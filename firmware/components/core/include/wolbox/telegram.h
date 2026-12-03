#ifndef WOLBOX_TELEGRAM_H
#define WOLBOX_TELEGRAM_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define WOLBOX_TELEGRAM_ARG_SIZE 64U

typedef enum {
    WOLBOX_TELEGRAM_UNKNOWN = 0,
    WOLBOX_TELEGRAM_WOL,
    WOLBOX_TELEGRAM_STATUS,
    WOLBOX_TELEGRAM_DEVICES,
    WOLBOX_TELEGRAM_ADD,
    WOLBOX_TELEGRAM_SCAN,
    WOLBOX_TELEGRAM_REBOOT,
    WOLBOX_TELEGRAM_HELP,
    WOLBOX_TELEGRAM_TUNNEL,
    WOLBOX_TELEGRAM_CONFIRM
} wolbox_telegram_cmd_t;

typedef struct {
    wolbox_telegram_cmd_t command;
    char arg1[WOLBOX_TELEGRAM_ARG_SIZE];
    char arg2[WOLBOX_TELEGRAM_ARG_SIZE];
    char mode[16];
    bool has_mode;
} wolbox_telegram_request_t;

/**
 * @brief Parses one Telegram command line.
 *
 * Accepts `/cmd`, `/cmd@bot`, optional arguments and the WoL mode suffix.
 * Returns false for empty or malformed input; `command` is UNKNOWN for a
 * syntactically valid but unsupported command.
 */
bool wolbox_telegram_parse(const char *text,
                           wolbox_telegram_request_t *request);

#endif /* WOLBOX_TELEGRAM_H */
