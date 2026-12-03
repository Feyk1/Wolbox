# ADR-008 — Transactional configuration and dirty-boot recovery

- **Date:** 2026-12-01
- **Status:** Accepted
- **Deciders:** Francisco Torres
- **Context:** A WiFi or channel change can leave the device without a network. There is no
  button or screen; recovery must be automatic and non-destructive.

## Context

- The configuration lives in NVS.
- An incorrect WiFi change is the most likely failure.
- The device may be in a place without convenient physical access.
- A restart via the API must not count as a failure.

## Decision

- **Dual configuration slot** (`cfg.slot_a`, `cfg.slot_b`) with CRC, sequence
  number and `last_ok`.
- The inactive slot is written, applied, and an N-minute watchdog is started.
- If the rescue channel comes back online, the change is confirmed; if not, it is reverted and
  the device restarts.
- **Three dirty boots** open the recovery AP:
  - `dirty=1` on boot; if the previous boot did not reach 30 s, `count++`.
  - `count>=3` → AP and `count=0`.
  - At 30 s, `dirty=0; count=0`.
  - A clean restart via the API clears `dirty` before restarting.
- The AP is **non-destructive**: it does not erase the config until a new one is confirmed.

## Considered alternatives

### Alternative A — Direct write to NVS

**Advantages:** simple.

**Drawbacks:** a bad change leaves the device without a network and with no way back;
NVS can be left half-written.

**Rejected because:** it does not meet the recovery requirement.

### Alternative B — Dedicated reset button

**Advantages:** explicit recovery.

**Drawbacks:** requires hardware and drilling the enclosure; the brief asks for no
button.

**Rejected for v1;** it remains available as a Kconfig option.

### Alternative C — Erase NVS after N failures

**Advantages:** returns to factory state.

**Drawbacks:** destructive; the user loses all devices and tokens.

**Rejected because:** the non-destructive AP is better.

## Consequences

### Positive

- A bad change does not leave the device unreachable.
- The user keeps the previous config.
- A clean restart does not trigger the AP.
- Recovery does not need extra hardware.

### Negative

- More complexity in `config_service` and at boot.
- The watchdog window delays confirmation.
- Three quick restarts can be difficult if the device is in an awkward
  place.
- NVS wears out; the dual slot and the CRC help, but they are not infinite.

### Neutral

- The button/touch remains available via Kconfig.
- The recovery AP uses the same UI and PoP.
- The logic is tested in HIL.

## Implementation notes

- `cfg` with `schema_version`, CRC and `seq`; the most recent valid slot is chosen.
- `boot` with `dirty` and `count`; atomic write and verification.
- Configurable watchdog; initial value 3 min.
- `POST /api/v1/reboot` clears `dirty`.
- `POST /api/v1/pairing` opens an authenticated AP.

## Review and model

- **Human review:** yes, of the boot state and the rollback.
- **Profile:** advanced for the design; standard for implementation.
- **Stop condition:** when the 3-reset HIL and the config rollback pass.

## References

- `docs/design/provisioning.md`.
- `docs/design/recovery.md`.
- `docs/01-architecture.md` §4.3/§4.5.
