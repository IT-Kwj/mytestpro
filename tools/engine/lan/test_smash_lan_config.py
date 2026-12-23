#!/usr/bin/env python3
"""Super Smash Bros. Ultimate v2031616 LAN build checks; no game files or network."""

import hashlib
import importlib.util
import json
import os
from pathlib import Path
import sys
import tempfile

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]

spec = importlib.util.spec_from_file_location("lan_patch", HERE / "patch.py")
patch = importlib.util.module_from_spec(spec)
spec.loader.exec_module(patch)

os.environ["DM_GAME"] = "01006A800016E000"
os.environ["S2M_LAN_NEXTENDO"] = "0"
os.environ.pop("S2M_LAN_PROFILE_DIR", None)

game = patch.lan_game()
assert game == {
    "title": "01006A800016E000",
    "name": "Super Smash Bros. Ultimate",
    "ssid": "Super Smash Bros. Ultimate LAN",
    "match_names": "super smash bros ultimate,super smash bros.,ssbu,大乱斗,任天堂明星大乱斗",
    "build_family": "nxnative-v2031616-lan",
    "eglantine_id": "72174692027785216",
    "nextendo": False,
    "profile": "",
}

manifest = json.loads((ROOT / "games/super-smash-bros-ultimate/game.json").read_text())
builds = {b["id"]: b for b in manifest["builds"]}
assert set(builds) == {"macnativegames", "nxnative", "nxnative-lan"}
offline = builds["nxnative"]
lan = builds["nxnative-lan"]
assert not offline.get("lan_only")
assert lan["lan_only"] is True
assert lan["language"] == "zh-Hans"
assert lan["app_name"] == "任天堂明星大乱斗 特别版 联机版"
assert lan["bundle_id"] == "org.nxnative.01006a800016e000.lan"
assert lan["shader_list"] == offline["shader_list"] == "shader_list-nxnative.tsv"
assert lan["versions"] == offline["versions"] == ["v2031616"]
assert {"DM_FOCUS_KEEP=1", "DM_NETWORK=off", "DM_LANG=zh-Hans"} <= set(lan["switches"])
assert lan["engine"] == offline["engine"]

commit = lan["engine"]["commit"]
release = "lan-" + hashlib.sha256(
    f"{commit}:nxnative-lan:01006A800016E000:lan-v1".encode()
).hexdigest()[:12]
assert len(release) == 16 and release.startswith("lan-")

sys.path.insert(0, str(ROOT / "tools"))
import shader_list

entries = shader_list.games()["01006A800016E000"]
exact = [g for g in entries if g["engine_id"] == f"nxnative-{commit[:12]}"]
assert len(exact) == 2
assert shader_list.build_for(entries, exact[0]["engine_id"]) in exact

ldn = (HERE / "hle_ldn.c").read_text()
assert "#define RES_LDN_INVALID_STATE (0xCBu | (32u << 9))" in ldn
assert "#define RES_LDN_INVALID_ARG (0xCBu | (96u << 9))" in ldn
assert "SetWirelessControllerRestriction" in ldn
assert "dm_lan_state(g_ldn) != DM_LAN_INIT" in ldn
assert "GetNetworkInfoEPNS0_11NetworkInfoEPNS0_16NodeLatestUpdateEi" in ldn
assert "ldn_resolve_lcid" in ldn
assert "NACP_LOCAL_COMM_ID" in ldn

sockets = (HERE / "hle_lan_socket.c").read_text()
assert "_ZN2nn6socket11GetAddrInfoEPKcS2_PK8addrinfoPPS3_" in sockets
assert "_ZN2nn6socket12FreeAddrInfoEP8addrinfo" in sockets
assert "_ZN2nn6socket11GAIStrErrorENS0_7AiErrnoE" in sockets

auth_schema = (HERE / "cloudflare/auth/schema.sql").read_text()
assert "'01006A800016E000', 'Super Smash Bros. Ultimate', 'lan-v1'" in auth_schema
assert "'[\"direct-lan\",\"eglantine-room-v1\"]'" in auth_schema

with tempfile.TemporaryDirectory() as directory:
    source = Path(directory) / "hle_offline.c"
    source.write_text(
        'HLE_FORCE("NETWORK", "network", Result, h_net, void) {\n'
        '    return RES_OK; }\n'
        'HLE_FORCE("KEEP", "friends", Result, h_keep, void) { return RES_OK; }\n'
    )
    patch.remove_call(source, 'HLE_FORCE("NETWORK"', "network")
    assert "KEEP" in source.read_text()

with tempfile.TemporaryDirectory() as directory:
    host = Path(directory)
    source = host / "hle_friends.c"
    source.write_text(
        '#include "hle.h"\n'
        'static Result key(void *k) { if (!dm_net_enabled() || !k) return RES_FAIL; return RES_OK; }\n'
        'static Result history(void) { return dm_net_enabled() ? RES_OK : RES_FAIL; }\n'
    )
    patch.patch_friends_lan(host)
    fixed = source.read_text()
    assert '#include "dm_lan.h"' in fixed
    assert "dm_net_enabled() || dm_lan_enabled()" in fixed
    assert "(dm_net_enabled() || dm_lan_enabled()) ? RES_OK" in fixed

print("ok smash LAN config")
