#ifndef WOLBOX_PROVISIONING_H
#define WOLBOX_PROVISIONING_H

#include <stdbool.h>

#include "wolbox/config_service.h"

/**
 * @brief Boot policy: connect saved WiFi or start the provisioning AP.
 */
bool provisioning_boot(wolbox_config_service_t *config);

/** @brief Starts AP + captive DNS + portal. */
bool provisioning_start(wolbox_config_service_t *config);

/** @brief Tries the saved WiFi credentials without starting the AP. */
bool provisioning_connect_saved(wolbox_config_service_t *config);

/** @brief Stops the AP, portal and captive DNS. Idempotent. */
void provisioning_stop(void);

bool provisioning_is_active(void);

#endif /* WOLBOX_PROVISIONING_H */
