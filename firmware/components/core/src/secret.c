#include "wolbox/secret.h"

#include <string.h>

#include "wolbox/platform.h"

static const uint8_t k_aad[] = "wolbox-secret-v1";

bool wolbox_secret_seal(const wolbox_crypto_t *crypto,
                        const uint8_t key[32], const uint8_t *plain,
                        size_t plain_len, wolbox_secret_blob_t *out)
{
    size_t offset = WOLBOX_SECRET_HEADER_SIZE;

    if ((crypto == NULL) || (crypto->aes_gcm_encrypt == NULL) ||
        (key == NULL) || (out == NULL)) {
        return false;
    }
    if ((plain_len > WOLBOX_SECRET_MAX_PLAIN) ||
        ((plain_len > 0U) && (plain == NULL))) {
        return false;
    }

    (void)memset(out, 0, sizeof(*out));
    out->bytes[0] = WOLBOX_SECRET_VERSION;
    wolbox_random_bytes(out->bytes + 1, WOLBOX_SECRET_NONCE_SIZE);
    out->bytes[13] = (uint8_t)(plain_len & 0xFFU);
    out->bytes[14] = (uint8_t)((plain_len >> 8U) & 0xFFU);

    if (!crypto->aes_gcm_encrypt(crypto->ctx, key, out->bytes + 1, k_aad,
                                 sizeof(k_aad) - 1U, plain, plain_len,
                                 out->bytes + offset,
                                 out->bytes + offset + plain_len)) {
        (void)memset(out, 0, sizeof(*out));
        return false;
    }

    out->len = offset + plain_len + WOLBOX_SECRET_TAG_SIZE;
    return true;
}

bool wolbox_secret_open(const wolbox_crypto_t *crypto,
                        const uint8_t key[32],
                        const wolbox_secret_blob_t *blob, uint8_t *plain,
                        size_t *plain_len)
{
    size_t cipher_len;
    size_t offset = WOLBOX_SECRET_HEADER_SIZE;

    if ((crypto == NULL) || (crypto->aes_gcm_decrypt == NULL) ||
        (key == NULL) || (blob == NULL) || (plain_len == NULL)) {
        return false;
    }
    if (blob->len < (WOLBOX_SECRET_HEADER_SIZE + WOLBOX_SECRET_TAG_SIZE)) {
        return false;
    }
    if (blob->bytes[0] != WOLBOX_SECRET_VERSION) {
        return false;
    }
    cipher_len = (size_t)blob->bytes[13] |
                 ((size_t)blob->bytes[14] << 8U);
    if (cipher_len > WOLBOX_SECRET_MAX_PLAIN) {
        return false;
    }
    if (blob->len != (offset + cipher_len + WOLBOX_SECRET_TAG_SIZE)) {
        return false;
    }
    if ((cipher_len > 0U) && (plain == NULL)) {
        return false;
    }

    if (!crypto->aes_gcm_decrypt(crypto->ctx, key, blob->bytes + 1, k_aad,
                                 sizeof(k_aad) - 1U, blob->bytes + offset,
                                 cipher_len,
                                 blob->bytes + offset + cipher_len, plain)) {
        return false;
    }

    *plain_len = cipher_len;
    return true;
}
