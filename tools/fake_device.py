#!/usr/bin/env python3
"""Fake device for Worker/WebSocket tests (B11).

This is a placeholder so the path and the contract exist. B11 implements the
client against `docs/design/protocol.md` without requiring hardware.
"""

from __future__ import annotations

import sys


def main() -> int:
    print("fake_device.py is implemented in B11 (Worker relay).")
    print("See docs/testing.md and docs/design/protocol.md.")
    return 2


if __name__ == "__main__":
    raise SystemExit(main())
