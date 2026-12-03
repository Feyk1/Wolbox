# Transports and channels

> Each channel is an independent task with its own state. All of them can wake and
> configure (except WiFi), and none must be able to bring down the others.

## 1. Multi-channel model

| Channel | How it arrives | Cost | Risk |
| :--- | :--- | :--- | :--- |
| Telegram | Outbound HTTPS long polling | 0 | Depends on Telegram |
| Cloudflare Worker + DO | Outbound WebSocket | 0 on the Free plan | Maintaining the Worker |

Rules:

1. **Telegram is the rescue channel:** it cannot be disabled without another
   enabled channel and a confirmation.
2. No change can bring down two channels at once.
3. Every configuration change is transactional, with rollback.
4. A downed channel does not block the others; state is reported separately.
5. Each channel's secrets are write-only and never returned by the API.

## 2. Channel state machine

```text
DISABLED → CONFIGURING → CONNECTING → ONLINE
                ↑             │          │
                └── ERROR ←───┴── BACKOFF┘
```

- `DISABLED`: the user turned it off or the build does not include it.
- `CONFIGURING`: a token or a validation is missing.
- `CONNECTING`: handshake in progress.
- `ONLINE`: operational; can receive orders.
- `BACKOFF`: transient error; retry with exponential backoff (1 s → 30 s).
- `ERROR`: permanent error (401, invalid configuration); requires action.

Each transport owns its own state; the API and the status aggregate them;
transports do not call each other.

## 3. Telegram

- One bot per device: the token only supports a single consumer.
- Created in `@BotFather` with `/newbot`. Step-by-step setup:
  [`docs/guides/telegram-bot.md`](../guides/telegram-bot.md).
- Identity: `@user` + numeric ID + display name. Bots have no phone number.
- On saving the token, the device calls `getMe` and the app shows the name and
  `@user`.
- Pairing with a deep link: `https://t.me/<bot>?start=<code>`.
- `chat_id` allowlist; the rest is ignored and logged without sensitive data.
- Revocation with `/revoke` in BotFather; the device detects 401 and asks for
  re-provisioning.
- Requires SNTP before connecting (mbedTLS rejects the certificate without a valid
  time).
- Long polling with a 25 s `timeout` and `offset` persisted in RAM; if it restarts,
  it requests again from the last known offset (or from zero).
- Local rate limit: maximum N commands per minute per chat.

### 3.1 Commands

| Command | Action |
| :--- | :--- |
| `/wol <name\|mac> [auto\|broadcast\|unicast]` | wake |
| `/status` | status |
| `/devices` | list |
| `/add <name> <mac> [auto\|broadcast\|unicast]` | add with an explicit mode |
| `/scan` | sweep |
| `/reboot` | clean restart |
| `/help` | help |

WiFi is not touched via Telegram.

## 4. Worker (relay)

- The Worker belongs to the user, not a central service. Its static UI is
  deployed with the Worker; the ESP32 never uploads it. Step-by-step setup:
  [`docs/guides/worker.md`](../guides/worker.md).
- The ESP32 opens an outbound WebSocket to `/ws/device` with
  `Authorization: Bearer <device_token>` in the handshake. **Never in the query.**
- A Durable Object stores the socket and routes browser requests.
- With WebSocket Hibernation the DO sleeps and is not billed while there is no
  traffic.
- The same Worker serves the static UI (`ui/dist`).
- Free plan: 100,000 requests/day and 13,000 GB-s/day; enough for personal use.
  Verify current limits before changing the channel.
- The browser authenticates with a Worker session (password/OAuth); the device
  with its token. They are two distinct planes.
- The Worker does not store machines or MACs; only the socket and the session.

### 4.1 Protocol

JSON messages, `v: 1`:

```json
{ "v": 1, "type": "wake", "id": "c-01", "payload": { "target": "pc" } }
{ "v": 1, "type": "ack", "id": "c-01", "payload": { "ok": true, "sent": ["broadcast"] } }
```

Types: `hello`, `wake`, `ack`, `nack`, `status`, `ping`, `pong`. Details in
`docs/design/protocol.md`.

## 5. Costs and limits

| Service | Plan | Relevant limit | Mitigation |
| :--- | :--- | :--- | :--- |
| Telegram | Bot API | Rate limit per chat | Backoff and bounded commands |
| Cloudflare Workers | Free | 100k req/day; CPU | DO hibernated; small messages |
| Durable Objects | Free | Storage/time limits | No persistent state; socket only |

Limits are verified when the channel changes; if they change, the channel is re-planned.

## 6. Adding a channel

1. Define its contract and state.
2. Implement `transport_<id>` with the same interface as the others.
3. Add its write-only configuration and its entry in `/transports`.
4. Test: parser unit, integration with a mock, real system.
5. Update this document, the threat model and the ADR if the model changes.
