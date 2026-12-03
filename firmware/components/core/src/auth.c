#include "wolbox/auth.h"

#include <stdio.h>
#include <string.h>

static const char k_hex[] = "0123456789abcdef";

static int hex_nibble(char c)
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

bool wolbox_constant_time_equal(const void *a, const void *b, size_t len)
{
    const uint8_t *left = (const uint8_t *)a;
    const uint8_t *right = (const uint8_t *)b;
    uint8_t diff = 0U;
    size_t i;

    if (len == 0U) {
        return true;
    }
    if ((left == NULL) || (right == NULL)) {
        return false;
    }
    for (i = 0U; i < len; i++) {
        diff |= (uint8_t)(left[i] ^ right[i]);
    }
    return diff == 0U;
}

bool wolbox_device_id_from_mac(const uint8_t mac[6],
                               char out[WOLBOX_DEVICE_ID_SIZE])
{
    int written;

    if ((mac == NULL) || (out == NULL)) {
        return false;
    }
    written = snprintf(out, WOLBOX_DEVICE_ID_SIZE,
                       "wolbox-%02x%02x%02x%02x%02x%02x", mac[0], mac[1],
                       mac[2], mac[3], mac[4], mac[5]);
    return (written > 0) && (written < (int)WOLBOX_DEVICE_ID_SIZE);
}

bool wolbox_api_key_hash(const wolbox_crypto_t *crypto, const uint8_t key[32],
                         const uint8_t salt[WOLBOX_API_SALT_SIZE],
                         uint8_t out[WOLBOX_SHA256_SIZE])
{
    uint8_t input[WOLBOX_API_SALT_SIZE + WOLBOX_API_KEY_SIZE];
    bool ok;

    if ((crypto == NULL) || (crypto->sha256 == NULL) || (key == NULL) ||
        (salt == NULL) || (out == NULL)) {
        return false;
    }
    (void)memcpy(input, salt, WOLBOX_API_SALT_SIZE);
    (void)memcpy(input + WOLBOX_API_SALT_SIZE, key, WOLBOX_API_KEY_SIZE);
    ok = crypto->sha256(crypto->ctx, input, sizeof(input), out);
    (void)memset(input, 0, sizeof(input));
    return ok;
}

bool wolbox_api_key_record_make(const wolbox_crypto_t *crypto,
                                const uint8_t key[32],
                                const uint8_t salt[WOLBOX_API_SALT_SIZE],
                                wolbox_api_key_record_t *out)
{
    if (out == NULL) {
        return false;
    }
    (void)memcpy(out->salt, salt, WOLBOX_API_SALT_SIZE);
    return wolbox_api_key_hash(crypto, key, salt, out->hash);
}

bool wolbox_api_key_record_verify(const wolbox_crypto_t *crypto,
                                  const uint8_t key[32],
                                  const wolbox_api_key_record_t *record)
{
    uint8_t hash[WOLBOX_SHA256_SIZE];
    bool ok;

    if (record == NULL) {
        return false;
    }
    if (!wolbox_api_key_hash(crypto, key, record->salt, hash)) {
        return false;
    }
    ok = wolbox_constant_time_equal(hash, record->hash, sizeof(hash));
    (void)memset(hash, 0, sizeof(hash));
    return ok;
}

void wolbox_api_key_to_hex(const uint8_t key[32],
                           char out[WOLBOX_API_KEY_HEX_SIZE])
{
    size_t i;

    if ((key == NULL) || (out == NULL)) {
        return;
    }
    for (i = 0U; i < WOLBOX_API_KEY_SIZE; i++) {
        out[i * 2U] = k_hex[(key[i] >> 4U) & 0x0FU];
        out[(i * 2U) + 1U] = k_hex[key[i] & 0x0FU];
    }
    out[WOLBOX_API_KEY_HEX_SIZE - 1U] = '\0';
}

bool wolbox_api_key_from_hex(const char *hex, uint8_t out[32])
{
    size_t i;

    if ((hex == NULL) || (out == NULL) ||
        (strlen(hex) != (WOLBOX_API_KEY_SIZE * 2U))) {
        return false;
    }
    for (i = 0U; i < WOLBOX_API_KEY_SIZE; i++) {
        int hi = hex_nibble(hex[i * 2U]);
        int lo = hex_nibble(hex[(i * 2U) + 1U]);
        if ((hi < 0) || (lo < 0)) {
            return false;
        }
        out[i] = (uint8_t)((hi << 4) | lo);
    }
    return true;
}

void wolbox_pop_generate(wolbox_pop_t *pop, const uint8_t random[6])
{
    size_t i;

    if ((pop == NULL) || (random == NULL)) {
        return;
    }
    for (i = 0U; i < WOLBOX_POP_DIGITS; i++) {
        pop->digits[i] = (uint8_t)(random[i] % 10U);
    }
    pop->attempts = 0U;
    pop->configured = true;
}

bool wolbox_pop_verify(wolbox_pop_t *pop, const char *code)
{
    uint8_t diff = 0U;
    size_t i;

    if ((pop == NULL) || (code == NULL) || (!pop->configured) ||
        (pop->attempts >= WOLBOX_POP_MAX_ATTEMPTS)) {
        return false;
    }
    if (strlen(code) != WOLBOX_POP_DIGITS) {
        pop->attempts++;
        return false;
    }
    for (i = 0U; i < WOLBOX_POP_DIGITS; i++) {
        int value = code[i] - '0';
        if ((value < 0) || (value > 9)) {
            diff = 1U;
            break;
        }
        diff |= (uint8_t)(pop->digits[i] ^ (uint8_t)value);
    }
    if (diff == 0U) {
        pop->attempts = 0U;
        return true;
    }
    if (pop->attempts < 255U) {
        pop->attempts++;
    }
    return false;
}

void wolbox_pop_reset(wolbox_pop_t *pop)
{
    if (pop != NULL) {
        pop->attempts = 0U;
    }
}

void wolbox_rate_limit_init(wolbox_rate_limit_t *rl, uint16_t limit,
                            uint32_t window_ms)
{
    if (rl == NULL) {
        return;
    }
    rl->window_start_ms = 0U;
    rl->count = 0U;
    rl->limit = limit;
    rl->window_ms = (window_ms == 0U) ? 1U : window_ms;
}

bool wolbox_rate_limit_allow(wolbox_rate_limit_t *rl, uint32_t now_ms)
{
    if ((rl == NULL) || (rl->limit == 0U)) {
        return false;
    }
    if ((uint32_t)(now_ms - rl->window_start_ms) >= rl->window_ms) {
        rl->window_start_ms = now_ms;
        rl->count = 0U;
    }
    if (rl->count >= rl->limit) {
        return false;
    }
    rl->count++;
    return true;
}
