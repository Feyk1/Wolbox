#ifndef WOLBOX_PLATFORM_H
#define WOLBOX_PLATFORM_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/*
 * Platform contracts consumed by `core`. `platform_esp` implements them over
 * ESP-IDF; host tests provide fakes. Keep this header free of ESP-IDF includes.
 */

typedef enum {
    WOLBOX_STORAGE_OK = 0,
    WOLBOX_STORAGE_ERR_INVALID = -1,
    WOLBOX_STORAGE_ERR_IO = -2,
    WOLBOX_STORAGE_ERR_RANGE = -3
} wolbox_storage_status_t;

typedef struct wolbox_storage {
    void *ctx;
    wolbox_storage_status_t (*read)(void *ctx, uint32_t addr, void *buf,
                                    size_t len);
    wolbox_storage_status_t (*write)(void *ctx, uint32_t addr, const void *buf,
                                     size_t len);
    wolbox_storage_status_t (*erase)(void *ctx, uint32_t addr, size_t len);
    wolbox_storage_status_t (*sync)(void *ctx);
} wolbox_storage_t;

typedef struct {
    bool on;
    uint8_t red;
    uint8_t green;
    uint8_t blue;
} wolbox_led_state_t;

/** @brief Monotonic milliseconds since boot. */
uint64_t wolbox_time_ms(void);

/** @brief True once SNTP has produced a valid clock. */
bool wolbox_time_is_synced(void);

/** @brief Fills a buffer with random bytes from the platform RNG. */
void wolbox_random_bytes(uint8_t *buf, size_t len);

/** @brief Clears the dirty-boot flag and restarts the device. */
void wolbox_reset_clean(void);

/** @brief Applies an LED state; a no-op when no LED is configured. */
void wolbox_led_set(const wolbox_led_state_t *state);

#endif /* WOLBOX_PLATFORM_H */
