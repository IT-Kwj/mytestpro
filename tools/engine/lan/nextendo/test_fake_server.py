from __future__ import annotations

import json
import unittest
import urllib.error
import urllib.parse
import urllib.request

from fake_server import FakeNextendo


class FakeNextendoTest(unittest.TestCase):
    def setUp(self):
        self.server = FakeNextendo().start()
        self.origin = self.server.origin

    def tearDown(self):
        self.server.stop()

    def request(self, path, *, data=None, token=None):
        request = urllib.request.Request(self.origin + path, data=data)
        if token:
            request.add_header("Authorization", f"Bearer {token}")
        with urllib.request.urlopen(request, timeout=3) as response:
            return response.status, json.load(response)

    def form(self, data):
        return urllib.parse.urlencode(data).encode()

    def test_contract(self):
        status, health = self.request("/health")
        self.assertEqual(status, 200)
        self.assertTrue(health["ok"])

        status, tokens = self.request(
            "/api/oauth/token",
            data=self.form({
                "grant_type": "authorization_code",
                "code": "fake-code",
                "code_verifier": "test",
            }),
        )
        self.assertEqual(status, 200)
        self.assertTrue(tokens["access_token"].startswith("fake-access"))

        status, profile = self.request(
            "/api/oauth/userinfo", token=tokens["access_token"],
        )
        self.assertEqual(status, 200)
        self.assertEqual(profile["username"], "HermitTest")

        status, me = self.request(
            "/api/me", token=tokens["access_token"],
        )
        self.assertEqual(status, 200)
        self.assertEqual(me["nsa"], "0123456789abcdef")

        status, game = self.request(
            "/api/nex-token", data=b"{}", token=tokens["access_token"],
        )
        self.assertEqual(status, 200)
        self.assertTrue(game["nex_token"].startswith("nx2"))

        status, network = self.request(
            "/api/developers/network-config", token=tokens["access_token"],
        )
        self.assertEqual(status, 200)
        self.assertEqual(network["server_host"], "127.0.0.1")
        self.assertIn("BEGIN CERTIFICATE", network["ca_pem"])

        status, online = self.request(
            "/api/online-status", token=game["nex_token"],
        )
        self.assertEqual(status, 200)
        self.assertTrue(online["allow"])

    def test_refused_account(self):
        self.server.allow_online = False
        status, online = self.request(
            "/api/online-status", token="nx2-fake-game-token",
        )
        self.assertEqual(status, 200)
        self.assertFalse(online["allow"])
        self.assertEqual(online["reason"], "disabled")

        status, counts = self.request("/api/online-counts")
        self.assertEqual(status, 200)
        self.assertEqual(counts["counts"]["0400C3F00006E000"], 7)
        self.assertEqual(counts["jeux"][0]["joueurs"], 7)

        status, live = self.request(
            "/api/status/live", token="fake-access-token",
        )
        self.assertEqual(status, 200)
        lobby = live["games"][0]["lobbies"][0]
        self.assertEqual(lobby["mode"], "Race")
        self.assertEqual(lobby["state"], "open")

    def test_unauthorized(self):
        with self.assertRaises(urllib.error.HTTPError) as caught:
            self.request("/api/oauth/userinfo")
        self.assertEqual(caught.exception.code, 401)


if __name__ == "__main__":
    unittest.main()
