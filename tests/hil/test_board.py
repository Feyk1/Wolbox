"""HIL smoke test over the board's LAN API and static UI.

This is the automated part of HIL that does not need serial access. Flashing,
reset and the real wake remain manual.
"""

from __future__ import annotations

import sys
import unittest
import urllib.error
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from support import BoardClient, board_url, load_key  # noqa: E402


class BoardHilTest(unittest.TestCase):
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

    def test_wifi_and_heap(self) -> None:
        status, body = self.client.request("/api/v1/status")
        self.assertEqual(status, 200)
        self.assertTrue(body["wifi"]["connected"])
        self.assertGreaterEqual(body["uptime_s"], 0)
        self.assertGreater(body["heap_free"], 20000)

    def test_channels_are_present(self) -> None:
        status, body = self.client.request("/api/v1/transports")
        self.assertEqual(status, 200)
        by_id = {item["id"]: item for item in body["transports"]}
        for channel in ("telegram", "worker"):
            self.assertTrue(by_id[channel]["enabled"])
            self.assertNotEqual(by_id[channel]["state"], "disabled")

    def test_static_ui(self) -> None:
        status, html = self.client.text("/")
        self.assertEqual(status, 200)
        self.assertIn("<title>Wolbox</title>", html)
        self.assertIn("assets/index-", html)
        asset = html.split("assets/", 1)[1].split('"', 1)[0]
        status, body = self.client.text("/assets/" + asset)
        self.assertEqual(status, 200)
        self.assertIn("Wolbox", body)
        self.assertIn("Cómo crear el bot", body)

    def test_auth_is_enforced(self) -> None:
        status, body = self.client.request("/api/v1/status", auth=False)
        self.assertEqual(status, 401)
        self.assertEqual(body["error"]["code"], "UNAUTHORIZED")


if __name__ == "__main__":
    unittest.main()
