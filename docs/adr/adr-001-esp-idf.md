# ADR-001 — ESP-IDF as the firmware framework

- **Date:** 2026-12-01
- **Status:** Accepted
- **Deciders:** Francisco Torres
- **Context:** Wolbox needs WiFi AP+STA, NVS, partitions, TLS, HTTP
  server, mDNS and fine-grained memory control. The project runs on
  development boards, not on a custom PCB.

## Context

The firmware must coexist with Telegram and Worker channels and a UI
on LittleFS. Size and RAM are limited, especially on the classic ESP32.
Installation must be reproducible and CI must build a matrix per target and
flash size.

Real options:

1. **ESP-IDF** directly, with CMake, Kconfig, NVS, `esp_http_server`,
   `esp_websocket_client`, mbedTLS and LittleFS.
2. **PlatformIO** with the ESP-IDF framework.
3. **Arduino** with third-party libraries.

## Decision

We use **ESP-IDF v5.x** directly, with CMake and Kconfig. The build runs in
the official `espressif/idf` image through Docker so it is reproducible both
locally and in CI. The build matrix is defined by `target` and `flash_mb`.

PlatformIO is not used as the main layer. If it adds value for the
editor in the future, it can be added as a wrapper, but the build contract remains
ESP-IDF.

## Considered alternatives

### Alternative A — PlatformIO with ESP-IDF

**Advantages:** VS Code integration, library management, multitarget.

**Drawbacks:** one more layer to maintain; some Kconfig options,
partitions and `pytest-embedded` require dropping out to `idf.py`; CI and
reproducibility depend on the wrapper version.

**Rejected because:** it does not remove the need for ESP-IDF and adds a configuration
surface that is not worth it for a small project.

### Alternative B — Arduino

**Advantages:** large ecosystem, examples, lower initial learning curve.

**Drawbacks:** NVS, partitions, fine-grained AP+STA, Kconfig and
`esp_http_server` are not up to par; memory control and tests are
worse.

**Rejected because:** the project needs system control, not just WiFi and
pins.

## Consequences

### Positive

- Direct access to NVS, partitions, mbedTLS and LittleFS.
- Reproducible build with Docker.
- Host tests kept separate from the ESP-IDF toolchain.
- Natural integration with `idf.py size`, `monitor` and `pytest-embedded`.

### Negative

- The toolchain is large (~2 GB) and the first download is slow.
- The ESP-IDF API changes between versions; a version must be pinned.
- Host development requires separating `core` from `platform` (ADR-005).

### Neutral

- CI must use the same Docker image as local development.
- The build matrix grows with each target.

## Implementation notes

- Image pinned by tag, not `latest`.
- `sdkconfig.defaults` + `sdkconfig.defaults.<target>`.
- `CONFIG_PARTITION_TABLE_CUSTOM=y` and a CSV per flash size.
- The generated `sdkconfig` is not committed.
- Explicit `idf.py set-target` in the build script.

## Review and model

- **Human review:** yes, of the partition CSV and the app size.
- **Profile:** advanced for the ADR; standard for the build.
- **Stop condition:** when the matrix compiles and the host test passes.

## References

- ESP-IDF v5.x documentation.
- `docs/design/hardware.md`.
