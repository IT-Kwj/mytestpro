#!/usr/bin/env python3
"""Mario Kart World 1.9 LAN configuration checks; no game files or network."""

import importlib.util
import json
import os
from pathlib import Path
import sys
import tempfile

HERE = Path(__file__).resolve().parent
spec = importlib.util.spec_from_file_location("lan_patch", HERE / "patch.py")
patch = importlib.util.module_from_spec(spec)
spec.loader.exec_module(patch)

os.environ["DM_GAME"] = "0400C3F00006E000"
os.environ["S2M_LAN_NEXTENDO"] = "0"
os.environ["S2M_LAN_BUILD_FAMILY"] = "no-lag-kart-1.9.0-lan"
os.environ["S2M_LAN_PROFILE_DIR"] = str(HERE / "profiles" / "mkw190")

game = patch.lan_game()
assert game["build_family"] == "no-lag-kart-1.9.0-lan"
assert game["nextendo"] is False
assert Path(game["profile"]).is_dir()

game_json = json.loads((HERE.parents[2] / "games/mario-kart-world/game.json").read_text())
mkw190 = next(b for b in game_json["builds"] if b["id"] == "no-lag-kart-190")
assert mkw190["bundle_id"] == "org.nxnative.0400c3f00006e000.nolag190"

required = {
    "game.tsv", "patches.py", "shader_map.tsv", "shader_pairs.tsv",
    "shader_facts.tsv", "pso_pairs.tsv", "cb_extent.tsv", "c1_full.tsv",
}
missing = required - {p.name for p in Path(game["profile"]).iterdir()}
assert not missing, f"missing 1.9 profile files: {sorted(missing)}"

with tempfile.TemporaryDirectory() as root:
    nx = Path(root)
    patch.patch_profile(nx)
    got = nx / "dm/games/0400C3F00006E000"
    for name in required:
        assert (got / name).read_bytes() == (Path(game["profile"]) / name).read_bytes()

launcher = (HERE.parent / "s2m_launcher.swift").read_text()
assert 'ProcessInfo.processInfo.environment["S2M_LAN_NEXTENDO"] == "1"' in launcher
assert 'allCases.filter { $0 != .nextendo || s2mNextendoRuntimeReady }' in launcher
assert 'saved == .nextendo && !s2mNextendoRuntimeReady ? .lan : saved' in launcher

rows = (HERE.parents[2] / "games/mario-kart-world/shader_list-no-lag-kart-190.tsv").read_text()
assert rows.startswith("# switch2mac shared shader list")
assert rows.count("\nR\t") == 12265
assert rows.count("\nC\t") == 241
assert rows.count("\nM\t") == 17
sys.path.insert(0, str(HERE.parents[2] / "tools"))
import shader_list
assert len(shader_list.rows(rows)) == 12523

print("ok mkw190 profile")
