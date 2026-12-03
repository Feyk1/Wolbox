# ADR-004 — Two combinable channels and the user's Worker

- **Date:** 2026-12-01
- **Status:** Accepted
- **Deciders:** Francisco Torres
- **Context:** The device must be reachable from outside without opening ports and without
  the author operating a central service. The channels have different costs, risks and
  dependencies.

## Context

Channels evaluated:

1. **Telegram:** outbound HTTPS long polling, cost 0, dependency on Telegram.
2. **Cloudflare Worker + Durable Object:** outbound WSS, cost 0 on Free, requires
   the user to maintain their Worker.
3. **Tailscale:** ts2021 client + WireGuard, cost 0 on personal, beta client and
   RAM consumption.

A single channel creates a single point of failure. A central service operated by
the author goes against the goal of not being a multi-user product.

## Decision

Wolbox supports **two combinable channels**, with these rules:

- **Telegram** is the rescue channel and cannot be disabled by accident.
- **Worker** belongs to the user; the project does not operate a central relay.
- **Tailscale** was evaluated and rejected for this 4 MB board.
- Both channels can wake and configure except WiFi.
- A change cannot take down both channels at once.
- Status is reported per channel; one down does not block the other.

## Considered alternatives

### Alternative A — Telegram only

**Advantages:** zero infrastructure, simple.

**Drawbacks:** total dependency on Telegram; no remote UI; if the bot goes down,
there is no access.

**Rejected because:** it does not meet the resilience goal or browser
access.

### Alternative B — Central relay operated by the author

**Advantages:** a single URL, uniform experience.

**Drawbacks:** operational cost, legal liability, user data,
goes against "not a central service".

**Rejected because:** it changes the project's model.

### Alternative C — Worker only

**Advantages:** real HTTPS and remote UI.

**Drawbacks:** depends on Cloudflare; without Telegram there is no independent
rescue channel; the user must deploy.

**Rejected because:** Telegram is the low-cost, high-availability rescue channel.

## Consequences

### Positive

- Resilience: if one channel goes down, the others keep working.
- The user chooses their level of infrastructure.
- Telegram covers the "I just want to wake the PC" case.
- The Worker covers the remote UI and the PWA.

### Negative

- More surface to maintain and test.
- Two external dependencies.
- The auth model changes per channel.
- Tailscale was rejected because it did not fit in RAM; no third stack is kept.

### Neutral

- Telegram and Worker are implemented; Tailscale was evaluated and rejected for 4 MB.
- Tailscale is not part of the build.
- The user can disable channels, except Telegram by accident.

## Implementation notes

- `transport_manager` with per-channel states.
- `transport_telegram`, `transport_worker`.
- Write-only configuration per channel.
- `/api/v1/transports` reports status.
- Rollback and watchdog rules in `config_service`.

## Review and model

- **Human review:** yes, of the channel model and the allowlist.
- **Profile:** advanced for the ADR; standard per transport.
- **Stop condition:** when each channel has its contract and its tests.

## References

- `docs/design/transports.md`.
- `docs/design/protocol.md`.

## Implementation note (2026-12-03)

The planned `transport_manager` was folded into the transports: each transport
owns its state and backoff, and the API and status aggregate them. This keeps the
decision and the allowlist rules unchanged without adding a pass-through layer.
