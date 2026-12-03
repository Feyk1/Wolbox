#include "wolbox/api_server.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cJSON.h"
#include "esp_app_desc.h"
#include "esp_flash.h"
#include "esp_http_server.h"
#include "esp_littlefs.h"
#include "esp_log.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sdkconfig.h"

#include "wolbox/auth.h"
#include "wolbox/mac.h"
#include "wolbox/oui.h"
#include "wolbox/platform.h"
#include "wolbox/scan.h"
#include "wolbox/telegram_transport.h"
#include "wolbox/wifi_mgr.h"
#include "wolbox/wol_service.h"
#include "wolbox/worker_transport.h"

#define BODY_MAX 512U
#define AUTH_HEADER_MAX 128U
#define UI_MOUNT "/littlefs"
#define UI_CHUNK 1024U

typedef bool (*wolbox_api_pairing_fn)(void *ctx);

static const char *TAG = "api_server";
static httpd_handle_t s_httpd;
static wolbox_config_service_t *s_config;
static wolbox_rate_limit_t s_rate;
static bool s_ui_mounted;
static wolbox_api_pairing_fn s_pairing_start;
static wolbox_api_pairing_fn s_pairing_active;
static void *s_pairing_ctx;
static struct {
    char name[WOLBOX_DEVICE_NAME_SIZE];
    uint32_t at_s;
    bool ok;
} s_last_wake;

static const char *status_text(int status)
{
    switch (status) {
    case 200: return "200 OK";
    case 201: return "201 Created";
    case 202: return "202 Accepted";
    case 400: return "400 Bad Request";
    case 401: return "401 Unauthorized";
    case 404: return "404 Not Found";
    case 409: return "409 Conflict";
    case 429: return "429 Too Many Requests";
    case 500: return "500 Internal Server Error";
    case 502: return "502 Bad Gateway";
    case 503: return "503 Service Unavailable";
    default: return "500 Internal Server Error";
    }
}

static esp_err_t send_json(httpd_req_t *req, int status, cJSON *root)
{
    char *text;
    esp_err_t err;

    text = cJSON_PrintUnformatted(root);
    if (text == NULL) {
        return ESP_ERR_NO_MEM;
    }
    httpd_resp_set_status(req, status_text(status));
    httpd_resp_set_type(req, "application/json; charset=utf-8");
    err = httpd_resp_send(req, text, (ssize_t)strlen(text));
    cJSON_free(text);
    return err;
}

static esp_err_t send_error(httpd_req_t *req, int status, const char *code,
                            const char *message)
{
    cJSON *root = cJSON_CreateObject();
    cJSON *error;
    esp_err_t err;

    if (root == NULL) {
        return ESP_ERR_NO_MEM;
    }
    error = cJSON_AddObjectToObject(root, "error");
    if (error != NULL) {
        cJSON_AddStringToObject(error, "code", code);
        cJSON_AddStringToObject(error, "message", message);
    }
    err = send_json(req, status, root);
    cJSON_Delete(root);
    return err;
}

/*
 * Reads exactly the declared body. Returns -1 for an empty, oversized or
 * broken body so handlers can answer 400 without parsing garbage.
 */
static int read_body(httpd_req_t *req, char *buf, size_t max)
{
    size_t total = 0U;
    int received;

    if ((req == NULL) || (buf == NULL) || (req->content_len > max)) {
        return -1;
    }
    while (total < req->content_len) {
        received = httpd_req_recv(req, buf + total, req->content_len - total);
        if (received == HTTPD_SOCK_ERR_TIMEOUT) {
            return -1;
        }
        if (received <= 0) {
            return -1;
        }
        total += (size_t)received;
    }
    if (total == 0U) {
        return -1;
    }
    buf[total] = '\0';
    return (int)total;
}

static const char *ui_content_type(const char *path)
{
    const char *dot = strrchr(path, '.');

    if (dot == NULL) {
        return "application/octet-stream";
    }
    if (strcmp(dot, ".html") == 0) {
        return "text/html; charset=utf-8";
    }
    if (strcmp(dot, ".js") == 0) {
        return "text/javascript; charset=utf-8";
    }
    if (strcmp(dot, ".css") == 0) {
        return "text/css; charset=utf-8";
    }
    if (strcmp(dot, ".json") == 0) {
        return "application/json; charset=utf-8";
    }
    if (strcmp(dot, ".svg") == 0) {
        return "image/svg+xml";
    }
    if (strcmp(dot, ".png") == 0) {
        return "image/png";
    }
    if (strcmp(dot, ".ico") == 0) {
        return "image/x-icon";
    }
    if (strcmp(dot, ".webp") == 0) {
        return "image/webp";
    }
    if (strcmp(dot, ".woff2") == 0) {
        return "font/woff2";
    }
    return "application/octet-stream";
}

static void send_plain(httpd_req_t *req, const char *status, const char *text)
{
    httpd_resp_set_status(req, status);
    httpd_resp_set_type(req, "text/plain; charset=utf-8");
    (void)httpd_resp_sendstr(req, text);
}

static esp_err_t send_ui_file(httpd_req_t *req, const char *path)
{
    char full[160];
    char chunk[UI_CHUNK];
    const char *dot;
    FILE *file;
    bool immutable;
    size_t read;

    if (!s_ui_mounted) {
        send_plain(req, "503 Service Unavailable", "UI not installed\n");
        return ESP_OK;
    }
    if ((path == NULL) || (path[0] != '/') ||
        (strstr(path, "..") != NULL) ||
        (strlen(path) >= (sizeof(full) - sizeof(UI_MOUNT)))) {
        send_plain(req, "400 Bad Request", "bad path\n");
        return ESP_OK;
    }
    (void)snprintf(full, sizeof(full), "%s%s", UI_MOUNT, path);
    file = fopen(full, "rb");
    if (file == NULL) {
        send_plain(req, "404 Not Found", "not found\n");
        return ESP_OK;
    }
    dot = strrchr(path, '.');
    immutable = (strncmp(path, "/assets/", 8U) == 0) && (dot != NULL);
    httpd_resp_set_status(req, "200 OK");
    httpd_resp_set_type(req, ui_content_type(path));
    httpd_resp_set_hdr(req, "Cache-Control",
                       immutable ? "public, max-age=31536000, immutable"
                                 : "no-cache");
    while ((read = fread(chunk, 1U, sizeof(chunk), file)) > 0U) {
        if (httpd_resp_send_chunk(req, chunk, read) != ESP_OK) {
            (void)fclose(file);
            return ESP_FAIL;
        }
    }
    (void)fclose(file);
    return httpd_resp_send_chunk(req, NULL, 0);
}

static esp_err_t ui_get(httpd_req_t *req)
{
    const char *path = req->uri;

    if (strncmp(path, "/api/", 5U) == 0) {
        send_plain(req, "404 Not Found", "unknown endpoint\n");
        return ESP_OK;
    }
    if ((strcmp(path, "/") == 0) || (path[0] == '\0')) {
        path = "/index.html";
    }
    return send_ui_file(req, path);
}

static bool is_authorized(httpd_req_t *req)
{
    char header[AUTH_HEADER_MAX];
    size_t len;
    uint8_t key[WOLBOX_API_KEY_SIZE];
    bool ok;

    if ((s_config == NULL) || (req == NULL)) {
        return false;
    }
    len = httpd_req_get_hdr_value_len(req, "Authorization");
    if ((len == 0U) || (len >= sizeof(header))) {
        return false;
    }
    if (httpd_req_get_hdr_value_str(req, "Authorization", header,
                                    sizeof(header)) != ESP_OK) {
        return false;
    }
    if (strncmp(header, "Bearer ", 7U) != 0) {
        return false;
    }
    if (!wolbox_api_key_from_hex(header + 7U, key)) {
        return false;
    }
    ok = wolbox_config_service_verify_api_key(s_config, key);
    (void)memset(key, 0, sizeof(key));
    return ok;
}

static bool require_auth(httpd_req_t *req)
{
    if (!wolbox_rate_limit_allow(&s_rate, (uint32_t)wolbox_time_ms())) {
        (void)send_error(req, 429, "RATE_LIMITED", "too many requests");
        return false;
    }
    if (!is_authorized(req)) {
        httpd_resp_set_hdr(req, "WWW-Authenticate", "Bearer");
        (void)send_error(req, 401, "UNAUTHORIZED", "missing or invalid token");
        return false;
    }
    return true;
}

static cJSON *device_to_json(const wolbox_device_t *device)
{
    cJSON *item = cJSON_CreateObject();
    char mac[WOLBOX_MAC_TEXT_SIZE];
    const char *mode = "auto";

    if (item == NULL) {
        return NULL;
    }
    (void)wolbox_mac_format(device->mac, mac);
    if (device->mode == WOLBOX_DEVICE_MODE_BROADCAST) {
        mode = "broadcast";
    } else if (device->mode == WOLBOX_DEVICE_MODE_UNICAST) {
        mode = "unicast";
    }
    cJSON_AddStringToObject(item, "id", device->name);
    cJSON_AddStringToObject(item, "name", device->name);
    cJSON_AddStringToObject(item, "mac", mac);
    cJSON_AddStringToObject(item, "mode", mode);
    if ((device->last_ip[0] | device->last_ip[1] | device->last_ip[2] |
         device->last_ip[3]) != 0U) {
        char ip[16];
        (void)snprintf(ip, sizeof(ip), "%u.%u.%u.%u", device->last_ip[0],
                       device->last_ip[1], device->last_ip[2],
                       device->last_ip[3]);
        cJSON_AddStringToObject(item, "last_ip", ip);
    }
    return item;
}

static bool parse_mode(const char *text, uint8_t *mode)
{
    if ((text == NULL) || (strcmp(text, "auto") == 0)) {
        *mode = (uint8_t)WOLBOX_DEVICE_MODE_AUTO;
        return true;
    }
    if (strcmp(text, "broadcast") == 0) {
        *mode = (uint8_t)WOLBOX_DEVICE_MODE_BROADCAST;
        return true;
    }
    if (strcmp(text, "unicast") == 0) {
        *mode = (uint8_t)WOLBOX_DEVICE_MODE_UNICAST;
        return true;
    }
    return false;
}

static esp_err_t status_get(httpd_req_t *req)
{
    cJSON *root;
    cJSON *wifi;
    cJSON *channels;
    char ip[16] = "";
    bool connected;

    if (!require_auth(req)) {
        return ESP_OK;
    }
    root = cJSON_CreateObject();
    if (root == NULL) {
        return ESP_ERR_NO_MEM;
    }
    (void)wifi_mgr_get_ip(ip, sizeof(ip));
    connected = (wifi_mgr_state() == WIFI_MGR_STA_CONNECTED);

    cJSON_AddStringToObject(root, "device_id", s_config->settings.device_id);
    cJSON_AddStringToObject(root, "version",
                            esp_app_get_description()->version);
    cJSON_AddNumberToObject(root, "uptime_s",
                            (double)(wolbox_time_ms() / 1000U));
    wifi = cJSON_AddObjectToObject(root, "wifi");
    if (wifi != NULL) {
        cJSON_AddBoolToObject(wifi, "connected", connected);
        cJSON_AddStringToObject(wifi, "ssid", s_config->settings.wifi_ssid);
        cJSON_AddStringToObject(wifi, "ip", ip);
        cJSON_AddNumberToObject(wifi, "rssi", wifi_mgr_get_rssi());
    }
    cJSON_AddNumberToObject(root, "heap_free",
                            (double)esp_get_free_heap_size());
    channels = cJSON_AddObjectToObject(root, "channels");
    if (channels != NULL) {
        cJSON_AddStringToObject(channels, "telegram", telegram_state_name());
        cJSON_AddStringToObject(channels, "worker", worker_state_name());
        cJSON_AddStringToObject(channels, "tailscale", "disabled");
    }
    if (s_last_wake.name[0] != '\0') {
        cJSON *last = cJSON_AddObjectToObject(root, "last_wake");
        if (last != NULL) {
            cJSON_AddStringToObject(last, "name", s_last_wake.name);
            cJSON_AddNumberToObject(last, "at_s", (double)s_last_wake.at_s);
            cJSON_AddBoolToObject(last, "ok", s_last_wake.ok);
        }
    } else {
        cJSON_AddNullToObject(root, "last_wake");
    }
    {
        esp_err_t err = send_json(req, 200, root);
        cJSON_Delete(root);
        return err;
    }
}

static esp_err_t caps_get(httpd_req_t *req)
{
    cJSON *root;
    cJSON *features;
    cJSON *led;
    uint32_t flash_size = 0U;
    esp_err_t err;

    if (!require_auth(req)) {
        return ESP_OK;
    }
    root = cJSON_CreateObject();
    if (root == NULL) {
        return ESP_ERR_NO_MEM;
    }
    cJSON_AddStringToObject(root, "target", CONFIG_IDF_TARGET);
    if (esp_flash_get_size(NULL, &flash_size) == ESP_OK) {
        cJSON_AddNumberToObject(root, "flash_mb",
                                (double)(flash_size / (1024U * 1024U)));
    } else {
        cJSON_AddNumberToObject(root, "flash_mb", 4);
    }
    cJSON_AddBoolToObject(root, "psram", false);
    cJSON_AddBoolToObject(root, "wol", true);
    features = cJSON_AddArrayToObject(root, "features");
    if (features != NULL) {
        cJSON_AddItemToArray(features, cJSON_CreateString("status"));
        cJSON_AddItemToArray(features, cJSON_CreateString("devices"));
        cJSON_AddItemToArray(features, cJSON_CreateString("scan"));
        cJSON_AddItemToArray(features, cJSON_CreateString("led"));
        cJSON_AddItemToArray(features, cJSON_CreateString("ui"));
        cJSON_AddItemToArray(features, cJSON_CreateString("wol"));
    }
    led = cJSON_AddObjectToObject(root, "led");
    if (led != NULL) {
        cJSON_AddNumberToObject(led, "type", s_config->settings.led_type);
        cJSON_AddNumberToObject(led, "pin", s_config->settings.led_pin);
    }
    err = send_json(req, 200, root);
    cJSON_Delete(root);
    return err;
}

static esp_err_t devices_get(httpd_req_t *req)
{
    wolbox_device_list_t list;
    cJSON *root;
    cJSON *array;
    esp_err_t err;
    uint16_t i;

    if (!require_auth(req)) {
        return ESP_OK;
    }
    if (!wolbox_config_service_devices_load(s_config, &list)) {
        return send_error(req, 500, "INTERNAL", "could not load devices");
    }
    root = cJSON_CreateObject();
    if (root == NULL) {
        return ESP_ERR_NO_MEM;
    }
    array = cJSON_AddArrayToObject(root, "devices");
    if (array == NULL) {
        cJSON_Delete(root);
        return ESP_ERR_NO_MEM;
    }
    for (i = 0U; i < list.count; i++) {
        cJSON *item = device_to_json(&list.items[i]);
        if (item == NULL) {
            cJSON_Delete(root);
            return ESP_ERR_NO_MEM;
        }
        cJSON_AddItemToArray(array, item);
    }
    err = send_json(req, 200, root);
    cJSON_Delete(root);
    return err;
}

static esp_err_t devices_post(httpd_req_t *req)
{
    char body[BODY_MAX + 1U];
    int received;
    cJSON *root;
    cJSON *response;
    const char *name;
    const char *mac_text;
    const char *mode_text;
    wolbox_device_t device;
    wolbox_device_list_t list;
    esp_err_t err;

    if (!require_auth(req)) {
        return ESP_OK;
    }
    received = read_body(req, body, BODY_MAX);
    if (received <= 0) {
        return send_error(req, 400, "INVALID_ARGUMENT", "empty or oversized body");
    }
    root = cJSON_Parse(body);
    if (root == NULL) {
        return send_error(req, 400, "INVALID_ARGUMENT", "invalid JSON");
    }
    name = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(root, "name"));
    mac_text = cJSON_GetStringValue(
        cJSON_GetObjectItemCaseSensitive(root, "mac"));
    mode_text = cJSON_GetStringValue(
        cJSON_GetObjectItemCaseSensitive(root, "mode"));
    (void)memset(&device, 0, sizeof(device));
    if ((name == NULL) || (mac_text == NULL) ||
        (strlen(name) == 0U) || (strlen(name) >= WOLBOX_DEVICE_NAME_SIZE) ||
        (!wolbox_mac_parse(mac_text, device.mac)) ||
        (!parse_mode(mode_text, &device.mode))) {
        cJSON_Delete(root);
        return send_error(req, 400, "INVALID_ARGUMENT", "invalid device");
    }
    (void)snprintf(device.name, sizeof(device.name), "%s", name);
    if (!wolbox_config_service_devices_load(s_config, &list)) {
        cJSON_Delete(root);
        return send_error(req, 500, "INTERNAL", "could not load devices");
    }
    if (!wolbox_device_list_add(&list, &device)) {
        cJSON_Delete(root);
        return send_error(req, 409, "DEVICE_EXISTS",
                          "duplicate device or list full");
    }
    if (!wolbox_config_service_devices_save(s_config, &list)) {
        cJSON_Delete(root);
        return send_error(req, 500, "INTERNAL", "could not save device");
    }
    response = cJSON_CreateObject();
    if (response == NULL) {
        cJSON_Delete(root);
        return ESP_ERR_NO_MEM;
    }
    cJSON_AddBoolToObject(response, "ok", true);
    cJSON_AddItemToObject(response, "device", device_to_json(&device));
    err = send_json(req, 201, response);
    cJSON_Delete(response);
    cJSON_Delete(root);
    return err;
}

static int hex_value(char c)
{
    if ((c >= '0') && (c <= '9')) {
        return c - '0';
    }
    if ((c >= 'a') && (c <= 'f')) {
        return (c - 'a') + 10;
    }
    if ((c >= 'A') && (c <= 'F')) {
        return (c - 'A') + 10;
    }
    return -1;
}

/*
 * Decodes %XX from the path so names with spaces work. '+' stays literal
 * because this is a path segment, not a query string.
 */
static bool device_name_from_uri(httpd_req_t *req,
                                 char name[WOLBOX_DEVICE_NAME_SIZE])
{
    static const char prefix[] = "/api/v1/devices/";
    const char *src;
    size_t out = 0U;

    if ((req == NULL) || (name == NULL) ||
        (strncmp(req->uri, prefix, sizeof(prefix) - 1U) != 0)) {
        return false;
    }
    src = req->uri + sizeof(prefix) - 1U;
    if (*src == '\0') {
        return false;
    }
    while (*src != '\0') {
        char decoded = *src;

        if (decoded == '%') {
            int high = hex_value(src[1]);
            int low = hex_value(src[2]);

            if ((high < 0) || (low < 0)) {
                return false;
            }
            decoded = (char)((high << 4) | low);
            src += 3;
        } else {
            src++;
        }
        if ((decoded == '\0') || (decoded == '/') ||
            ((out + 1U) >= WOLBOX_DEVICE_NAME_SIZE)) {
            return false;
        }
        name[out++] = decoded;
    }
    name[out] = '\0';
    return out > 0U;
}

static esp_err_t device_put(httpd_req_t *req)
{
    char name[WOLBOX_DEVICE_NAME_SIZE];
    char body[BODY_MAX + 1U];
    int received;
    cJSON *root;
    const char *mac_text;
    const char *mode_text;
    wolbox_device_list_t list;
    uint8_t mac[WOLBOX_DEVICE_MAC_SIZE];
    uint8_t mode;
    int index;
    cJSON *response;
    esp_err_t err;

    if (!require_auth(req)) {
        return ESP_OK;
    }
    if (!device_name_from_uri(req, name)) {
        return send_error(req, 400, "INVALID_ARGUMENT", "missing device id");
    }
    received = read_body(req, body, BODY_MAX);
    if (received <= 0) {
        return send_error(req, 400, "INVALID_ARGUMENT", "empty or oversized body");
    }
    root = cJSON_Parse(body);
    if (root == NULL) {
        return send_error(req, 400, "INVALID_ARGUMENT", "invalid JSON");
    }
    if (!wolbox_config_service_devices_load(s_config, &list)) {
        cJSON_Delete(root);
        return send_error(req, 500, "INTERNAL", "could not load devices");
    }
    index = wolbox_device_list_find(&list, name);
    if (index < 0) {
        cJSON_Delete(root);
        return send_error(req, 404, "NOT_FOUND", "device not found");
    }
    (void)memcpy(mac, list.items[index].mac, sizeof(mac));
    mode = list.items[index].mode;
    mac_text = cJSON_GetStringValue(
        cJSON_GetObjectItemCaseSensitive(root, "mac"));
    mode_text = cJSON_GetStringValue(
        cJSON_GetObjectItemCaseSensitive(root, "mode"));
    if ((mac_text != NULL) && (!wolbox_mac_parse(mac_text, mac))) {
        cJSON_Delete(root);
        return send_error(req, 400, "INVALID_ARGUMENT", "invalid MAC");
    }
    if ((mode_text != NULL) && (!parse_mode(mode_text, &mode))) {
        cJSON_Delete(root);
        return send_error(req, 400, "INVALID_ARGUMENT", "invalid mode");
    }
    if (!wolbox_device_list_update(&list, name, mac, mode)) {
        cJSON_Delete(root);
        return send_error(req, 409, "DEVICE_EXISTS", "MAC already stored");
    }
    if (!wolbox_config_service_devices_save(s_config, &list)) {
        cJSON_Delete(root);
        return send_error(req, 500, "INTERNAL", "could not update device");
    }
    index = wolbox_device_list_find(&list, name);
    response = cJSON_CreateObject();
    if (response == NULL) {
        cJSON_Delete(root);
        return ESP_ERR_NO_MEM;
    }
    cJSON_AddBoolToObject(response, "ok", true);
    cJSON_AddItemToObject(response, "device",
                          device_to_json(&list.items[index]));
    err = send_json(req, 200, response);
    cJSON_Delete(response);
    cJSON_Delete(root);
    return err;
}

static esp_err_t device_delete(httpd_req_t *req)
{
    char name[WOLBOX_DEVICE_NAME_SIZE];
    wolbox_device_list_t list;
    cJSON *root;
    esp_err_t err;

    if (!require_auth(req)) {
        return ESP_OK;
    }
    if (!device_name_from_uri(req, name)) {
        return send_error(req, 400, "INVALID_ARGUMENT", "missing device id");
    }
    if (!wolbox_config_service_devices_load(s_config, &list)) {
        return send_error(req, 500, "INTERNAL", "could not load devices");
    }
    if (!wolbox_device_list_remove(&list, name)) {
        return send_error(req, 404, "NOT_FOUND", "device not found");
    }
    if (!wolbox_config_service_devices_save(s_config, &list)) {
        return send_error(req, 500, "INTERNAL", "could not save devices");
    }
    root = cJSON_CreateObject();
    if (root == NULL) {
        return ESP_ERR_NO_MEM;
    }
    cJSON_AddBoolToObject(root, "ok", true);
    err = send_json(req, 200, root);
    cJSON_Delete(root);
    return err;
}

static esp_err_t transports_get(httpd_req_t *req)
{
    static const char *ids[] = {"telegram", "worker", "tailscale"};
    cJSON *root;
    cJSON *array;
    esp_err_t err;
    size_t i;

    if (!require_auth(req)) {
        return ESP_OK;
    }
    root = cJSON_CreateObject();
    if (root == NULL) {
        return ESP_ERR_NO_MEM;
    }
    array = cJSON_AddArrayToObject(root, "transports");
    if (array == NULL) {
        cJSON_Delete(root);
        return ESP_ERR_NO_MEM;
    }
    for (i = 0U; i < (sizeof(ids) / sizeof(ids[0])); i++) {
        cJSON *item = cJSON_CreateObject();
        const char *state = "disabled";
        bool enabled = false;

        if (item == NULL) {
            cJSON_Delete(root);
            return ESP_ERR_NO_MEM;
        }
        if (strcmp(ids[i], "telegram") == 0) {
            state = telegram_state_name();
            enabled = ((s_config->settings.channels_enabled &
                        WOLBOX_CHANNEL_TELEGRAM) != 0U);
        } else if (strcmp(ids[i], "worker") == 0) {
            state = worker_state_name();
            enabled = ((s_config->settings.channels_enabled &
                        WOLBOX_CHANNEL_WORKER) != 0U);
        }
        cJSON_AddStringToObject(item, "id", ids[i]);
        cJSON_AddBoolToObject(item, "enabled", enabled);
        cJSON_AddStringToObject(item, "state", state);
        if ((strcmp(ids[i], "telegram") == 0) &&
            (telegram_bot_username()[0] != '\0')) {
            char detail[80];
            (void)snprintf(detail, sizeof(detail), "@%s",
                           telegram_bot_username());
            cJSON_AddStringToObject(item, "detail", detail);
        } else if ((strcmp(ids[i], "worker") == 0) &&
                   (worker_detail()[0] != '\0')) {
            cJSON_AddStringToObject(item, "detail", worker_detail());
        }
        cJSON_AddItemToArray(array, item);
    }
    err = send_json(req, 200, root);
    cJSON_Delete(root);
    return err;
}

static esp_err_t scan_post(httpd_req_t *req)
{
    char body[BODY_MAX + 1U];
    uint32_t timeout_ms = 3000U;
    wolbox_scan_host_t *hosts;
    size_t count = 0U;
    uint32_t duration_ms = 0U;
    wolbox_device_list_t list;
    bool devices_changed = false;
    cJSON *root;
    cJSON *array;
    size_t i;
    esp_err_t err;

    if (!require_auth(req)) {
        return ESP_OK;
    }
    if (req->content_len > 0U) {
        cJSON *parsed;
        cJSON *timeout_item;
        int received = read_body(req, body, BODY_MAX);

        if (received <= 0) {
            return send_error(req, 400, "INVALID_ARGUMENT",
                              "empty or oversized body");
        }
        parsed = cJSON_Parse(body);
        if (parsed == NULL) {
            return send_error(req, 400, "INVALID_ARGUMENT", "invalid JSON");
        }
        timeout_item = cJSON_GetObjectItemCaseSensitive(parsed, "timeout_ms");
        if (timeout_item != NULL) {
            if ((!cJSON_IsNumber(timeout_item)) ||
                (timeout_item->valuedouble < 500.0) ||
                (timeout_item->valuedouble > 10000.0)) {
                cJSON_Delete(parsed);
                return send_error(req, 400, "INVALID_ARGUMENT",
                                  "timeout_ms must be 500..10000");
            }
            timeout_ms = (uint32_t)timeout_item->valuedouble;
        }
        cJSON_Delete(parsed);
    }
    if (wifi_mgr_state() != WIFI_MGR_STA_CONNECTED) {
        return send_error(req, 503, "NO_NETWORK", "WiFi is not connected");
    }

    hosts = calloc(WOLBOX_SCAN_MAX_HOSTS, sizeof(*hosts));
    if (hosts == NULL) {
        return ESP_ERR_NO_MEM;
    }
    if (!wolbox_scan_lan(timeout_ms, hosts, WOLBOX_SCAN_MAX_HOSTS, &count,
                         &duration_ms)) {
        free(hosts);
        return send_error(req, 500, "INTERNAL", "scan failed");
    }

    /* Remember the last seen IP so unicast wake can use it later. */
    if (wolbox_config_service_devices_load(s_config, &list)) {
        for (i = 0U; i < count; i++) {
            int index =
                wolbox_device_list_find_mac(&list, hosts[i].mac);
            if ((index >= 0) &&
                (memcmp(list.items[index].last_ip, hosts[i].ip, 4U) != 0)) {
                (void)memcpy(list.items[index].last_ip, hosts[i].ip, 4U);
                devices_changed = true;
            }
        }
        if (devices_changed &&
            (!wolbox_config_service_devices_save(s_config, &list))) {
            ESP_LOGW(TAG, "scan: could not persist last_ip");
        }
    }

    root = cJSON_CreateObject();
    if (root == NULL) {
        free(hosts);
        return ESP_ERR_NO_MEM;
    }
    array = cJSON_AddArrayToObject(root, "hosts");
    if (array == NULL) {
        cJSON_Delete(root);
        free(hosts);
        return ESP_ERR_NO_MEM;
    }
    for (i = 0U; i < count; i++) {
        cJSON *item = cJSON_CreateObject();
        const char *vendor;
        char ip[16];
        char mac[WOLBOX_MAC_TEXT_SIZE];

        if (item == NULL) {
            cJSON_Delete(root);
            free(hosts);
            return ESP_ERR_NO_MEM;
        }
        (void)snprintf(ip, sizeof(ip), "%u.%u.%u.%u", hosts[i].ip[0],
                       hosts[i].ip[1], hosts[i].ip[2], hosts[i].ip[3]);
        (void)wolbox_mac_format(hosts[i].mac, mac);
        cJSON_AddStringToObject(item, "ip", ip);
        cJSON_AddStringToObject(item, "mac", mac);
        vendor = wolbox_oui_vendor(hosts[i].mac);
        if (vendor != NULL) {
            cJSON_AddStringToObject(item, "vendor", vendor);
        }
        cJSON_AddItemToArray(array, item);
    }
    cJSON_AddNumberToObject(root, "duration_ms", (double)duration_ms);
    err = send_json(req, 200, root);
    cJSON_Delete(root);
    free(hosts);
    return err;
}

static esp_err_t config_led_put(httpd_req_t *req)
{
    char body[BODY_MAX + 1U];
    cJSON *root;
    cJSON *type_item;
    cJSON *pin_item;
    cJSON *response;
    int received;
    uint8_t type;
    uint8_t pin;
    esp_err_t err;

    if (!require_auth(req)) {
        return ESP_OK;
    }
    received = read_body(req, body, BODY_MAX);
    if (received <= 0) {
        return send_error(req, 400, "INVALID_ARGUMENT",
                          "empty or oversized body");
    }
    root = cJSON_Parse(body);
    if (root == NULL) {
        return send_error(req, 400, "INVALID_ARGUMENT", "invalid JSON");
    }
    type_item = cJSON_GetObjectItemCaseSensitive(root, "type");
    pin_item = cJSON_GetObjectItemCaseSensitive(root, "pin");
    if ((!cJSON_IsNumber(type_item)) || (!cJSON_IsNumber(pin_item)) ||
        (type_item->valueint < 0) || (type_item->valueint > 2) ||
        (pin_item->valueint < 0) || (pin_item->valueint > 39)) {
        cJSON_Delete(root);
        return send_error(req, 400, "INVALID_ARGUMENT", "invalid LED config");
    }
    type = (uint8_t)type_item->valueint;
    pin = (uint8_t)pin_item->valueint;
    if (!wolbox_config_service_set_led(s_config, type, pin)) {
        cJSON_Delete(root);
        return send_error(req, 500, "INTERNAL", "could not save LED config");
    }
    cJSON_Delete(root);
    response = cJSON_CreateObject();
    if (response == NULL) {
        return ESP_ERR_NO_MEM;
    }
    cJSON_AddBoolToObject(response, "ok", true);
    {
        cJSON *led = cJSON_AddObjectToObject(response, "led");
        if (led != NULL) {
            cJSON_AddNumberToObject(led, "type", type);
            cJSON_AddNumberToObject(led, "pin", pin);
        }
    }
    err = send_json(req, 200, response);
    cJSON_Delete(response);
    return err;
}

typedef struct {
    char name[WOLBOX_DEVICE_NAME_SIZE];
    uint8_t mac[WOLBOX_DEVICE_MAC_SIZE];
    uint8_t mode;
    uint8_t last_ip[4];
    bool has_last_ip;
    const char *error;
} wake_target_t;

static void remember_wake(const char *name, bool ok)
{
    if (name == NULL) {
        return;
    }
    (void)snprintf(s_last_wake.name, sizeof(s_last_wake.name), "%s", name);
    s_last_wake.at_s = (uint32_t)(wolbox_time_ms() / 1000U);
    s_last_wake.ok = ok;
}

static void add_wake_modes(cJSON *item, uint8_t mode, bool has_ip,
                           const wolbox_wol_result_t *result)
{
    cJSON *sent = cJSON_AddArrayToObject(item, "sent");
    cJSON *failed = cJSON_AddArrayToObject(item, "failed");
    bool limited = (mode == WOLBOX_DEVICE_MODE_AUTO) ||
                   (mode == WOLBOX_DEVICE_MODE_BROADCAST);
    bool unicast = (mode == WOLBOX_DEVICE_MODE_UNICAST) ||
                   ((mode == WOLBOX_DEVICE_MODE_AUTO) && has_ip);

    if (limited) {
        cJSON_AddItemToArray(result->limited ? sent : failed,
                             cJSON_CreateString("limited_broadcast"));
        cJSON_AddItemToArray(result->directed ? sent : failed,
                             cJSON_CreateString("directed_broadcast"));
    }
    if (unicast) {
        cJSON_AddItemToArray(result->unicast ? sent : failed,
                             cJSON_CreateString("unicast"));
    }
}

static void add_wake_identity(cJSON *item, const wake_target_t *target)
{
    char mac[WOLBOX_MAC_TEXT_SIZE];

    cJSON_AddStringToObject(item, "target", target->name);
    if (wolbox_mac_format(target->mac, mac)) {
        cJSON_AddStringToObject(item, "mac", mac);
    }
}

static bool target_from_device(wake_target_t *target,
                               const wolbox_device_t *device)
{
    (void)memset(target, 0, sizeof(*target));
    (void)snprintf(target->name, sizeof(target->name), "%s", device->name);
    (void)memcpy(target->mac, device->mac, WOLBOX_DEVICE_MAC_SIZE);
    target->mode = device->mode;
    if ((device->last_ip[0] | device->last_ip[1] | device->last_ip[2] |
         device->last_ip[3]) != 0U) {
        (void)memcpy(target->last_ip, device->last_ip, 4U);
        target->has_last_ip = true;
    }
    return true;
}

static esp_err_t wol_single(httpd_req_t *req, const wake_target_t *target)
{
    wolbox_wol_result_t result;
    cJSON *root;
    esp_err_t err;
    bool sent;

    if ((target->mode == WOLBOX_DEVICE_MODE_UNICAST) &&
        (!target->has_last_ip)) {
        return send_error(req, 400, "INVALID_ARGUMENT",
                          "unicast needs a known last_ip");
    }
    sent = wolbox_wol_send(target->mac, target->mode,
                           target->has_last_ip ? target->last_ip : NULL,
                           &result);
    remember_wake(target->name, sent);

    root = cJSON_CreateObject();
    if (root == NULL) {
        return ESP_ERR_NO_MEM;
    }
    cJSON_AddBoolToObject(root, "ok", sent);
    add_wake_identity(root, target);
    add_wake_modes(root, target->mode, target->has_last_ip, &result);
    err = send_json(req, 200, root);
    cJSON_Delete(root);
    return err;
}

static esp_err_t wol_post(httpd_req_t *req)
{
    char body[BODY_MAX + 1U];
    cJSON *root;
    cJSON *targets_item;
    cJSON *all_item;
    cJSON *name_item;
    cJSON *mac_item;
    cJSON *mode_item;
    const char *name_text;
    const char *mac_text;
    const char *mode_text;
    uint8_t mode = WOLBOX_DEVICE_MODE_AUTO;
    bool has_mode = false;
    bool all;
    int received;
    wolbox_device_list_t list;

    if (!require_auth(req)) {
        return ESP_OK;
    }
    if (wifi_mgr_state() != WIFI_MGR_STA_CONNECTED) {
        return send_error(req, 503, "NO_NETWORK", "WiFi is not connected");
    }
    received = read_body(req, body, BODY_MAX);
    if (received <= 0) {
        return send_error(req, 400, "INVALID_ARGUMENT",
                          "empty or oversized body");
    }
    root = cJSON_Parse(body);
    if (root == NULL) {
        return send_error(req, 400, "INVALID_ARGUMENT", "invalid JSON");
    }
    targets_item = cJSON_GetObjectItemCaseSensitive(root, "targets");
    all_item = cJSON_GetObjectItemCaseSensitive(root, "all");
    name_item = cJSON_GetObjectItemCaseSensitive(root, "name");
    mac_item = cJSON_GetObjectItemCaseSensitive(root, "mac");
    mode_item = cJSON_GetObjectItemCaseSensitive(root, "mode");
    name_text = cJSON_GetStringValue(name_item);
    mac_text = cJSON_GetStringValue(mac_item);
    mode_text = cJSON_GetStringValue(mode_item);
    all = cJSON_IsTrue(all_item);

    if ((all_item != NULL) && (!cJSON_IsBool(all_item))) {
        cJSON_Delete(root);
        return send_error(req, 400, "INVALID_ARGUMENT", "all must be boolean");
    }
    if ((mode_item != NULL) && (mode_text == NULL)) {
        cJSON_Delete(root);
        return send_error(req, 400, "INVALID_ARGUMENT", "mode must be a string");
    }
    if ((mode_text != NULL) && (!parse_mode(mode_text, &mode))) {
        cJSON_Delete(root);
        return send_error(req, 400, "INVALID_ARGUMENT", "invalid mode");
    }
    has_mode = (mode_text != NULL);

    if (all && (targets_item != NULL)) {
        cJSON_Delete(root);
        return send_error(req, 400, "INVALID_ARGUMENT",
                          "all and targets are exclusive");
    }

    if ((!all) && (targets_item == NULL)) {
        wake_target_t target;
        int index;

        if ((name_text == NULL) && (mac_text == NULL)) {
            cJSON_Delete(root);
            return send_error(req, 400, "INVALID_ARGUMENT",
                              "name, mac, targets or all required");
        }
        if ((name_text != NULL) && (mac_text != NULL)) {
            cJSON_Delete(root);
            return send_error(req, 400, "INVALID_ARGUMENT",
                              "name and mac are exclusive");
        }
        (void)memset(&target, 0, sizeof(target));
        if (name_text != NULL) {
            if (!wolbox_config_service_devices_load(s_config, &list)) {
                cJSON_Delete(root);
                return send_error(req, 500, "INTERNAL",
                                  "could not load devices");
            }
            index = wolbox_device_list_find(&list, name_text);
            if (index < 0) {
                cJSON_Delete(root);
                return send_error(req, 404, "NOT_FOUND", "device not found");
            }
            target_from_device(&target, &list.items[index]);
        } else {
            (void)snprintf(target.name, sizeof(target.name), "%s", mac_text);
            if (!wolbox_mac_parse(mac_text, target.mac)) {
                cJSON_Delete(root);
                return send_error(req, 400, "INVALID_ARGUMENT", "invalid MAC");
            }
        }
        if (has_mode) {
            target.mode = mode;
        }
        cJSON_Delete(root);
        return wol_single(req, &target);
    }

    {
        wake_target_t targets[WOLBOX_DEVICE_MAX];
        size_t count = 0U;
        size_t i;
        cJSON *results;
        cJSON *response;
        bool all_ok = true;
        esp_err_t err;

        (void)memset(targets, 0, sizeof(targets));
        if (!wolbox_config_service_devices_load(s_config, &list)) {
            cJSON_Delete(root);
            return send_error(req, 500, "INTERNAL", "could not load devices");
        }
        if (all) {
            for (i = 0U; (i < (size_t)list.count) && (count < WOLBOX_DEVICE_MAX);
                 i++) {
                target_from_device(&targets[count], &list.items[i]);
                if (has_mode) {
                    targets[count].mode = mode;
                }
                count++;
            }
        } else {
            const cJSON *entry;

            if (!cJSON_IsArray(targets_item)) {
                cJSON_Delete(root);
                return send_error(req, 400, "INVALID_ARGUMENT",
                                  "targets must be an array");
            }
            cJSON_ArrayForEach(entry, targets_item) {
                const char *entry_name = cJSON_GetStringValue(entry);
                bool duplicate = false;

                if ((entry_name == NULL) || (entry_name[0] == '\0') ||
                    (strlen(entry_name) >= WOLBOX_DEVICE_NAME_SIZE)) {
                    cJSON_Delete(root);
                    return send_error(req, 400, "INVALID_ARGUMENT",
                                      "invalid target");
                }
                if (count >= WOLBOX_DEVICE_MAX) {
                    cJSON_Delete(root);
                    return send_error(req, 400, "INVALID_ARGUMENT",
                                      "too many targets");
                }
                for (i = 0U; i < count; i++) {
                    if (strcmp(targets[i].name, entry_name) == 0) {
                        duplicate = true;
                        break;
                    }
                }
                if (duplicate) {
                    continue;
                }
                (void)snprintf(targets[count].name,
                               sizeof(targets[count].name), "%s", entry_name);
                {
                    int index = wolbox_device_list_find(&list, entry_name);
                    if (index < 0) {
                        targets[count].error = "NOT_FOUND";
                    } else {
                        wake_target_t resolved;
                        target_from_device(&resolved, &list.items[index]);
                        (void)memcpy(targets[count].mac, resolved.mac,
                                     WOLBOX_DEVICE_MAC_SIZE);
                        targets[count].mode = has_mode ? mode : resolved.mode;
                        (void)memcpy(targets[count].last_ip, resolved.last_ip,
                                     4U);
                        targets[count].has_last_ip = resolved.has_last_ip;
                    }
                }
                count++;
            }
            if (count == 0U) {
                cJSON_Delete(root);
                return send_error(req, 400, "INVALID_ARGUMENT",
                                  "targets is empty");
            }
        }
        cJSON_Delete(root);

        response = cJSON_CreateObject();
        if (response == NULL) {
            return ESP_ERR_NO_MEM;
        }
        results = cJSON_AddArrayToObject(response, "results");
        if (results == NULL) {
            cJSON_Delete(response);
            return ESP_ERR_NO_MEM;
        }
        for (i = 0U; i < count; i++) {
            cJSON *item = cJSON_CreateObject();

            if (item == NULL) {
                cJSON_Delete(response);
                return ESP_ERR_NO_MEM;
            }
            if (targets[i].error != NULL) {
                cJSON_AddStringToObject(item, "target", targets[i].name);
                cJSON *error = cJSON_AddObjectToObject(item, "error");
                if (error != NULL) {
                    cJSON_AddStringToObject(error, "code", targets[i].error);
                    cJSON_AddStringToObject(error, "message",
                                            "unknown device");
                }
                all_ok = false;
            } else if ((targets[i].mode == WOLBOX_DEVICE_MODE_UNICAST) &&
                       (!targets[i].has_last_ip)) {
                cJSON_AddStringToObject(item, "target", targets[i].name);
                cJSON *error = cJSON_AddObjectToObject(item, "error");
                if (error != NULL) {
                    cJSON_AddStringToObject(error, "code", "INVALID_ARGUMENT");
                    cJSON_AddStringToObject(error, "message",
                                            "unicast needs a known last_ip");
                }
                all_ok = false;
            } else {
                wolbox_wol_result_t result;
                bool sent = wolbox_wol_send(
                    targets[i].mac, targets[i].mode,
                    targets[i].has_last_ip ? targets[i].last_ip : NULL,
                    &result);
                add_wake_identity(item, &targets[i]);
                add_wake_modes(item, targets[i].mode, targets[i].has_last_ip,
                               &result);
                if (!sent) {
                    all_ok = false;
                }
            }
            cJSON_AddItemToArray(results, item);
        }
        cJSON_AddBoolToObject(response, "ok", all_ok);
        remember_wake(all ? "all" : targets[0].name, all_ok);
        err = send_json(req, 200, response);
        cJSON_Delete(response);
        return err;
    }
}

static bool json_chat_id(cJSON *root, char *out, size_t out_size)
{
    cJSON *item = cJSON_GetObjectItemCaseSensitive(root, "chat_id");

    if (cJSON_IsString(item) && (item->valuestring != NULL)) {
        (void)snprintf(out, out_size, "%s", item->valuestring);
    } else if (cJSON_IsNumber(item)) {
        (void)snprintf(out, out_size, "%.0f", item->valuedouble);
    } else {
        return false;
    }
    {
        char *end = NULL;
        long long value = strtoll(out, &end, 10);

        return (end != out) && (*end == '\0') && (value != 0);
    }
}

static esp_err_t telegram_secret_post(httpd_req_t *req)
{
    char body[BODY_MAX + 1U];
    char chat[WOLBOX_TELEGRAM_CHAT_SIZE];
    char username[64] = "";
    char name[64] = "";
    cJSON *root;
    cJSON *token_item;
    const char *token;
    int received;
    int http_status = 0;
    cJSON *response;
    esp_err_t err;

    if (!require_auth(req)) {
        return ESP_OK;
    }
    received = read_body(req, body, BODY_MAX);
    if (received <= 0) {
        return send_error(req, 400, "INVALID_ARGUMENT",
                          "empty or oversized body");
    }
    root = cJSON_Parse(body);
    if (root == NULL) {
        return send_error(req, 400, "INVALID_ARGUMENT", "invalid JSON");
    }
    token_item = cJSON_GetObjectItemCaseSensitive(root, "token");
    token = cJSON_GetStringValue(token_item);
    if ((token == NULL) || (strlen(token) < 20U) ||
        (strlen(token) >= 128U) || (strchr(token, ':') == NULL) ||
        (!json_chat_id(root, chat, sizeof(chat)))) {
        cJSON_Delete(root);
        return send_error(req, 400, "INVALID_ARGUMENT",
                          "token and numeric chat_id required");
    }
    if (!telegram_validate_token(token, username, sizeof(username), name,
                                 sizeof(name), &http_status)) {
        cJSON_Delete(root);
        if (http_status == 401) {
            return send_error(req, 400, "INVALID_ARGUMENT",
                              "Telegram rejected the token");
        }
        return send_error(req, 502, "INTERNAL",
                          "could not reach Telegram");
    }
    if ((!wolbox_config_service_seal(s_config, "tg_token",
                                     (const uint8_t *)token, strlen(token))) ||
        (!wolbox_config_service_seal(s_config, "tg_chat",
                                     (const uint8_t *)chat, strlen(chat))) ||
        (!wolbox_config_service_set_channel(s_config,
                                            WOLBOX_CHANNEL_TELEGRAM, true))) {
        cJSON_Delete(root);
        return send_error(req, 500, "INTERNAL",
                          "could not save Telegram config");
    }
    cJSON_Delete(root);
    response = cJSON_CreateObject();
    if (response == NULL) {
        return ESP_ERR_NO_MEM;
    }
    cJSON_AddBoolToObject(response, "ok", true);
    {
        cJSON *bot = cJSON_AddObjectToObject(response, "bot");
        if (bot != NULL) {
            cJSON_AddStringToObject(bot, "username", username);
            cJSON_AddStringToObject(bot, "name", name);
        }
    }
    err = send_json(req, 200, response);
    cJSON_Delete(response);
    if (telegram_bot_username()[0] == '\0') {
        ESP_LOGW(TAG, "Telegram token saved but identity not learned");
    }
    return err;
}

static esp_err_t telegram_transport_put(httpd_req_t *req)
{
    static const char prefix[] = "/api/v1/transports/";
    const char *id;
    char body[BODY_MAX + 1U];
    char chat[WOLBOX_TELEGRAM_CHAT_SIZE];
    cJSON *root;
    cJSON *enabled_item;
    cJSON *response;
    int received;
    bool enabled;
    esp_err_t err;

    if (!require_auth(req)) {
        return ESP_OK;
    }
    if (strncmp(req->uri, prefix, sizeof(prefix) - 1U) != 0) {
        return send_error(req, 404, "NOT_FOUND", "unknown transport");
    }
    id = req->uri + sizeof(prefix) - 1U;
    if (strcmp(id, "telegram") != 0) {
        return send_error(req, 503, "NOT_IMPLEMENTED",
                          "channel belongs to a later block");
    }
    received = read_body(req, body, BODY_MAX);
    if (received <= 0) {
        return send_error(req, 400, "INVALID_ARGUMENT",
                          "empty or oversized body");
    }
    root = cJSON_Parse(body);
    if (root == NULL) {
        return send_error(req, 400, "INVALID_ARGUMENT", "invalid JSON");
    }
    enabled_item = cJSON_GetObjectItemCaseSensitive(root, "enabled");
    if (!cJSON_IsBool(enabled_item)) {
        cJSON_Delete(root);
        return send_error(req, 400, "INVALID_ARGUMENT",
                          "enabled must be boolean");
    }
    enabled = cJSON_IsTrue(enabled_item);
    if (enabled) {
        uint8_t token[128];
        size_t token_len = sizeof(token) - 1U;

        if (!wolbox_config_service_open(s_config, "tg_token", token,
                                        &token_len)) {
            cJSON_Delete(root);
            return send_error(req, 400, "INVALID_ARGUMENT",
                              "configure the token first");
        }
        (void)memset(token, 0, sizeof(token));
    }
    if (cJSON_GetObjectItemCaseSensitive(root, "chat_id") != NULL) {
        if (!json_chat_id(root, chat, sizeof(chat))) {
            cJSON_Delete(root);
            return send_error(req, 400, "INVALID_ARGUMENT",
                              "chat_id must be numeric");
        }
        if (!wolbox_config_service_seal(s_config, "tg_chat",
                                        (const uint8_t *)chat,
                                        strlen(chat))) {
            cJSON_Delete(root);
            return send_error(req, 500, "INTERNAL",
                              "could not save chat_id");
        }
    }
    if (!wolbox_config_service_set_channel(s_config, WOLBOX_CHANNEL_TELEGRAM,
                                           enabled)) {
        cJSON_Delete(root);
        return send_error(req, 500, "INTERNAL",
                          "could not save channel state");
    }
    cJSON_Delete(root);
    response = cJSON_CreateObject();
    if (response == NULL) {
        return ESP_ERR_NO_MEM;
    }
    cJSON_AddBoolToObject(response, "ok", true);
    {
        cJSON *transport = cJSON_AddObjectToObject(response, "transport");
        if (transport != NULL) {
            cJSON_AddStringToObject(transport, "id", "telegram");
            cJSON_AddBoolToObject(transport, "enabled", enabled);
            cJSON_AddStringToObject(transport, "state",
                                    telegram_state_name());
        }
    }
    err = send_json(req, 200, response);
    cJSON_Delete(response);
    return err;
}

static bool normalize_worker_url(const char *input, char *out, size_t size)
{
    const char *rest;
    const char *prefix;

    if ((input == NULL) || (out == NULL) || (size == 0U)) {
        return false;
    }
    if (strncmp(input, "http://", 7U) == 0) {
        prefix = "ws://";
        rest = input + 7U;
    } else if (strncmp(input, "https://", 8U) == 0) {
        prefix = "wss://";
        rest = input + 8U;
    } else if (strncmp(input, "ws://", 5U) == 0) {
        prefix = "ws://";
        rest = input + 5U;
    } else if (strncmp(input, "wss://", 6U) == 0) {
        prefix = "wss://";
        rest = input + 6U;
    } else {
        return false;
    }
    if ((rest[0] == '\0') || (strchr(rest, ' ') != NULL)) {
        return false;
    }
    (void)snprintf(out, size, "%s%s", prefix, rest);
    {
        size_t length = strlen(out);
        while ((length > 0U) && (out[length - 1U] == '/')) {
            out[--length] = '\0';
        }
    }
    return true;
}

static esp_err_t worker_secret_post(httpd_req_t *req)
{
    char body[BODY_MAX + 1U];
    char url[256];
    cJSON *root;
    const char *url_text;
    const char *token;
    cJSON *response;
    int received;
    esp_err_t err;

    if (!require_auth(req)) {
        return ESP_OK;
    }
    received = read_body(req, body, BODY_MAX);
    if (received <= 0) {
        return send_error(req, 400, "INVALID_ARGUMENT",
                          "empty or oversized body");
    }
    root = cJSON_Parse(body);
    if (root == NULL) {
        return send_error(req, 400, "INVALID_ARGUMENT", "invalid JSON");
    }
    url_text = cJSON_GetStringValue(
        cJSON_GetObjectItemCaseSensitive(root, "url"));
    token = cJSON_GetStringValue(
        cJSON_GetObjectItemCaseSensitive(root, "token"));
    if ((url_text == NULL) || (!normalize_worker_url(url_text, url,
                                                     sizeof(url))) ||
        (token == NULL) || (strlen(token) < 8U) || (strlen(token) >= 256U)) {
        cJSON_Delete(root);
        return send_error(req, 400, "INVALID_ARGUMENT",
                          "ws(s) URL and token required");
    }
    if ((!wolbox_config_service_seal(s_config, "worker_url",
                                     (const uint8_t *)url, strlen(url))) ||
        (!wolbox_config_service_seal(s_config, "worker_token",
                                     (const uint8_t *)token, strlen(token))) ||
        (!wolbox_config_service_set_channel(s_config, WOLBOX_CHANNEL_WORKER,
                                            true))) {
        cJSON_Delete(root);
        return send_error(req, 500, "INTERNAL", "could not save Worker config");
    }
    cJSON_Delete(root);
    worker_reload();
    response = cJSON_CreateObject();
    if (response == NULL) {
        return ESP_ERR_NO_MEM;
    }
    cJSON_AddBoolToObject(response, "ok", true);
    cJSON_AddStringToObject(response, "url", url);
    err = send_json(req, 200, response);
    cJSON_Delete(response);
    return err;
}

static esp_err_t worker_transport_put(httpd_req_t *req)
{
    char body[BODY_MAX + 1U];
    char url[256];
    cJSON *root;
    cJSON *enabled_item;
    cJSON *url_item;
    cJSON *token_item;
    const char *url_text;
    const char *token;
    cJSON *response;
    int received;
    bool enabled;
    esp_err_t err;

    received = read_body(req, body, BODY_MAX);
    if (received <= 0) {
        return send_error(req, 400, "INVALID_ARGUMENT",
                          "empty or oversized body");
    }
    root = cJSON_Parse(body);
    if (root == NULL) {
        return send_error(req, 400, "INVALID_ARGUMENT", "invalid JSON");
    }
    enabled_item = cJSON_GetObjectItemCaseSensitive(root, "enabled");
    if (!cJSON_IsBool(enabled_item)) {
        cJSON_Delete(root);
        return send_error(req, 400, "INVALID_ARGUMENT",
                          "enabled must be boolean");
    }
    enabled = cJSON_IsTrue(enabled_item);
    url_item = cJSON_GetObjectItemCaseSensitive(root, "url");
    token_item = cJSON_GetObjectItemCaseSensitive(root, "token");
    url_text = cJSON_GetStringValue(url_item);
    token = cJSON_GetStringValue(token_item);
    if (url_text != NULL) {
        if (!normalize_worker_url(url_text, url, sizeof(url))) {
            cJSON_Delete(root);
            return send_error(req, 400, "INVALID_ARGUMENT", "invalid ws URL");
        }
        if (!wolbox_config_service_seal(s_config, "worker_url",
                                        (const uint8_t *)url, strlen(url))) {
            cJSON_Delete(root);
            return send_error(req, 500, "INTERNAL", "could not save URL");
        }
    }
    if (token != NULL) {
        if ((strlen(token) < 8U) || (strlen(token) >= 256U) ||
            (!wolbox_config_service_seal(s_config, "worker_token",
                                         (const uint8_t *)token,
                                         strlen(token)))) {
            cJSON_Delete(root);
            return send_error(req, 400, "INVALID_ARGUMENT", "invalid token");
        }
    }
    if (enabled) {
        uint8_t stored[256];
        size_t stored_len = sizeof(stored) - 1U;

        if (!wolbox_config_service_open(s_config, "worker_token", stored,
                                        &stored_len)) {
            cJSON_Delete(root);
            return send_error(req, 400, "INVALID_ARGUMENT",
                              "configure the Worker token first");
        }
        (void)memset(stored, 0, sizeof(stored));
    }
    if (!wolbox_config_service_set_channel(s_config, WOLBOX_CHANNEL_WORKER,
                                           enabled)) {
        cJSON_Delete(root);
        return send_error(req, 500, "INTERNAL", "could not save channel");
    }
    cJSON_Delete(root);
    worker_reload();
    response = cJSON_CreateObject();
    if (response == NULL) {
        return ESP_ERR_NO_MEM;
    }
    cJSON_AddBoolToObject(response, "ok", true);
    {
        cJSON *transport = cJSON_AddObjectToObject(response, "transport");
        if (transport != NULL) {
            cJSON_AddStringToObject(transport, "id", "worker");
            cJSON_AddBoolToObject(transport, "enabled", enabled);
            cJSON_AddStringToObject(transport, "state",
                                    worker_state_name());
        }
    }
    err = send_json(req, 200, response);
    cJSON_Delete(response);
    return err;
}

static esp_err_t transport_put(httpd_req_t *req)
{
    static const char prefix[] = "/api/v1/transports/";
    const char *id;

    if (!require_auth(req)) {
        return ESP_OK;
    }
    if (strncmp(req->uri, prefix, sizeof(prefix) - 1U) != 0) {
        return send_error(req, 404, "NOT_FOUND", "unknown transport");
    }
    id = req->uri + sizeof(prefix) - 1U;
    if (strcmp(id, "telegram") == 0) {
        return telegram_transport_put(req);
    }
    if (strcmp(id, "worker") == 0) {
        return worker_transport_put(req);
    }
    return send_error(req, 503, "NOT_IMPLEMENTED",
                      "channel belongs to a later block");
}

static void pairing_task(void *arg)
{
    (void)arg;
    vTaskDelay(pdMS_TO_TICKS(300));
    wolbox_api_server_stop();
    if ((s_pairing_start == NULL) || (!s_pairing_start(s_pairing_ctx))) {
        ESP_LOGE(TAG, "pairing: could not start AP");
        if (!wolbox_api_server_start(s_config)) {
            ESP_LOGE(TAG, "pairing: could not restore API");
        }
    }
    vTaskDelete(NULL);
}

static esp_err_t pairing_post(httpd_req_t *req)
{
    cJSON *root;
    esp_err_t err;

    if (!require_auth(req)) {
        return ESP_OK;
    }
    if ((s_pairing_start == NULL) || (s_pairing_active == NULL)) {
        return send_error(req, 503, "NOT_IMPLEMENTED",
                          "pairing is not available");
    }
    if (s_pairing_active(s_pairing_ctx)) {
        return send_error(req, 409, "BUSY", "provisioning is already active");
    }
    root = cJSON_CreateObject();
    if (root == NULL) {
        return ESP_ERR_NO_MEM;
    }
    cJSON_AddBoolToObject(root, "ok", true);
    err = send_json(req, 202, root);
    cJSON_Delete(root);
    if (err == ESP_OK) {
        if (xTaskCreate(pairing_task, "pairing", 4096, NULL, 5, NULL) != pdPASS) {
            return send_error(req, 500, "INTERNAL", "could not start pairing");
        }
    }
    return err;
}

void wolbox_api_server_set_pairing(wolbox_api_pairing_fn start,
                                   wolbox_api_pairing_fn active, void *ctx)
{
    s_pairing_start = start;
    s_pairing_active = active;
    s_pairing_ctx = ctx;
}

static void reboot_task(void *arg)
{
    (void)arg;
    vTaskDelay(pdMS_TO_TICKS(500));
    if (!wolbox_config_service_clean_reboot(s_config)) {
        esp_restart();
    }
    vTaskDelete(NULL);
}

static esp_err_t reboot_post(httpd_req_t *req)
{
    cJSON *root;
    esp_err_t err;

    if (!require_auth(req)) {
        return ESP_OK;
    }
    root = cJSON_CreateObject();
    if (root == NULL) {
        return ESP_ERR_NO_MEM;
    }
    cJSON_AddBoolToObject(root, "ok", true);
    err = send_json(req, 202, root);
    cJSON_Delete(root);
    if (err == ESP_OK) {
        (void)xTaskCreate(reboot_task, "api_reboot", 3072, NULL, 5, NULL);
    }
    return err;
}

static esp_err_t not_implemented(httpd_req_t *req)
{
    if (!require_auth(req)) {
        return ESP_OK;
    }
    return send_error(req, 503, "NOT_IMPLEMENTED",
                      "this endpoint belongs to a later block");
}

static const httpd_uri_t s_status_uri = {
    .uri = "/api/v1/status", .method = HTTP_GET, .handler = status_get,
    .user_ctx = NULL};
static const httpd_uri_t s_caps_uri = {
    .uri = "/api/v1/caps", .method = HTTP_GET, .handler = caps_get,
    .user_ctx = NULL};
static const httpd_uri_t s_devices_get_uri = {
    .uri = "/api/v1/devices", .method = HTTP_GET, .handler = devices_get,
    .user_ctx = NULL};
static const httpd_uri_t s_devices_post_uri = {
    .uri = "/api/v1/devices", .method = HTTP_POST, .handler = devices_post,
    .user_ctx = NULL};
static const httpd_uri_t s_device_put_uri = {
    .uri = "/api/v1/devices/*", .method = HTTP_PUT, .handler = device_put,
    .user_ctx = NULL};
static const httpd_uri_t s_device_delete_uri = {
    .uri = "/api/v1/devices/*", .method = HTTP_DELETE,
    .handler = device_delete, .user_ctx = NULL};
static const httpd_uri_t s_transports_uri = {
    .uri = "/api/v1/transports", .method = HTTP_GET,
    .handler = transports_get, .user_ctx = NULL};
static const httpd_uri_t s_reboot_uri = {
    .uri = "/api/v1/reboot", .method = HTTP_POST, .handler = reboot_post,
    .user_ctx = NULL};
static const httpd_uri_t s_wol_uri = {
    .uri = "/api/v1/wol", .method = HTTP_POST, .handler = wol_post,
    .user_ctx = NULL};
static const httpd_uri_t s_pairing_uri = {
    .uri = "/api/v1/pairing", .method = HTTP_POST,
    .handler = pairing_post, .user_ctx = NULL};
static const httpd_uri_t s_scan_uri = {
    .uri = "/api/v1/scan", .method = HTTP_POST, .handler = scan_post,
    .user_ctx = NULL};
static const httpd_uri_t s_transport_put_uri = {
    .uri = "/api/v1/transports/*", .method = HTTP_PUT,
    .handler = transport_put, .user_ctx = NULL};
static const httpd_uri_t s_telegram_secret_uri = {
    .uri = "/api/v1/secrets/telegram", .method = HTTP_POST,
    .handler = telegram_secret_post, .user_ctx = NULL};
static const httpd_uri_t s_worker_secret_uri = {
    .uri = "/api/v1/secrets/worker", .method = HTTP_POST,
    .handler = worker_secret_post, .user_ctx = NULL};
static const httpd_uri_t s_ota_post_uri = {
    .uri = "/api/v1/ota", .method = HTTP_POST, .handler = not_implemented,
    .user_ctx = NULL};
static const httpd_uri_t s_ota_status_uri = {
    .uri = "/api/v1/ota/status", .method = HTTP_GET,
    .handler = not_implemented, .user_ctx = NULL};
static const httpd_uri_t s_config_led_uri = {
    .uri = "/api/v1/config/led", .method = HTTP_PUT,
    .handler = config_led_put, .user_ctx = NULL};
static const httpd_uri_t s_ui_root_uri = {
    .uri = "/", .method = HTTP_GET, .handler = ui_get, .user_ctx = NULL};
static const httpd_uri_t s_ui_all_uri = {
    .uri = "/*", .method = HTTP_GET, .handler = ui_get, .user_ctx = NULL};

bool wolbox_api_server_start(wolbox_config_service_t *config)
{
    httpd_config_t http = HTTPD_DEFAULT_CONFIG();
    esp_vfs_littlefs_conf_t littlefs = {
        .base_path = UI_MOUNT,
        .partition_label = "storage",
        .format_if_mount_failed = true,
        .dont_mount = false,
    };

    if (config == NULL) {
        return false;
    }
    if (s_httpd != NULL) {
        return true;
    }
    s_config = config;
    wolbox_rate_limit_init(&s_rate, 60U, 60000U);

    if (esp_vfs_littlefs_register(&littlefs) == ESP_OK) {
        size_t total = 0U;
        size_t used = 0U;

        s_ui_mounted = true;
        if (esp_littlefs_info("storage", &total, &used) == ESP_OK) {
            ESP_LOGI(TAG, "LittleFS %u/%u bytes", (unsigned)used,
                     (unsigned)total);
        }
    } else {
        s_ui_mounted = false;
        ESP_LOGW(TAG, "LittleFS mount failed; UI unavailable");
    }

    http.max_uri_handlers = 24;
    http.stack_size = 12288;
    http.server_port = 80;
    http.lru_purge_enable = true;
    http.uri_match_fn = httpd_uri_match_wildcard;
    if (httpd_start(&s_httpd, &http) != ESP_OK) {
        s_httpd = NULL;
        return false;
    }
    if ((httpd_register_uri_handler(s_httpd, &s_status_uri) != ESP_OK) ||
        (httpd_register_uri_handler(s_httpd, &s_caps_uri) != ESP_OK) ||
        (httpd_register_uri_handler(s_httpd, &s_devices_get_uri) != ESP_OK) ||
        (httpd_register_uri_handler(s_httpd, &s_devices_post_uri) != ESP_OK) ||
        (httpd_register_uri_handler(s_httpd, &s_device_put_uri) != ESP_OK) ||
        (httpd_register_uri_handler(s_httpd, &s_device_delete_uri) != ESP_OK) ||
        (httpd_register_uri_handler(s_httpd, &s_transports_uri) != ESP_OK) ||
        (httpd_register_uri_handler(s_httpd, &s_reboot_uri) != ESP_OK) ||
        (httpd_register_uri_handler(s_httpd, &s_wol_uri) != ESP_OK) ||
        (httpd_register_uri_handler(s_httpd, &s_pairing_uri) != ESP_OK) ||
        (httpd_register_uri_handler(s_httpd, &s_scan_uri) != ESP_OK) ||
        (httpd_register_uri_handler(s_httpd, &s_transport_put_uri) != ESP_OK) ||
        (httpd_register_uri_handler(s_httpd, &s_telegram_secret_uri) !=
         ESP_OK) ||
        (httpd_register_uri_handler(s_httpd, &s_worker_secret_uri) != ESP_OK) ||
        (httpd_register_uri_handler(s_httpd, &s_ota_post_uri) != ESP_OK) ||
        (httpd_register_uri_handler(s_httpd, &s_ota_status_uri) != ESP_OK) ||
        (httpd_register_uri_handler(s_httpd, &s_config_led_uri) != ESP_OK) ||
        (httpd_register_uri_handler(s_httpd, &s_ui_root_uri) != ESP_OK) ||
        (httpd_register_uri_handler(s_httpd, &s_ui_all_uri) != ESP_OK)) {
        (void)httpd_stop(s_httpd);
        s_httpd = NULL;
        return false;
    }
    ESP_LOGI(TAG, "API on :80%s", s_ui_mounted ? " + UI" : "");
    return true;
}

void wolbox_api_server_stop(void)
{
    if (s_httpd != NULL) {
        (void)httpd_stop(s_httpd);
        s_httpd = NULL;
    }
}
