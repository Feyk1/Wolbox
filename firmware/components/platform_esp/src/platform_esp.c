#include "wolbox/platform.h"

#include <time.h>

#include "esp_random.h"
#include "esp_system.h"
#include "esp_timer.h"

uint64_t wolbox_time_ms(void)
{
    return (uint64_t)(esp_timer_get_time() / 1000);
}

bool wolbox_time_is_synced(void)
{
    return time(NULL) > (time_t)1600000000L;
}

void wolbox_random_bytes(uint8_t *buf, size_t len)
{
    if ((buf != NULL) && (len > 0U)) {
        esp_fill_random(buf, len);
    }
}

void wolbox_reset_clean(void)
{
    /* B04 clears the dirty-boot flag before this call. */
    esp_restart();
}

void wolbox_led_set(const wolbox_led_state_t *state)
{
    (void)state;
    /* B02 implements the LED profiles. */
}
