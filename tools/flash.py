#!/usr/bin/env python3
"""Flash Wolbox without erasing NVS by default.

Default mode writes bootloader, partition table, app and the LittleFS UI image
at their offsets, so the NVS partition (0x9000-0xEFFF) and the saved WiFi/API
key are preserved. `--merged` writes the full merged image at 0x0, which
initializes NVS and is intended for a clean install. `--erase` erases the whole
flash and requires `--yes`.

Examples:
    python3 tools/flash.py --port /dev/ttyUSB0 --target esp32 --flash 4
    python3 tools/flash.py --port /dev/ttyUSB0 --target esp32 --flash 4 --merged
    python3 tools/flash.py --port /dev/ttyUSB0 --target esp32 --flash 4 --erase --yes
"""

from __future__ import annotations

import argparse
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
DEFAULT_APP_OFFSET = "0x10000"
DEFAULT_BOOTLOADER_OFFSET = "0x1000"
DEFAULT_PARTITION_OFFSET = "0x8000"


def find_esptool() -> list[str] | None:
    for name in ("esptool.py", "esptool"):
        path = shutil.which(name)
        if path:
            return [path]
    try:
        subprocess.run(
            [sys.executable, "-m", "esptool", "--help"],
            stdout=subprocess.DEVNULL,
            stderr=subprocess.DEVNULL,
            check=True,
        )
        return [sys.executable, "-m", "esptool"]
    except (OSError, subprocess.CalledProcessError):
        return None


def build_dir(target: str, flash: int) -> Path:
    return ROOT / "firmware" / "build" / f"{target}-{flash}mb"


def merged_image(target: str, flash: int) -> Path:
    return build_dir(target, flash) / f"wolbox-{target}-{flash}mb.bin"


def component_images(target: str, flash: int) -> list[tuple[str, Path]]:
    directory = build_dir(target, flash)
    images = [
        (DEFAULT_BOOTLOADER_OFFSET, directory / "bootloader" / "bootloader.bin"),
        (DEFAULT_PARTITION_OFFSET, directory / "partition_table" / "partition-table.bin"),
        (DEFAULT_APP_OFFSET, directory / "wolbox.bin"),
    ]
    storage = directory / "storage.bin"
    offset = storage_offset(flash)
    if (offset is not None) and storage.is_file():
        images.append((offset, storage))
    return images


def storage_offset(flash: int) -> str | None:
    """Reads the storage offset from the partition CSV for this flash size."""
    table = ROOT / "firmware" / "partitions" / f"{flash}mb.csv"
    if not table.is_file():
        return None
    for raw in table.read_text(encoding="utf-8").splitlines():
        line = raw.strip()
        if line.startswith("#") or not line:
            continue
        fields = [field.strip() for field in line.split(",")]
        if len(fields) >= 4 and fields[0] == "storage":
            return fields[3]
    return None


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", required=True)
    parser.add_argument("--target", required=True,
                        choices=["esp32", "esp32s3", "esp32c3", "esp32c6"])
    parser.add_argument("--flash", required=True, type=int, choices=[4, 8])
    parser.add_argument("--merged", action="store_true",
                        help="write the merged image at 0x0 (initializes NVS)")
    parser.add_argument("--bin", default=None,
                        help="custom merged image; written at 0x0")
    parser.add_argument("--erase", action="store_true")
    parser.add_argument("--yes", action="store_true")
    args = parser.parse_args()

    esptool = find_esptool()
    if esptool is None:
        print("esptool not found. Install it with: pipx install esptool", file=sys.stderr)
        return 2

    if args.erase and not args.yes:
        print("Refusing to erase flash without --yes.", file=sys.stderr)
        return 2

    if args.erase:
        print(f"Erasing flash on {args.port} (explicit --erase --yes)")
        subprocess.run([*esptool, "--port", args.port, "erase_flash"], check=True)

    if args.bin is not None:
        image = Path(args.bin).expanduser()
        if not image.is_file():
            print(f"Image not found: {image}", file=sys.stderr)
            return 2
        print(f"Writing merged image {image} at 0x0 (NVS will be initialized)")
        subprocess.run(
            [*esptool, "--port", args.port, "write_flash", "0x0", str(image)],
            check=True,
        )
        return 0

    if args.merged:
        image = merged_image(args.target, args.flash)
        if not image.is_file():
            print("Merged image not found. Build it first:", file=sys.stderr)
            print(f"  ./scripts/build-firmware.sh --target {args.target} --flash {args.flash}",
                  file=sys.stderr)
            return 2
        print(f"Writing merged image {image} at 0x0 (NVS will be initialized)")
        subprocess.run(
            [*esptool, "--port", args.port, "write_flash", "0x0", str(image)],
            check=True,
        )
        return 0

    components = component_images(args.target, args.flash)
    missing = [str(path) for _, path in components if not path.is_file()]
    if missing:
        print("Build components not found:", file=sys.stderr)
        for path in missing:
            print(f"  {path}", file=sys.stderr)
        print("Build first:", file=sys.stderr)
        print(f"  ./scripts/build-firmware.sh --target {args.target} --flash {args.flash}",
              file=sys.stderr)
        return 2

    command = [*esptool, "--port", args.port, "write_flash"]
    for offset, path in components:
        command.extend([offset, str(path)])
    print(f"Writing bootloader, partition table and app to {args.port} (NVS preserved)")
    subprocess.run(command, check=True)
    print("Done. Configuration in NVS is preserved.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
