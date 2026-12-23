#!/usr/bin/env python3
"""Monster Hunter Rise v2228224 LAN build checks; no game files or network."""

import importlib.util
import json
import os
from pathlib import Path
import tempfile


HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]

spec = importlib.util.spec_from_file_location("lan_patch", HERE / "patch.py")
patch = importlib.util.module_from_spec(spec)
spec.loader.exec_module(patch)

os.environ["DM_GAME"] = "0100559011740000"
os.environ["S2M_LAN_NEXTENDO"] = "0"
os.environ.pop("S2M_LAN_PROFILE_DIR", None)
game = patch.lan_game()
assert game == {
    "title": "0100559011740000",
    "name": "Monster Hunter Rise",
    "ssid": "Monster Hunter Rise LAN",
    "match_names": "monster hunter rise,mhr,怪物猎人：崛起,怪物猎人崛起,崛起",
    "build_family": "nxnative-v2228224-lan",
    "eglantine_id": "72151671294394368",
    "nextendo": False,
    "profile": "",
}

os.environ["DM_GAME"] = "0100B04011742000"
game_official = patch.lan_game()
assert game_official["title"] == "0100B04011742000"
assert game_official["eglantine_id"] == "72251383255146496"

manifest = json.loads((ROOT / "games/monster-hunter-rise/game.json").read_text())
builds = {b["id"]: b for b in manifest["builds"]}
assert set(builds) == {"nxnative", "nxnative-lan"}
offline = builds["nxnative"]
lan = builds["nxnative-lan"]
assert lan["lan_only"] is True
assert lan["language"] == "zh-Hans"
assert lan["app_name"] == "怪物猎人：崛起 联机版"
assert lan["bundle_id"] == "org.nxnative.0100b04011742000.lan"
assert lan["shader_list"] == offline["shader_list"] == "shader_list.tsv"
assert lan["versions"] == offline["versions"] == ["v2228224"]
assert {"DM_FOCUS_KEEP=1", "DM_NETWORK=off", "DM_LANG=zh-Hans"} <= set(lan["switches"])
assert lan["engine"] == offline["engine"]

hermit = (ROOT / "hermit.py").read_text()
assert "'0100B04011742000': {'nxnative-lan'}" in hermit
assert "'S2M_LAN_EGLANTINE_GAME_ID': '72251383255146496'" in hermit
assert "--lan builds do not bundle cheats" not in hermit

# The nxnative-lan engine directory is shared by Smash and Monster Hunter Rise.
# Repatching it for MHR must update the existing Info.plist identity fields,
# not leave Smash's identity in pack_app.py.
with tempfile.TemporaryDirectory() as directory:
    nx = Path(directory)
    path = nx / "dm/mac/pack_app.py"
    path.parent.mkdir(parents=True)
    path.write_text(
        "def info_plist(a, minos, icon):\n"
        "    p = {\n"
        "         'DMLanUI': '1', 'DMLobbyURL': 'https://api.ynet-fun.xyz/lobby',\n"
        "         'DMLanLicenseURL': 'https://auth.gamex.de5.net',\n"
        "         'DMBuildFamily': 'nxnative-v2031616-lan',\n"
        "         'DMReleaseID': os.environ.get('S2M_RELEASE_ID', 'nxnative-v2031616-lan'),\n"
        "         'DMGameName': 'Super Smash Bros. Ultimate',\n"
        "         'DMGameSSID': 'Super Smash Bros. Ultimate LAN',\n"
        "         'DMGameMatchNames': 'super smash bros ultimate,ssbu',\n"
        "         'DMEGlantineGameID': os.environ.get('S2M_LAN_EGLANTINE_GAME_ID', '72174692027785216'),\n"
        "         'NSLocalNetworkUsageDescription': 'old',\n"
        "         'NSBluetoothAlwaysUsageDescription': 'bluetooth',\n"
        "    }\n"
    )
    os.environ["DM_GAME"] = "0100559011740000"
    saved = (
        patch.patch_pack_launcher,
        patch.patch_pack_policy,
        patch.patch_launcher_alert,
        patch.patch_launcher_auth_env,
    )
    patch.patch_pack_launcher = lambda _: None
    patch.patch_pack_policy = lambda _: None
    patch.patch_launcher_alert = lambda _: None
    patch.patch_launcher_auth_env = lambda _: None
    try:
        patch.patch_pack_app(nx)
    finally:
        (
            patch.patch_pack_launcher,
            patch.patch_pack_policy,
            patch.patch_launcher_alert,
            patch.patch_launcher_auth_env,
        ) = saved
    updated = path.read_text()
    assert "'DMBuildFamily': 'nxnative-v2228224-lan'" in updated
    assert "'DMGameName': 'Monster Hunter Rise'" in updated
    assert "'DMGameSSID': 'Monster Hunter Rise LAN'" in updated
    assert (
        "os.environ.get('S2M_LAN_EGLANTINE_GAME_ID', '72151671294394368')"
        in updated
    )
    assert "Super Smash Bros. Ultimate" not in updated
    assert "Monster Hunter Rise游戏" in updated

print("ok monster hunter LAN config")
