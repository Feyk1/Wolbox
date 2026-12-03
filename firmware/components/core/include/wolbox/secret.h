#ifndef WOLBOX_SECRET_H
#define WOLBOX_SECRET_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "wolbox/crypto.h"

#define WOLBOX_SECRET_VERSION 1U
#define WOLBOX_SECRET_MAX_PLAIN 256U
#define WOLBOX_SECRET_NONCE_SIZE 12U
#define WOLBOX_SECRET_TAG_SIZE 16U
#define WOLBOX_SECRET_HEADER_SIZE 15U
#define WOLBOX_SECRET_MAX_BLOB                                            \
    (WOLBOX_SECRET_HEADER_SIZE + WOLBOX_SECRET_MAX_PLAIN +               \
     WOLBOX_SECRET_TAG_SIZE)

typedef struct {
    uint8_t bytes[WOLBOX_SECRET_MAX_BLOB];
    size_t len;
} wolbox_secret_blob_t;

/**
 * @brief Seals a secret with AES-256-GCM and a random nonce.
 *
 * Layout: version(1) || nonce(12) || cipher_len(2 LE) || ciphertext || tag(16).
 */
bool wolbox_secret_seal(const wolbox_crypto_t *crypto,
                        const uint8_t key[32], const uint8_t *plain,
                        size_t plain_len, wolbox_secret_blob_t *out);

/**
 * @brief Opens a secret blob; false on wrong key, tampering or bad format.
 */
bool wolbox_secret_open(const wolbox_crypto_t *crypto,
                        const uint8_t key[32],
                        const wolbox_secret_blob_t *blob, uint8_t *plain,
                        size_t *plain_len);

#endif /* WOLBOX_SECRET_H */
