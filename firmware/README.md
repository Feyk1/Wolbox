# Wolbox firmware

ESP-IDF v5.x. The firmware is split into small components so the pure logic can
be tested on the host.

| Directory | Content |
| :--- | :--- |
| `main/` | `app_main`, Kconfig and boot. |
| `components/core/` | Pure logic without ESP-IDF; host-tested. |
| `components/platform/` | Storage, time, reset and RNG contracts. |
| `components/platform_esp/` | ESP-IDF implementation of `platform`. |
| `components/` | Services: WiFi, provisioning, API, transports, WoL and scan. |
| `partitions/` | 4 MB and 8 MB partition tables. |
| `test/host/` | CMake + CTest for `core`. |
| `test/target/` | On-board checks. |
| `data/` | Built UI for LittleFS (generated). |

## Build

```bash
./scripts/build-firmware.sh --target esp32 --flash 4
```

The reference board is a 4 MB ESP32-D0WD-V3. Use `--flash 8` only with an 8 MB
board; the value selects the partition table and build directory.

Without Docker:

```bash
idf.py set-target esp32
idf.py build
```

The script pins the `espressif/idf` image by tag; it does not use `latest`.

## Tests

```bash
../scripts/test-host.sh   # core on the host
../scripts/test-hil.sh    # HTTP smoke against a board on the LAN
```

The HIL smoke checks WiFi, heap, enabled channels and the static UI. Flashing,
reset and the real wake are manual.

## Security

- No eFuses are written.
- The flash is not erased without an explicit `--erase --yes`.
- A different target is never flashed by accident.
- Secrets are not logged.
