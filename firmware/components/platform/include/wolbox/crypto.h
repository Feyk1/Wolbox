#ifndef WOLBOX_CRYPTO_H
#define WOLBOX_CRYPTO_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/*
 * Cryptographic operations required by `core`. `platform_esp` implements this
 * over mbedTLS; host tests use OpenSSL. Keep this header free of ESP-IDF.
 */
typedef struct wolbox_crypto {
    void *ctx;

    bool (*sha256)(void *ctx, const uint8_t *data, size_t len,
                   uint8_t out[32]);

    bool (*aes_gcm_encrypt)(void *ctx, const uint8_t key[32],
                            const uint8_t nonce[12], const uint8_t *aad,
                            size_t aad_len, const uint8_t *plain,
                            size_t plain_len, uint8_t *cipher,
                            uint8_t tag[16]);

    bool (*aes_gcm_decrypt)(void *ctx, const uint8_t key[32],
                            const uint8_t nonce[12], const uint8_t *aad,
                            size_t aad_len, const uint8_t *cipher,
                            size_t cipher_len, const uint8_t tag[16],
                            uint8_t *plain);
} wolbox_crypto_t;

#endif /* WOLBOX_CRYPTO_H */
