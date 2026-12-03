# ADR-010 — Worker with a Durable Object and outbound WebSocket

- **Date:** 2026-12-01
- **Status:** Accepted
- **Deciders:** Francisco Torres
- **Context:** Remote access must work without opening ports or operating a
  central server. The device is behind NAT and cannot accept
  connections.

## Context

Options:

1. **Cloudflare Worker + Durable Object + outbound WSS.**
2. **Own relay on a VPS.**
3. **Cloudflare Tunnel / ngrok.**
4. **MQTT with a public broker.**

The user's Worker is free on the Free plan, requires no server and can
serve the UI. The DO keeps the socket and routes. Hibernation avoids billing
wall-clock time.

## Decision

- The ESP32 opens an outbound WebSocket to `/ws/device`.
- The Worker validates the device token and associates it with a `device_id`.
- A Durable Object holds the socket and routes browser requests.
- WebSocket Hibernation so idle time is not billed.
- The Worker serves the static UI from `ui/dist`.
- The browser uses a Worker session; the device uses its token. Two distinct
  authentication planes.
- The token goes in the handshake header, never in the query.
- The DO does not store devices or MACs; only the socket and the session.

## Considered alternatives

### Alternative A — Own relay on a VPS

**Advantages:** full control; no dependency on Cloudflare.

**Drawbacks:** monthly cost, maintenance, TLS, backups, liability.

**Rejected because:** it goes against "no central server" and adds operational burden.

### Alternative B — Cloudflare Tunnel / ngrok

**Advantages:** no need to write a relay.

**Drawbacks:** they require a Linux agent; they do not run on the chip; they depend on a
host being powered on.

**Rejected because:** it does not fit the hardware.

### Alternative C — MQTT with a public broker

**Advantages:** well-known protocol.

**Drawbacks:** additional broker, auth, retention, surface; it does not solve the UI
or the cost.

**Rejected because:** it adds a dependency without simplifying.

## Consequences

### Positive

- Remote access without opening ports or a fixed IP.
- Cost 0 on Free for personal use.
- UI and relay in the same Worker.
- Hibernation and low consumption.

### Negative

- Dependency on Cloudflare and its Free plan.
- The user must deploy and maintain their Worker.
- The DO has limits and different behavior locally (`wrangler dev`).
- Without ECIES, Cloudflare can see commands.

### Neutral

- Tailscale was evaluated as an alternative and rejected for this board.
- The protocol is documented and tested with a fake device.
- The Worker is not a service operated by the author.

## Implementation notes

- `wrangler.jsonc` with the `DEVICE_DO` binding and migrations.
- `state.acceptWebSocket()` and `webSocketMessage()` for hibernation.
- Token in `Authorization`; `device_id` validation.
- Small JSON messages; rate limit.
- `wrangler dev` + `vitest` with `@cloudflare/vitest-pool-workers`.
- Verify Free plan limits.

## Review and model

- **Human review:** yes, of auth and the protocol.
- **Profile:** advanced for the protocol; standard for implementation.
- **Stop condition:** when the fake device and the Playwright E2E pass.

## References

- `docs/design/transports.md` §4.
- `docs/design/protocol.md` §5.
- `docs/testing.md` L2/L5.

## Implementation note (2026-12-03)

The Worker was verified with the fake device and the real board. Browser E2E is
covered by manual/browser review.
