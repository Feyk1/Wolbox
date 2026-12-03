#ifndef WOLBOX_TIME_SYNC_H
#define WOLBOX_TIME_SYNC_H

#include <stdbool.h>
#include <stdint.h>

/** @brief Starts SNTP once; safe to call repeatedly. */
void time_sync_start(void);

/** @brief Waits up to `timeout_ms` for the first valid clock. */
bool time_sync_wait(uint32_t timeout_ms);

/** @brief True when the clock looks like a real UTC time. */
bool time_sync_ready(void);

#endif /* WOLBOX_TIME_SYNC_H */
