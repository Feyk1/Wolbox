#ifndef WOLBOX_AUTH_H
#define WOLBOX_AUTH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "wolbox/crypto.h"

#define WOLBOX_DEVICE_ID_SIZE 20U
#define WOLBOX_API_KEY_SIZE 32U
#define WOLBOX_API_KEY_HEX_SIZE 65U
#define WOLBOX_API_SALT_SIZE 16U
#define WOLBOX_SHA256_SIZE 32U
#define WOLBOX_POP_DIGITS 6U
#define WOLBOX_POP_MAX_ATTEMPTS 5U

typedef struct {
    uint8_t salt[WOLBOX_API_SALT_SIZE];
    uint8_t hash[WOLBOX_SHA256_SIZE];
} wolbox_api_key_record_t;

typedef struct {
    uint8_t digits[WOLBOX_POP_DIGITS];
    uint8_t attempts;
    bool configured;
} wolbox_pop_t;

typedef struct {
    uint32_t window_start_ms;
    uint16_t count;
    uint16_t limit;
    uint32_t window_ms;
} wolbox_rate_limit_t;

/** @brief Constant-time equality; false for NULL pointers with len > 0. */
bool wolbox_constant_time_equal(const void *a, const void *b, size_t len);

/** @brief Derives "wolbox-" + 12 lowercase hex digits from a MAC. */
bool wolbox_device_id_from_mac(const uint8_t mac[6],
                               char out[WOLBOX_DEVICE_ID_SIZE]);

/** @brief SHA-256(salt || key). */
bool wolbox_api_key_hash(const wolbox_crypto_t *crypto, const uint8_t key[32],
                         const uint8_t salt[WOLBOX_API_SALT_SIZE],
                         uint8_t out[WOLBOX_SHA256_SIZE]);

/** @brief Builds the salt+hash record from a raw key and salt. */
bool wolbox_api_key_record_make(const wolbox_crypto_t *crypto,
                                const uint8_t key[32],
                                const uint8_t salt[WOLBOX_API_SALT_SIZE],
                                wolbox_api_key_record_t *out);

/** @brief Recomputes and compares the hash in constant time. */
bool wolbox_api_key_record_verify(const wolbox_crypto_t *crypto,
                                  const uint8_t key[32],
                                  const wolbox_api_key_record_t *record);

/** @brief Encodes 32 bytes as 64 lowercase hex characters + NUL. */
void wolbox_api_key_to_hex(const uint8_t key[32],
                           char out[WOLBOX_API_KEY_HEX_SIZE]);

/** @brief Parses exactly 64 hex characters into 32 bytes. */
bool wolbox_api_key_from_hex(const char *hex, uint8_t out[32]);

/** @brief Generates a 6-digit PoP from six random bytes. */
void wolbox_pop_generate(wolbox_pop_t *pop, const uint8_t random[6]);

/** @brief Verifies a 6-digit PoP, increments attempts and locks at 5. */
bool wolbox_pop_verify(wolbox_pop_t *pop, const char *code);

/** @brief Clears attempts without changing the digits. */
void wolbox_pop_reset(wolbox_pop_t *pop);

/** @brief Initializes a fixed-window rate limiter. */
void wolbox_rate_limit_init(wolbox_rate_limit_t *rl, uint16_t limit,
                            uint32_t window_ms);

/** @brief Returns true if one more request fits in the current window. */
bool wolbox_rate_limit_allow(wolbox_rate_limit_t *rl, uint32_t now_ms);

#endif /* WOLBOX_AUTH_H */
