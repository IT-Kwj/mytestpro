#!/usr/bin/env python3
"""Launch two isolated LAN instances of a supported game on one Mac."""

from __future__ import annotations

import argparse
import json
import os
from pathlib import Path
import shutil
import subprocess
import time


ROOT = Path(__file__).resolve().parents[3]
TITLES = {
    "0400C3F00006E000": {
        "app": ROOT / "work" / "Mario Kart World LAN 1.8.0.app",
        "data": Path.home() / "Library/Application Support/nxnative/0400C3F00006E000",
        "test": ROOT / "work" / "lan-single-mac",
        "name": "Mario Kart World",
        "ssid": "Mario Kart World LAN",
        "family": "no-lag-kart-1.8.0-lan",
        "eglantine_id": "288445811711729664",
    },
    "0400380020056000": {
        "app": ROOT / "work" / "斯普拉遁 涂击队 联机版.app",
        "data": Path.home() / "Library/Application Support/nxnative/0400380020056000",
        "test": ROOT / "work" / "lan-single-mac-raiders",
        "name": "Splatoon Raiders",
        "ssid": "Splatoon Raiders LAN",
        "matches": "splatoon raiders,涂击队",
        "family": "nxnative-v65536-lan",
        "eglantine_id": "288291949340090368",
    },
    "01006A800016E000": {
        "app": ROOT / "work" / "任天堂明星大乱斗 特别版 联机版.app",
        "data": Path.home() / "Library/Application Support/nxnative/01006A800016E000",
        "test": ROOT / "work" / "lan-single-mac-smash",
        "name": "Super Smash Bros. Ultimate",
        "ssid": "Super Smash Bros. Ultimate LAN",
        "matches": "super smash bros ultimate,ssbu,大乱斗,任天堂明星大乱斗",
        "family": "nxnative-v2031616-lan",
        "eglantine_id": "72174692027785216",
    },
    "0100559011740000": {
        "app": ROOT / "work" / "怪物猎人：崛起 联机版.app",
        "data": Path.home() / "Library/Application Support/nxnative/0100559011740000",
        "test": ROOT / "work" / "lan-single-mac-mhr",
        "name": "Monster Hunter Rise",
        "ssid": "Monster Hunter Rise LAN",
        "matches": "monster hunter rise,mhr,怪物猎人：崛起,怪物猎人崛起,崛起",
        "family": "nxnative-v2228224-lan",
        "eglantine_id": "72151671294394368",
    },
    "0100C2500FC20000": {
        "app": ROOT / "work" / "斯普拉遁 3 联机版.app",
        "data": Path.home() / "Library/Application Support/nxnative/0100C2500FC20000",
        "test": ROOT / "work" / "lan-single-mac-splatoon3",
        "name": "Splatoon 3",
        "ssid": "Splatoon 3 LAN",
        "matches": "splatoon 3,splatoon3,斯普拉顿3,斯普拉遁 3,斯普拉遁3",
        "family": "nxnative-v2883584-lan",
        "eglantine_id": "72271243155472384",
    },
    "0100152000022000": {
        "app": ROOT / "work" / "马里奥赛车8 联机版.app",
        "data": Path.home() / "Library/Application Support/nxnative/0100152000022000",
        "test": ROOT / "work" / "lan-single-mac-mk8",
        "name": "Mario Kart 8 Deluxe",
        "ssid": "Mario Kart 8 Deluxe LAN",
        "matches": "mario kart 8 deluxe,mario kart 8,mk8dx,mk8,马里奥赛车8,马里奥赛车8 豪华版,马车8",
        "family": "nxnative-v1507328-lan",
        "eglantine_id": "72080821221203968",
    },
}


def clone_tree(source: Path, destination: Path) -> None:
    if not source.is_dir():
        return
    if destination.exists():
        if not destination.is_dir() or any(destination.iterdir()):
            return
        destination.rmdir()
    destination.parent.mkdir(parents=True, exist_ok=True)
    result = subprocess.run(["cp", "-cR", str(source), str(destination)], check=False)
    if result.returncode:
        shutil.copytree(source, destination)


def copy_file(source: Path, destination: Path) -> None:
    if destination.exists() or not source.is_file():
        return
    destination.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy2(source, destination)


def instance_dirs(index: int, fresh: bool, config: dict) -> tuple[Path, Path, Path]:
    root = config["test"] / ("a" if index == 0 else "b")
    if fresh and root.exists():
        shutil.rmtree(root)
    save = root / "save"
    temp = root / "temp"
    root.mkdir(parents=True, exist_ok=True)
    temp.mkdir(parents=True, exist_ok=True)
    clone_tree(config["data"] / "save", save)
    save.mkdir(parents=True, exist_ok=True)
    clone_tree(config["data"] / "pso_archive", root / "pso_archive")
    copy_file(config["data"] / "pso_user.tsv", root / "pso_user.tsv")
    return root, save, temp


def start_session(app: Path, title_id: str, config: dict) -> str:
    existing = os.environ.get("DM_LAN_SESSION")
    if existing:
        return existing
    host = app / "Contents" / "MacOS" / "dmhost"
    api = os.environ.get("DM_LAN_AUTH_URL") or "https://auth.gamex.de5.net"
    result = subprocess.run(
        [str(host), "--lan-auth-start", api, title_id, config["family"]],
        capture_output=True, text=True)
    try:
        reply = json.loads(result.stdout)
    except (TypeError, ValueError):
        raise SystemExit("LAN authorization did not return valid JSON")
    if result.returncode or not reply.get("active") or not reply.get("token"):
        raise SystemExit(f"LAN authorization is not active: {reply.get('message') or 'unknown error'}")
    return reply["token"]


def launch(app: Path, title_id: str, config: dict, index: int, fresh: bool, trace: bool,
           eglantine_host: str | None, eglantine_port: int, password: str, session: str) -> None:
    root, save, temp = instance_dirs(index, fresh, config)
    env = {
        "DM_LAUNCHER": "0",
        "DM_LDN": "1",
        "DM_GAME_ID": title_id,
        "DM_LAN_AUTH_URL": "https://auth.gamex.de5.net",
        "DM_LAN_BUILD_FAMILY": config["family"],
        "DM_LAN_GAME_NAME": config["name"],
        "DM_LAN_GAME_SSID": config["ssid"],
        "DM_LAN_GAME_MATCH_NAMES": config.get("matches", config["name"].lower()),
        "DM_EGLANTINE_GAME_ID": config["eglantine_id"],
        "DM_ROOT": str(root),
        "DM_SAVE": str(save),
        "DM_TEMP": str(temp),
        "DM_PSO_USER": str(root / "pso_user.tsv"),
        "DM_PSO_ARCHIVE": str(root / "pso_archive"),
        "DM_FOCUS_KEEP": "1",
        "DM_FULLSCREEN": "0",
        "DM_AUDIO": "1" if index == 0 else "0",
    }
    if eglantine_host:
        env.update({
            "DM_LAN_INSTANCE": str(index),
            "DM_LAN_MODE": "eglantine",
            "DM_EGLANTINE_HOST": eglantine_host,
            "DM_EGLANTINE_PORT": str(eglantine_port),
            "DM_EGLANTINE_PASSWORD": password,
            "DM_EGLANTINE_NICKNAME": "IT_K" if index == 0 else f"IT_K-{index + 1}",
            "DM_NICK": "IT_K" if index == 0 else f"IT_K-{index + 1}",
        })
    else:
        env.update({
            "DM_LAN_INSTANCE": str(index),
            "DM_LAN_MODE": "lan",
        })
    env["DM_LAN_SESSION"] = session
    if trace:
        env["DM_LDN_TRACE"] = "1"
        env["DM_IMPORTS"] = "1"
        env["DM_HLECOUNT"] = str(root / "hlecount-%d.tsv")
    command = ["open", "-n", "-a", str(app)]
    for key, value in env.items():
        command.extend(["--env", f"{key}={value}"])
    command.extend(["--args", "--no-launcher", "-window.show", "NO"])
    subprocess.run(command, check=True)
    print(f"instance {index}: {root}")


def stop(app: Path) -> int:
    executable = app / "Contents" / "MacOS" / "nxnative"
    result = subprocess.run(["pkill", "-TERM", "-f", str(executable)], check=False)
    return 0 if result.returncode in (0, 1) else result.returncode


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--title-id", choices=sorted(TITLES),
                        default="0400C3F00006E000")
    parser.add_argument("--app", type=Path)
    parser.add_argument("--fresh", action="store_true", help="replace the two test save folders")
    parser.add_argument("--no-trace", action="store_true", help="turn off LAN packet traces")
    parser.add_argument("--eglantine-host", help="test both instances in this Eglantine room IP")
    parser.add_argument("--eglantine-port", type=int, default=24872,
                        help="Eglantine room port (default 24872)")
    parser.add_argument("--eglantine-password", default="", help="Eglantine room password")
    parser.add_argument("--stop", action="store_true", help="stop both test instances")
    args = parser.parse_args()
    config = TITLES[args.title_id]
    app = (args.app or config["app"]).resolve()
    if not (app / "Contents" / "MacOS" / "nxnative").is_file():
        parser.error(f"not a packed game app: {app}")
    if args.stop:
        return stop(app)
    if args.eglantine_host and not 0 < args.eglantine_port <= 65535:
        parser.error("--eglantine-port must be 1...65535")
    session = start_session(app, args.title_id, config)
    launch(app, args.title_id, config, 0, args.fresh, not args.no_trace,
           args.eglantine_host, args.eglantine_port, args.eglantine_password, session)
    time.sleep(2)
    launch(app, args.title_id, config, 1, args.fresh, not args.no_trace,
           args.eglantine_host, args.eglantine_port, args.eglantine_password, session)
    print(f"logs: ~/Library/Logs/nxnative/{args.title_id}.log and .prev.log")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
