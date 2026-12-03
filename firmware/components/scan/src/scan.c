#include "wolbox/scan.h"

#include <string.h>

#include "esp_netif.h"
#include "esp_netif_net_stack.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lwip/etharp.h"
#include "lwip/ip4_addr.h"
#include "lwip/netif.h"
#include "lwip/tcpip.h"

#include "wolbox/platform.h"
#include "wolbox/scan_plan.h"

#define SCAN_BATCH 8U
#define SCAN_MIN_TIMEOUT_MS 500U
#define SCAN_MAX_TIMEOUT_MS 10000U
#define SCAN_MIN_DELAY_MS 10U
#define SCAN_MAX_DELAY_MS 150U

typedef struct {
    struct netif *netif;
    uint32_t ips[SCAN_BATCH];
    uint8_t macs[SCAN_BATCH][6];
    bool found[SCAN_BATCH];
    size_t count;
} scan_batch_t;

static void scan_send_cb(void *arg)
{
    scan_batch_t *batch = (scan_batch_t *)arg;
    size_t i;

    for (i = 0U; i < batch->count; i++) {
        ip4_addr_t target;
        uint32_t ip = batch->ips[i];

        IP4_ADDR(&target, (uint8_t)(ip >> 24U), (uint8_t)(ip >> 16U),
                 (uint8_t)(ip >> 8U), (uint8_t)ip);
        (void)etharp_request(batch->netif, &target);
    }
}

static void scan_collect_cb(void *arg)
{
    scan_batch_t *batch = (scan_batch_t *)arg;
    size_t i;

    for (i = 0U; i < batch->count; i++) {
        ip4_addr_t target;
        struct eth_addr *eth = NULL;
        const ip4_addr_t *found_ip = NULL;
        uint32_t ip = batch->ips[i];

        IP4_ADDR(&target, (uint8_t)(ip >> 24U), (uint8_t)(ip >> 16U),
                 (uint8_t)(ip >> 8U), (uint8_t)ip);
        batch->found[i] = false;
        if ((etharp_find_addr(batch->netif, &target, &eth, &found_ip) >= 0) &&
            (eth != NULL)) {
            (void)memcpy(batch->macs[i], eth->addr, 6U);
            batch->found[i] = true;
        }
    }
}

static bool run_callback(tcpip_callback_fn fn, scan_batch_t *batch)
{
    return tcpip_callback_with_block(fn, batch, 1) == ERR_OK;
}

static void store_batch(const scan_batch_t *batch, wolbox_scan_host_t *hosts,
                        size_t max, size_t *count)
{
    size_t i;

    for (i = 0U; (i < batch->count) && (*count < max); i++) {
        uint32_t ip;
        wolbox_scan_host_t *host;

        if (!batch->found[i]) {
            continue;
        }
        ip = batch->ips[i];
        host = &hosts[*count];
        host->ip[0] = (uint8_t)(ip >> 24U);
        host->ip[1] = (uint8_t)(ip >> 16U);
        host->ip[2] = (uint8_t)(ip >> 8U);
        host->ip[3] = (uint8_t)ip;
        (void)memcpy(host->mac, batch->macs[i], sizeof(host->mac));
        (*count)++;
    }
}

bool wolbox_scan_lan(uint32_t timeout_ms, wolbox_scan_host_t *hosts, size_t max,
                     size_t *count, uint32_t *duration_ms)
{
    esp_netif_t *sta;
    esp_netif_ip_info_t info;
    ip4_addr_t local_ip;
    ip4_addr_t local_mask;
    struct netif *netif;
    uint32_t ip;
    uint32_t mask;
    uint32_t targets[WOLBOX_SCAN_MAX_HOSTS];
    size_t total;
    size_t batches;
    size_t offset = 0U;
    uint32_t delay_ms;
    uint32_t start;
    scan_batch_t batch;

    if ((hosts == NULL) || (count == NULL) || (max == 0U)) {
        return false;
    }
    *count = 0U;
    sta = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
    if (sta == NULL) {
        return false;
    }
    netif = (struct netif *)esp_netif_get_netif_impl(sta);
    if (netif == NULL) {
        return false;
    }
    if (esp_netif_get_ip_info(sta, &info) != ESP_OK) {
        return false;
    }
    local_ip.addr = info.ip.addr;
    local_mask.addr = info.netmask.addr;
    ip = ((uint32_t)ip4_addr1_16(&local_ip) << 24U) |
         ((uint32_t)ip4_addr2_16(&local_ip) << 16U) |
         ((uint32_t)ip4_addr3_16(&local_ip) << 8U) |
         (uint32_t)ip4_addr4_16(&local_ip);
    mask = ((uint32_t)ip4_addr1_16(&local_mask) << 24U) |
           ((uint32_t)ip4_addr2_16(&local_mask) << 16U) |
           ((uint32_t)ip4_addr3_16(&local_mask) << 8U) |
           (uint32_t)ip4_addr4_16(&local_mask);
    if ((ip == 0U) || (mask == 0U)) {
        return false;
    }

    total = wolbox_scan_ipv4_hosts(ip, mask, targets, WOLBOX_SCAN_MAX_HOSTS);
    if (total == 0U) {
        return true;
    }
    batches = (total + SCAN_BATCH - 1U) / SCAN_BATCH;
    if (timeout_ms < SCAN_MIN_TIMEOUT_MS) {
        timeout_ms = SCAN_MIN_TIMEOUT_MS;
    } else if (timeout_ms > SCAN_MAX_TIMEOUT_MS) {
        timeout_ms = SCAN_MAX_TIMEOUT_MS;
    }
    delay_ms = timeout_ms / (uint32_t)batches;
    if (delay_ms < SCAN_MIN_DELAY_MS) {
        delay_ms = SCAN_MIN_DELAY_MS;
    } else if (delay_ms > SCAN_MAX_DELAY_MS) {
        delay_ms = SCAN_MAX_DELAY_MS;
    }

    start = (uint32_t)wolbox_time_ms();
    while (offset < total) {
        size_t i;

        (void)memset(&batch, 0, sizeof(batch));
        batch.netif = netif;
        batch.count = total - offset;
        if (batch.count > SCAN_BATCH) {
            batch.count = SCAN_BATCH;
        }
        for (i = 0U; i < batch.count; i++) {
            batch.ips[i] = targets[offset + i];
        }
        if (!run_callback(scan_send_cb, &batch)) {
            return false;
        }
        vTaskDelay(pdMS_TO_TICKS(delay_ms));
        if (!run_callback(scan_collect_cb, &batch)) {
            return false;
        }
        store_batch(&batch, hosts, max, count);
        offset += batch.count;
    }
    if (duration_ms != NULL) {
        *duration_ms = (uint32_t)wolbox_time_ms() - start;
    }
    return true;
}
