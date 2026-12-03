#ifndef WOLBOX_TELEGRAM_TRANSPORT_H
#define WOLBOX_TELEGRAM_TRANSPORT_H

#include <stdbool.h>
#include <stddef.h>

#include "wolbox/config_service.h"

#define WOLBOX_TELEGRAM_CHAT_SIZE 32U

typedef enum {
    WOLBOX_TELEGRAM_DISABLED = 0,
    WOLBOX_TELEGRAM_CONFIGURING,
    WOLBOX_TELEGRAM_CONNECTING,
    WOLBOX_TELEGRAM_ONLINE,
    WOLBOX_TELEGRAM_BACKOFF,
    WOLBOX_TELEGRAM_ERROR
} wolbox_telegram_state_t;

/** @brief Starts the long-poll task once; disabled config makes it idle. */
bool telegram_start(wolbox_config_service_t *config);

/** @brief Asks the task to exit at the next safe point. */
void telegram_stop(void);

/** @brief Current channel state as a stable lowercase string. */
const char *telegram_state_name(void);

/** @brief Bot username learned from getMe, or an empty string. */
const char *telegram_bot_username(void);

/**
 * @brief Validates a bot token with getMe.
 *
 * Returns false for network errors or a rejected token; `http_status` receives
 * the HTTP code when available. The token is never logged.
 */
bool telegram_validate_token(const char *token, char *username,
                             size_t username_size, char *name,
                             size_t name_size, int *http_status);

#endif /* WOLBOX_TELEGRAM_TRANSPORT_H */
