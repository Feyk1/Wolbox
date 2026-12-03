# Components

Only implemented components live here. Each one has a single responsibility.

| Component | Responsibility |
| :--- | :--- |
| `core` | Pure logic: CRC32, MAC, WoL packet, parsers and state machines. No ESP-IDF. |
| `platform` | Storage, time, reset and RNG contracts. |
| `platform_esp` | ESP-IDF implementation of `platform`. |
| `config_service` | NVS, dual slot, device key, API key and secrets. |
| `wifi_mgr` | AP+STA, mDNS, reconnection and events. |
| `provisioning` | AP, captive portal, PoP and configuration commit. |
| `api_server` | LittleFS UI and the authenticated HTTP API. |
| `transport_telegram` | Long polling, allowlist and commands. |
| `transport_worker` | Outbound WebSocket, framing and reconnection. |
| `wol_service` | Magic packet over limited broadcast, directed broadcast and unicast. |
| `scan_service` | ARP/ICMP sweep and OUI lookup. |
| `time_sync` | SNTP and a valid clock for TLS. |

Rule: `core` does not include `esp_*.h`. Services may use `platform`, but
business logic does not belong in `platform_esp`.
