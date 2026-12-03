#include "wolbox/crypto_esp.h"

#include <stddef.h>
#include <stdint.h>

#include <mbedtls/gcm.h>
#include <mbedtls/sha256.h>

static bool esp_sha256(void *ctx, const uint8_t *data, size_t len,
                       uint8_t out[32])
{
    (void)ctx;
    if (out == NULL) {
        return false;
    }
    if ((data == NULL) && (len > 0U)) {
        return false;
    }
    return mbedtls_sha256(data, len, out, 0) == 0;
}

static bool esp_gcm_encrypt(void *ctx, const uint8_t key[32],
                            const uint8_t nonce[12], const uint8_t *aad,
                            size_t aad_len, const uint8_t *plain,
                            size_t plain_len, uint8_t *cipher,
                            uint8_t tag[16])
{
    mbedtls_gcm_context gcm;
    int rc;

    (void)ctx;
    if ((key == NULL) || (nonce == NULL) || (tag == NULL) ||
        ((plain_len > 0U) && (plain == NULL)) ||
        ((plain_len > 0U) && (cipher == NULL)) ||
        ((aad_len > 0U) && (aad == NULL))) {
        return false;
    }

    mbedtls_gcm_init(&gcm);
    rc = mbedtls_gcm_setkey(&gcm, MBEDTLS_CIPHER_ID_AES, key, 256);
    if (rc == 0) {
        rc = mbedtls_gcm_crypt_and_tag(
            &gcm, MBEDTLS_GCM_ENCRYPT, plain_len, nonce, 12U, aad, aad_len,
            plain, cipher, 16U, tag);
    }
    mbedtls_gcm_free(&gcm);
    return rc == 0;
}

static bool esp_gcm_decrypt(void *ctx, const uint8_t key[32],
                            const uint8_t nonce[12], const uint8_t *aad,
                            size_t aad_len, const uint8_t *cipher,
                            size_t cipher_len, const uint8_t tag[16],
                            uint8_t *plain)
{
    mbedtls_gcm_context gcm;
    int rc;

    (void)ctx;
    if ((key == NULL) || (nonce == NULL) || (tag == NULL) ||
        ((cipher_len > 0U) && (cipher == NULL)) ||
        ((cipher_len > 0U) && (plain == NULL)) ||
        ((aad_len > 0U) && (aad == NULL))) {
        return false;
    }

    mbedtls_gcm_init(&gcm);
    rc = mbedtls_gcm_setkey(&gcm, MBEDTLS_CIPHER_ID_AES, key, 256);
    if (rc == 0) {
        rc = mbedtls_gcm_auth_decrypt(&gcm, cipher_len, nonce, 12U, aad,
                                      aad_len, tag, 16U, cipher, plain);
    }
    mbedtls_gcm_free(&gcm);
    return rc == 0;
}

const wolbox_crypto_t *wolbox_crypto_esp(void)
{
    static const wolbox_crypto_t crypto = {
        NULL,
        esp_sha256,
        esp_gcm_encrypt,
        esp_gcm_decrypt,
    };
    return &crypto;
}
