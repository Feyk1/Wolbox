#ifndef WOLBOX_API_SERVER_H
#define WOLBOX_API_SERVER_H

#include <stdbool.h>

#include "wolbox/config_service.h"

typedef bool (*wolbox_api_pairing_fn)(void *ctx);

/** @brief Starts the authenticated HTTP API on port 80 (idempotent). */
bool wolbox_api_server_start(wolbox_config_service_t *config);

/** @brief Registers the provisioning callbacks used by `POST /pairing`. */
void wolbox_api_server_set_pairing(wolbox_api_pairing_fn start,
                                   wolbox_api_pairing_fn active, void *ctx);

void wolbox_api_server_stop(void);

#endif /* WOLBOX_API_SERVER_H */
