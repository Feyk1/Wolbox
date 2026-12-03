#!/usr/bin/env python3
"""Build and send a Wake-on-LAN magic packet from this computer.

Examples:
    python3 tools/wol_probe.py --mac AA:BB:CC:DD:EE:FF --dry-run
    python3 tools/wol_probe.py --mac AA:BB:CC:DD:EE:FF --target 192.168.1.255
    python3 tools/wol_probe.py --mac AA:BB:CC:DD:EE:FF --target 192.168.1.10 \
        --ping-host 192.168.1.10 --wait 90
"""

from __future__ import annotations

import argparse
import os
import re
import socket
import subprocess
import sys
import time

MAC_RE = re.compile(r"^[0-9A-Fa-f]{12}$")
PORT_DEFAULT = 9
WAIT_INTERVAL = 2.0


def parse_mac(text: str) -> bytes:
    """Parse AA:BB:CC:DD:EE:FF, aa-bb-..., or 12 hex digits."""
    cleaned = re.sub(r"[:\-\.\s]", "", text)
    if not MAC_RE.match(cleaned):
        raise ValueError(f"invalid MAC: {text!r}")
    mac = bytes.fromhex(cleaned)
    if mac == b"\x00" * 6 or mac == b"\xff" * 6:
        raise ValueError("MAC must be a unicast address, not all zero or all ones")
    return mac


def build_packet(mac: bytes) -> bytes:
    """Return 6 x FF followed by 16 copies of the MAC (102 bytes)."""
    return b"\xff" * 6 + mac * 16


def send(packet: bytes, destination: str, port: int) -> None:
    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    try:
        sock.setsockopt(socket.SOL_SOCKET, socket.SO_BROADCAST, 1)
        sock.sendto(packet, (destination, port))
    finally:
        sock.close()


def ping(host: str) -> bool:
    """Best-effort reachability check; the target may still be asleep."""
    if os.name == "nt":
        command = ["ping", "-n", "1", "-w", "1000", host]
    else:
        command = ["ping", "-c", "1", host]
    try:
        result = subprocess.run(
            command,
            stdout=subprocess.DEVNULL,
            stderr=subprocess.DEVNULL,
            check=False,
            timeout=2,
        )
    except (FileNotFoundError, subprocess.TimeoutExpired):
        return False
    return result.returncode == 0


def wait_for(host: str, seconds: float) -> bool:
    """Poll until the host answers ping or the timeout expires."""
    deadline = time.monotonic() + seconds
    print(f"waiting for {host} up to {seconds:.0f}s", flush=True)
    while True:
        if ping(host):
            print(f"{host}: up")
            return True
        if time.monotonic() >= deadline:
            print(f"{host}: no response after {seconds:.0f}s", file=sys.stderr)
            return False
        time.sleep(WAIT_INTERVAL)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--mac", required=True, help="target MAC")
    parser.add_argument(
        "--target",
        "--broadcast",
        dest="target",
        default="255.255.255.255",
        help="destination IP: broadcast or unicast (default 255.255.255.255)",
    )
    parser.add_argument("--port", type=int, default=PORT_DEFAULT)
    parser.add_argument("--repeat", type=int, default=1)
    parser.add_argument("--interval", type=float, default=0.2)
    parser.add_argument("--dry-run", action="store_true")
    parser.add_argument("--ping-host", default=None)
    parser.add_argument(
        "--wait",
        type=float,
        default=0.0,
        help="seconds to poll --ping-host after sending (default 0)",
    )
    args = parser.parse_args()

    try:
        mac = parse_mac(args.mac)
    except ValueError as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        return 2

    if not (0 < args.port < 65536):
        print("ERROR: port out of range", file=sys.stderr)
        return 2
    if args.wait < 0:
        print("ERROR: --wait must be zero or positive", file=sys.stderr)
        return 2
    if args.wait > 0 and not args.ping_host:
        print("ERROR: --wait requires --ping-host", file=sys.stderr)
        return 2

    packet = build_packet(mac)
    print(f"MAC: {mac.hex(':').upper()}")
    print(f"packet: {len(packet)} bytes")
    print(f"target: {args.target}:{args.port}")
    if args.dry_run:
        print(packet.hex())
        return 0

    for _ in range(max(1, args.repeat)):
        send(packet, args.target, args.port)
        print(f"sent to {args.target}:{args.port}")
        time.sleep(max(0.0, args.interval))

    if args.ping_host:
        if args.wait > 0:
            return 0 if wait_for(args.ping_host, args.wait) else 1
        print(f"ping {args.ping_host}: {'up' if ping(args.ping_host) else 'no response'}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
