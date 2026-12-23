#!/usr/bin/env python3
"""Small local Nextendo contract server for account and network development."""

from __future__ import annotations

import argparse
import json
import ssl
import threading
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import parse_qs, urlencode, urlsplit


FAKE_CA = """-----BEGIN CERTIFICATE-----
MIIBfTCCASOgAwIBAgIUfake-nextendo-test-ca-not-a-real-certificate
-----END CERTIFICATE-----
"""


class FakeNextendo:
    def __init__(
        self,
        host: str = "127.0.0.1",
        port: int = 0,
        *,
        server_host: str = "127.0.0.1",
        nat_host: str = "127.0.0.1",
        allow_online: bool = True,
        ca_pem: str = FAKE_CA,
    ) -> None:
        self.server_host = server_host
        self.nat_host = nat_host
        self.allow_online = allow_online
        self.ca_pem = ca_pem
        self.httpd = ThreadingHTTPServer((host, port), self._handler())
        self.thread: threading.Thread | None = None

    @property
    def port(self) -> int:
        return int(self.httpd.server_address[1])

    @property
    def origin(self) -> str:
        return f"http://127.0.0.1:{self.port}"

    def start(self) -> "FakeNextendo":
        self.thread = threading.Thread(target=self.httpd.serve_forever, daemon=True)
        self.thread.start()
        return self

    def stop(self) -> None:
        self.httpd.shutdown()
        self.httpd.server_close()
        if self.thread:
            self.thread.join(timeout=2)

    def _handler(self):
        owner = self

        class Handler(BaseHTTPRequestHandler):
            server_version = "FakeNextendo/1"

            def log_message(self, format, *args):
                return

            def _json(self, status: int, value: dict):
                body = json.dumps(value, separators=(",", ":")).encode()
                self.send_response(status)
                self.send_header("content-type", "application/json")
                self.send_header("content-length", str(len(body)))
                self.end_headers()
                self.wfile.write(body)

            def _body(self) -> bytes:
                length = int(self.headers.get("content-length", "0"))
                return self.rfile.read(length) if length else b""

            def _form(self) -> dict[str, str]:
                parsed = parse_qs(self._body().decode(), keep_blank_values=True)
                return {key: values[-1] for key, values in parsed.items() if values}

            def _authorized(self, prefix: str | None = None) -> bool:
                value = self.headers.get("authorization", "")
                if not value.startswith("Bearer "):
                    return False
                token = value[7:]
                return token.startswith(prefix) if prefix else bool(token)

            def do_GET(self):
                url = urlsplit(self.path)
                if url.path == "/health":
                    self._json(200, {"ok": True})
                    return
                if url.path == "/api/oauth/authorize":
                    query = parse_qs(url.query)
                    redirect = (query.get("redirect_uri") or [""])[-1]
                    state = (query.get("state") or [""])[-1]
                    if not redirect.startswith("http://127.0.0.1:"):
                        self._json(400, {"error": "invalid redirect"})
                        return
                    separator = "&" if "?" in redirect else "?"
                    self.send_response(302)
                    self.send_header(
                        "location",
                        redirect + separator + urlencode({"code": "fake-code", "state": state}),
                    )
                    self.end_headers()
                    return
                if url.path == "/api/oauth/userinfo":
                    if not self._authorized("fake-access"):
                        self._json(401, {"error": "unauthorized"})
                        return
                    self._json(200, {
                        "pid": 12345,
                        "username": "HermitTest",
                        "display_name": "Hermit Test",
                        "friend_code": "SW-0000-0000-0001",
                        "npln_account_id": "0123456789abcdef",
                    })
                    return
                if url.path == "/api/me":
                    if not self._authorized("fake-access"):
                        self._json(401, {"error": "unauthorized"})
                        return
                    self._json(200, {
                        "pid": 12345,
                        "username": "HermitTest",
                        "friend_code": "SW-0000-0000-0001",
                        "nsa": "0123456789abcdef",
                        "account": {"nsa": "0123456789abcdef"},
                    })
                    return
                if url.path == "/api/developers/network-config":
                    if not self._authorized("fake-access"):
                        self._json(401, {"error": "unauthorized"})
                        return
                    self._json(200, {
                        "server_host": owner.server_host,
                        "nat_host": owner.nat_host,
                        "npln": {"endpoint": owner.server_host},
                        "ca_pem": owner.ca_pem,
                    })
                    return
                if url.path == "/api/online-status":
                    if not self._authorized("nx2"):
                        self._json(401, {"error": "unauthorized"})
                        return
                    self._json(200, {
                        "allow": owner.allow_online,
                        "reason": "" if owner.allow_online else "disabled",
                    })
                    return
                if url.path == "/api/online-counts":
                    self._json(200, {
                        "counts": {"0400C3F00006E000": 7},
                        "noms": {"0400C3F00006E000": "Mario Kart World"},
                        "jeux": [{
                            "nom": "Mario Kart World",
                            "titres": ["0400C3F00006E000"],
                            "joueurs": 7,
                        }],
                    })
                    return
                if url.path == "/api/status/live":
                    if not self._authorized("fake-access"):
                        self._json(401, {"error": "unauthorized"})
                        return
                    self._json(200, {
                        "games": [{
                            "titles": ["0400c3f00006e000"],
                            "players": [{}, {}],
                            "lobbies": [{
                                "count": 3,
                                "kind": "mkw-race",
                                "max": 24,
                                "mode": "Race",
                                "players": [{}, {}, {}],
                                "state": "open",
                            }],
                        }],
                    })
                    return
                self._json(404, {"error": "not found"})

            def do_POST(self):
                url = urlsplit(self.path)
                if url.path == "/api/oauth/token":
                    form = self._form()
                    grant = form.get("grant_type")
                    if grant == "authorization_code":
                        if form.get("code") != "fake-code" or not form.get("code_verifier"):
                            self._json(400, {"error": "invalid grant"})
                            return
                    elif grant != "refresh_token":
                        self._json(400, {"error": "unsupported grant"})
                        return
                    self._json(200, {
                        "access_token": "fake-access-token",
                        "refresh_token": "fake-refresh-token",
                        "expires_in": 3600,
                        "scope": "identity friends presence game.matchmaking",
                    })
                    return
                if url.path == "/api/nex-token":
                    if not self._authorized("fake-access"):
                        self._json(401, {"error": "unauthorized"})
                        return
                    self._json(200, {
                        "nex_token": "nx2-fake-game-token",
                        "pid": 12345,
                        "username": "HermitTest",
                        "friend_code": "SW-0000-0000-0001",
                        "npln_account_id": "0123456789abcdef",
                        "expires_in": 86400,
                    })
                    return
                if url.path == "/api/oauth/revoke":
                    self._json(200, {"ok": True})
                    return
                self._json(404, {"error": "not found"})

        return Handler


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", type=int, default=0)
    parser.add_argument("--server-host", default="127.0.0.1")
    parser.add_argument("--nat-host", default="127.0.0.1")
    parser.add_argument("--refuse-online", action="store_true")
    parser.add_argument("--print-port", action="store_true")
    args = parser.parse_args()
    server = FakeNextendo(
        port=args.port,
        server_host=args.server_host,
        nat_host=args.nat_host,
        allow_online=not args.refuse_online,
    )
    if args.print_port:
        print(server.port, flush=True)
    try:
        server.httpd.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        server.httpd.server_close()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
