# ADR-003 — HTTP on the LAN and TLS at the edge

- **Date:** 2026-12-01
- **Status:** Accepted
- **Deciders:** Francisco Torres
- **Context:** The UI is served from the ESP32 on the LAN and from the Worker on
  the Internet. The chip cannot obtain a valid certificate for a private IP or
  for `wolbox.local`.

## Context

Options for protecting the UI and the API:

1. **HTTP on the LAN** and TLS terminated at the Worker.
2. **Self-signed HTTPS on the chip**, with a browser warning.
3. **Worker only**, without a local UI.

The local UI is needed to configure without depending on the Internet and to recover
access. Mixed content and Local Network Access prevent a public HTTPS page from
talking directly to a private IP without special permissions.

## Decision

- On the LAN, the UI and the API use **HTTP**.
- The Worker serves the same UI over **HTTPS** and terminates TLS.
- The Worker carries HTTPS for the remote UI.
- No self-signed certificate is used on the chip.
- Secrets are protected with Bearer, write-only and encryption in NVS; WiFi
  protects the local link.

## Considered alternatives

### Alternative A — Self-signed HTTPS on the ESP32

**Advantages:** encrypts the local leg; does not depend on WiFi.

**Drawbacks:** the browser shows a warning; the user has to
accept an exception; the app is not a trusted secure context; the
certificate expires and must be regenerated; extra RAM and flash.

**Rejected because:** the friction and the false sense of security outweigh the
benefit.

### Alternative B — Worker only

**Advantages:** real HTTPS and PWA.

**Drawbacks:** without Internet there is no configuration or recovery; first
boot has no WiFi; you depend on Cloudflare for everything.

**Rejected because:** the AP and local recovery are Must requirements.

## Consequences

### Positive

- Configuration and recovery without Internet.
- No certificate warnings.
- The same UI is built for LAN and Worker.
- The Worker provides real HTTPS and PWA.

### Negative

- On the LAN, a neighbor with the PSK could sniff the Bearer.
- The local UI is not installable and has no service worker.
- There is no end-to-end encryption on the local leg.

### Neutral

- The UI checks `isSecureContext` to hide features that do not apply.
- The documentation must explain the LAN/Worker difference.

## Implementation notes

- CORS closed; the UI is served from the same origin.
- Bearer on all routes except provisioning and static assets.
- The API is not exposed outside the LAN; the Worker is the only public edge.
- If ECIES is added later, it is done in the Worker (HTTPS), not on the LAN.

## Review and model

- **Human review:** yes, of the threat model and the Worker configuration.
- **Profile:** advanced.
- **Stop condition:** when the threat model and the LAN/Worker UI are documented.

## References

- `docs/design/security.md`.
- `docs/design/ui.md`.
- `docs/threat-model.md`.
