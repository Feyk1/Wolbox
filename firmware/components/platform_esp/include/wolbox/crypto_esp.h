#ifndef WOLBOX_CRYPTO_ESP_H
#define WOLBOX_CRYPTO_ESP_H

#include "wolbox/crypto.h"

/** @brief mbedTLS-backed crypto backend. */
const wolbox_crypto_t *wolbox_crypto_esp(void);

#endif /* WOLBOX_CRYPTO_ESP_H */
