#include "wolbox/telegram.h"

#include <ctype.h>
#include <string.h>

static void copy_token(char *out, size_t out_size, const char *start,
                       size_t length)
{
    if ((out == NULL) || (out_size == 0U)) {
        return;
    }
    if (length >= out_size) {
        length = out_size - 1U;
    }
    (void)memcpy(out, start, length);
    out[length] = '\0';
}

static bool parse_mode(const char *text)
{
    return (strcmp(text, "auto") == 0) || (strcmp(text, "broadcast") == 0) ||
           (strcmp(text, "unicast") == 0);
}

static wolbox_telegram_cmd_t command_from_name(const char *name)
{
    if (strcmp(name, "wol") == 0) {
        return WOLBOX_TELEGRAM_WOL;
    }
    if (strcmp(name, "status") == 0) {
        return WOLBOX_TELEGRAM_STATUS;
    }
    if (strcmp(name, "devices") == 0) {
        return WOLBOX_TELEGRAM_DEVICES;
    }
    if (strcmp(name, "add") == 0) {
        return WOLBOX_TELEGRAM_ADD;
    }
    if (strcmp(name, "scan") == 0) {
        return WOLBOX_TELEGRAM_SCAN;
    }
    if (strcmp(name, "reboot") == 0) {
        return WOLBOX_TELEGRAM_REBOOT;
    }
    if (strcmp(name, "help") == 0) {
        return WOLBOX_TELEGRAM_HELP;
    }
    if (strcmp(name, "tunnel") == 0) {
        return WOLBOX_TELEGRAM_TUNNEL;
    }
    if (strcmp(name, "confirm") == 0) {
        return WOLBOX_TELEGRAM_CONFIRM;
    }
    return WOLBOX_TELEGRAM_UNKNOWN;
}

bool wolbox_telegram_parse(const char *text,
                           wolbox_telegram_request_t *request)
{
    char command[24];
    char args[3][WOLBOX_TELEGRAM_ARG_SIZE];
    size_t arg_count = 0U;
    const char *cursor;
    size_t command_len = 0U;
    size_t i;

    if ((text == NULL) || (request == NULL)) {
        return false;
    }
    (void)memset(request, 0, sizeof(*request));
    while ((*text == ' ') || (*text == '\t')) {
        text++;
    }
    if (*text != '/') {
        return false;
    }
    text++;
    cursor = text;
    while ((*cursor != '\0') && (*cursor != ' ') && (*cursor != '\t') &&
           (*cursor != '@')) {
        cursor++;
    }
    command_len = (size_t)(cursor - text);
    if ((command_len == 0U) || (command_len >= sizeof(command))) {
        return false;
    }
    for (i = 0U; i < command_len; i++) {
        command[i] = (char)tolower((unsigned char)text[i]);
    }
    command[command_len] = '\0';
    if (*cursor == '@') {
        while ((*cursor != '\0') && (*cursor != ' ') && (*cursor != '\t')) {
            cursor++;
        }
    }
    request->command = command_from_name(command);

    while (arg_count < 3U) {
        const char *start;
        size_t length;

        while ((*cursor == ' ') || (*cursor == '\t')) {
            cursor++;
        }
        if (*cursor == '\0') {
            break;
        }
        start = cursor;
        while ((*cursor != '\0') && (*cursor != ' ') && (*cursor != '\t')) {
            cursor++;
        }
        length = (size_t)(cursor - start);
        if (length >= WOLBOX_TELEGRAM_ARG_SIZE) {
            return false;
        }
        copy_token(args[arg_count], sizeof(args[arg_count]), start, length);
        arg_count++;
    }
    while ((*cursor == ' ') || (*cursor == '\t')) {
        cursor++;
    }
    if (*cursor != '\0') {
        return false;
    }

    if (arg_count > 0U) {
        (void)memcpy(request->arg1, args[0], sizeof(request->arg1));
    }
    if (arg_count > 1U) {
        (void)memcpy(request->arg2, args[1], sizeof(request->arg2));
    }
    if ((request->command == WOLBOX_TELEGRAM_WOL) && (arg_count >= 2U) &&
        parse_mode(args[arg_count - 1U])) {
        (void)memcpy(request->mode, args[arg_count - 1U],
                     sizeof(request->mode));
        request->has_mode = true;
        if (arg_count == 2U) {
            request->arg2[0] = '\0';
        } else if (arg_count == 3U) {
            request->arg2[0] = '\0';
        }
    }
    if (request->command == WOLBOX_TELEGRAM_ADD) {
        if ((arg_count < 2U) || (request->arg1[0] == '\0') ||
            (request->arg2[0] == '\0')) {
            return false;
        }
        if (arg_count >= 3U) {
            if (!parse_mode(args[2])) {
                return false;
            }
            (void)memcpy(request->mode, args[2], sizeof(request->mode));
            request->has_mode = true;
        }
    }
    return true;
}
