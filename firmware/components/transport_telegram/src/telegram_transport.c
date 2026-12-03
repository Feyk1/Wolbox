#include "wolbox/telegram_transport.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cJSON.h"
#include "esp_app_desc.h"
#include "esp_crt_bundle.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "wolbox/device.h"
#include "wolbox/mac.h"
#include "wolbox/oui.h"
#include "wolbox/platform.h"
#include "wolbox/scan.h"
#include "wolbox/telegram.h"
#include "wolbox/time_sync.h"
#include "wolbox/wifi_mgr.h"
#include "wolbox/wol_service.h"

#define TG_BASE "https://api.telegram.org/bot"
#define TG_BODY_MAX 16384U
#define TG_TOKEN_MAX 128U
#define TG_CHAT_MAX 32U
#define TG_POLL_TIMEOUT_S 25
#define TG_TASK_STACK 12288U
#define TG_RATE_LIMIT 20U
#define TG_RATE_WINDOW_MS 60000U

typedef struct {
    char *buffer;
    size_t capacity;
    size_t length;
} tg_body_t;

static const char *TAG = "telegram";
static wolbox_config_service_t *s_config;
static TaskHandle_t s_task;
static volatile bool s_stop;
static volatile wolbox_telegram_state_t s_state = WOLBOX_TELEGRAM_DISABLED;
static char s_username[64];
static char s_poll_response[TG_BODY_MAX];
static uint32_t s_rate_start;
static uint16_t s_rate_count;

static esp_err_t http_event(esp_http_client_event_t *event)
{
    tg_body_t *body = (tg_body_t *)event->user_data;

    if ((event->event_id == HTTP_EVENT_ON_DATA) && (body != NULL) &&
        (event->data != NULL) && (event->data_len > 0)) {
        size_t available = body->capacity - body->length - 1U;
        size_t copy = (size_t)event->data_len;

        if (copy > available) {
            copy = available;
        }
        if (copy > 0U) {
            (void)memcpy(body->buffer + body->length, event->data, copy);
            body->length += copy;
            body->buffer[body->length] = '\0';
        }
    }
    return ESP_OK;
}

static bool http_request(const char *url, const char *post, char *response,
                         size_t capacity, int *status)
{
    esp_http_client_config_t config = {
        .url = url,
        .crt_bundle_attach = esp_crt_bundle_attach,
        .timeout_ms = 35000,
        .buffer_size = 2048,
        .buffer_size_tx = 2048,
    };
    tg_body_t body = {.buffer = response, .capacity = capacity, .length = 0U};
    esp_http_client_handle_t client;
    esp_err_t err;

    if ((url == NULL) || (response == NULL) || (capacity == 0U)) {
        return false;
    }
    response[0] = '\0';
    config.event_handler = http_event;
    config.user_data = &body;
    client = esp_http_client_init(&config);
    if (client == NULL) {
        return false;
    }
    if (post != NULL) {
        esp_http_client_set_method(client, HTTP_METHOD_POST);
        esp_http_client_set_header(client, "Content-Type", "application/json");
        esp_http_client_set_post_field(client, post, (int)strlen(post));
    }
    err = esp_http_client_perform(client);
    if (status != NULL) {
        *status = esp_http_client_get_status_code(client);
    }
    (void)esp_http_client_cleanup(client);
    return err == ESP_OK;
}

static bool parse_bool_ok(const char *json, cJSON **root_out)
{
    cJSON *root = cJSON_Parse(json);
    cJSON *ok;

    if (root == NULL) {
        return false;
    }
    ok = cJSON_GetObjectItemCaseSensitive(root, "ok");
    if (!cJSON_IsTrue(ok)) {
        cJSON_Delete(root);
        return false;
    }
    if (root_out != NULL) {
        *root_out = root;
    } else {
        cJSON_Delete(root);
    }
    return true;
}

bool telegram_validate_token(const char *token, char *username,
                             size_t username_size, char *name,
                             size_t name_size, int *http_status)
{
    char url[512];
    char response[2048];
    cJSON *root = NULL;
    cJSON *result;
    cJSON *value;
    int status = 0;

    if ((token == NULL) || (token[0] == '\0') ||
        (strlen(token) >= TG_TOKEN_MAX)) {
        return false;
    }
    (void)snprintf(url, sizeof(url), "%s%s/getMe", TG_BASE, token);
    (void)time_sync_wait(10000U);
    if (!http_request(url, NULL, response, sizeof(response), &status)) {
        if (http_status != NULL) {
            *http_status = status;
        }
        return false;
    }
    if (http_status != NULL) {
        *http_status = status;
    }
    if (status != 200) {
        return false;
    }
    if (!parse_bool_ok(response, &root)) {
        return false;
    }
    result = cJSON_GetObjectItemCaseSensitive(root, "result");
    value = cJSON_GetObjectItemCaseSensitive(result, "username");
    if (cJSON_IsString(value) && (username != NULL)) {
        (void)snprintf(username, username_size, "%s", value->valuestring);
        (void)snprintf(s_username, sizeof(s_username), "%s", value->valuestring);
    }
    value = cJSON_GetObjectItemCaseSensitive(result, "first_name");
    if (cJSON_IsString(value) && (name != NULL)) {
        (void)snprintf(name, name_size, "%s", value->valuestring);
    }
    cJSON_Delete(root);
    return true;
}

static bool send_message(int64_t chat_id, const char *text)
{
    char url[512];
    char response[2048];
    cJSON *root;
    cJSON *payload;
    char *json;
    int status = 0;
    bool ok;

    if ((s_config == NULL) || (text == NULL)) {
        return false;
    }
    {
        uint8_t token[TG_TOKEN_MAX];
        size_t token_len = sizeof(token) - 1U;

        if (!wolbox_config_service_open(s_config, "tg_token", token,
                                        &token_len)) {
            return false;
        }
        token[token_len] = '\0';
        (void)snprintf(url, sizeof(url), "%s%s/sendMessage", TG_BASE,
                       (char *)token);
        (void)memset(token, 0, sizeof(token));
    }
    root = cJSON_CreateObject();
    if (root == NULL) {
        return false;
    }
    cJSON_AddNumberToObject(root, "chat_id", (double)chat_id);
    cJSON_AddStringToObject(root, "text", text);
    json = cJSON_PrintUnformatted(root);
    cJSON_Delete(root);
    if (json == NULL) {
        return false;
    }
    ok = http_request(url, json, response, sizeof(response), &status);
    cJSON_free(json);
    if (!ok || (status != 200)) {
        ESP_LOGW(TAG, "sendMessage failed (HTTP %d)", status);
        return false;
    }
    payload = cJSON_Parse(response);
    ok = (payload != NULL) &&
         cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(payload, "ok"));
    cJSON_Delete(payload);
    return ok;
}

static void append(char *buffer, size_t size, const char *text)
{
    size_t used = strlen(buffer);

    if (used < size) {
        (void)snprintf(buffer + used, size - used, "%s", text);
    }
}

static void append_device_result(char *buffer, size_t size, const char *name,
                                 bool sent, const wolbox_wol_result_t *result)
{
    char line[160];
    const char *status = sent ? "enviado" : "fallo";
    char modes[96] = "";

    if (result != NULL) {
        if (result->limited) {
            append(modes, sizeof(modes), " limited");
        }
        if (result->directed) {
            append(modes, sizeof(modes), " directed");
        }
        if (result->unicast) {
            append(modes, sizeof(modes), " unicast");
        }
    }
    (void)snprintf(line, sizeof(line), "%s: %s%s\n", name, status, modes);
    append(buffer, size, line);
}

static void command_wol(const wolbox_telegram_request_t *request, int64_t chat)
{
    wolbox_device_list_t list;
    char targets[WOLBOX_TELEGRAM_ARG_SIZE];
    char reply[1200] = "";
    uint8_t mode = WOLBOX_DEVICE_MODE_AUTO;
    char *save = NULL;
    char *token;
    bool any = false;

    if (request->arg1[0] == '\0') {
        (void)send_message(chat, "Uso: /wol <nombre|mac|all> [auto|broadcast|unicast]");
        return;
    }
    if (request->has_mode) {
        if (strcmp(request->mode, "broadcast") == 0) {
            mode = WOLBOX_DEVICE_MODE_BROADCAST;
        } else if (strcmp(request->mode, "unicast") == 0) {
            mode = WOLBOX_DEVICE_MODE_UNICAST;
        }
    }
    if (!wolbox_config_service_devices_load(s_config, &list)) {
        (void)send_message(chat, "No pude leer los equipos guardados.");
        return;
    }
    (void)snprintf(targets, sizeof(targets), "%s", request->arg1);
    if (strcmp(targets, "all") == 0) {
        size_t i;

        if (list.count == 0U) {
            (void)send_message(chat, "No hay equipos guardados.");
            return;
        }
        for (i = 0U; i < (size_t)list.count; i++) {
            wolbox_wol_result_t result;
            uint8_t target_mode = request->has_mode ? mode : list.items[i].mode;
            bool sent = wolbox_wol_send(
                list.items[i].mac, target_mode,
                ((list.items[i].last_ip[0] | list.items[i].last_ip[1] |
                  list.items[i].last_ip[2] | list.items[i].last_ip[3]) != 0U)
                    ? list.items[i].last_ip
                    : NULL,
                &result);
            append_device_result(reply, sizeof(reply), list.items[i].name, sent,
                                 &result);
            any = any || sent;
        }
        (void)send_message(chat, any ? reply : "No se pudo enviar ningún paquete.");
        return;
    }
    for (token = strtok_r(targets, ",", &save); token != NULL;
         token = strtok_r(NULL, ",", &save)) {
        uint8_t mac[WOLBOX_MAC_SIZE];
        int index;
        wolbox_wol_result_t result;
        bool sent;
        uint8_t target_mode;
        const uint8_t *last_ip = NULL;

        while (*token == ' ') {
            token++;
        }
        if (wolbox_mac_parse(token, mac)) {
            sent = wolbox_wol_send(mac, mode, NULL, &result);
            append_device_result(reply, sizeof(reply), token, sent, &result);
            any = any || sent;
            continue;
        }
        index = wolbox_device_list_find(&list, token);
        if (index < 0) {
            char line[96];
            (void)snprintf(line, sizeof(line), "%s: no encontrado\n", token);
            append(reply, sizeof(reply), line);
            continue;
        }
        target_mode = request->has_mode ? mode : list.items[index].mode;
        if ((list.items[index].last_ip[0] | list.items[index].last_ip[1] |
             list.items[index].last_ip[2] | list.items[index].last_ip[3]) !=
            0U) {
            last_ip = list.items[index].last_ip;
        }
        sent = wolbox_wol_send(list.items[index].mac, target_mode, last_ip,
                               &result);
        append_device_result(reply, sizeof(reply), list.items[index].name, sent,
                             &result);
        any = any || sent;
    }
    (void)send_message(chat, any ? reply : "No se pudo enviar el paquete.");
}

static void command_devices(int64_t chat)
{
    wolbox_device_list_t list;
    char reply[1200] = "";

    if (!wolbox_config_service_devices_load(s_config, &list)) {
        (void)send_message(chat, "No pude leer los equipos.");
        return;
    }
    if (list.count == 0U) {
        (void)send_message(chat, "No hay equipos guardados.");
        return;
    }
    for (uint16_t i = 0U; i < list.count; i++) {
        char line[128];
        char mac[WOLBOX_MAC_TEXT_SIZE];

        (void)wolbox_mac_format(list.items[i].mac, mac);
        (void)snprintf(line, sizeof(line), "%s · %s\n", list.items[i].name, mac);
        append(reply, sizeof(reply), line);
    }
    (void)send_message(chat, reply);
}

static void command_add(const wolbox_telegram_request_t *request, int64_t chat)
{
    wolbox_device_list_t list;
    wolbox_device_t device;
    uint8_t mode = WOLBOX_DEVICE_MODE_AUTO;

    (void)memset(&device, 0, sizeof(device));
    if ((!wolbox_mac_parse(request->arg2, device.mac)) ||
        (strlen(request->arg1) >= WOLBOX_DEVICE_NAME_SIZE)) {
        (void)send_message(chat, "Uso: /add <nombre> <MAC> [auto|broadcast|unicast]");
        return;
    }
    if (request->has_mode) {
        if (strcmp(request->mode, "broadcast") == 0) {
            mode = WOLBOX_DEVICE_MODE_BROADCAST;
        } else if (strcmp(request->mode, "unicast") == 0) {
            mode = WOLBOX_DEVICE_MODE_UNICAST;
        }
    }
    (void)memcpy(device.name, request->arg1, strlen(request->arg1) + 1U);
    device.mode = mode;
    if (!wolbox_config_service_devices_load(s_config, &list) ||
        (!wolbox_device_list_add(&list, &device)) ||
        (!wolbox_config_service_devices_save(s_config, &list))) {
        (void)send_message(chat, "No pude añadir el equipo.");
        return;
    }
    (void)send_message(chat, "Equipo añadido.");
}

static void command_scan(int64_t chat)
{
    wolbox_scan_host_t *hosts;
    size_t count = 0U;
    uint32_t duration = 0U;
    char reply[1600] = "";

    hosts = calloc(WOLBOX_SCAN_MAX_HOSTS, sizeof(*hosts));
    if (hosts == NULL) {
        (void)send_message(chat, "Sin memoria para escanear.");
        return;
    }
    if (!wolbox_scan_lan(3000U, hosts, WOLBOX_SCAN_MAX_HOSTS, &count,
                         &duration)) {
        free(hosts);
        (void)send_message(chat, "El escaneo falló.");
        return;
    }
    for (size_t i = 0U; i < count; i++) {
        char line[128];
        char mac[WOLBOX_MAC_TEXT_SIZE];
        const char *vendor = wolbox_oui_vendor(hosts[i].mac);

        (void)wolbox_mac_format(hosts[i].mac, mac);
        (void)snprintf(line, sizeof(line), "%u.%u.%u.%u · %s%s%s\n",
                       hosts[i].ip[0], hosts[i].ip[1], hosts[i].ip[2],
                       hosts[i].ip[3], mac, vendor ? " · " : "",
                       vendor ? vendor : "");
        append(reply, sizeof(reply), line);
    }
    free(hosts);
    if (count == 0U) {
        (void)send_message(chat, "No encontré equipos despiertos.");
    } else {
        (void)send_message(chat, reply);
    }
}

static void command_status(int64_t chat)
{
    char ip[16] = "";
    char reply[320];
    const char *state = "WiFi desconectada";

    (void)wifi_mgr_get_ip(ip, sizeof(ip));
    if (wifi_mgr_state() == WIFI_MGR_STA_CONNECTED) {
        state = "WiFi conectada";
    }
    (void)snprintf(reply, sizeof(reply), "%s\nIP: %s\nHeap: %u KB\nVersión: %s",
                   state, ip[0] ? ip : "—",
                   (unsigned)(esp_get_free_heap_size() / 1024U),
                   esp_app_get_description()->version);
    (void)send_message(chat, reply);
}

static bool chat_allowed(int64_t chat_id, int64_t allowed)
{
    return (allowed != 0) && (chat_id == allowed);
}

static void handle_update(cJSON *update, int64_t allowed_chat,
                          int64_t *offset)
{
    cJSON *message = cJSON_GetObjectItemCaseSensitive(update, "message");
    cJSON *chat = cJSON_GetObjectItemCaseSensitive(message, "chat");
    cJSON *chat_id = cJSON_GetObjectItemCaseSensitive(chat, "id");
    cJSON *text = cJSON_GetObjectItemCaseSensitive(message, "text");
    cJSON *update_id = cJSON_GetObjectItemCaseSensitive(update, "update_id");
    wolbox_telegram_request_t request;
    int64_t chat_value;

    if (cJSON_IsNumber(update_id)) {
        *offset = (int64_t)update_id->valuedouble + 1;
    }
    if ((!cJSON_IsNumber(chat_id)) || (!cJSON_IsString(text))) {
        return;
    }
    chat_value = (int64_t)chat_id->valuedouble;
    if (!chat_allowed(chat_value, allowed_chat)) {
        return;
    }
    if (++s_rate_count == 1U) {
        s_rate_start = (uint32_t)wolbox_time_ms();
    }
    if ((uint32_t)wolbox_time_ms() - s_rate_start > TG_RATE_WINDOW_MS) {
        s_rate_start = (uint32_t)wolbox_time_ms();
        s_rate_count = 1U;
    }
    if (s_rate_count > TG_RATE_LIMIT) {
        (void)send_message(chat_value, "Demasiados comandos; espera un minuto.");
        return;
    }
    if (!wolbox_telegram_parse(text->valuestring, &request)) {
        (void)send_message(chat_value, "No entendí el comando. Usa /help.");
        return;
    }
    switch (request.command) {
    case WOLBOX_TELEGRAM_WOL:
        command_wol(&request, chat_value);
        break;
    case WOLBOX_TELEGRAM_STATUS:
        command_status(chat_value);
        break;
    case WOLBOX_TELEGRAM_DEVICES:
        command_devices(chat_value);
        break;
    case WOLBOX_TELEGRAM_ADD:
        command_add(&request, chat_value);
        break;
    case WOLBOX_TELEGRAM_SCAN:
        command_scan(chat_value);
        break;
    case WOLBOX_TELEGRAM_REBOOT:
        (void)send_message(chat_value, "Reiniciando Wolbox…");
        vTaskDelay(pdMS_TO_TICKS(500));
        (void)wolbox_config_service_clean_reboot(s_config);
        break;
    case WOLBOX_TELEGRAM_TUNNEL:
        (void)send_message(chat_value,
                           "Configura el relay desde el panel local de Wolbox.");
        break;
    case WOLBOX_TELEGRAM_CONFIRM:
        (void)send_message(chat_value, "No hay nada pendiente de confirmar.");
        break;
    case WOLBOX_TELEGRAM_HELP:
    case WOLBOX_TELEGRAM_UNKNOWN:
    default:
        (void)send_message(chat_value,
                           "Comandos:\n/wol <nombre|mac|all>\n/status\n"
                           "/devices\n/add <nombre> <mac> [auto|broadcast|unicast]\n/scan\n/reboot\n/help");
        break;
    }
}

static bool load_credentials(char *token, char *chat_text, int64_t *chat_id)
{
    size_t token_len = TG_TOKEN_MAX - 1U;
    size_t chat_len = TG_CHAT_MAX - 1U;
    char *end = NULL;

    if (!wolbox_config_service_open(s_config, "tg_token", (uint8_t *)token,
                                    &token_len)) {
        return false;
    }
    token[token_len] = '\0';
    if (!wolbox_config_service_open(s_config, "tg_chat", (uint8_t *)chat_text,
                                    &chat_len)) {
        (void)memset(token, 0, TG_TOKEN_MAX);
        return false;
    }
    chat_text[chat_len] = '\0';
    *chat_id = strtoll(chat_text, &end, 10);
    if ((end == chat_text) || (*end != '\0') || (*chat_id == 0)) {
        (void)memset(token, 0, TG_TOKEN_MAX);
        return false;
    }
    return true;
}

static void telegram_task(void *arg)
{
    uint32_t backoff = 1000U;
    int64_t offset = 0;

    (void)arg;
    for (;;) {
        char token[TG_TOKEN_MAX];
        char chat_text[TG_CHAT_MAX];
        int64_t allowed_chat = 0;
        bool enabled;

        if (s_stop) {
            break;
        }
        enabled = (s_config->settings.channels_enabled &
                   WOLBOX_CHANNEL_TELEGRAM) != 0U;
        if (!enabled) {
            s_state = WOLBOX_TELEGRAM_DISABLED;
            vTaskDelay(pdMS_TO_TICKS(5000));
            continue;
        }
        if (s_state != WOLBOX_TELEGRAM_ONLINE) {
            s_state = WOLBOX_TELEGRAM_CONNECTING;
        }
        if (!load_credentials(token, chat_text, &allowed_chat)) {
            s_state = WOLBOX_TELEGRAM_CONFIGURING;
            vTaskDelay(pdMS_TO_TICKS(5000));
            continue;
        }
        if (wifi_mgr_state() != WIFI_MGR_STA_CONNECTED) {
            s_state = WOLBOX_TELEGRAM_CONNECTING;
            (void)memset(token, 0, sizeof(token));
            vTaskDelay(pdMS_TO_TICKS(2000));
            continue;
        }
        if (!time_sync_wait(10000U)) {
            s_state = WOLBOX_TELEGRAM_BACKOFF;
            (void)memset(token, 0, sizeof(token));
            vTaskDelay(pdMS_TO_TICKS(5000));
            continue;
        }
        if (s_username[0] == '\0') {
            char username[64];
            char name[64];
            int identity_status = 0;

            if (!telegram_validate_token(token, username, sizeof(username),
                                         name, sizeof(name),
                                         &identity_status)) {
                if (identity_status == 401) {
                    s_state = WOLBOX_TELEGRAM_ERROR;
                    (void)memset(token, 0, sizeof(token));
                    vTaskDelay(pdMS_TO_TICKS(60000));
                    continue;
                }
            }
        }
        {
            char url[512];
            int status = 0;
            cJSON *root = NULL;
            cJSON *result;

            (void)snprintf(url, sizeof(url), "%s%s/getUpdates?timeout=%d&offset=%lld",
                           TG_BASE, token, TG_POLL_TIMEOUT_S,
                           (long long)offset);
            if (!http_request(url, NULL, s_poll_response,
                              sizeof(s_poll_response), &status)) {
                s_state = WOLBOX_TELEGRAM_BACKOFF;
                ESP_LOGW(TAG, "getUpdates failed (HTTP %d)", status);
                vTaskDelay(pdMS_TO_TICKS(backoff));
                backoff = (backoff < 30000U) ? backoff * 2U : 30000U;
                (void)memset(token, 0, sizeof(token));
                continue;
            }
            if (status == 401) {
                s_state = WOLBOX_TELEGRAM_ERROR;
                ESP_LOGE(TAG, "token rejected; reconfigure Telegram");
                vTaskDelay(pdMS_TO_TICKS(60000));
                (void)memset(token, 0, sizeof(token));
                continue;
            }
            if ((status != 200) || (!parse_bool_ok(s_poll_response, &root))) {
                s_state = WOLBOX_TELEGRAM_BACKOFF;
                vTaskDelay(pdMS_TO_TICKS(backoff));
                backoff = (backoff < 30000U) ? backoff * 2U : 30000U;
                (void)memset(token, 0, sizeof(token));
                continue;
            }
            backoff = 1000U;
            s_state = WOLBOX_TELEGRAM_ONLINE;
            result = cJSON_GetObjectItemCaseSensitive(root, "result");
            if (cJSON_IsArray(result)) {
                cJSON *update;
                cJSON_ArrayForEach(update, result) {
                    handle_update(update, allowed_chat, &offset);
                }
            }
            cJSON_Delete(root);
        }
        (void)memset(token, 0, sizeof(token));
        (void)memset(chat_text, 0, sizeof(chat_text));
    }
    s_state = WOLBOX_TELEGRAM_DISABLED;
    s_task = NULL;
    vTaskDelete(NULL);
}

bool telegram_start(wolbox_config_service_t *config)
{
    if (config == NULL) {
        return false;
    }
    s_config = config;
    if (s_task != NULL) {
        return true;
    }
    s_stop = false;
    if (xTaskCreate(telegram_task, "telegram", TG_TASK_STACK, NULL, 4,
                    &s_task) != pdPASS) {
        s_task = NULL;
        return false;
    }
    return true;
}

void telegram_stop(void)
{
    s_stop = true;
}

const char *telegram_state_name(void)
{
    switch (s_state) {
    case WOLBOX_TELEGRAM_CONFIGURING:
        return "configuring";
    case WOLBOX_TELEGRAM_CONNECTING:
        return "connecting";
    case WOLBOX_TELEGRAM_ONLINE:
        return "online";
    case WOLBOX_TELEGRAM_BACKOFF:
        return "backoff";
    case WOLBOX_TELEGRAM_ERROR:
        return "error";
    case WOLBOX_TELEGRAM_DISABLED:
    default:
        return "disabled";
    }
}

const char *telegram_bot_username(void)
{
    return s_username;
}
