#include <string.h>

#include "test_support.h"
#include "test_util.h"

#include "wolbox/auth.h"

int main(void)
{
    const uint8_t mac[6] = {0x88U, 0x57U, 0x21U, 0xC2U, 0x48U, 0x68U};
    uint8_t key[WOLBOX_API_KEY_SIZE];
    uint8_t salt[WOLBOX_API_SALT_SIZE];
    wolbox_api_key_record_t record;
    char hex[WOLBOX_API_KEY_HEX_SIZE];
    uint8_t decoded[WOLBOX_API_KEY_SIZE];
    size_t i;

    for (i = 0U; i < sizeof(key); i++) {
        key[i] = (uint8_t)i;
    }
    for (i = 0U; i < sizeof(salt); i++) {
        salt[i] = (uint8_t)(0xA0U + i);
    }

    char device_id[WOLBOX_DEVICE_ID_SIZE];
    CHECK(wolbox_device_id_from_mac(mac, device_id));
    CHECK(strcmp(device_id, "wolbox-885721c24868") == 0);
    CHECK(!wolbox_device_id_from_mac(NULL, device_id));

    CHECK(wolbox_constant_time_equal("abc", "abc", 3U));
    CHECK(!wolbox_constant_time_equal("abc", "abd", 3U));
    CHECK(wolbox_constant_time_equal(NULL, NULL, 0U));
    CHECK(!wolbox_constant_time_equal(NULL, "a", 1U));

    CHECK(wolbox_api_key_record_make(host_crypto(), key, salt, &record));
    CHECK(wolbox_api_key_record_verify(host_crypto(), key, &record));
    key[0] ^= 0x01U;
    CHECK(!wolbox_api_key_record_verify(host_crypto(), key, &record));
    key[0] ^= 0x01U;

    wolbox_api_key_to_hex(key, hex);
    CHECK(strlen(hex) == (WOLBOX_API_KEY_SIZE * 2U));
    CHECK(wolbox_api_key_from_hex(hex, decoded));
    CHECK(memcmp(key, decoded, sizeof(key)) == 0);
    CHECK(!wolbox_api_key_from_hex("00", decoded));
    CHECK(!wolbox_api_key_from_hex(
        "zzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzz",
        decoded));

    wolbox_pop_t pop;
    const uint8_t random[6] = {1U, 2U, 3U, 4U, 5U, 6U};
    wolbox_pop_generate(&pop, random);
    CHECK(pop.configured);
    CHECK(wolbox_pop_verify(&pop, "123456"));
    CHECK(!wolbox_pop_verify(&pop, "000000"));
    CHECK(pop.attempts == 1U);
    for (i = 0U; i < WOLBOX_POP_MAX_ATTEMPTS; i++) {
        (void)wolbox_pop_verify(&pop, "999999");
    }
    CHECK(pop.attempts == WOLBOX_POP_MAX_ATTEMPTS);
    CHECK(!wolbox_pop_verify(&pop, "123456"));
    wolbox_pop_reset(&pop);
    CHECK(wolbox_pop_verify(&pop, "123456"));

    wolbox_rate_limit_t limit;
    wolbox_rate_limit_init(&limit, 3U, 1000U);
    CHECK(wolbox_rate_limit_allow(&limit, 0U));
    CHECK(wolbox_rate_limit_allow(&limit, 0U));
    CHECK(wolbox_rate_limit_allow(&limit, 0U));
    CHECK(!wolbox_rate_limit_allow(&limit, 0U));
    CHECK(wolbox_rate_limit_allow(&limit, 1000U));
    CHECK(wolbox_rate_limit_allow(&limit, 1000U));
    CHECK(wolbox_rate_limit_allow(&limit, 1000U));
    CHECK(!wolbox_rate_limit_allow(&limit, 1000U));
    CHECK(wolbox_rate_limit_allow(&limit, 2001U));

    return 0;
}
