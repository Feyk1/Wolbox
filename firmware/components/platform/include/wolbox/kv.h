#ifndef WOLBOX_KV_H
#define WOLBOX_KV_H

#include <stdbool.h>
#include <stddef.h>

/*
 * Key-value storage for configuration and secret blobs. On target it wraps NVS;
 * host tests use an in-memory fake.
 */
typedef struct wolbox_kv {
    void *ctx;

    /*
     * Reads `key` into `buf`. On input, `*len` is the buffer capacity. On success,
     * `*len` is the value length. If the buffer is too small, returns false and
     * sets `*len` to the required size.
     */
    bool (*get)(void *ctx, const char *key, void *buf, size_t *len);

    bool (*set)(void *ctx, const char *key, const void *buf, size_t len);
    bool (*erase)(void *ctx, const char *key);
    bool (*commit)(void *ctx);
} wolbox_kv_t;

#endif /* WOLBOX_KV_H */
