# Hardware and builds

> Development boards. The goal is that a correct binary and one command are enough
> to get the device running.

## 1. Supported chips

| Chip | Cores | SRAM | Notes |
| :--- | :--- | :--- | :--- |
| ESP32 | 2 × Xtensa LX6 | 520 KB | Internal EMAC |
| ESP32-S3 | 2 × Xtensa LX7 | 512 KB + PSRAM | USB OTG, PSRAM; no EMAC (not needed) |
| ESP32-C3 | 1 × RISC-V | 400 KB | Cheap; no touch |
| ESP32-C6 | 1 × RISC-V | 512 KB | WiFi 6 and Thread |

**Recommendation if buying:** ESP32-S3 DevKitC-1 N16R8 (8 MB flash + 8 MB
PSRAM). It is the option with the most headroom for Telegram + HTTP + Worker +
LittleFS. The current board is a 4 MB ESP32-D0WD-V3 (see §5).

> The ESP32 does not need Ethernet: the magic packet goes out over WiFi to the LAN
> broadcast. The target machine itself can be wired.

## 2. Power and antenna

- 3.3 V; USB-C with LDO or buck.
- Leave 10 mm free around the antenna; avoid metal enclosures.
- If the enclosure attenuates, use a module with an IPEX connector.
- Do not power from a weak port; an unpowered hub can cause reboots.

## 3. Builds

Two dimensions: **target** and **flash size**.

Both 4 MB and 8 MB builds include the full firmware: HTTP API, UI, Telegram,
Worker and WoL. The 8 MB build has more room for the app and LittleFS; the 4 MB
build fits because the UI lives in a 1 MB LittleFS partition.

### 3.1 Artifacts

```text
wolbox-esp32-4mb.bin
wolbox-esp32-8mb.bin
wolbox-esp32s3-8mb.bin
wolbox-esp32c3-4mb.bin
wolbox-esp32c6-8mb.bin
```

**Merged** binaries at `0x0` (bootloader + table + app + assets): one file and
one command.

### 3.2 Flashing

`tools/flash.py` (or `scripts/build-firmware.sh` + `esptool`):

1. Lists the ports and asks which one to use.
2. `esptool.py chip_id` detects the chip and flash size.
3. Selects the matching `.bin`.
4. `esptool.py write_flash 0x0 <file>`.

With `--target` and `--port` it asks nothing. **The flash is not erased without
explicit confirmation.**

## 4. Partitions

### 4.1 Layout for 8 MB

| Partition | Offset | Size | Use |
| :--- | :--- | :--- | :--- |
| `nvs` | `0x9000` | 24 KB | configuration and secrets |
| `phy_init` | `0xF000` | 4 KB | RF calibration |
| `factory` | `0x10000` | 3 MB | app |
| `storage` | `0x310000` | 1 MB | LittleFS with the UI |

The rest of the flash remains free for growth. The exact table lives in
`firmware/partitions/8mb.csv`.

### 4.2 Layout for 4 MB

| Partition | Offset | Size | Use |
| :--- | :--- | :--- | :--- |
| `nvs` | `0x9000` | 24 KB | configuration and secrets |
| `phy_init` | `0xF000` | 4 KB | RF calibration |
| `factory` | `0x10000` | 1.75 MB | app |
| `storage` | `0x1D0000` | 1 MB | LittleFS |

Firmware updates are over USB.

## 5. Board identification

### 5.1 Connected board

| Field | Value |
| :--- | :--- |
| Chip | ESP32-D0WD-V3 (revision v3.1) |
| Flash | 4 MB |
| USB-serial | CH340 (`1a86:7523`) on `/dev/ttyUSB0` |
| MAC | Read from the board; not published |
| PSRAM | No; not needed for v1 |
| Target / flash | `esp32` / 4 MB |

Consequences: the 4 MB partition table and the `esp32` profile are used.
PSRAM is not assumed.

### 5.2 Procedure

`tools/identify_board.py`:

1. Lists serial ports and USB devices.
2. Runs `esptool` (local or Docker) to read chip, revision, flash and MAC.
3. Looks up the MAC OUI and the table of known boards.
4. Reports target, flash, probable PSRAM and USB mode.
5. If there is ambiguity, asks for a photo of the silkscreen and checks the
   chip markings.

What the script **cannot** guarantee: the exact commercial name or the board
revision. What it does determine is what the build needs: chip, flash, PSRAM and
USB.

## 6. Build matrix

| Target | Flash | Notes |
| :--- | :--- | :--- |
| `esp32` | 4 MB | Common clone; Telegram + HTTP + WoL |
| `esp32` | 8 MB | 8 MB board without PSRAM; watch RAM |
| `esp32s3` | 8 MB | Recommended; PSRAM |
| `esp32c3` | 4 MB | Cheap; no touch |
| `esp32c6` | 8 MB | WiFi 6 |

The matrix is a hypothesis until each target is tested. No binary is published
for a target that has not been tested.
