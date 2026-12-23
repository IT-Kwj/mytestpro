#!/usr/bin/env python3
"""Check Nextendo TCP and TLS reachability without starting the game."""

from __future__ import annotations

import argparse
import json
import socket
import ssl
from pathlib import Path


def tcp_probe(host: str, port: int, timeout: float) -> None:
    with socket.create_connection((host, port), timeout=timeout):
        return


def tls_probe(host: str, port: int, ca_file: Path | None, timeout: float) -> dict:
    context = ssl.create_default_context(cafile=str(ca_file) if ca_file else None)
    try:
        with socket.create_connection((host, port), timeout=timeout) as raw:
            with context.wrap_socket(raw, server_hostname=host) as tls:
                return {
                    "ok": True,
                    "tls_version": tls.version(),
                    "cipher": tls.cipher()[0] if tls.cipher() else "",
                    "detail": "TLS 证书和主机名验证通过",
                }
    except ssl.SSLCertVerificationError as error:
        return {"ok": False, "error": f"TLS 证书验证失败: {error}"}
    except (OSError, ssl.SSLError) as error:
        return {"ok": False, "error": f"TLS 握手失败: {error}"}


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--host", required=True)
    parser.add_argument("--port", type=int, default=443)
    parser.add_argument("--ca", type=Path, help="pinned Nextendo CA; omitted uses the system trust store")
    parser.add_argument("--timeout", type=float, default=8)
    args = parser.parse_args()
    result = {"host": args.host, "port": args.port, "tcp": False, "tls": False}
    try:
        tcp_probe(args.host, args.port, args.timeout)
        result["tcp"] = True
    except OSError as error:
        result["error"] = f"TCP 连接失败: {error}"
        print(json.dumps(result, ensure_ascii=False))
        return 1
    tls = tls_probe(args.host, args.port, args.ca, args.timeout)
    result["tls"] = bool(tls["ok"])
    if not tls["ok"]:
        result["error"] = tls["error"]
    elif tls.get("detail"):
        result["detail"] = tls["detail"]
    print(json.dumps(result, ensure_ascii=False))
    return 0 if result["tls"] else 1


if __name__ == "__main__":
    raise SystemExit(main())
