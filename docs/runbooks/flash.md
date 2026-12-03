# Runbook — flash the firmware

> It does not erase the flash. If the command is going to erase something,
> explicit confirmation is requested.

## 1. Identify the board

```bash
python3 tools/identify_board.py
```

- If there is a serial port, it reads chip, flash, MAC and probable PSRAM.
- If there is no board, it prints the instructions and does not fail.
- Save the result with the board.

If the script does not conclude, check the silkscreen and the chip markings;
do not guess the target.

## 2. Build

```bash
./scripts/build-firmware.sh --target esp32 --flash 4
```

`--flash` is the flash size in MB. Use `4` for the reference 4 MB ESP32 and `8`
for an 8 MB board; the value selects the partition table and the build directory,
and must match the board.

- Uses Docker with the pinned `espressif/idf` image.
- Generates `firmware/build/wolbox-<target>-<flash>.bin` (merged).
- If Docker or the image is missing, the script explains how to install it; the
  gate does not fail by default.

## 3. Flash

```bash
python3 tools/flash.py --port /dev/ttyUSB0 --target esp32 --flash 4
```

or, if using native ESP-IDF:

```bash
idf.py -p /dev/ttyUSB0 flash monitor
```

- By default it writes bootloader (`0x1000`), table (`0x8000`) and app (`0x10000`);
  **it preserves NVS** and the configuration.
- `--merged` writes the full image at `0x0`; it initializes NVS and is used for a
  clean install.
- `--erase --yes` erases the entire flash; use it only when you want a factory
  reset.
- When finished, it shows the boot log.

## 4. Verify

- The log shows the chip, flash and version.
- The `Wolbox-XXXX` AP appears if WiFi is not configured.
- `http://192.168.4.1/` responds on the AP.
- The board does not restart within 10 minutes.

## 5. Recover

- If it does not boot: check power, USB cable and `dmesg`.
- If the port does not appear: hold the BOOT button and press RESET to enter
  download mode.
- If the firmware is corrupt: flash the merged binary again.
- If the board enters a boot loop: three quick resets → AP; if not, flash over
  USB.

## 6. What not to do

- Do not run `esptool erase_flash` without confirmation.
- Do not flash a target different from the detected one.
- Do not publish a binary for an untested target.

## 7. Evidence

Record the result:

```text
board: <target> <flash> <psram>
port: /dev/ttyUSB0
command: ./scripts/build-firmware.sh --target ... --flash ...
result: OK, boot log ...
```
