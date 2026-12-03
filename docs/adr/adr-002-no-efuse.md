# ADR-002 — No eFuse: obfuscated secrets and revocation

- **Date:** 2026-12-01
- **Status:** Accepted
- **Deciders:** Francisco Torres
- **Context:** The device is installed in the user's home and must be recoverable and
  reusable. We do not want to make the hardware irreversible or introduce a key
  chain of custody that the user cannot manage.

## Context

The hardware security alternatives on ESP32 are Flash Encryption and Secure
Boot, both using one-way eFuses. Once burned, the device cannot be
reflashed or recovered without the corresponding key. The threat model includes
the remote attacker and the WiFi neighbor, but **not** the physical attacker with a
programmer and time.

## Decision

**No eFuse is burned.** Neither Flash Encryption nor Secure Boot is used. Secret
protection is:

- AES-256-GCM for blobs in NVS, with a per-device key.
- Constant-time comparison and write-only endpoints.
- Revocation as the primary response: Telegram bot, API key and Worker are rotated.

The threat model documents that an attacker with physical access can extract
secrets; the damage is bounded by revoking credentials.

## Considered alternatives

### Alternative A — Flash Encryption + Secure Boot

**Advantages:** protects the firmware and secrets in hardware; prevents reflashing.

**Drawbacks:** irreversible eFuse; if the key is lost, the device is a
brick; complicates development and recovery; does not fit a project that is
flashed over USB.

**Rejected because:** the recovery cost outweighs the benefit for the threat
model.

### Alternative B — No encryption, HTTPS only

**Advantages:** simple.

**Drawbacks:** tokens remain in plaintext in flash; `strings` reveals them; does not
meet the brief's goal.

**Rejected because:** it does not protect even against a casual dump.

## Consequences

### Positive

- The device can be reflashed and recovered.
- There is no eFuse that can be burned by mistake.
- Credential rotation is the response mechanism.

### Negative

- There is no hardware root of trust.
- The AES key lives on the device and can be extracted with effort.

### Neutral

- A future "hardened" build can offer eFuse as an explicit option, never by
  default.
- The documentation must be honest about the limits.

## Implementation notes

- The AES key is generated on first boot with the chip's RNG.
- Blobs include version, nonce and tag.
- `memset_s`/`explicit_bzero` after using secrets.
- Tokens are not logged and are not included in coredumps.
- `docs/threat-model.md` and `docs/design/security.md` are the reference.

## Review and model

- **Human review:** yes, line by line in `config_service` and in the token
  comparison.
- **Profile:** advanced + human.
- **Stop condition:** when the dump and authentication tests pass.

## References

- `docs/threat-model.md`.
- `docs/design/security.md`.
- ADR-006 (auth).
