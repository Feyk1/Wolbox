"""Contract smoke test against a live board.

Checks the JSON shapes documented in docs/design/protocol.md. It never writes
configuration, wakes a machine or reboots the board.
"""

from __future__ import annotations

import sys
import unittest
import urllib.error
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from support import BoardClient, board_url, load_key  # noqa: E402


class ApiContractTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        key = load_key()
        if not key:
            raise unittest.SkipTest("no WOLBOX_API_KEY or API key file")
        cls.client = BoardClient(board_url(), key)
        try:
            status, _ = cls.client.request("/api/v1/status")
        except (urllib.error.URLError, TimeoutError, OSError) as error:
            raise unittest.SkipTest(f"board unreachable: {error}") from error
        if status != 200:
            raise unittest.SkipTest(f"board returned HTTP {status}")

    def assert_fields(self, value: dict, fields: dict[str, type]) -> None:
        for name, expected in fields.items():
            self.assertIn(name, value)
            self.assertIsInstance(value[name], expected)

    def test_status_shape(self) -> None:
        status, body = self.client.request("/api/v1/status")
        self.assertEqual(status, 200)
        self.assert_fields(
            body,
            {
                "device_id": str,
                "version": str,
                "uptime_s": int,
                "wifi": dict,
                "heap_free": int,
                "channels": dict,
            },
        )
        self.assert_fields(
            body["wifi"],
            {"connected": bool, "ssid": str, "ip": str, "rssi": int},
        )
        for channel in ("telegram", "worker"):
            self.assertIn(channel, body["channels"])
            self.assertIsInstance(body["channels"][channel], str)

    def test_caps_shape(self) -> None:
        status, body = self.client.request("/api/v1/caps")
        self.assertEqual(status, 200)
        self.assert_fields(
            body,
            {
                "target": str,
                "flash_mb": int,
                "psram": bool,
                "wol": bool,
                "features": list,
                "led": dict,
            },
        )

    def test_devices_shape(self) -> None:
        status, body = self.client.request("/api/v1/devices")
        self.assertEqual(status, 200)
        self.assertIn("devices", body)
        self.assertIsInstance(body["devices"], list)
        for device in body["devices"]:
            self.assert_fields(
                device,
                {"id": str, "name": str, "mac": str, "mode": str},
            )

    def test_transports_shape(self) -> None:
        status, body = self.client.request("/api/v1/transports")
        self.assertEqual(status, 200)
        self.assertIn("transports", body)
        by_id = {item["id"]: item for item in body["transports"]}
        for channel in ("telegram", "worker"):
            self.assertIn(channel, by_id)
            self.assert_fields(
                by_id[channel],
                {"id": str, "enabled": bool, "state": str},
            )

    def test_auth_required(self) -> None:
        status, body = self.client.request("/api/v1/status", auth=False)
        self.assertEqual(status, 401)
        self.assertEqual(body["error"]["code"], "UNAUTHORIZED")


if __name__ == "__main__":
    unittest.main()
