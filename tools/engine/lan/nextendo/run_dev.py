#!/usr/bin/env python3
"""Launch the Nextendo development app with an isolated save and trace log."""

from __future__ import annotations

import argparse
import json
import os
import plistlib
import shutil
import socket
import subprocess
import time
from pathlib import Path


ROOT = Path(__file__).resolve().parents[4]
TITLE_ID = "0400C3F00006E000"
NEXTENDO_ORIGIN = "https://nextendo.network"
DEFAULT_APP = ROOT / "work/nextendo-dev/Mario Kart World Nextendo Dev.app"
DEFAULT_ROOT = ROOT / "work/nextendo-dev/root"
FORMAL_ROOT = Path.home() / "Library/Application Support/nxnative" / TITLE_ID


def clone_tree(source: Path, destination: Path) -> None:
    destination.parent.mkdir(parents=True, exist_ok=True)
    if destination.exists():
        return
    if not source.is_dir():
        destination.mkdir(parents=True)
        return
    subprocess.run(
        ["/bin/cp", "-cR", str(source), str(destination)],
        check=True,
        capture_output=True,
    )


def resolved_ipv4(host: str) -> str:
    if not host:
        return ""
    try:
        return socket.gethostbyname(host)
    except OSError:
        return host


def load_cached_reply(path: Path) -> dict:
    try:
        reply = json.loads(path.read_text(encoding="utf-8"))
    except (OSError, ValueError):
        return {}
    if not isinstance(reply, dict):
        return {}
    expires_at = reply.get("expires_at")
    if not isinstance(expires_at, (int, float)):
        return {}
    if expires_at <= time.time() + 120:
        return {}
    return reply


def save_private_reply(path: Path, reply: dict) -> None:
    path.write_text(json.dumps(reply, separators=(",", ":")), encoding="utf-8")
    path.chmod(0o600)


def run_host_json(command: list[str], environment: dict[str, str]) -> dict:
    result = subprocess.run(
        command,
        env=environment,
        capture_output=True,
        text=True,
        check=False,
    )
    if result.returncode != 0:
        return {}
    try:
        reply = json.loads(result.stdout)
    except json.JSONDecodeError:
        return {}
    return reply if isinstance(reply, dict) else {}


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--app", type=Path, default=DEFAULT_APP)
    parser.add_argument("--root", type=Path, default=DEFAULT_ROOT)
    parser.add_argument("--fresh-save", action="store_true")
    args = parser.parse_args()
    app = args.app.expanduser().resolve()
    root = args.root.expanduser().resolve()
    if not app.is_dir():
        parser.error(f"development app not found: {app}")
    root.mkdir(parents=True, exist_ok=True)
    if args.fresh_save:
        shutil.rmtree(root / "save", ignore_errors=True)
        (root / "save").mkdir(parents=True, exist_ok=True)
    else:
        clone_tree(FORMAL_ROOT / "save", root / "save")
    (root / "temp").mkdir(exist_ok=True)
    # The retail RomFS has no _npln:/npln_config.json. NPLN expects the
    # mounted _npln volume to provide it; an empty object is enough for the
    # first auth request. Keep this in the isolated development root.
    overlay = root / "overlay"
    config = overlay / "npln_config.json"
    config.parent.mkdir(parents=True, exist_ok=True)
    config.write_text("{}\n", encoding="utf-8")
    control = root / "ctl.txt"
    control.write_text("", encoding="utf-8")
    stdout = root / "launcher.stdout.log"
    stderr = root / "launcher.stderr.log"
    environment = os.environ.copy()
    environment.update({
        "DM_ROOT": str(root),
        "DM_ROMFS_OVERLAY": str(overlay),
        "DM_SAVE": str(root / "save"),
        "DM_TEMP": str(root / "temp"),
        "DM_CTL": str(control),
        "DM_IMPORTS": "1",
        "DM_LDN_TRACE": "1",
        "DM_NEXTENDO_TRACE": "1",
        "DM_NEXTENDO_NPLN_DELAY_MS": "0",
        "DM_GAME_ENV": (
            "GRPC_NOT_USE_SYSTEM_SSL_ROOTS=1 "
            "GRPC_DEFAULT_SSL_ROOTS_FILE_PATH=_npln:/nextendo-ca.pem"
        ),
        "DM_LAUNCHER": "0",
    })
    info = plistlib.loads((app / "Contents/Info.plist").read_bytes())
    license_url = info.get("DMLanLicenseURL", "")
    build_family = info.get("DMBuildFamily", "")
    auth_cache = root / "lan-auth-session.json"
    auth_reply = load_cached_reply(auth_cache)
    for attempt in range(3):
        if auth_reply.get("active") and auth_reply.get("token"):
            break
        auth_reply = run_host_json(
            [
                str(app / "Contents/MacOS/dmhost"),
                "--lan-auth-start",
                str(license_url),
                TITLE_ID,
                str(build_family),
            ],
            environment,
        )
        if auth_reply.get("active") and auth_reply.get("token"):
            save_private_reply(auth_cache, auth_reply)
            break
        if attempt < 2:
            time.sleep(2)
    session_token = auth_reply.get("token", "")
    authorized = bool(auth_reply.get("active") and session_token)
    if authorized:
        environment.update({
            "DM_LAN_SESSION": session_token,
            "DM_LAN_AUTH_URL": str(license_url),
            "DM_GAME_ID": TITLE_ID,
            "DM_LAN_BUILD_FAMILY": str(build_family),
        })
    else:
        print(f"LAN authorization failed: {auth_reply.get('message', 'no valid reply')}")
    client_id = info.get("DMNextendoClientID", "")
    nextendo_ready = False
    if client_id:
        nextendo_cache = root / "nextendo-session.json"
        reply = load_cached_reply(nextendo_cache)
        for attempt in range(3):
            if reply.get("state") == "ready" and reply.get("nex_token"):
                break
            reply = run_host_json(
                [
                    str(app / "Contents/MacOS/dmhost"),
                    "--nextendo-prepare",
                    NEXTENDO_ORIGIN,
                    str(client_id),
                    TITLE_ID,
                    str(root),
                ],
                environment,
            )
            if reply.get("state") == "ready" and reply.get("nex_token"):
                save_private_reply(nextendo_cache, reply)
                break
            if attempt < 2:
                time.sleep(2)
        if reply.get("state") == "ready" and reply.get("nex_token"):
            ca_file = Path(reply.get("ca_file", "")).expanduser()
            if ca_file.is_file():
                shutil.copyfile(ca_file, overlay / "nextendo-ca.pem")
            environment.update({
                "DM_NEXTENDO": "1",
                "DM_LAN_MODE": "nextendo",
                "DM_NEXTENDO_NEX_TOKEN": reply.get("nex_token", ""),
                "DM_NEXTENDO_SERVER_HOST": (
                    reply.get("server_ip")
                    or resolved_ipv4(reply.get("server_host", ""))
                ),
                "DM_NEXTENDO_NAT_HOST": (
                    reply.get("nat_ip")
                    or resolved_ipv4(reply.get("nat_host", ""))
                ),
                "DM_NEXTENDO_CA_FILE": reply.get("ca_file", ""),
                "DM_NEXTENDO_USERNAME": reply.get("username", ""),
                "DM_NEXTENDO_PID": str(reply.get("pid", "")),
                "DM_NEXTENDO_ACCOUNT_ID": str(reply.get("account", "")),
                "DM_NEXTENDO_GAME_VERSION": info.get(
                    "CFBundleShortVersionString", "1.8.0"),
            })
            nextendo_ready = True
        else:
            print(f"Nextendo prepare failed: {reply.get('message', 'no valid reply')}")
    if not authorized or not nextendo_ready:
        return 1
    with stdout.open("ab") as out, stderr.open("ab") as err:
        subprocess.Popen(
            [str(app / "Contents/MacOS/nxnative")],
            cwd=str(app.parent),
            env=environment,
            stdout=out,
            stderr=err,
            start_new_session=True,
        )
    print(f"app: {app}")
    print(f"root: {root}")
    print(f"stdout: {stdout}")
    print(f"stderr: {stderr}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
