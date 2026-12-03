#!/usr/bin/env python3
"""Configures a Wolbox Telegram bot without exposing the token.

Reads the bot token from TELEGRAM_BOT_TOKEN, discovers the chat_id from the
latest pending update (send /start to the bot first), validates the bot with
getMe, and posts the configuration to the board's authenticated API.

The board API key is read from WOLBOX_API_KEY, from --api-key-file, or from a
hidden prompt. A prompted key is kept in memory and is not saved.

The bot token is never printed. The board stores it sealed in NVS.
"""

from __future__ import annotations

import argparse
import getpass
import json
import os
import sys
import urllib.error
import urllib.request
from pathlib import Path

DEFAULT_BOARD = "http://wolbox.local"
DEFAULT_KEY_FILE = "~/.wolbox/api_key"


def telegram(token: str, method: str) -> dict:
    url = f"https://api.telegram.org/bot{token}/{method}"
    try:
        with urllib.request.urlopen(url, timeout=20) as response:
            return json.loads(response.read())
    except urllib.error.HTTPError as error:
        return {"ok": False, "http_status": error.code}
    except (urllib.error.URLError, TimeoutError):
        return {"ok": False, "http_status": 0}


def post_board(board: str, key: str, token: str, chat_id: int) -> tuple[int, str]:
    body = json.dumps({"token": token, "chat_id": str(chat_id)}).encode()
    request = urllib.request.Request(
        f"{board.rstrip('/')}/api/v1/secrets/telegram",
        data=body,
        method="POST",
    )
    request.add_header("Authorization", f"Bearer {key}")
    request.add_header("Content-Type", "application/json")
    try:
        with urllib.request.urlopen(request, timeout=40) as response:
            return response.status, response.read().decode()
    except urllib.error.HTTPError as error:
        return error.code, error.read().decode()


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--board", default=DEFAULT_BOARD)
    parser.add_argument(
        "--api-key-file",
        default=os.environ.get("WOLBOX_API_KEY_FILE", DEFAULT_KEY_FILE),
    )
    args = parser.parse_args()

    token = os.environ.get("TELEGRAM_BOT_TOKEN", "").strip()
    if not token or ":" not in token:
        print("TELEGRAM_BOT_TOKEN is missing or invalid", flush=True)
        return 2
    key = os.environ.get("WOLBOX_API_KEY", "").strip()
    key_source = "WOLBOX_API_KEY environment variable"
    if not key:
        key_path = Path(args.api_key_file).expanduser()
        if key_path.is_file():
            key = key_path.read_text(encoding="utf-8").strip()
            key_source = f"file {key_path}"
    if not key:
        if not sys.stdin.isatty():
            print(
                "Board API key not found. Set WOLBOX_API_KEY or use "
                "--api-key-file.",
                flush=True,
            )
            return 2
        key = getpass.getpass("Board API key (input hidden, not saved): ").strip()
        key_source = "prompt (not saved)"
    if not key:
        print("Board API key is empty", flush=True)
        return 2
    print(f"Board API key: {key_source}", flush=True)

    me = telegram(token, "getMe")
    if not me.get("ok"):
        print("Telegram rejected the token (getMe)", flush=True)
        return 1
    username = me["result"].get("username", "?")
    name = me["result"].get("first_name", "")

    updates = telegram(token, "getUpdates?limit=20")
    if not updates.get("ok"):
        print("Could not read Telegram updates", flush=True)
        return 1
    chat_id = None
    for update in reversed(updates.get("result", [])):
        message = update.get("message") or update.get("edited_message") or {}
        chat = message.get("chat") or {}
        if chat.get("id") is not None:
            chat_id = int(chat["id"])
            break
    if chat_id is None:
        print("No chat found. Send /start to the bot and run again.", flush=True)
        return 1

    status, body = post_board(args.board, key, token, chat_id)
    if status != 200:
        print(f"Board rejected the configuration (HTTP {status}): {body}", flush=True)
        return 1
    print(f"Configured @{username} ({name}) for chat {chat_id}.", flush=True)
    print("Send /status or /devices from that chat to test.", flush=True)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
