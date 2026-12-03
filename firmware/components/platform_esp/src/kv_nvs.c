#include "wolbox/kv_nvs.h"

#include <stddef.h>
#include <string.h>

#include "esp_err.h"
#include "nvs.h"

#define WOLBOX_NVS_NAMESPACE "wolbox"

static bool nvs_kv_get(void *ctx, const char *key, void *buf, size_t *len)
{
    nvs_handle_t handle;
    esp_err_t err;
    size_t required;

    (void)ctx;
    if ((key == NULL) || (len == NULL)) {
        return false;
    }
    required = *len;
    err = nvs_open(WOLBOX_NVS_NAMESPACE, NVS_READONLY, &handle);
    if (err == ESP_ERR_NVS_NOT_FOUND) {
        return false;
    }
    if (err != ESP_OK) {
        return false;
    }
    err = nvs_get_blob(handle, key, buf, &required);
    nvs_close(handle);
    if (err == ESP_ERR_NVS_NOT_FOUND) {
        return false;
    }
    if (err == ESP_ERR_NVS_INVALID_LENGTH) {
        *len = required;
        return false;
    }
    if (err != ESP_OK) {
        return false;
    }
    *len = required;
    return true;
}

static bool nvs_kv_set(void *ctx, const char *key, const void *buf, size_t len)
{
    nvs_handle_t handle;
    esp_err_t err;

    (void)ctx;
    if ((key == NULL) || ((buf == NULL) && (len > 0U))) {
        return false;
    }
    err = nvs_open(WOLBOX_NVS_NAMESPACE, NVS_READWRITE, &handle);
    if (err != ESP_OK) {
        return false;
    }
    err = nvs_set_blob(handle, key, buf, len);
    nvs_close(handle);
    return err == ESP_OK;
}

static bool nvs_kv_erase(void *ctx, const char *key)
{
    nvs_handle_t handle;
    esp_err_t err;

    (void)ctx;
    if (key == NULL) {
        return false;
    }
    err = nvs_open(WOLBOX_NVS_NAMESPACE, NVS_READWRITE, &handle);
    if (err != ESP_OK) {
        return false;
    }
    err = nvs_erase_key(handle, key);
    nvs_close(handle);
    return (err == ESP_OK) || (err == ESP_ERR_NVS_NOT_FOUND);
}

static bool nvs_kv_commit(void *ctx)
{
    nvs_handle_t handle;
    esp_err_t err;

    (void)ctx;
    err = nvs_open(WOLBOX_NVS_NAMESPACE, NVS_READWRITE, &handle);
    if (err == ESP_ERR_NVS_NOT_FOUND) {
        return true;
    }
    if (err != ESP_OK) {
        return false;
    }
    err = nvs_commit(handle);
    nvs_close(handle);
    return err == ESP_OK;
}

const wolbox_kv_t *wolbox_kv_nvs(void)
{
    static const wolbox_kv_t kv = {
        NULL,
        nvs_kv_get,
        nvs_kv_set,
        nvs_kv_erase,
        nvs_kv_commit,
    };
    return &kv;
}
