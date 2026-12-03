#!/usr/bin/env python3
"""Samples /api/v1/status for a soak test and appends CSV rows."""

from __future__ import annotations

import argparse
import json
import sys
import time
import urllib.error
import urllib.request
from datetime import datetime, timezone
from pathlib import Path


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--board", default="http://wolbox.local")
    parser.add_argument("--key-file", default="~/.wolbox/api_key")
    parser.add_argument("--interval", type=float, default=60.0)
    parser.add_argument("--log", default="~/.wolbox/soak.csv")
    args = parser.parse_args()

    key = Path(args.key_file).expanduser().read_text(encoding="utf-8").strip()
    log = Path(args.log).expanduser()
    log.parent.mkdir(parents=True, exist_ok=True)
    if not log.exists():
        log.write_text(
            "timestamp,uptime_s,heap_free,wifi,ip,rssi,telegram,worker,error\n",
            encoding="utf-8",
        )

    while True:
        stamp = datetime.now(timezone.utc).isoformat(timespec="seconds")
        error = ""
        row = ["", "", "", "", "", "", "", "", ""]
        try:
            request = urllib.request.Request(args.board.rstrip("/") + "/api/v1/status")
            request.add_header("Authorization", "Bearer " + key)
            with urllib.request.urlopen(request, timeout=10) as response:
                status = json.loads(response.read())
            wifi = status.get("wifi", {})
            channels = status.get("channels", {})
            row = [
                stamp,
                status.get("uptime_s", ""),
                status.get("heap_free", ""),
                "1" if wifi.get("connected") else "0",
                wifi.get("ip", ""),
                wifi.get("rssi", ""),
                channels.get("telegram", ""),
                channels.get("worker", ""),
                "",
            ]
        except (urllib.error.URLError, TimeoutError, ValueError) as exc:
            error = type(exc).__name__
            row[0] = stamp
            row[8] = error
        with log.open("a", encoding="utf-8") as handle:
            handle.write(",".join(str(value) for value in row) + "\n")
        time.sleep(args.interval)


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except KeyboardInterrupt:
        sys.exit(0)
