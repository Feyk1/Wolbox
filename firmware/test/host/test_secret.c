#include <string.h>

#include "test_support.h"
#include "test_util.h"

#include "wolbox/secret.h"

int main(void)
{
    uint8_t key[32];
    uint8_t other_key[32];
    const uint8_t plain[] = "hello wolbox";
    uint8_t out[WOLBOX_SECRET_MAX_PLAIN];
    size_t out_len = 0U;
    size_t i;
    wolbox_secret_blob_t blob;

    for (i = 0U; i < sizeof(key); i++) {
        key[i] = (uint8_t)(0x10U + i);
        other_key[i] = (uint8_t)(0x80U + i);
    }
    host_random_reset(0x1234U);

    CHECK(wolbox_secret_seal(host_crypto(), key, plain, sizeof(plain) - 1U,
                             &blob));
    CHECK(blob.len ==
          (WOLBOX_SECRET_HEADER_SIZE + sizeof(plain) - 1U +
           WOLBOX_SECRET_TAG_SIZE));
    CHECK(wolbox_secret_open(host_crypto(), key, &blob, out, &out_len));
    CHECK(out_len == (sizeof(plain) - 1U));
    CHECK(memcmp(out, plain, out_len) == 0);

    blob.bytes[blob.len - 1U] ^= 0x01U;
    CHECK(!wolbox_secret_open(host_crypto(), key, &blob, out, &out_len));

    CHECK(wolbox_secret_seal(host_crypto(), key, plain, sizeof(plain) - 1U,
                             &blob));
    CHECK(!wolbox_secret_open(host_crypto(), other_key, &blob, out, &out_len));

    blob.len--;
    CHECK(!wolbox_secret_open(host_crypto(), key, &blob, out, &out_len));

    uint8_t big[WOLBOX_SECRET_MAX_PLAIN];
    (void)memset(big, 0xA5, sizeof(big));
    CHECK(wolbox_secret_seal(host_crypto(), key, big, sizeof(big), &blob));
    CHECK(wolbox_secret_open(host_crypto(), key, &blob, out, &out_len));
    CHECK(out_len == sizeof(big));
    CHECK(memcmp(out, big, sizeof(big)) == 0);

    uint8_t too_big[WOLBOX_SECRET_MAX_PLAIN + 1U];
    (void)memset(too_big, 0, sizeof(too_big));
    CHECK(!wolbox_secret_seal(host_crypto(), key, too_big, sizeof(too_big),
                              &blob));

    return 0;
}
