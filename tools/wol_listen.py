#!/usr/bin/env python3
"""Receives and validates a Wake-on-LAN magic packet.

Useful for checking that a sender really put a valid 102-byte payload on the
wire. It does not wake anything by itself.

Examples:
    python3 tools/wol_listen.py --port 9 --timeout 30
    python3 tools/wol_listen.py --port 9 --mac AA:BB:CC:DD:EE:FF
"""

from __future__ import annotations

import argparse
import socket
import sys
import time

MAGIC_SIZE = 102
MAGIC_REPEATS = 16


def parse_mac(text: str) -> bytes:
    clean = text.replace(":", "").replace("-", "").replace(".", "")
    if len(clean) != 12:
        raise argparse.ArgumentTypeError("MAC must have 12 hex digits")
    try:
        return bytes.fromhex(clean)
    except ValueError as error:
        raise argparse.ArgumentTypeError("MAC must be hexadecimal") from error


def validate(data: bytes, mac: bytes | None) -> list[str]:
    errors: list[str] = []
    if len(data) != MAGIC_SIZE:
        errors.append(f"length is {len(data)}, expected {MAGIC_SIZE}")
        return errors
    if data[:6] != b"\xff" * 6:
        errors.append("payload does not start with six 0xFF bytes")
    for index in range(MAGIC_REPEATS):
        chunk = data[6 + index * 6 : 6 + (index + 1) * 6]
        if mac is not None and chunk != mac:
            errors.append(f"MAC repetition {index + 1} differs")
            break
    return errors


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", type=int, default=9, help="UDP port (default 9)")
    parser.add_argument("--timeout", type=float, default=30.0,
                        help="seconds to wait (default 30)")
    parser.add_argument("--mac", type=parse_mac, default=None,
                        help="expected target MAC")
    parser.add_argument("--count", type=int, default=1,
                        help="packets to receive before exiting (default 1)")
    args = parser.parse_args()

    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    sock.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    sock.bind(("0.0.0.0", args.port))
    sock.settimeout(args.timeout)
    print(f"listening on UDP {args.port} for {args.timeout:.0f}s", flush=True)

    deadline = time.monotonic() + args.timeout
    received = 0
    failed = False
    while received < args.count:
        remaining = deadline - time.monotonic()
        if remaining <= 0:
            print("timeout without a packet", file=sys.stderr)
            return 1
        sock.settimeout(remaining)
        try:
            data, address = sock.recvfrom(4096)
        except socket.timeout:
            print("timeout without a packet", file=sys.stderr)
            return 1
        received += 1
        errors = validate(data, args.mac)
        print(f"packet {received}: {len(data)} bytes from {address[0]}:{address[1]}")
        print(data.hex())
        if errors:
            failed = True
            for error in errors:
                print(f"invalid: {error}", file=sys.stderr)
        else:
            print("magic packet OK: 6xFF + 16xMAC", flush=True)
    return 1 if failed else 0


if __name__ == "__main__":
    raise SystemExit(main())
