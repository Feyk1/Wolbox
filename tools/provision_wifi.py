#!/usr/bin/env python3
"""Provision Wolbox through the Windows USB WiFi adapter over SSH.

This is a development helper for the bench setup where Windows has a second
WiFi adapter connected to the Wolbox AP and WSL can SSH into Windows.

Required environment:
    WIFI_PASSWORD   password of the 2.4 GHz network (never printed)

Required:
    WIFI_SSID                SSID of the 2.4 GHz network
    WOLBOX_WINDOWS_HOST      Windows host (LAN or Tailscale)
    WOLBOX_WINDOWS_USER      Windows user

Optional:
    WOLBOX_WINDOWS_KEY       default: ~/.ssh/wolbox_windows
    WOLBOX_PORTAL            default: http://192.168.4.1
    WOLBOX_KEY_FILE          default: ~/.wolbox/api_key

The script fetches the PoP from the portal, posts the provisioning request with
a random API key, saves the key with mode 0600 and prints only ok/ip. It
announces the key file path; the key itself is never printed.
"""

from __future__ import annotations

import json
import os
import pathlib
import re
import secrets
import subprocess
import sys

HOST = os.environ.get("WOLBOX_WINDOWS_HOST", "")
USER = os.environ.get("WOLBOX_WINDOWS_USER", "")
KEY = os.path.expanduser(
    os.environ.get("WOLBOX_WINDOWS_KEY", "~/.ssh/wolbox_windows")
)
PORTAL = os.environ.get("WOLBOX_PORTAL", "http://192.168.4.1")
SSID = os.environ.get("WIFI_SSID", "")
KEY_FILE = pathlib.Path(
    os.path.expanduser(os.environ.get("WOLBOX_KEY_FILE", "~/.wolbox/api_key"))
)

if not HOST or not USER or not SSID:
    raise SystemExit(
        "WOLBOX_WINDOWS_HOST, WOLBOX_WINDOWS_USER and WIFI_SSID are required"
    )

SSH = [
    "ssh",
    "-i",
    KEY,
    "-o",
    "StrictHostKeyChecking=no",
    "-o",
    "ConnectTimeout=5",
    f"{USER}@{HOST}",
]


def remote(command: str, stdin: str | None = None) -> subprocess.CompletedProcess:
    return subprocess.run(
        SSH + [command],
        input=stdin,
        capture_output=True,
        text=True,
        check=False,
    )


def main() -> int:
    password = os.environ.get("WIFI_PASSWORD", "")
    if not password:
        print("ERROR: missing WIFI_PASSWORD", file=sys.stderr)
        return 2

    page = remote(f"curl.exe -s -m 5 {PORTAL}/")
    if page.returncode != 0 or not page.stdout:
        print(
            "ERROR: cannot read the portal. Is Windows connected to the "
            "Wolbox AP?",
            file=sys.stderr,
        )
        return 2
    match = re.search(r'class="pop">(\d{6})<', page.stdout)
    if match is None:
        print("ERROR: PoP not found in the portal", file=sys.stderr)
        return 2
    pop = match.group(1)

    api_key = secrets.token_hex(32)
    KEY_FILE.parent.mkdir(mode=0o700, parents=True, exist_ok=True)
    if KEY_FILE.exists():
        print(f"Replacing API key file {KEY_FILE} (mode 0600).", file=sys.stderr)
    else:
        print(f"Saving a new API key to {KEY_FILE} (mode 0600).", file=sys.stderr)
    KEY_FILE.write_text(api_key + "\n", encoding="utf-8")
    KEY_FILE.chmod(0o600)

    body = json.dumps(
        {"ssid": SSID, "password": password, "pop": pop, "api_key": api_key}
    )
    result = remote(
        'curl.exe -s -m 30 -X POST -H "content-type: application/json" '
        f"--data-binary @- {PORTAL}/api/v1/provision",
        stdin=body,
    )
    if result.returncode != 0:
        print("ERROR: SSH/curl failed", file=sys.stderr)
        print(result.stderr[:500], file=sys.stderr)
        return 2

    try:
        data = json.loads(result.stdout)
    except json.JSONDecodeError as exc:
        print(f"ERROR: non-JSON response: {exc}", file=sys.stderr)
        print(result.stdout[:500], file=sys.stderr)
        return 2

    print("ok:", data.get("ok"), "ip:", data.get("ip"))
    if not data.get("ok"):
        print("error:", data.get("error"), file=sys.stderr)
    print("API key saved at", KEY_FILE)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
