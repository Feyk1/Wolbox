# ADR-006 — Authentication: Bearer, PoP and deferred ECIES

- **Date:** 2026-12-01
- **Status:** Accepted
- **Deciders:** Francisco Torres
- **Context:** The local API, the provisioning AP, Telegram and the Worker have
  different contexts. The original design proposed ECIES for commands, but the
  UI served over HTTP is not a secure context.

## Context

- The LAN UI is served over `http://192.168.4.1` or `http://wolbox.local`; it is **not**
  a secure context, so `crypto.subtle` (X25519/AES-GCM) is not available.
- The AP is open; without PoP, anyone could configure the device.
- Telegram already uses TLS and an allowlist; the token is write-only.
- The Worker uses WSS and could add an end-to-end encryption layer, but that
  complicates the firmware and the UI.

## Decision

- **LAN API:** `Authorization: Bearer <api_key>`; the key is shown once and
  its hash is stored. Rate limiting and constant-time comparison.
- **Provisioning:** AP + PoP; without PoP nothing is stored.
- **Telegram:** `chat_id` allowlist; write-only token; 401 → reconfigure.
- **Worker:** device token in the handshake header + browser
  session; never a token in the query string.
- **ECIES:** deferred. If implemented, it will be in the Worker UI (HTTPS),
  with a JS library or WebCrypto, not in the LAN UI.
- **Secrets:** write-only; never returned by the API.

## Considered alternatives

### Alternative A — ECIES from the start

**Advantages:** the Worker does not see commands; protects secrets in transit.

**Drawbacks:** on the LAN there is no WebCrypto; a JS library must be bundled;
more keys, more states and more tests; the real value is limited if TLS/WSS is already present.

**Rejected for v1 because:** it adds complexity without solving the main problem
(authentication and revocation) and does not work uniformly on the LAN.

### Alternative B — Edge TLS only, without a device token

**Advantages:** simple.

**Drawbacks:** anyone with the Worker URL could attempt commands; the
Worker would not know which device it is; there is no per-device revocation.

**Rejected because:** it does not authenticate the device.

### Alternative C — Shared password on the LAN

**Advantages:** familiar.

**Drawbacks:** it gets reused, leaked, and cannot be rotated per device;
worse than a random token.

**Rejected because:** the token is simpler and rotatable.

## Consequences

### Positive

- Works on the LAN without a secure context.
- Clear revocation per channel.
- Less complexity in v1.
- The UI does not need cryptography to work.

### Negative

- Without ECIES, Cloudflare can see the Worker's commands.
- The LAN Bearer can be sniffed by someone with the PSK.
- The open AP depends on PoP and on the window.

### Neutral

- ECIES can be added later without breaking the API.
- The Worker UI can detect `isSecureContext` and enable encryption.
- The threat model documents this as residual risk.

## Implementation notes

- API key hash with salt; constant-time comparison.
- PoP with attempt limit and temporary lockout.
- Rate limit per IP/token/chat.
- Log redaction.
- Auth, replay and allowlist tests.

## Review and model

- **Human review:** yes, line by line in auth and PoP.
- **Profile:** advanced + human.
- **Stop condition:** when the 401/403/rate limit tests pass.

## References

- `docs/design/security.md`.
- `docs/threat-model.md`.
- `docs/design/protocol.md`.
