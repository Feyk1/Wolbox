# 01 — Architecture

> Describes the system that will be built, not the process. A new reader should
> understand the components, responsibilities and contracts in 10 minutes. Costly
> decisions are summarized here and linked to an ADR.

## 1. Context

- **What it is:** an always-on ESP32 bridge that receives commands through outbound
  channels and emits magic packets on the LAN.
- **Users:** a technical person with a home LAN and machines with WoL.
- **Expected scale:** 1 device, 1–10 saved machines, 1–2 active channels.
- **Key constraints:** no open ports, no fixed IP, no TLS on the chip,
  UI served by the device itself, builds per target and flash.
- **Status:** 1.0.0; firmware, UI and Worker deployed. Wake-on-LAN is validated
  end-to-end from the LAN UI, Worker UI and Telegram in Automatic mode; the test
  NIC ignored broadcast-only packets. The stability soak was completed and
  reviewed: no heap leak and WiFi stable.

## 2. Context diagram

```mermaid
flowchart LR
    Phone[Phone / browser] -->|HTTPS| Worker[Cloudflare Worker<br/>+ Durable Object]
    Phone -->|Telegram app| Telegram[Telegram Bot API]
    Phone -->|LAN HTTP| Device[Wolbox ESP32]
    Worker -->|Outbound WSS| Device
    Device -->|Outbound HTTPS long poll| Telegram
    Device -->|UDP 9 broadcast/unicast| Target[Sleeping machine]
```

Rule: **the ESP32 never accepts incoming connections from the Internet.** Every
remote channel is initiated by the device or terminated at the edge (Worker/VPN).

## 3. Components

| Component | Responsibility | Technology | Status |
| :--- | :--- | :--- | :--- |
| `wifi_mgr` | AP+STA, mDNS, reconnection, events, channel | ESP-IDF Wi-Fi + mDNS | Implemented |
| `provisioning` | AP, captive portal, PoP, config commit | ESP-IDF HTTP + DNS | Implemented |
| `api_server` | Authenticated HTTP API + static UI in LittleFS | `esp_http_server` + cJSON + LittleFS | Implemented |
| `transport_telegram` | Long polling, allowlist, commands, pairing | HTTPS + cJSON | Implemented |
| `transport_worker` | Outbound WebSocket, framing, reconnection | `esp_websocket_client` | Implemented |
| `wol_service` | Build and send the magic packet | UDP sockets | Implemented |
| `scan_service` | ARP/ICMP sweep of the /24, OUI and `last_ip` | lwIP | Implemented |
| `time_sync` | SNTP and a valid clock for TLS | `esp_netif_sntp` | Implemented |
| `config_service` | NVS, slots, rollback, secrets | NVS + AES-GCM | Implemented |
| `core` | Pure logic: MAC, WoL, parsers, states, commands | C without ESP-IDF | Implemented |
| `platform` | Storage, network, time, reset, RNG | C | Implemented |
| `platform_esp` | ESP-IDF implementation of `platform` | ESP-IDF | Implemented |
| `worker` | HTTPS relay, DO, WSS, remote UI | TypeScript + Wrangler | Implemented |
| `ui` | UI shared between LittleFS and the Worker | Svelte 5 + Vite + TS | Implemented |
| `tools` | Identification, flashing, WoL, mocks, HIL | Python | Implemented |

Each component has **one** main responsibility. If you need "and" to describe it,
it is probably two.

### 3.1 `core` / `platform` split

`core` does not include ESP-IDF headers. It is compiled and tested on the host with
CMake + CTest. `platform` defines the interfaces that `core` needs (storage, time,
reset, RNG, network) and `platform_esp` implements them on ESP-IDF. This makes
it possible to test critical logic without a board and is an architecture decision
(ADR-005).

## 4. Main flows

### 4.1 Flow: wake

```mermaid
sequenceDiagram
    actor U as User
    participant C as Channel (Telegram/Worker/UI)
    participant D as ESP32
    participant L as LAN
    U->>C: /wol pc
    C->>D: command + name/MAC
    D->>D: resolve MAC and build 6×FF + 16×MAC
    D->>L: UDP 9 limited broadcast
    D->>L: UDP 9 directed broadcast
    D->>L: UDP 9 unicast to last IP (if any)
    D-->>C: ack with result
    C-->>U: confirmation
```

1. The command arrives (Telegram, Worker or UI).
2. The MAC is resolved by name or as a literal MAC.
3. `wol_service` assembles 102 bytes: 6 × `FF` + 16 × MAC.
4. It sends to `255.255.255.255:9`, to the directed broadcast and, when applicable, unicast.
5. It reports the result to all active channels.

**Errors:** invalid MAC → 400; unknown device → 404; no network → 503 with
retry; no confirmation → it is reported but not retried indefinitely.

### 4.2 Flow: provisioning

```mermaid
sequenceDiagram
    actor U as Phone
    participant D as ESP32 (AP)
    participant R as Router
    U->>D: connect to Wolbox-XXXX
    U->>D: GET http://192.168.4.1/
    D-->>U: captive portal
    U->>D: POST /api/v1/provision (SSID, pass, PoP)
    D->>D: validate PoP and save config
    D->>R: STA connect
    D-->>U: response before bringing the AP down
    D->>D: close the AP and continue as STA
```

- Open AP + PoP in the API, same criterion as ESPHome.
- 10-minute window; it closes when a valid configuration is confirmed.
- On confirmation, the AP may change channel because the STA takes over; the app
  tolerates the drop.
- The previous configuration is not erased until the new one confirms.

### 4.3 Flow: transactional configuration change

1. The authenticated client sends the change (Bearer on the LAN; WSS + token in the Worker).
2. `config_service` validates and writes to the inactive slot with CRC and sequence
   number.
3. It is applied and a watchdog starts for N minutes.
4. If the channel is back online, the slot is confirmed.
5. If not, it reverts to the last good slot and reboots.

**Rule:** no change may leave Telegram and the rest without a channel at the same time.

### 4.4 Flow: recovery via dirty boots

In NVS, namespace `boot`: `dirty` (u8) and `count` (u8).

```text
on boot:
  if dirty == 1 → count++
  else          → count = 0
  dirty = 1
  if count >= 3 → count = 0; AP mode

30 s after running:
  dirty = 0; count = 0

reboot requested by API:
  dirty = 0; esp_restart()
```

The real rule: **a boot only counts if the previous one lasted less than 30 seconds.**

### 4.5 Flow: Telegram

1. The device long-polls `getUpdates` with a timeout.
2. It filters by the allowlist `chat_id`; the rest is ignored and logged without
   sensitive data.
3. It parses `/wol`, `/status`, `/devices`, `/add`, `/scan`, `/reboot`,
   `/help`.
4. It executes and replies to the same chat.
5. If `getMe`/`getUpdates` returns 401, it marks the channel as not configured and
   asks to re-provision the token.

## 5. Data model (NVS)

| Namespace | Keys | Notes |
| :--- | :--- | :--- |
| `wifi` | `ssid`, `pass` (encrypted blob) | Change only from the AP |
| `auth` | `api_key_hash`, `device_id`, `ecies_priv` (future) | No plaintext secrets |
| `dev` | `devices` (binary blob with CRC in NVS `wolbox`) | `{name, mac, mode, flags, last_ip}`; max. 10, unique name and MAC |
| `tg` | `token` (encrypted blob), `chat_id`, `enabled` | Write-only token |
| `cf` | `url`, `secret` (encrypted blob), `enabled` | User's Worker |
| `boot` | `boot_dirty`, `boot_count` (NVS `wolbox`) | Recovery; the current boot counts |
| `cfg` | `slot_a`, `slot_b`, `last_ok` | Transactional config, CRC + seq |

- **Source of truth:** NVS on the device; the Worker stores no device state except
  the socket and the session.
- **Consistency:** config changes are transactional per slot; secrets are written
  with AES-256-GCM and only read for internal use.
- **Retention:** until a USB erase or a confirmed change.
- **Migrations:** `schema_version` in `cfg`; a new version must read the previous
  one or migrate explicitly.

## 6. Contracts and interfaces

### 6.1 Local HTTP API

All routes carry `Authorization: Bearer <api_key>` except `/api/v1/provision`
(on the AP, with PoP) and the static UI.

| Method | Route | Description |
| :--- | :--- | :--- |
| GET | `/api/v1/status` | General status; never secrets |
| GET | `/api/v1/caps` | What this build and this chip support |
| POST | `/api/v1/wol` | `{name? , mac?, mode?}` → sends the magic packet |
| GET/POST/PUT/DELETE | `/api/v1/devices` | CRUD for saved machines |
| POST | `/api/v1/scan` | ARP/ICMP sweep of the LAN |
| GET | `/api/v1/transports` | Status of each channel |
| PUT | `/api/v1/transports/{id}` | Configure a channel, with rollback |
| POST | `/api/v1/secrets/telegram` | Token + chat, write-only |
| POST | `/api/v1/pairing` | Reboot into AP mode (authenticated) |
| POST | `/api/v1/reboot` | Clean reboot (does not count toward the three) |
| POST | `/api/v1/provision` | AP only, with PoP |

The static UI is served at `/` and `/assets/*` without authentication; the API still
requires Bearer. Both share port 80 and a single HTTP server.

- **Versioning:** `/api/v1` prefix; incompatible changes → `/api/v2`.
- **Status:** The API implements `status`, `caps`, `devices`, `transports`, `wol`,
  `scan`, `secrets/telegram`, `secrets/worker`, `pairing` and `reboot`; the static UI shares port 80.
- **Authentication:** Bearer for the LAN; device token for the Worker.
- **Limits:** body ≤ 512 bytes; global rate limit of 60 req/min (per IP/token
  if usage requires it).
- **Compatibility:** adding fields is compatible; removing them or changing
  semantics is not.

Details and examples: `docs/design/protocol.md`.

### 6.2 Worker WebSocket

- Endpoint: `wss://<worker>/ws/device`.
- The device connects as a client with `Authorization: Bearer <device_token>`
  in the handshake (never in the query string).
- JSON messages with `v: 1`, `type`, `id` and `payload`.
- Types: `hello`, `wake`, `ack`, `nack`, `status`, `ping`, `pong`.
- The Durable Object keeps the socket and routes browser requests.
- WebSocket Hibernation: the DO sleeps without traffic; billing is per request, not
  per clock time.

Details and schema: `docs/design/protocol.md`.

### 6.3 Telegram

Commands: `/wol <name|mac>`, `/status`, `/devices`, `/add <name> <mac>`,
`/scan`, `/reboot`, `/help`. WiFi is not touched via Telegram. Allowlist per
`chat_id`; the rest is ignored.

### 6.4 Internal contracts

- `core` does not include ESP-IDF; it receives dependencies through `platform`.
- Secrets are never returned by the API: write-only endpoints.
- Logs do not include tokens, passwords or sensitive payloads.
- API errors use `{ "error": { "code": "...", "message": "..." } }`.

## 7. Cross-cutting concerns

| Area | Decision | Where it is implemented |
| :--- | :--- | :--- |
| **Security** | Obfuscated secrets; Worker session; revocation | `config_service`, ADR-002 |
| **Observability** | Logs by level, `/status`, heap and RSSI; no secrets | `log`, `http_server` |
| **Errors** | Stable codes and actionable messages | `core`, `http_server` |
| **Configuration** | NVS with slots and rollback; write-only secrets | `config_service` |
| **Internationalization** | English UI default, Spanish available (PDR-010) | `ui/lib/i18n` |
| **Accessibility** | Keyboard, focus, contrast, `prefers-reduced-motion` | `ui` |
| **Performance** | LAN response < 500 ms; Telegram < 5 s | `transport_*`, `wol_service` |
| **Resilience** | Backoff, watchdog, reconnection, rollback | `transport_telegram`, `transport_worker`, `config_service` |

## 8. Deployment and runtime

| Aspect | Decision |
| :--- | :--- |
| Local environment | Docker `espressif/idf` for firmware; Node for Worker/UI; Python for tools |
| CI/CD | GitHub Actions: docs, host tests, ESP-IDF matrix, Worker, UI, static |
| Production | ESP32 on the LAN + user's Worker + Telegram; no central service |
| Secrets | Local `.env`, GitHub Secrets/Cloudflare Secrets; never in the repo |
| Rollback | Config: previous slot; Worker: previous version |
| Backup | No central user data; export config from the UI (future) |

```mermaid
flowchart LR
    Dev[Dev] --> CI[GitHub Actions]
    CI -->|build + tests| Bin[.bin per target]
    CI -->|deploy| Worker[User's Worker]
    Bin -->|flash.py| Device[ESP32]
    UI[ui/dist] --> Device
    UI --> Worker
```

## 9. Failure modes

| Failure | Detection | Effect | Mitigation | Recovery |
| :--- | :--- | :--- | :--- | :--- |
| WiFi drops | STA event + retries | No remote channels | Backoff and reconnection | AP after 3 boots |
| Telegram 401 | `getMe`/`getUpdates` | Channel down | Request a new token | Re-provision |
| Worker down | WSS closed | No remote access | Backoff; Telegram continues | Reconnection |
| Config change breaks the network | No channel online in N min | Loss of access | Dual slot + rollback | Reboot into the good slot |
| Low heap | `/status` | Reboots or failures | Soak and limits | Clean reboot |
| Magic packet does not wake | No ping to the machine | False negative | Try 3 modes and the checks | WoWLAN diagnostics |
| AP does not appear | Status | No configuration | Three boots and a button if the hardware requires it | Recovery via Kconfig |

## 10. Trade-offs and ADRs

| Decision | Alternatives | Why | ADR |
| :--- | :--- | :--- | :--- |
| ESP-IDF + Docker | Arduino, PlatformIO | Control over NVS, partitions and tests | ADR-001 |
| LAN HTTP, TLS at the edge | Self-signed TLS on the chip | There is no valid certificate for a private IP | ADR-003 |
| Combinable channels | Telegram only | Resilience and user choice | ADR-004 |
| Pure `core` + HAL | Code coupled to ESP-IDF | Host tests without a board | ADR-005 |
| Bearer + PoP; ECIES later | ECIES from the start | WebCrypto does not exist on local HTTP | ADR-006 |
| Config with dual slot | Direct write | A change must not leave the device offline | ADR-008 |
| Svelte 5 + Vite | React, vanilla | Small bundle and shared UI | ADR-009 |
| Worker + DO | Own relay, MQTT | No central server and within the free tier | ADR-010 |

## 11. Budgets

| Resource | Budget | How it is measured |
| :--- | :--- | :--- |
| Free RAM after boot | ≥ 80 KB on ESP32; ≥ 150 KB on S3 | `/api/v1/status` and logs |
| App per slot | ≤ 1.5 MB | `idf.py size` |
| LittleFS | ≤ 1 MB | `idf.py size-files` |
| LAN latency | < 500 ms p95 | HIL measurement |
| Telegram latency | < 5 s p95 | Timestamp log |
| Monthly cost | €0 on free tiers | Cloudflare/Telegram usage |
| `core` coverage | ≥ 70 % on critical modules | `gcovr`/`lcov` (signal, not a goal) |

A budget without measurement is an opinion.

## 12. How this document is maintained

- It is updated in the same commit that changes the structure.
- Diagrams use Mermaid or local assets.
- New decisions are linked to an ADR.
- If the document stops being true, it is fixed or deleted; it is not left "for
  later".
