#include "wolbox/wol_service.h"

#include <string.h>

#include "esp_log.h"
#include "esp_netif.h"
#include "lwip/ip4_addr.h"
#include "lwip/sockets.h"

#include "wolbox/wol.h"

#define WOL_PORT 9U

static const char *TAG = "wol_service";

static bool last_ip_known(const uint8_t last_ip[4])
{
    return (last_ip != NULL) &&
           ((last_ip[0] | last_ip[1] | last_ip[2] | last_ip[3]) != 0U);
}

static bool send_packet(int sock, uint32_t address,
                        const uint8_t packet[WOLBOX_WOL_PACKET_SIZE])
{
    struct sockaddr_in destination;

    (void)memset(&destination, 0, sizeof(destination));
    destination.sin_family = AF_INET;
    destination.sin_port = htons(WOL_PORT);
    destination.sin_addr.s_addr = address;
    return sendto(sock, packet, WOLBOX_WOL_PACKET_SIZE, 0,
                  (struct sockaddr *)&destination, sizeof(destination)) ==
           (int)WOLBOX_WOL_PACKET_SIZE;
}

static bool send_unicast(int sock,
                         const uint8_t packet[WOLBOX_WOL_PACKET_SIZE],
                         const uint8_t last_ip[4])
{
    ip4_addr_t target;

    IP4_ADDR(&target, last_ip[0], last_ip[1], last_ip[2], last_ip[3]);
    return send_packet(sock, target.addr, packet);
}

bool wolbox_wol_send(const uint8_t mac[WOLBOX_MAC_SIZE], uint8_t mode,
                     const uint8_t last_ip[4], wolbox_wol_result_t *result)
{
    uint8_t packet[WOLBOX_WOL_PACKET_SIZE];
    esp_netif_t *sta;
    esp_netif_ip_info_t info;
    int sock;
    int broadcast = 1;
    bool has_unicast;

    if (result != NULL) {
        (void)memset(result, 0, sizeof(*result));
    }
    if ((!wolbox_mac_is_valid(mac)) ||
        ((mode != WOLBOX_DEVICE_MODE_AUTO) &&
         (mode != WOLBOX_DEVICE_MODE_BROADCAST) &&
         (mode != WOLBOX_DEVICE_MODE_UNICAST)) ||
        (!wolbox_wol_build_packet(mac, packet))) {
        return false;
    }
    has_unicast = last_ip_known(last_ip);
    if ((mode == WOLBOX_DEVICE_MODE_UNICAST) && (!has_unicast)) {
        ESP_LOGW(TAG, "unicast requested without a known IP");
        return false;
    }

    sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (sock < 0) {
        ESP_LOGE(TAG, "socket() failed");
        return false;
    }
    (void)setsockopt(sock, SOL_SOCKET, SO_BROADCAST, &broadcast,
                     sizeof(broadcast));

    if ((mode == WOLBOX_DEVICE_MODE_AUTO) ||
        (mode == WOLBOX_DEVICE_MODE_BROADCAST)) {
        if (send_packet(sock, htonl(INADDR_BROADCAST), packet)) {
            if (result != NULL) {
                result->limited = true;
            }
        }
        sta = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
        if ((sta != NULL) &&
            (esp_netif_get_ip_info(sta, &info) == ESP_OK) &&
            (info.ip.addr != 0U) && (info.netmask.addr != 0U)) {
            uint32_t directed = info.ip.addr | (uint32_t)~info.netmask.addr;

            if (send_packet(sock, directed, packet) && (result != NULL)) {
                result->directed = true;
            }
        }
    }
    if (((mode == WOLBOX_DEVICE_MODE_AUTO) && has_unicast) ||
        (mode == WOLBOX_DEVICE_MODE_UNICAST)) {
        if (send_unicast(sock, packet, last_ip) && (result != NULL)) {
            result->unicast = true;
        }
    }
    (void)close(sock);

    if (result == NULL) {
        return true;
    }
    ESP_LOGI(TAG, "sent limited=%d directed=%d unicast=%d",
             (int)result->limited, (int)result->directed,
             (int)result->unicast);
    return result->limited || result->directed || result->unicast;
}
