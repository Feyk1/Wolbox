#!/usr/bin/env python3
"""Identify an ESP32 board without writing to it.

Reads chip, flash size and MAC with esptool (local or Docker), lists USB serial
ports and suggests a build target. It does not erase, flash or touch eFuses.

Examples:
    python3 tools/identify_board.py
    python3 tools/identify_board.py --port /dev/ttyACM0
    python3 tools/identify_board.py --port /dev/ttyACM0 --json
"""

from __future__ import annotations

import argparse
import glob
import json
import re
import shutil
import subprocess
import sys
from pathlib import Path

DEFAULT_IMAGE = "espressif/idf:v5.4.1"

CHIP_TARGETS = {
    "ESP32-S3": "esp32s3",
    "ESP32-C6": "esp32c6",
    "ESP32-C3": "esp32c3",
    "ESP32": "esp32",
}


def find_ports() -> list[str]:
    patterns = [
        "/dev/ttyACM*",
        "/dev/ttyUSB*",
        "/dev/cu.usbmodem*",
        "/dev/cu.usbserial*",
    ]
    ports: list[str] = []
    for pattern in patterns:
        ports.extend(sorted(glob.glob(pattern)))
    return ports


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


def run_esptool(command: list[str], args: list[str], port: str, docker: bool,
                image: str) -> str:
    if docker:
        full = [
            "docker", "run", "--rm",
            "--device", f"{port}:{port}",
            image,
            "esptool.py", "--port", port,
            *args,
        ]
    else:
        full = [*command, "--port", port, *args]
    result = subprocess.run(
        full,
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        text=True,
        check=False,
    )
    return result.stdout


def parse_output(text: str) -> dict[str, str]:
    info: dict[str, str] = {}
    # esptool v5 prints "Chip type: ESP32-D0WD-V3"; v4 prints "Chip is ESP32...".
    chip = re.search(r"Chip type:\s+(ESP32[^\s]*)", text)
    if chip is None:
        chip = re.search(r"Chip is (ESP32[^\s]*)", text)
    if chip:
        info["chip"] = chip.group(1)
    flash = re.search(r"Detected flash size:\s*([0-9]+MB)", text)
    if flash:
        info["flash"] = flash.group(1)
    mac = re.search(r"MAC:\s*([0-9a-fA-F:]{17})", text)
    if mac:
        info["mac"] = mac.group(1).upper()
    return info


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", default=None)
    parser.add_argument("--docker", action="store_true")
    parser.add_argument("--image", default=DEFAULT_IMAGE)
    parser.add_argument("--json", action="store_true")
    args = parser.parse_args()

    ports = find_ports()
    port = args.port or (ports[0] if ports else None)

    if not port:
        print("No serial port found.")
        print("Connect the board by USB, check the cable and your permissions.")
        print("On Linux, the user must be in the 'dialout' group.")
        return 0

    command = None if args.docker else find_esptool()
    if not args.docker and command is None:
        print("esptool not found. Install it or use --docker.")
        print("  pipx install esptool")
        print(f"  python3 tools/identify_board.py --port {port} --docker")
        return 0

    text = ""
    text += run_esptool(command or [], ["chip_id"], port, args.docker, args.image)
    text += "\n"
    text += run_esptool(command or [], ["flash_id"], port, args.docker, args.image)

    info = parse_output(text)
    target = None
    for chip, candidate in CHIP_TARGETS.items():
        if info.get("chip", "").startswith(chip):
            target = candidate
            break

    summary = {
        "port": port,
        "chip": info.get("chip", "unknown"),
        "flash": info.get("flash", "unknown"),
        "mac": info.get("mac", "unknown"),
        "target": target or "unknown",
        "psram": "unknown (probe in B02)",
        "led": "unknown (probe in B02)",
    }

    if args.json:
        print(json.dumps(summary, indent=2))
    else:
        print("Board summary")
        for key, value in summary.items():
            print(f"  {key}: {value}")
        flash_mb = info.get("flash", "").replace("MB", "") or "8"
        if target:
            print(
                f"\nSuggested build: ./scripts/build-firmware.sh "
                f"--target {target} --flash {flash_mb}"
            )
        if flash_mb == "4":
            print("4 MB: the app and UI share the flash; see docs/design/hardware.md §4.2.")
        print("No flash, NVS or eFuse was written.")

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
