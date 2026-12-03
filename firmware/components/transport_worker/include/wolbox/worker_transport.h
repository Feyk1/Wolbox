#ifndef WOLBOX_WORKER_TRANSPORT_H
#define WOLBOX_WORKER_TRANSPORT_H

#include <stdbool.h>
#include <stddef.h>

#include "wolbox/config_service.h"

typedef enum {
    WOLBOX_WORKER_DISABLED = 0,
    WOLBOX_WORKER_CONFIGURING,
    WOLBOX_WORKER_CONNECTING,
    WOLBOX_WORKER_ONLINE,
    WOLBOX_WORKER_BACKOFF,
    WOLBOX_WORKER_ERROR
} wolbox_worker_state_t;

bool worker_start(wolbox_config_service_t *config);
void worker_stop(void);
void worker_reload(void);
const char *worker_state_name(void);
const char *worker_detail(void);

#endif /* WOLBOX_WORKER_TRANSPORT_H */
