# ADR-005 — Pure `core` and `platform` HAL for host tests

- **Date:** 2026-12-01
- **Status:** Accepted
- **Deciders:** Francisco Torres
- **Context:** The critical logic (WoL, parsers, config, state machines, auth) must be
  testable without a board and without ESP-IDF. Hardware and the operating system change more
  than the logic.

## Context

Options:

1. **Code coupled to ESP-IDF**, with tests only on the board.
2. **`core` / `platform` split**, with `core` compilable on host.
3. **Full simulator** of the firmware in POSIX.

The project needs fast, repeatable tests in CI, but also real tests
on hardware. Business logic should not depend on `esp_*`.

## Decision

- `firmware/components/core/`: pure C, without ESP-IDF headers. Contains MAC, WoL,
  serialization, CRC, parsers, state machines and commands.
- `firmware/components/platform/`: interfaces (storage, network, time, reset, RNG,
  LED) that `core` consumes.
- `firmware/components/platform_esp/`: implementation on top of ESP-IDF.
- `firmware/test/host/`: CMake + CTest builds `core` and its tests with GCC/Clang.
- `firmware/test/target/` and `pytest-embedded`: tests on the board.
- `platform` is tested with fakes on host and with the real implementation in HIL.

## Considered alternatives

### Alternative A — Code coupled to ESP-IDF

**Advantages:** fewer layers, direct access.

**Drawbacks:** slow tests that depend on hardware; difficult CI; the logic
gets mixed with WiFi/NVS.

**Rejected because:** the test cost and portability get worse.

### Alternative B — Full POSIX simulator

**Advantages:** runs the whole firmware on host.

**Drawbacks:** WiFi, NVS, UDP and timers must be simulated; it does not represent the chip;
maintaining the simulator is a separate project.

**Rejected because:** it does not replace the board and adds a lot of maintenance.

## Consequences

### Positive

- Logic tests in milliseconds, without a board.
- Green CI without hardware.
- The logic is reused if the chip or framework changes.
- The interfaces enforce clear boundaries.

### Negative

- More files and a layer of indirection.
- Fakes and adapters must be maintained.
- Not everything can be tested on host (WiFi, real NVS, LED).

### Neutral

- The split does not prevent using ESP-IDF in `platform_esp`.
- Host tests do not need Unity; a minimal harness is used.
- Coverage is measured on `core`, not on the adapter.

## Implementation notes

- `core` does not include `esp_*.h`; a CI test verifies this.
- The interfaces use standard types (`stdint.h`, `stdbool.h`, `size_t`).
- The fakes live in `platform/host/`.
- `platform_esp` has no business logic.
- `docs/testing.md` defines what is tested at each level.

## Review and model

- **Human review:** yes, of the interfaces and the boundaries.
- **Profile:** advanced for the design; standard for implementation.
- **Stop condition:** when `core` compiles on host and on target without business `#ifdef`s.

## References

- `docs/testing.md`.
- `docs/01-architecture.md` §3.1.
- `firmware/components/README.md`.

## Implementation note (2026-12-03)

The LED contract remains in the platform interface for bring-up probes, but the
status LED is out of v1 scope; see [PDR-011](../project-decisions.md#pdr-011).
