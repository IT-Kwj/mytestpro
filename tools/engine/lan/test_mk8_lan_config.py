#!/usr/bin/env python3
"""Mario Kart 8 Deluxe v1507328 LAN build checks; no game files or network."""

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

os.environ["DM_GAME"] = "0100152000022000"
os.environ["S2M_LAN_NEXTENDO"] = "0"
os.environ.pop("S2M_LAN_PROFILE_DIR", None)

game = patch.lan_game()
assert game == {
    "title": "0100152000022000",
    "name": "Mario Kart 8 Deluxe",
    "ssid": "Mario Kart 8 Deluxe LAN",
    "match_names": "mario kart 8 deluxe,mario kart 8,mk8dx,mk8,马里奥赛车8,马里奥赛车8 豪华版,马车8",
    "build_family": "nxnative-v1507328-lan",
    "eglantine_id": "72080821221203968",
    "nextendo": False,
    "profile": "",
}

manifest = json.loads(
    (ROOT / "games/mario-kart-8-deluxe-0100152000022000/game.json").read_text()
)
builds = {b["id"]: b for b in manifest["builds"]}
assert set(builds) == {"nxnative", "nxnative-lan"}
offline = builds["nxnative"]
lan = builds["nxnative-lan"]
assert not offline.get("lan_only")
assert "v1507328" in offline["versions"]
assert lan["lan_only"] is True
assert lan["language"] == "zh-Hans"
assert manifest["language"] == "zh-Hans"
assert lan["app_name"] == "马里奥赛车8 联机版"
assert lan["bundle_id"] == "org.nxnative.0100152000022000.lan"
assert lan["shader_list"] == offline["shader_list"] == "shader_list.tsv"
assert lan["versions"] == ["v1507328"]
assert lan["version_names"] == {"v1507328": "4.0.1"}
assert {"DM_FOCUS_KEEP=1", "DM_NETWORK=off", "DM_LANG=zh-Hans"} <= set(
    lan["switches"]
)
assert lan["engine"]["kind"] == offline["engine"]["kind"] == "nxnative"

commit = lan["engine"]["commit"]
release = "lan-" + hashlib.sha256(
    f"{commit}:nxnative-lan:0100152000022000:lan-v1".encode()
).hexdigest()[:12]
assert release == "lan-51570d11f6b3"

hermit = (ROOT / "hermit.py").read_text()
assert "'0100152000022000': {'nxnative-lan'}" in hermit
assert "'S2M_LAN_GAME_NAME': 'Mario Kart 8 Deluxe'" in hermit
assert "'S2M_LAN_GAME_SSID': 'Mario Kart 8 Deluxe LAN'" in hermit
assert (
    "'S2M_LAN_GAME_MATCH_NAMES': "
    "'mario kart 8 deluxe,mario kart 8,mk8dx,mk8,马里奥赛车8,马里奥赛车8 豪华版,马车8'"
    in hermit
)
assert "'S2M_LAN_BUILD_FAMILY': 'nxnative-v1507328-lan'" in hermit
assert "'S2M_LAN_EGLANTINE_GAME_ID': '72080821221203968'" in hermit
assert "Mario Kart 8 Deluxe 4.0.1" in hermit

migration = (
    HERE / "cloudflare/auth/migrations/0009-mario-kart-8-deluxe-lan.sql"
).read_text()
assert "0100152000022000" in migration
assert "Mario Kart 8 Deluxe" in migration
assert "nextendo-v1" not in migration
schema = (HERE / "cloudflare/auth/schema.sql").read_text()
assert "0100152000022000" in schema
assert "Mario Kart 8 Deluxe" in schema

run_single = (HERE / "run_single_mac.py").read_text()
assert '"0100152000022000": {' in run_single
assert '"family": "nxnative-v1507328-lan"' in run_single
assert '"eglantine_id": "72080821221203968"' in run_single

lan_patch = (HERE / "patch.py").read_text()
assert "dm_net_enabled() || dm_lan_enabled()" in lan_patch
assert "LAN play-history hooks enabled" in lan_patch

# The pinned SDK 4 nxnative host has no dmsh_chain.h include; the LAN auth
# tool must still attach to main.c without requiring the newer include.
with tempfile.TemporaryDirectory() as directory:
    host = Path(directory) / "dm/host"
    host.mkdir(parents=True)
    main = host / "main.c"
    main.write_text(
        '#include "dm.h"\n'
        "int main(int argc, char **argv) {\n"
        "    return 0;\n"
        "}\n"
    )
    patch.patch_host_auth_tool(host)
    text = main.read_text()
    assert '#include "dm_lan_auth.h"' in text
    assert "static int dm_lan_auth_tool" in text

print("ok Mario Kart 8 Deluxe LAN config")
