#!/usr/bin/env python3
"""Splatoon 3 v2883584 LAN build checks; no game files or network."""

import hashlib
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

os.environ["DM_GAME"] = "0100C2500FC20000"
os.environ["S2M_LAN_NEXTENDO"] = "0"
os.environ.pop("S2M_LAN_PROFILE_DIR", None)

game = patch.lan_game()
assert game == {
    "title": "0100C2500FC20000",
    "name": "Splatoon 3",
    "ssid": "Splatoon 3 LAN",
    "match_names": "splatoon 3,splatoon3,斯普拉顿3,斯普拉遁 3,斯普拉遁3",
    "build_family": "nxnative-v2883584-lan",
    "eglantine_id": "72271243155472384",
    "nextendo": False,
    "profile": "",
}

manifest = json.loads((ROOT / "games/splatoon-3/game.json").read_text())
builds = {b["id"]: b for b in manifest["builds"]}
assert set(builds) == {"nxnative", "nxnative-lan"}
offline = builds["nxnative"]
lan = builds["nxnative-lan"]
assert not offline.get("lan_only")
assert "v2883584" in offline["versions"]
assert lan["lan_only"] is True
assert lan["language"] == "zh-Hans"
assert lan["app_name"] == "斯普拉遁 3 联机版"
assert lan["bundle_id"] == "org.nxnative.0100c2500fc20000.lan"
assert lan["shader_list"] == offline["shader_list"] == "shader_list.tsv"
assert lan["versions"] == ["v2883584"]
assert lan["version_names"] == {"v2883584": "12.0.1"}
assert {"DM_FOCUS_KEEP=1", "DM_NETWORK=off", "DM_LANG=zh-Hans"} <= set(lan["switches"])
assert lan["engine"]["kind"] == offline["engine"]["kind"] == "nxnative"

commit = lan["engine"]["commit"]
release = "lan-" + hashlib.sha256(
    f"{commit}:nxnative-lan:0100C2500FC20000:lan-v1".encode()
).hexdigest()[:12]
assert release == "lan-ec2994023ef0"

hermit = (ROOT / "hermit.py").read_text()
assert "'0100C2500FC20000': {'nxnative-lan'}" in hermit
assert "'S2M_LAN_GAME_NAME': 'Splatoon 3'" in hermit
assert "'S2M_LAN_GAME_SSID': 'Splatoon 3 LAN'" in hermit
assert "'S2M_LAN_GAME_MATCH_NAMES': 'splatoon 3,splatoon3,斯普拉顿3,斯普拉遁 3,斯普拉遁3'" in hermit
assert "'S2M_LAN_BUILD_FAMILY': 'nxnative-v2883584-lan'" in hermit
assert "'S2M_LAN_EGLANTINE_GAME_ID': '72271243155472384'" in hermit

launcher = (HERE.parent / "s2m_launcher.swift").read_text()
assert 'ProcessInfo.processInfo.environment["S2M_LAN_NEXTENDO"] == "1"' in launcher
assert 'allCases.filter { $0 != .nextendo || s2mNextendoRuntimeReady }' in launcher

migration = (
    HERE / "cloudflare/auth/migrations/0008-splatoon-3-lan.sql"
).read_text()
assert "0100C2500FC20000" in migration
assert "Splatoon 3" in migration
assert "nextendo-v1" not in migration
schema = (HERE / "cloudflare/auth/schema.sql").read_text()
assert "0100C2500FC20000" in schema
assert "Splatoon 3" in schema

run_single = (HERE / "run_single_mac.py").read_text()
assert '"0100C2500FC20000": {' in run_single
assert '"family": "nxnative-v2883584-lan"' in run_single
assert '"eglantine_id": "72271243155472384"' in run_single

lan_patch = (HERE / "patch.py").read_text()
assert "dm_net_enabled() || dm_lan_enabled()" in lan_patch
assert "LAN play-history hooks enabled" in lan_patch

engine_patch_spec = importlib.util.spec_from_file_location(
    "engine_patch", ROOT / "tools/engine/patch.py"
)
engine_patch = importlib.util.module_from_spec(engine_patch_spec)
engine_patch_spec.loader.exec_module(engine_patch)
with tempfile.TemporaryDirectory() as directory:
    root = Path(directory)
    hid = root / "dm/host/hle_hid_sv.c"
    hid.parent.mkdir(parents=True)
    hid.write_text(
        "enum {\n"
        "    HID_CMD_STOP_JCMS = 0xc29,   // 3113\n"
        "};\n"
        "static Result hid_server_answer(sf_req *r) {\n"
        "    switch (r->cmd) {\n"
        "    default:\n"
        "        return 0xf601u;\n"
        "    }\n"
        "}\n"
    )
    engine_patch.hid_service(root)
    patched = hid.read_text()
    assert "HID_CMD_IS_USB_FULL_KEY_CONTROLLER_ENABLED = 400" in patched
    assert "r->out[0] = 0;" in patched
    assert "r->out_len = 1;" in patched
    engine_patch.hid_service(root)
    assert hid.read_text() == patched

print("ok Splatoon 3 LAN config")
