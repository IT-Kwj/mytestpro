#!/usr/bin/env python3
"""Splatoon Raiders v65536 LAN build checks; no game files or network."""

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

os.environ["DM_GAME"] = "0400380020056000"
os.environ["S2M_LAN_NEXTENDO"] = "0"
os.environ.pop("S2M_LAN_PROFILE_DIR", None)

game = patch.lan_game()
assert game == {
    "title": "0400380020056000",
    "name": "Splatoon Raiders",
    "ssid": "Splatoon Raiders LAN",
    "match_names": "splatoon raiders,涂击队",
    "build_family": "nxnative-v65536-lan",
    "eglantine_id": "288291949340090368",
    "nextendo": False,
    "profile": "",
}

manifest = json.loads((ROOT / "games/splatoon-raiders/game.json").read_text())
builds = {b["id"]: b for b in manifest["builds"]}
assert set(builds) == {"nxnative", "nxnative-lan", "macnativegames"}
offline = builds["nxnative"]
lan = builds["nxnative-lan"]
assert builds["macnativegames"]["engine"]["kind"] == "macnativegames"
assert not offline.get("lan_only")
assert lan["lan_only"] is True
assert lan["language"] == "zh-Hans"
assert lan["app_name"] == "斯普拉遁 涂击队 联机版"
assert lan["bundle_id"] == "org.nxnative.0400380020056000.lan"
assert lan["shader_list"] == offline["shader_list"] == "shader_list.tsv"
assert lan["versions"] == offline["versions"] == ["v65536"]
assert {"DM_FOCUS_KEEP=1", "DM_NETWORK=off", "DM_LANG=zh-Hans"} <= set(lan["switches"])
assert lan["engine"] == offline["engine"]

commit = lan["engine"]["commit"]
release = "lan-" + hashlib.sha256(
    f"{commit}:nxnative-lan:0400380020056000:lan-v1".encode()
).hexdigest()[:12]
assert len(release) == 16 and release.startswith("lan-")

sys.path.insert(0, str(ROOT / "tools"))
import shader_list

entries = shader_list.games()["0400380020056000"]
exact = [g for g in entries if g["engine_id"] == f"nxnative-{commit[:12]}"]
assert len(exact) == 2
assert shader_list.build_for(entries, exact[0]["engine_id"]) in exact

launcher = (HERE.parent / "s2m_launcher.swift").read_text()
assert 'ProcessInfo.processInfo.environment["S2M_LAN_NEXTENDO"] == "1"' in launcher
assert 'allCases.filter { $0 != .nextendo || s2mNextendoRuntimeReady }' in launcher

patch_text = (HERE.parent / "patch.py").read_text()
assert "if os.environ.get('S2M_LAN') == '1':" in patch_text
assert "raiders_mods(nx)" in patch_text
ldn = (HERE / "hle_ldn.c").read_text()
assert "#define RES_LDN_INVALID_STATE (0xCBu | (32u << 9))" in ldn
assert "ldn_result(dm_lan_network_info(g_ldn, out))" in ldn
assert "memset(out, 0, 0x480)" in ldn
dm_lan = (HERE / "dm_lan.c").read_text()
assert "decompress_zero_run" in dm_lan
assert "dm_lan_packet_decode_into" in dm_lan
eglantine = (HERE / "dm_eglantine.c").read_text()
assert "compress_packet(" in eglantine
assert "ZSTD_compress(" in eglantine
assert "put_bytes(&p, compressed, compressed_size);" in eglantine

account = '''#include "hle.h"
#include "front.h"
#include "account_users.h"
typedef struct { uint64_t v[2]; } Uid;
typedef struct { uint64_t v[3]; } UserHandle;
static const Uid k_uid = {{DM_UID0, DM_UID1}};
static Uid user_uid(int i) { return (Uid){{DM_UID0 + (uint64_t)i, DM_UID1}}; }
HLE_FORCE("_ZN2nn7account36EnsureNetworkServiceAccountAvailableERKNS0_10UserHandleE", "offline network account check returns applet cancellation", Result, h_acc_EnsureNsa, const UserHandle *h) { (void)h; return RES_ACC_CANCELED; }
HLE_FORCE("_ZN2nn7account26GetNetworkServiceAccountIdEPNS0_23NetworkServiceAccountIdERKNS0_10UserHandleE", "network service account, out of scope; cut", Result, h_acc_GetNsaId, void *id, const UserHandle *h) { (void)id; (void)h; return RES_FAIL; }
HLE_FORCE("_ZN2nn7account32IsNetworkServiceAccountAvailableEPbRKNS0_10UserHandleE", "network service account, out of scope; always unavailable", Result, h_acc_NsaAvail, uint8_t *out, const UserHandle *h) { (void)h; *out = 0; return RES_OK; }
'''
old_lan_uid = '''static Uid h_acc_local_uid(void) {   // (switch2mac LAN uid)
    Uid uid = {{0x78626c0000000001ull, 0x53574e4154495645ull}};
    uid.v[0] ^= dm_lan_identity_u64(0x6163636f756e7421ull);
    uid.v[1] ^= dm_lan_identity_u64(0x757365722d756964ull);
    if (!(uid.v[0] | uid.v[1])) uid.v[0] = 1;
    return uid;
}
#define k_uid h_acc_local_uid()
static Uid user_uid(int i) {
    Uid uid = h_acc_local_uid();
    uid.v[0] += (uint64_t)i;
    return uid;
}
'''
with tempfile.TemporaryDirectory() as directory:
    host = Path(directory)
    source = host / "hle_account.c"
    source.write_text(account)
    patch.patch_account_identity(host)
    fixed = source.read_text()
    assert "static const Uid k_uid = {{DM_UID0, DM_UID1}};" in fixed
    assert "h_acc_local_uid" not in fixed
    assert "// (switch2mac LAN account)" in fixed

    source.write_text(account.replace(
        "static const Uid k_uid = {{DM_UID0, DM_UID1}};\n"
        "static Uid user_uid(int i) { return (Uid){{DM_UID0 + (uint64_t)i, DM_UID1}}; }\n",
        old_lan_uid,
    ))
    patch.patch_account_identity(host)
    restored = source.read_text()
    assert "static const Uid k_uid = {{DM_UID0, DM_UID1}};" in restored
    assert "h_acc_local_uid" not in restored

print("ok splatoon LAN config")
