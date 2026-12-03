#include "wolbox/worker_transport.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cJSON.h"
#include "esp_app_desc.h"
#include "esp_crt_bundle.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_websocket_client.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "wolbox/device.h"
#include "wolbox/mac.h"
#include "wolbox/platform.h"
#include "wolbox/telegram_transport.h"
#include "wolbox/wifi_mgr.h"
#include "wolbox/wol_service.h"

#define WORKER_TASK_STACK 12288U
#define WORKER_RX_MAX 4096U
#define WORKER_URL_MAX 256U
#define WORKER_TOKEN_MAX 256U

static const char *TAG = "worker";
static wolbox_config_service_t *s_config;
static esp_websocket_client_handle_t s_client;
static TaskHandle_t s_task;
static volatile bool s_stop;
static volatile bool s_reload;
static volatile wolbox_worker_state_t s_state = WOLBOX_WORKER_DISABLED;
static char s_rx[WORKER_RX_MAX];
static size_t s_rx_len;
static char s_detail[96];

static void set_state(wolbox_worker_state_t state)
{
    s_state = state;
}

static bool send_json(cJSON *root)
{
    char *text;
    int sent;
    bool ok;

    if (s_client == NULL) {
        cJSON_Delete(root);
        return false;
    }
    text = cJSON_PrintUnformatted(root);
    cJSON_Delete(root);
    if (text == NULL) {
        return false;
    }
    sent = esp_websocket_client_send_text(s_client, text, (int)strlen(text),
                                          pdMS_TO_TICKS(5000));
    free(text);
    ok = sent >= 0;
    return ok;
}

static cJSON *status_payload(void)
{
    cJSON *root = cJSON_CreateObject();
    char ip[16] = "";
    cJSON *wifi;
    cJSON *channels;

    if (root == NULL) {
        return NULL;
    }
    (void)wifi_mgr_get_ip(ip, sizeof(ip));
    cJSON_AddStringToObject(root, "device_id", s_config->settings.device_id);
    cJSON_AddStringToObject(root, "version",
                            esp_app_get_description()->version);
    cJSON_AddNumberToObject(root, "uptime_s",
                            (double)(wolbox_time_ms() / 1000U));
    wifi = cJSON_AddObjectToObject(root, "wifi");
    if (wifi != NULL) {
        cJSON_AddBoolToObject(wifi, "connected",
                              wifi_mgr_state() == WIFI_MGR_STA_CONNECTED);
        cJSON_AddStringToObject(wifi, "ssid", s_config->settings.wifi_ssid);
        cJSON_AddStringToObject(wifi, "ip", ip);
        cJSON_AddNumberToObject(wifi, "rssi", 0);
    }
    cJSON_AddNumberToObject(root, "heap_free",
                            (double)esp_get_free_heap_size());
    channels = cJSON_AddObjectToObject(root, "channels");
    if (channels != NULL) {
        cJSON_AddStringToObject(channels, "telegram", telegram_state_name());
        cJSON_AddStringToObject(channels, "worker", worker_state_name());
        cJSON_AddStringToObject(channels, "tailscale", "disabled");
    }
    cJSON_AddNullToObject(root, "last_wake");
    return root;
}

static cJSON *device_list_payload(void)
{
    wolbox_device_list_t list;
    cJSON *root = cJSON_CreateObject();
    cJSON *array;

    if (root == NULL) {
        return NULL;
    }
    if (!wolbox_config_service_devices_load(s_config, &list)) {
        cJSON_Delete(root);
        return NULL;
    }
    array = cJSON_AddArrayToObject(root, "devices");
    if (array == NULL) {
        cJSON_Delete(root);
        return NULL;
    }
    for (uint16_t i = 0U; i < list.count; i++) {
        cJSON *item = cJSON_CreateObject();
        char mac[WOLBOX_MAC_TEXT_SIZE];

        if (item == NULL) {
            cJSON_Delete(root);
            return NULL;
        }
        (void)wolbox_mac_format(list.items[i].mac, mac);
        cJSON_AddStringToObject(item, "id", list.items[i].name);
        cJSON_AddStringToObject(item, "name", list.items[i].name);
        cJSON_AddStringToObject(item, "mac", mac);
        cJSON_AddStringToObject(item, "mode",
                                list.items[i].mode == WOLBOX_DEVICE_MODE_BROADCAST
                                    ? "broadcast"
                                    : (list.items[i].mode ==
                                               WOLBOX_DEVICE_MODE_UNICAST
                                           ? "unicast"
                                           : "auto"));
        if ((list.items[i].last_ip[0] | list.items[i].last_ip[1] |
             list.items[i].last_ip[2] | list.items[i].last_ip[3]) != 0U) {
            char ip[16];

            (void)snprintf(ip, sizeof(ip), "%u.%u.%u.%u",
                           list.items[i].last_ip[0],
                           list.items[i].last_ip[1],
                           list.items[i].last_ip[2],
                           list.items[i].last_ip[3]);
            cJSON_AddStringToObject(item, "last_ip", ip);
        }
        cJSON_AddItemToArray(array, item);
    }
    return root;
}

static void add_modes(cJSON *item, const wolbox_wol_result_t *result)
{
    cJSON *sent = cJSON_AddArrayToObject(item, "sent");
    cJSON *failed = cJSON_AddArrayToObject(item, "failed");

    if (result->limited) {
        cJSON_AddItemToArray(sent, cJSON_CreateString("limited_broadcast"));
    }
    if (result->directed) {
        cJSON_AddItemToArray(sent, cJSON_CreateString("directed_broadcast"));
    }
    if (result->unicast) {
        cJSON_AddItemToArray(sent, cJSON_CreateString("unicast"));
    }
    if (!result->limited && !result->directed && !result->unicast) {
        cJSON_AddItemToArray(failed, cJSON_CreateString("all"));
    }
}

static void send_ack(const char *id, cJSON *payload)
{
    cJSON *root;

    if (payload == NULL) {
        return;
    }
    root = cJSON_CreateObject();
    if (root == NULL) {
        cJSON_Delete(payload);
        return;
    }
    cJSON_AddNumberToObject(root, "v", 1);
    cJSON_AddStringToObject(root, "type", "ack");
    if (id != NULL) {
        cJSON_AddStringToObject(root, "id", id);
    }
    cJSON_AddItemToObject(root, "payload", payload);
    (void)send_json(root);
}

static void send_nack(const char *id, const char *code, const char *message)
{
    cJSON *root = cJSON_CreateObject();
    cJSON *payload;
    cJSON *error;

    if (root == NULL) {
        return;
    }
    cJSON_AddNumberToObject(root, "v", 1);
    cJSON_AddStringToObject(root, "type", "nack");
    if (id != NULL) {
        cJSON_AddStringToObject(root, "id", id);
    }
    payload = cJSON_AddObjectToObject(root, "payload");
    error = cJSON_AddObjectToObject(payload, "error");
    if (error != NULL) {
        cJSON_AddStringToObject(error, "code", code);
        cJSON_AddStringToObject(error, "message", message);
    }
    (void)send_json(root);
}

static bool resolve_target(const char *name, uint8_t mac[6], uint8_t *mode,
                           uint8_t last_ip[4], bool *has_ip)
{
    wolbox_device_list_t list;
    int index;

    if (!wolbox_config_service_devices_load(s_config, &list)) {
        return false;
    }
    index = wolbox_device_list_find(&list, name);
    if (index < 0) {
        return false;
    }
    (void)memcpy(mac, list.items[index].mac, 6U);
    *mode = list.items[index].mode;
    *has_ip = (list.items[index].last_ip[0] | list.items[index].last_ip[1] |
               list.items[index].last_ip[2] | list.items[index].last_ip[3]) !=
              0U;
    if (*has_ip) {
        (void)memcpy(last_ip, list.items[index].last_ip, 4U);
    }
    return true;
}

static void handle_wake_batch(const char *id, cJSON *payload)
{
    wolbox_device_list_t list;
    cJSON *targets = cJSON_GetObjectItemCaseSensitive(payload, "targets");
    bool all = cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(payload, "all"));
    const char *mode_text = cJSON_GetStringValue(
        cJSON_GetObjectItemCaseSensitive(payload, "mode"));
    uint8_t mode = WOLBOX_DEVICE_MODE_AUTO;
    cJSON *response;
    cJSON *results;
    bool all_ok = true;

    if ((mode_text != NULL) && (strcmp(mode_text, "broadcast") == 0)) {
        mode = WOLBOX_DEVICE_MODE_BROADCAST;
    } else if ((mode_text != NULL) && (strcmp(mode_text, "unicast") == 0)) {
        mode = WOLBOX_DEVICE_MODE_UNICAST;
    }
    if (!wolbox_config_service_devices_load(s_config, &list)) {
        send_nack(id, "INTERNAL", "could not load devices");
        return;
    }
    response = cJSON_CreateObject();
    if (response == NULL) {
        send_nack(id, "INTERNAL", "out of memory");
        return;
    }
    results = cJSON_AddArrayToObject(response, "results");
    if (all) {
        for (uint16_t i = 0U; i < list.count; i++) {
            cJSON *item = cJSON_CreateObject();
            wolbox_wol_result_t result;
            bool has_ip = (list.items[i].last_ip[0] | list.items[i].last_ip[1] |
                           list.items[i].last_ip[2] |
                           list.items[i].last_ip[3]) != 0U;
            bool sent = wolbox_wol_send(
                list.items[i].mac,
                mode != WOLBOX_DEVICE_MODE_AUTO ? mode : list.items[i].mode,
                has_ip ? list.items[i].last_ip : NULL, &result);

            if (item == NULL) {
                continue;
            }
            cJSON_AddStringToObject(item, "target", list.items[i].name);
            add_modes(item, &result);
            cJSON_AddItemToArray(results, item);
            all_ok = all_ok && sent;
        }
    } else if (cJSON_IsArray(targets)) {
        cJSON *entry;

        cJSON_ArrayForEach(entry, targets) {
            const char *name = cJSON_GetStringValue(entry);
            uint8_t mac[6];
            uint8_t target_mode = mode;
            uint8_t last_ip[4] = {0};
            bool has_ip = false;
            cJSON *item;
            wolbox_wol_result_t result;
            bool sent;

            if ((name == NULL) || (name[0] == '\0')) {
                continue;
            }
            item = cJSON_CreateObject();
            if (item == NULL) {
                continue;
            }
            cJSON_AddStringToObject(item, "target", name);
            if (!resolve_target(name, mac, &target_mode, last_ip, &has_ip)) {
                cJSON *error = cJSON_AddObjectToObject(item, "error");
                if (error != NULL) {
                    cJSON_AddStringToObject(error, "code", "NOT_FOUND");
                    cJSON_AddStringToObject(error, "message", "unknown device");
                }
                all_ok = false;
                cJSON_AddItemToArray(results, item);
                continue;
            }
            if (mode != WOLBOX_DEVICE_MODE_AUTO) {
                target_mode = mode;
            }
            sent = wolbox_wol_send(mac, target_mode, has_ip ? last_ip : NULL,
                                   &result);
            add_modes(item, &result);
            cJSON_AddItemToArray(results, item);
            all_ok = all_ok && sent;
        }
    } else {
        cJSON_Delete(response);
        send_nack(id, "INVALID_ARGUMENT", "targets or all required");
        return;
    }
    cJSON_AddBoolToObject(response, "ok", all_ok);
    send_ack(id, response);
}

static void handle_wake(const char *id, cJSON *payload)
{
    if ((cJSON_GetObjectItemCaseSensitive(payload, "targets") != NULL) ||
        (cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(payload, "all")))) {
        handle_wake_batch(id, payload);
        return;
    }
    const char *name = cJSON_GetStringValue(
        cJSON_GetObjectItemCaseSensitive(payload, "name"));
    const char *mac_text = cJSON_GetStringValue(
        cJSON_GetObjectItemCaseSensitive(payload, "mac"));
    const char *mode_text = cJSON_GetStringValue(
        cJSON_GetObjectItemCaseSensitive(payload, "mode"));
    uint8_t mac[6];
    uint8_t mode = WOLBOX_DEVICE_MODE_AUTO;
    uint8_t last_ip[4] = {0};
    bool has_ip = false;
    wolbox_wol_result_t result;
    cJSON *response;
    bool sent;

    if ((mode_text != NULL) && (strcmp(mode_text, "broadcast") == 0)) {
        mode = WOLBOX_DEVICE_MODE_BROADCAST;
    } else if ((mode_text != NULL) && (strcmp(mode_text, "unicast") == 0)) {
        mode = WOLBOX_DEVICE_MODE_UNICAST;
    }
    if (name != NULL) {
        if (!resolve_target(name, mac, &mode, last_ip, &has_ip)) {
            send_nack(id, "NOT_FOUND", "unknown device");
            return;
        }
    } else if ((mac_text != NULL) && (wolbox_mac_parse(mac_text, mac))) {
        has_ip = false;
    } else {
        send_nack(id, "INVALID_ARGUMENT", "name or mac required");
        return;
    }
    sent = wolbox_wol_send(mac, mode, has_ip ? last_ip : NULL, &result);
    response = cJSON_CreateObject();
    if (response == NULL) {
        send_nack(id, "INTERNAL", "out of memory");
        return;
    }
    cJSON_AddBoolToObject(response, "ok", sent);
    if (name != NULL) {
        cJSON_AddStringToObject(response, "target", name);
    }
    add_modes(response, &result);
    send_ack(id, response);
}

static void handle_message(const char *data, size_t length)
{
    cJSON *root = cJSON_ParseWithLength(data, length);
    cJSON *type;
    cJSON *id;
    cJSON *payload;
    const char *type_text;
    const char *id_text;

    if (root == NULL) {
        return;
    }
    type = cJSON_GetObjectItemCaseSensitive(root, "type");
    id = cJSON_GetObjectItemCaseSensitive(root, "id");
    payload = cJSON_GetObjectItemCaseSensitive(root, "payload");
    type_text = cJSON_GetStringValue(type);
    id_text = cJSON_GetStringValue(id);
    if (type_text == NULL) {
        cJSON_Delete(root);
        return;
    }
    if (strcmp(type_text, "ping") == 0) {
        cJSON *pong = cJSON_CreateObject();
        if (pong != NULL) {
            cJSON_AddNumberToObject(pong, "v", 1);
            cJSON_AddStringToObject(pong, "type", "pong");
            if (id_text != NULL) {
                cJSON_AddStringToObject(pong, "id", id_text);
            }
            (void)send_json(pong);
        }
    } else if (strcmp(type_text, "status") == 0) {
        send_ack(id_text, status_payload());
    } else if (strcmp(type_text, "devices") == 0) {
        send_ack(id_text, device_list_payload());
    } else if (strcmp(type_text, "wake") == 0) {
        handle_wake(id_text, payload);
    } else if (strcmp(type_text, "reboot") == 0) {
        cJSON *response = cJSON_CreateObject();
        if (response != NULL) {
            cJSON_AddBoolToObject(response, "ok", true);
            send_ack(id_text, response);
        }
        vTaskDelay(pdMS_TO_TICKS(500));
        (void)wolbox_config_service_clean_reboot(s_config);
    } else if (strcmp(type_text, "pong") != 0) {
        send_nack(id_text, "NOT_SUPPORTED", "unknown command");
    }
    cJSON_Delete(root);
}

static void websocket_event(void *arg, esp_event_base_t base, int32_t event_id,
                            void *event_data)
{
    esp_websocket_event_data_t *data = (esp_websocket_event_data_t *)event_data;

    (void)arg;
    (void)base;
    switch (event_id) {
    case WEBSOCKET_EVENT_CONNECTED: {
        cJSON *hello = cJSON_CreateObject();
        cJSON *payload;

        set_state(WOLBOX_WORKER_ONLINE);
        ESP_LOGI(TAG, "connected");
        if (hello == NULL) {
            break;
        }
        cJSON_AddNumberToObject(hello, "v", 1);
        cJSON_AddStringToObject(hello, "type", "hello");
        payload = cJSON_AddObjectToObject(hello, "payload");
        if (payload != NULL) {
            cJSON_AddStringToObject(payload, "device_id",
                                    s_config->settings.device_id);
            cJSON_AddStringToObject(payload, "version",
                                    esp_app_get_description()->version);
        }
        (void)send_json(hello);
        break;
    }
    case WEBSOCKET_EVENT_DISCONNECTED:
        set_state(WOLBOX_WORKER_BACKOFF);
        break;
    case WEBSOCKET_EVENT_ERROR:
        set_state(WOLBOX_WORKER_ERROR);
        break;
    case WEBSOCKET_EVENT_DATA:
        if ((data == NULL) || (data->op_code != 0x1) ||
            (data->data_len <= 0)) {
            break;
        }
        if (data->payload_offset == 0) {
            s_rx_len = 0U;
        }
        if ((s_rx_len + (size_t)data->data_len) >= sizeof(s_rx)) {
            s_rx_len = 0U;
            break;
        }
        (void)memcpy(s_rx + s_rx_len, data->data_ptr, (size_t)data->data_len);
        s_rx_len += (size_t)data->data_len;
        if ((data->payload_len <= 0) ||
            (data->payload_offset + data->data_len >= data->payload_len)) {
            handle_message(s_rx, s_rx_len);
            s_rx_len = 0U;
        }
        break;
    default:
        break;
    }
}

static bool load_config(char *url, char *token)
{
    size_t url_len = WORKER_URL_MAX - 1U;
    size_t token_len = WORKER_TOKEN_MAX - 1U;

    if (!wolbox_config_service_open(s_config, "worker_url", (uint8_t *)url,
                                    &url_len)) {
        return false;
    }
    url[url_len] = '\0';
    if (!wolbox_config_service_open(s_config, "worker_token", (uint8_t *)token,
                                    &token_len)) {
        (void)memset(url, 0, WORKER_URL_MAX);
        return false;
    }
    token[token_len] = '\0';
    (void)snprintf(s_detail, sizeof(s_detail), "%s", url);
    return true;
}

static bool start_client(const char *url, const char *token)
{
    esp_websocket_client_config_t config = {
        .reconnect_timeout_ms = 5000,
        .network_timeout_ms = 10000,
        .crt_bundle_attach = esp_crt_bundle_attach,
    };
    char uri[WORKER_URL_MAX + 96U];
    char header[WORKER_TOKEN_MAX + 32U];

    if (strncmp(url, "ws://", 5U) != 0 && strncmp(url, "wss://", 6U) != 0) {
        ESP_LOGW(TAG, "worker URL must start with ws:// or wss://");
        return false;
    }
    (void)snprintf(uri, sizeof(uri), "%s/ws/device?device=%s", url,
                   s_config->settings.device_id);
    (void)snprintf(header, sizeof(header), "Bearer %s", token);
    config.uri = uri;
    s_client = esp_websocket_client_init(&config);
    if (s_client == NULL) {
        return false;
    }
    (void)esp_websocket_client_append_header(s_client, "Authorization", header);
    (void)esp_websocket_register_events(s_client, WEBSOCKET_EVENT_ANY,
                                        websocket_event, NULL);
    if (esp_websocket_client_start(s_client) != ESP_OK) {
        (void)esp_websocket_client_destroy(s_client);
        s_client = NULL;
        return false;
    }
    set_state(WOLBOX_WORKER_CONNECTING);
    return true;
}

static void stop_client(void)
{
    if (s_client != NULL) {
        (void)esp_websocket_client_stop(s_client);
        (void)esp_websocket_client_destroy(s_client);
        s_client = NULL;
    }
}

static void worker_task(void *arg)
{
    (void)arg;
    for (;;) {
        char url[WORKER_URL_MAX];
        char token[WORKER_TOKEN_MAX];
        bool enabled;

        if (s_stop) {
            break;
        }
        if (s_reload) {
            s_reload = false;
            stop_client();
            s_rx_len = 0U;
        }
        enabled = (s_config->settings.channels_enabled &
                   WOLBOX_CHANNEL_WORKER) != 0U;
        if (!enabled) {
            stop_client();
            set_state(WOLBOX_WORKER_DISABLED);
            vTaskDelay(pdMS_TO_TICKS(5000));
            continue;
        }
        if (!load_config(url, token)) {
            stop_client();
            set_state(WOLBOX_WORKER_CONFIGURING);
            vTaskDelay(pdMS_TO_TICKS(5000));
            continue;
        }
        if (wifi_mgr_state() != WIFI_MGR_STA_CONNECTED) {
            stop_client();
            set_state(WOLBOX_WORKER_CONNECTING);
            (void)memset(token, 0, sizeof(token));
            vTaskDelay(pdMS_TO_TICKS(2000));
            continue;
        }
        if (s_client == NULL) {
            if (!start_client(url, token)) {
                set_state(WOLBOX_WORKER_ERROR);
                (void)memset(token, 0, sizeof(token));
                vTaskDelay(pdMS_TO_TICKS(5000));
                continue;
            }
        }
        (void)memset(token, 0, sizeof(token));
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
    stop_client();
    set_state(WOLBOX_WORKER_DISABLED);
    s_task = NULL;
    vTaskDelete(NULL);
}

bool worker_start(wolbox_config_service_t *config)
{
    if (config == NULL) {
        return false;
    }
    s_config = config;
    if (s_task != NULL) {
        return true;
    }
    s_stop = false;
    if (xTaskCreate(worker_task, "worker", WORKER_TASK_STACK, NULL, 4,
                    &s_task) != pdPASS) {
        s_task = NULL;
        return false;
    }
    return true;
}

void worker_stop(void)
{
    s_stop = true;
}

void worker_reload(void)
{
    s_reload = true;
}

const char *worker_state_name(void)
{
    switch (s_state) {
    case WOLBOX_WORKER_CONFIGURING:
        return "configuring";
    case WOLBOX_WORKER_CONNECTING:
        return "connecting";
    case WOLBOX_WORKER_ONLINE:
        return "online";
    case WOLBOX_WORKER_BACKOFF:
        return "backoff";
    case WOLBOX_WORKER_ERROR:
        return "error";
    case WOLBOX_WORKER_DISABLED:
    default:
        return "disabled";
    }
}

const char *worker_detail(void)
{
    return s_detail;
}
