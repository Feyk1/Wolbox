#include "test_support.h"

#include <limits.h>
#include <stddef.h>
#include <string.h>

#include <openssl/evp.h>
#include <openssl/sha.h>

static uint32_t s_rng = 0x12345678U;

static bool host_sha256(void *ctx, const uint8_t *data, size_t len,
                        uint8_t out[32])
{
    (void)ctx;
    if (out == NULL) {
        return false;
    }
    if ((data == NULL) && (len > 0U)) {
        return false;
    }
    return SHA256(data, len, out) != NULL;
}

static bool host_gcm_encrypt(void *ctx, const uint8_t key[32],
                             const uint8_t nonce[12], const uint8_t *aad,
                             size_t aad_len, const uint8_t *plain,
                             size_t plain_len, uint8_t *cipher,
                             uint8_t tag[16])
{
    EVP_CIPHER_CTX *evp;
    int written = 0;
    int total = 0;
    bool ok = false;

    (void)ctx;
    if ((key == NULL) || (nonce == NULL) || (tag == NULL) ||
        (plain_len > 0U && plain == NULL) || (plain_len > 0U && cipher == NULL) ||
        (aad_len > 0U && aad == NULL) || (plain_len > (size_t)INT_MAX)) {
        return false;
    }

    evp = EVP_CIPHER_CTX_new();
    if (evp == NULL) {
        return false;
    }
    if (EVP_EncryptInit_ex(evp, EVP_aes_256_gcm(), NULL, NULL, NULL) != 1) {
        goto done;
    }
    if (EVP_CIPHER_CTX_ctrl(evp, EVP_CTRL_GCM_SET_IVLEN, 12, NULL) != 1) {
        goto done;
    }
    if (EVP_EncryptInit_ex(evp, NULL, NULL, key, nonce) != 1) {
        goto done;
    }
    if (aad_len > 0U) {
        if (EVP_EncryptUpdate(evp, NULL, &written, aad, (int)aad_len) != 1) {
            goto done;
        }
    }
    if (plain_len > 0U) {
        if (EVP_EncryptUpdate(evp, cipher, &written, plain,
                              (int)plain_len) != 1) {
            goto done;
        }
        total = written;
    }
    if (EVP_EncryptFinal_ex(evp, cipher + total, &written) != 1) {
        goto done;
    }
    total += written;
    if ((size_t)total != plain_len) {
        goto done;
    }
    if (EVP_CIPHER_CTX_ctrl(evp, EVP_CTRL_GCM_GET_TAG, 16, tag) != 1) {
        goto done;
    }
    ok = true;

done:
    EVP_CIPHER_CTX_free(evp);
    return ok;
}

static bool host_gcm_decrypt(void *ctx, const uint8_t key[32],
                             const uint8_t nonce[12], const uint8_t *aad,
                             size_t aad_len, const uint8_t *cipher,
                             size_t cipher_len, const uint8_t tag[16],
                             uint8_t *plain)
{
    EVP_CIPHER_CTX *evp;
    uint8_t tag_copy[16];
    int written = 0;
    int total = 0;
    bool ok = false;

    (void)ctx;
    if ((key == NULL) || (nonce == NULL) || (tag == NULL) ||
        (cipher_len > 0U && cipher == NULL) ||
        (cipher_len > 0U && plain == NULL) ||
        (aad_len > 0U && aad == NULL) || (cipher_len > (size_t)INT_MAX)) {
        return false;
    }
    (void)memcpy(tag_copy, tag, sizeof(tag_copy));

    evp = EVP_CIPHER_CTX_new();
    if (evp == NULL) {
        return false;
    }
    if (EVP_DecryptInit_ex(evp, EVP_aes_256_gcm(), NULL, NULL, NULL) != 1) {
        goto done;
    }
    if (EVP_CIPHER_CTX_ctrl(evp, EVP_CTRL_GCM_SET_IVLEN, 12, NULL) != 1) {
        goto done;
    }
    if (EVP_DecryptInit_ex(evp, NULL, NULL, key, nonce) != 1) {
        goto done;
    }
    if (aad_len > 0U) {
        if (EVP_DecryptUpdate(evp, NULL, &written, aad, (int)aad_len) != 1) {
            goto done;
        }
    }
    if (cipher_len > 0U) {
        if (EVP_DecryptUpdate(evp, plain, &written, cipher,
                              (int)cipher_len) != 1) {
            goto done;
        }
        total = written;
    }
    if (EVP_CIPHER_CTX_ctrl(evp, EVP_CTRL_GCM_SET_TAG, 16, tag_copy) != 1) {
        goto done;
    }
    if (EVP_DecryptFinal_ex(evp, plain + total, &written) != 1) {
        goto done;
    }
    total += written;
    if ((size_t)total != cipher_len) {
        goto done;
    }
    ok = true;

done:
    EVP_CIPHER_CTX_free(evp);
    return ok;
}

const wolbox_crypto_t *host_crypto(void)
{
    static const wolbox_crypto_t crypto = {
        NULL,
        host_sha256,
        host_gcm_encrypt,
        host_gcm_decrypt,
    };
    return &crypto;
}

void host_random_reset(uint32_t seed)
{
    s_rng = (seed == 0U) ? 1U : seed;
}

void wolbox_random_bytes(uint8_t *buf, size_t len)
{
    size_t i;

    if (buf == NULL) {
        return;
    }
    for (i = 0U; i < len; i++) {
        s_rng ^= s_rng << 13U;
        s_rng ^= s_rng >> 17U;
        s_rng ^= s_rng << 5U;
        buf[i] = (uint8_t)(s_rng & 0xFFU);
    }
}
