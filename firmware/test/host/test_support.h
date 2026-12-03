#ifndef WOLBOX_TEST_SUPPORT_H
#define WOLBOX_TEST_SUPPORT_H

#include <stdint.h>

#include "wolbox/crypto.h"

/** @brief OpenSSL-backed crypto backend for host tests. */
const wolbox_crypto_t *host_crypto(void);

/** @brief Resets the deterministic RNG used by core tests. */
void host_random_reset(uint32_t seed);

#endif /* WOLBOX_TEST_SUPPORT_H */
