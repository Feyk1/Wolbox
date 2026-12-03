#include "wolbox/mac.h"

#include <stddef.h>

static int hex_nibble(char c)
{
    if ((c >= '0') && (c <= '9')) {
        return c - '0';
    }
    if ((c >= 'a') && (c <= 'f')) {
        return (c - 'a') + 10;
    }
    if ((c >= 'A') && (c <= 'F')) {
        return (c - 'A') + 10;
    }
    return -1;
}

static size_t text_length(const char *text)
{
    size_t len = 0U;

    while (text[len] != '\0') {
        len++;
    }
    return len;
}

bool wolbox_mac_parse(const char *text, uint8_t out[WOLBOX_MAC_SIZE])
{
    size_t len;
    size_t i;

    if ((text == NULL) || (out == NULL)) {
        return false;
    }

    len = text_length(text);
    if (len == 12U) {
        for (i = 0U; i < WOLBOX_MAC_SIZE; i++) {
            int hi = hex_nibble(text[i * 2U]);
            int lo = hex_nibble(text[(i * 2U) + 1U]);
            if ((hi < 0) || (lo < 0)) {
                return false;
            }
            out[i] = (uint8_t)((hi << 4) | lo);
        }
        return wolbox_mac_is_valid(out);
    }

    if (len != 17U) {
        return false;
    }
    for (i = 0U; i < WOLBOX_MAC_SIZE; i++) {
        size_t pos = i * 3U;
        int hi;
        int lo;
        char sep;

        if (i < (WOLBOX_MAC_SIZE - 1U)) {
            sep = text[pos + 2U];
            if ((sep != ':') && (sep != '-')) {
                return false;
            }
        }
        hi = hex_nibble(text[pos]);
        lo = hex_nibble(text[pos + 1U]);
        if ((hi < 0) || (lo < 0)) {
            return false;
        }
        out[i] = (uint8_t)((hi << 4) | lo);
    }
    return wolbox_mac_is_valid(out);
}

bool wolbox_mac_format(const uint8_t mac[WOLBOX_MAC_SIZE],
                       char out[WOLBOX_MAC_TEXT_SIZE])
{
    static const char hex[] = "0123456789ABCDEF";
    size_t i;

    if ((mac == NULL) || (out == NULL)) {
        return false;
    }
    for (i = 0U; i < WOLBOX_MAC_SIZE; i++) {
        out[i * 3U] = hex[(mac[i] >> 4U) & 0x0FU];
        out[(i * 3U) + 1U] = hex[mac[i] & 0x0FU];
        out[(i * 3U) + 2U] = (i < (WOLBOX_MAC_SIZE - 1U)) ? ':' : '\0';
    }
    return true;
}

bool wolbox_mac_is_valid(const uint8_t mac[WOLBOX_MAC_SIZE])
{
    bool all_zero = true;
    bool all_ff = true;
    size_t i;

    if (mac == NULL) {
        return false;
    }
    for (i = 0U; i < WOLBOX_MAC_SIZE; i++) {
        if (mac[i] != 0x00U) {
            all_zero = false;
        }
        if (mac[i] != 0xFFU) {
            all_ff = false;
        }
    }
    return (!all_zero) && (!all_ff);
}
