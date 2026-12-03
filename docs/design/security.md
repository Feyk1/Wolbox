# Security

> Implementation detail. The threat model and limits are in
> [`docs/threat-model.md`](../threat-model.md). This document does not promise more
> than the hardware allows.

## 1. Principles

- **Obfuscation, not hardware:** there is no hardware root of trust. Protection
  is obfuscation and revocation (ADR-002).
- **Write-only for secrets:** the API never returns tokens, keys or passwords.
- **Validate at the boundary:** all external input (HTTP, WS, Telegram, NVS) is
  validated and bounded.
- **Least privilege:** each channel has its own token and scope.
- **Revoke rather than protect:** if a token is compromised, it is rotated; no
  "heroic cryptography" is attempted on a chip without a secure element.
- **No secrets in logs, coredumps or UART.**

## 2. Secret storage

| Data | Where | Protection |
| :--- | :--- | :--- |
| WiFi password | NVS `wifi` | AES-256-GCM, blob |
| Telegram token | NVS `tg` | AES-256-GCM, write-only |
| Worker URL and token | NVS `worker` | AES-256-GCM, write-only |
| API key | NVS `auth` | Hash + salt; the value is not stored |

- The AES key is generated on first boot with the chip RNG and stored in NVS.
  An attacker with a programmer can extract it; it is obfuscation.
- Each unit has its own key; there is no shared factory key.
- Blobs carry a version, nonce and tag; they are rejected if the tag does not
  validate.
- Token comparison is constant-time.
- Secret buffers are wiped with `memset_s`/`explicit_bzero` after use.

## 3. Local API

- `Authorization: Bearer <api_key>` on all routes except `/provision` and the
  static UI.
- The API key is shown once during configuration; afterwards only its hash is
  stored.
- Global rate limit of 60 req/min; the per-IP and per-token limit remains an
  improvement if usage demands it.
- Maximum body 16 KB; short timeouts.
- CORS closed by default; the UI is served from the same origin.
- Generic errors: "nonexistent token" is not distinguished from "incorrect token".
- `POST /api/v1/pairing` requires authentication; the AP cannot be opened from
  Telegram.

## 4. PoP and AP

- The AP is open, but configuration requires PoP.
- 10-minute window; it closes on confirmation.
- PoP attempt limit; temporary lockout.
- The portal does not load external resources (no CDN, no remote fonts).
- The provisioning response is sent before changing channel; the app tolerates the
  drop.

## 5. Telegram

- `chat_id` allowlist; any other chat is ignored.
- The token is write-only; it is validated with `getMe` before storing it.
- If `getMe`/`getUpdates` returns 401, the channel goes to `ERROR` and a new token
  is requested.
- Messages are size-limited and validated before execution.
- Commands that change WiFi are not accepted.

## 6. Worker

- The device connects with `Authorization: Bearer <device_token>` in the
  handshake; never in the query string.
- The browser uses a Worker session (password/OAuth); it does not reuse the device
  token.
- The DO validates the `device_id` and routes only to the correct socket.
- Messages with `v`, `type`, `id` and size limits; unknown ones are rejected.
- Rate limit per device and per session.
- The Worker does not store machines, MACs or LAN secrets.

## 7. Logs and diagnostics

- Levels: error, warn, info, debug, trace; info by default.
- Tokens, passwords, secret payloads and the API key are never logged.
- Sensitive identifiers are redacted or hashed.
- Coredumps are disabled or limited; if enabled, they are reviewed before being
  shared.
- The `/status` endpoint returns state, heap, RSSI and uptime; never secrets.

## 8. Known limits

- An attacker with physical access and time can extract secrets.
- Local HTTP is not encrypted; confidentiality depends on WiFi.
- Without ECIES, the Worker/Cloudflare can see the commands (metadata and payload).
- There is no attestation or boot measurement.
- The open AP is an accepted trade-off with PoP and a short window.

## 9. Security tests

| Test | Level | Criterion |
| :--- | :--- | :--- |
| No token / invalid token | L3 | 401, no effect |
| Telegram allowlist | L2/L4 | Unauthorized chat ignored |
| Rate limit | L3 | Temporary lockout after N attempts |
| Command replay | L2 | Does not duplicate effects |
| `strings` over dump | L3 | No plain-text tokens |
| Logs | L3 | No secrets |
| Security review | — | Cryptographic code and auth |
