"""Shared helpers for board contract and HIL smoke tests."""

from __future__ import annotations

import json
import os
import urllib.error
import urllib.request
from pathlib import Path
from typing import Any

DEFAULT_BOARD = "http://wolbox.local"
DEFAULT_KEY_FILE = "~/.wolbox/api_key"


def board_url() -> str:
    return os.environ.get("WOLBOX_BOARD", DEFAULT_BOARD).rstrip("/")


def load_key() -> str | None:
    key = os.environ.get("WOLBOX_API_KEY", "").strip()
    if key:
        return key
    path = Path(os.environ.get("WOLBOX_API_KEY_FILE", DEFAULT_KEY_FILE)).expanduser()
    if path.is_file():
        return path.read_text(encoding="utf-8").strip()
    return None


class BoardClient:
    def __init__(self, board: str, key: str) -> None:
        self.board = board.rstrip("/")
        self.key = key

    def request(
        self,
        path: str,
        method: str = "GET",
        body: dict[str, Any] | None = None,
        auth: bool = True,
    ) -> tuple[int, Any]:
        data = None
        if body is not None:
            data = json.dumps(body).encode()
        request = urllib.request.Request(self.board + path, data=data, method=method)
        if data is not None:
            request.add_header("Content-Type", "application/json")
        if auth:
            request.add_header("Authorization", "Bearer " + self.key)
        try:
            with urllib.request.urlopen(request, timeout=10) as response:
                raw = response.read()
                status = response.status
        except urllib.error.HTTPError as error:
            raw = error.read()
            status = error.code
        if not raw:
            return status, None
        try:
            return status, json.loads(raw)
        except json.JSONDecodeError:
            return status, raw.decode("utf-8", errors="replace")

    def text(self, path: str) -> tuple[int, str]:
        request = urllib.request.Request(self.board + path)
        try:
            with urllib.request.urlopen(request, timeout=10) as response:
                return response.status, response.read().decode("utf-8", errors="replace")
        except urllib.error.HTTPError as error:
            return error.code, error.read().decode("utf-8", errors="replace")
