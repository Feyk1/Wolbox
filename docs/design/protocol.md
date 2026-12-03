# Protocol

> Contract between firmware, Worker, UI and tools. If the code and this document
> disagree, the bug belongs to both.

## 1. Conventions

- JSON in UTF-8, no comments.
- Fields in `snake_case`.
- Timestamps in milliseconds since boot, or ISO-8601 UTC when displayed.
- Command `id`: short string, unique per session; used for ack/nack.
- `v`: protocol version; starts at `1`.
- Limits: HTTP body ≤ 512 bytes; WS message ≤ 4 KB; Telegram ≤ 4096 bytes.

## 2. Authentication

| Context | Mechanism |
| :--- | :--- |
| LAN API | `Authorization: Bearer <api_key>` |
| Provisioning | PoP in the body, AP only |
| Worker ↔ device | `Authorization: Bearer <device_token>` in the handshake |
| Browser ↔ Worker | Worker session (cookie/token) |
| Telegram | `chat_id` allowlist; bot token on the device |

A token in the query string is never accepted. Secrets are written once and are
not returned. The API applies a global limit of 60 req/min per device. The static UI
(`/` and `/assets/*`) is public; only the API requires Bearer.

## 3. Errors

```json
{
  "error": {
    "code": "INVALID_MAC",
    "message": "MAC must be six hex octets"
  }
}
```

| Code | HTTP | Meaning |
| :--- | :--- | :--- |
| `UNAUTHORIZED` | 401 | Missing or invalid token |
| `FORBIDDEN` | 403 | Valid token without permission |
| `NOT_FOUND` | 404 | Resource does not exist |
| `INVALID_ARGUMENT` | 400 | Invalid input |
| `INVALID_MAC` | 400 | Malformed MAC |
| `DEVICE_EXISTS` | 409 | Duplicate name or MAC |
| `RATE_LIMITED` | 429 | Too many attempts |
| `BUSY` | 503 | Channel busy |
| `NO_NETWORK` | 503 | No WiFi/network |
| `NOT_IMPLEMENTED` | 503 | Route reserved for a later block |
| `INTERNAL` | 500 | Unexpected error; no internal details |

## 4. Local HTTP API

Implemented: `status`, `caps`, `devices` (CRUD),
`transports` (`GET`/`PUT` Telegram and Worker), `wol` (single/batch/all), `scan`,
`secrets/telegram`, `secrets/worker`, `pairing`, `reboot` and the static UI. Unknown routes respond `503 NOT_IMPLEMENTED`. Current bodies
are limited to 512 bytes.

### 4.1 `GET /api/v1/status`

```json
{
  "device_id": "wolbox-a1b2c3",
  "version": "1.0.0",
  "uptime_s": 12345,
  "wifi": { "connected": true, "ssid": "casa", "ip": "192.168.1.42", "rssi": -61 },
  "heap_free": 142336,
  "channels": {
    "telegram": "online",
    "worker": "backoff"
  },
  "last_wake": { "name": "pc", "at_s": 12000, "ok": true }
}
```

It never includes tokens, passwords or the API key.

### 4.2 `GET /api/v1/caps`

```json
{
  "target": "esp32",
  "flash_mb": 4,
  "psram": false,
  "wol": true,
  "features": ["status", "devices", "scan", "ui", "wol"]
}
```

`wol` and the per-channel features become `true`/present when their block is
implemented.

### 4.3 `POST /api/v1/wol`

```json
{ "name": "pc", "mode": "auto" }
```

or

```json
{ "mac": "AA:BB:CC:DD:EE:FF", "mode": "broadcast" }
```

Single response:

```json
{
  "ok": true,
  "target": "pc",
  "mac": "AA:BB:CC:DD:EE:FF",
  "sent": ["limited_broadcast", "directed_broadcast"],
  "failed": []
}
```

For several machines (`1–10` names):

```json
{ "targets": ["pc", "tv"], "mode": "auto" }
```

For all saved machines:

```json
{ "all": true, "mode": "auto" }
```

Batch response (200 even if some target fails):

```json
{
  "ok": false,
  "results": [
    { "target": "pc", "mac": "AA:BB:CC:DD:EE:FF", "sent": ["limited_broadcast"], "failed": [] },
    { "target": "tv", "error": { "code": "NOT_FOUND", "message": "unknown device" } }
  ]
}
```

Batch rules: `targets` and `all` are mutually exclusive; duplicate names are
deduplicated; one failure does not cancel the rest; `all` with no machines
returns an empty `results`; `ok` is `true` only if every target emitted at least
one mode. The single-target format does not change.

`mode`: `auto` (three modes), `broadcast` (two broadcasts), `unicast` (only
`last_ip`). If the name does not exist → 404; invalid MAC → 400; no network →
503. The state exposes `last_wake` with the last target and its result.

### 4.4 `/api/v1/devices`

`GET` lists; `POST` creates; `PUT /{id}` updates; `DELETE /{id}` deletes.

```json
{
  "id": "pc",
  "name": "pc",
  "mac": "AA:BB:CC:DD:EE:FF",
  "mode": "auto",
  "last_ip": "192.168.1.10"
}
```

Rules: unique name, 1–32 characters; MAC unique and valid. `POST` with a
duplicate name or MAC, or a full list (10), returns 409 `DEVICE_EXISTS`.
`PUT`/`DELETE` on a nonexistent name returns 404 `NOT_FOUND`. The name is
encoded in the URL (`%20` for spaces).

### 4.5 `POST /api/v1/scan`

```json
{ "timeout_ms": 3000 }
```

The body is optional; `timeout_ms` ranges from 500 to 10000 and defaults to 3000.
The sweep covers at most the local /24 (even if the mask is larger) and excludes
its own IP and the network/broadcast addresses. It is synchronous: the response
may take up to the timeout.

Response:

```json
{
  "hosts": [
    { "ip": "192.168.1.10", "mac": "AA:BB:CC:DD:EE:FF", "vendor": "Intel" }
  ],
  "duration_ms": 2400
}
```

`vendor` is omitted if the OUI is not in the short table. If a saved machine
matches by MAC, its `last_ip` is updated for unicast mode. No WiFi → 503
`NO_NETWORK`; `timeout_ms` out of range → 400 `INVALID_ARGUMENT`.

It does not discover sleeping machines.

### 4.6 `/api/v1/transports`

`GET` returns the state of each channel; `PUT /{id}` changes its configuration.
Telegram and Worker are configurable; other transports are not part of this
build and respond 503.

```json
{
  "transports": [
    { "id": "telegram", "enabled": true, "state": "online", "detail": "@mi_bot" },
    { "id": "worker", "enabled": true, "state": "online" }
  ]
}
```

States: `disabled`, `configuring`, `connecting`, `online`, `backoff`, `error`.

Secrets are sent through write-only endpoints, not in this payload.

### 4.7 `POST /api/v1/secrets/telegram`

```json
{ "token": "123:ABC...", "chat_id": "123456789" }
```

Validates with `getMe`; on failure → 400 `INVALID_ARGUMENT`; if there is no
network → 502. Stores the token and `chat_id` sealed and enables the channel. It
does not return the token.

```json
{ "ok": true, "bot": { "username": "mi_bot", "name": "Mi bot" } }
```

A `401` from Telegram is translated to 400; the token is never logged. The
`chat_id` is the allowlist: only that chat can run commands.

### 4.8 `POST /api/v1/provision` (AP only)

```json
{
  "ssid": "casa",
  "password": "••••••••",
  "pop": "482913",
  "api_key": "clave-larga-y-aleatoria"
}
```

It responds before bringing the AP down. If the STA does not connect, it reverts.

### 4.9 `POST /api/v1/pairing` and `POST /api/v1/reboot`

- `pairing`: authenticated; returns 202, pauses the API and opens the
  non-destructive AP (`Wolbox-XXXX`, portal at `192.168.4.1`). If already active →
  409 `BUSY`.
- `reboot`: clean restart; it does not count toward the three dirty boots.

## 5. Worker WebSocket

### 5.0 Browser session

| Method | Route | Body | Response |
| :--- | :--- | :--- | :--- |
| POST | `/api/session` | `{ "password": "..." }` | `HttpOnly` HMAC cookie |
| GET | `/api/session` | — | `{ authenticated, device }` |
| DELETE | `/api/session` | — | Deletes the cookie |

The cookie is signed with `SESSION_SECRET`, lasts 7 days and only carries
`Secure` over HTTPS. The Worker routes `/api/v1/status`, `/api/v1/devices`,
`/api/v1/wol` and `/api/v1/reboot`; all require the cookie and forward the
command to the DO. `/api/v1/caps` is static; `/api/v1/transports` is derived from
the device status.

### 5.1 Handshake

```http
GET /ws/device HTTP/1.1
Host: wolbox.example.workers.dev
Upgrade: websocket
Connection: Upgrade
Authorization: Bearer <device_token>
Sec-WebSocket-Version: 13
```

The Worker validates the token, associates `device_id` and accepts. The DO stores
the socket.

### 5.2 Messages

```json
{ "v": 1, "type": "hello", "id": "s-1", "payload": { "device_id": "wolbox-a1b2c3", "version": "1.0.0" } }
{ "v": 1, "type": "wake", "id": "c-1", "payload": { "target": "pc", "mode": "auto" } }
{ "v": 1, "type": "ack", "id": "c-1", "payload": { "ok": true, "sent": ["limited_broadcast"] } }
{ "v": 1, "type": "nack", "id": "c-1", "payload": { "code": "NOT_FOUND", "message": "unknown device" } }
{ "v": 1, "type": "status", "id": "c-2", "payload": { "heap_free": 142336 } }
{ "v": 1, "type": "ping", "id": "p-1" }
{ "v": 1, "type": "pong", "id": "p-1" }
```

- `id` is mandatory in `wake`, `status` and responses.
- `ping`/`pong` every 30 s; if there is no pong within 90 s, it reconnects.
- Backoff: 1 s, 2 s, 4 s… up to 30 s; it resets after 30 s online.
- Unknown messages → `nack` with `NOT_SUPPORTED`; the socket is not closed.
- The server must not send fragmented frames; the client rejects them.

## 6. Telegram

Grammar:

```text
/wol <name|mac> [auto|broadcast|unicast]
/wol <a,b> [auto|broadcast|unicast]
/wol all [auto|broadcast|unicast]
/status
/devices
/add <name> <mac> [auto|broadcast|unicast]
/scan
/reboot
/help
```

Short replies, in Spanish, without secrets. Errors: "No conozco ese equipo"
("I don't know that machine"), "MAC inválida" ("Invalid MAC"), "Sin red" ("No
network"), "No autorizado" ("Not authorized") (logged only; no reply is sent to
the unauthorized chat so as not to reveal the bot).

## 7. Versioning and compatibility

- `v` on every WS message; the receiver rejects versions higher than its own.
- `/api/v1` on HTTP; incompatible changes → `/api/v2`.
- Adding fields is compatible; changing semantics or removing them is not.
- Errors have a stable `code`; the `message` may change.
- Contract tests are updated in the same commit as the contract.

## 8. Error examples

```json
{ "error": { "code": "INVALID_MAC", "message": "MAC must be six hex octets" } }
```

```json
{ "error": { "code": "RATE_LIMITED", "message": "try again in 30 seconds" } }
```

No traces, internal paths or tokens are included in errors.
