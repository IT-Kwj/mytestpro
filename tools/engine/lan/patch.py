#!/usr/bin/env python3
"""Apply the LAN local-play host changes to an nxnative checkout.

This is only called for `hermit.py build --lan`. It leaves ordinary builds and
their offline network behavior untouched.
"""

from pathlib import Path
import os
import re
import shutil
import sys


HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
MARK = "(switch2mac LAN)"
PROFILE_ROOT = HERE / "profiles"
NEXTENDO_CORE = (
    "dm_nextendo.c", "dm_nextendo.h", "dm_nextendo_route.c", "dm_nextendo_route.h",
    "dm_nextendo_dns.c", "dm_nextendo_dns.h", "dm_nextendo_ssl.h",
)
NEXTENDO_FEATURE = (
    "dm_nextendo_auth.m", "dm_nextendo_auth.h", "hle_nextendo_ssl.m",
    "hle_nextendo_friends.c", "hle_nextendo_nsd.c", "hle_nextendo_socket.c",
)
NO_NEXTENDO_STUB = "no_nextendo.c"


def game_setting(name, fallback):
    return os.environ.get(name) or fallback


def lan_game():
    title = os.environ.get("DM_GAME", "0400C3F00006E000")
    if title == "01006A800016E000":
        return {
            "title": title,
            "name": game_setting("S2M_LAN_GAME_NAME", "Super Smash Bros. Ultimate"),
            "ssid": game_setting(
                "S2M_LAN_GAME_SSID", "Super Smash Bros. Ultimate LAN"),
            "match_names": game_setting(
                "S2M_LAN_GAME_MATCH_NAMES",
                "super smash bros ultimate,super smash bros.,ssbu,大乱斗,任天堂明星大乱斗"),
            "build_family": game_setting(
                "S2M_LAN_BUILD_FAMILY", "nxnative-v2031616-lan"),
            "eglantine_id": game_setting(
                "S2M_LAN_EGLANTINE_GAME_ID", "72174692027785216"),
            "nextendo": os.environ.get("S2M_LAN_NEXTENDO", "0") == "1",
            "profile": os.environ.get("S2M_LAN_PROFILE_DIR", ""),
        }
    if title == "0400380020056000":
        return {
            "title": title,
            "name": game_setting("S2M_LAN_GAME_NAME", "Splatoon Raiders"),
            "ssid": game_setting("S2M_LAN_GAME_SSID", "Splatoon Raiders LAN"),
            "match_names": game_setting(
                "S2M_LAN_GAME_MATCH_NAMES", "splatoon raiders,涂击队"),
            "build_family": game_setting(
                "S2M_LAN_BUILD_FAMILY", "nxnative-v65536-lan"),
            "eglantine_id": game_setting(
                "S2M_LAN_EGLANTINE_GAME_ID", "288291949340090368"),
            "nextendo": os.environ.get("S2M_LAN_NEXTENDO", "0") == "1",
            "profile": os.environ.get("S2M_LAN_PROFILE_DIR", ""),
        }
    if title == "0100C2500FC20000":
        return {
            "title": title,
            "name": game_setting("S2M_LAN_GAME_NAME", "Splatoon 3"),
            "ssid": game_setting("S2M_LAN_GAME_SSID", "Splatoon 3 LAN"),
            "match_names": game_setting(
                "S2M_LAN_GAME_MATCH_NAMES",
                "splatoon 3,splatoon3,斯普拉顿3,斯普拉遁 3,斯普拉遁3",
            ),
            "build_family": game_setting(
                "S2M_LAN_BUILD_FAMILY", "nxnative-v2883584-lan"),
            "eglantine_id": game_setting(
                "S2M_LAN_EGLANTINE_GAME_ID", "72271243155472384"),
            "nextendo": os.environ.get("S2M_LAN_NEXTENDO", "0") == "1",
            "profile": os.environ.get("S2M_LAN_PROFILE_DIR", ""),
        }
    if title == "0100152000022000":
        return {
            "title": title,
            "name": game_setting("S2M_LAN_GAME_NAME", "Mario Kart 8 Deluxe"),
            "ssid": game_setting(
                "S2M_LAN_GAME_SSID", "Mario Kart 8 Deluxe LAN"),
            "match_names": game_setting(
                "S2M_LAN_GAME_MATCH_NAMES",
                "mario kart 8 deluxe,mario kart 8,mk8dx,mk8,马里奥赛车8,马里奥赛车8 豪华版,马车8",
            ),
            "build_family": game_setting(
                "S2M_LAN_BUILD_FAMILY", "nxnative-v1507328-lan"),
            "eglantine_id": game_setting(
                "S2M_LAN_EGLANTINE_GAME_ID", "72080821221203968"),
            "nextendo": os.environ.get("S2M_LAN_NEXTENDO", "0") == "1",
            "profile": os.environ.get("S2M_LAN_PROFILE_DIR", ""),
        }
    if title in ("0100559011740000", "0100B04011742000"):
        return {
            "title": title,
            "name": game_setting("S2M_LAN_GAME_NAME", "Monster Hunter Rise"),
            "ssid": game_setting("S2M_LAN_GAME_SSID", "Monster Hunter Rise LAN"),
            "match_names": game_setting(
                "S2M_LAN_GAME_MATCH_NAMES",
                "monster hunter rise,mhr,怪物猎人：崛起,怪物猎人崛起,崛起"),
            "build_family": game_setting(
                "S2M_LAN_BUILD_FAMILY", "nxnative-v2228224-lan"),
            "eglantine_id": game_setting(
                "S2M_LAN_EGLANTINE_GAME_ID", str(int(title, 16))),
            "nextendo": os.environ.get("S2M_LAN_NEXTENDO", "0") == "1",
            "profile": os.environ.get("S2M_LAN_PROFILE_DIR", ""),
        }
    profile = os.environ.get("S2M_LAN_PROFILE_DIR", "")
    return {
        "title": "0400C3F00006E000",
        "name": game_setting("S2M_LAN_GAME_NAME", "Mario Kart World"),
        "ssid": game_setting("S2M_LAN_GAME_SSID", "Mario Kart World LAN"),
        "match_names": game_setting(
            "S2M_LAN_GAME_MATCH_NAMES", "mario kart world,mkw"),
        "build_family": game_setting(
            "S2M_LAN_BUILD_FAMILY", "no-lag-kart-1.9.0-lan"),
        "eglantine_id": game_setting(
            "S2M_LAN_EGLANTINE_GAME_ID", "288445811711729664"),
        "nextendo": os.environ.get("S2M_LAN_NEXTENDO", "0") == "1",
        "profile": profile,
    }


def patch_profile(nx):
    """Install the checked 1.9 profile before the game's host and launcher are patched."""
    raw = lan_game()["profile"]
    if not raw:
        return
    source = Path(raw).expanduser().resolve()
    if not source.is_dir():
        sys.exit(f"{source}: LAN profile directory does not exist")
    destination = nx / "dm/games" / lan_game()["title"]
    destination.mkdir(parents=True, exist_ok=True)
    copied = 0
    for item in sorted(source.iterdir()):
        if not item.is_file() or item.name.startswith("."):
            continue
        target = destination / item.name
        data = item.read_bytes()
        if not target.is_file() or target.read_bytes() != data:
            target.write_bytes(data)
            copied += 1
    if copied:
        print(f"  {destination.name}: {copied} {lan_game()['name']} LAN profile files installed")


def remove_line(path, prefix, why, optional=False):
    text = path.read_text()
    start = text.find(prefix)
    if start < 0 or (start and text[start - 1] != "\n"):
        if f"{MARK} removed {why}" in text:
            return
        if optional:
            return
        sys.exit(f"{path}: no {why} line")
    line_end = text.find("\n", start)
    end = len(text) if line_end < 0 else line_end + 1
    first = text[start:end]
    if first.count("{") > first.count("}"):
        depth = 0
        for i in range(start, len(text)):
            if text[i] == "{":
                depth += 1
            elif text[i] == "}":
                depth -= 1
                if depth == 0:
                    end = text.find("\n", i)
                    end = len(text) if end < 0 else end + 1
                    break
    text = text[:start] + f"// {MARK} removed {why}; hle_ldn.c serves it\n" + text[end:]
    path.write_text(text)
    print(f"  {path.name}: removed offline {why}")


def remove_call(path, prefix, why, optional=False):
    text = path.read_text()
    if f"{MARK} removed {why}" in text:
        return
    start = text.find(prefix)
    if start < 0:
        if optional:
            return
        sys.exit(f"{path}: no call for {why}")
    open_brace = text.find("{", start)
    if open_brace < 0:
        sys.exit(f"{path}: no body for {why}")
    depth = 0
    quote = ""
    escaped = False
    line_comment = False
    block_comment = False
    end = None
    i = open_brace
    while i < len(text):
        ch = text[i]
        nxt = text[i + 1] if i + 1 < len(text) else ""
        if line_comment:
            if ch == "\n":
                line_comment = False
            i += 1
            continue
        if block_comment:
            if ch == "*" and nxt == "/":
                block_comment = False
                i += 2
                continue
            i += 1
            continue
        if quote:
            if escaped:
                escaped = False
            elif ch == "\\":
                escaped = True
            elif ch == quote:
                quote = ""
            i += 1
            continue
        if ch == "/" and nxt == "/":
            line_comment = True
            i += 2
            continue
        if ch == "/" and nxt == "*":
            block_comment = True
            i += 2
            continue
        if ch in ('"', "'"):
            quote = ch
        elif ch == "{":
            depth += 1
        elif ch == "}":
            depth -= 1
            if depth == 0:
                line_end = text.find("\n", i)
                end = len(text) if line_end < 0 else line_end + 1
                break
        i += 1
    if end is None:
        sys.exit(f"{path}: no end for {why}")
    text = text[:start] + f"// {MARK} removed {why}; hle_ldn.c serves it\n" + text[end:]
    path.write_text(text)
    print(f"  {path.name}: removed offline {why}")


def cut_block(path, start_marker, end_marker, why):
    text = path.read_text()
    if f"{MARK} moved {why}" in text:
        return
    start = text.find(start_marker)
    end = text.find(end_marker, start + len(start_marker)) if start >= 0 else -1
    if start < 0 or end < 0:
        sys.exit(f"{path}: no block anchors for {why}")
    text = text[:start] + f"// {MARK} moved {why}; hle_ldn.c serves it\n" + text[end:]
    path.write_text(text)
    print(f"  {path.name}: moved {why} to the LAN service")


def patch_offline(host):
    path = host / "hle_offline.c"
    text = path.read_text()
    if "// ---------- ldn:" in text:
        cut_block(path, "// ---------- ldn:", "// ---------- bluetooth:", "LDN")
        remove_line(path, "static _Alignas(16) uint8_t g_ev_ldn", "unused offline LDN event")
    elif ("ldn: local wireless lives in hle_ldn.c" not in text
          and f"{MARK} moved LDN" not in text):
        sys.exit(f"{path}: no LDN block or handoff comment")
    else:
        print("  hle_offline.c: LDN already handed to hle_ldn.c")
    cut_block(path, "// ---------- socket:", "// ---------- irsensor:", "BSD socket aliases")
    for name, why in (
        ("nnsocketAccept", "C accept"),
        ("nnsocketListen", "C listen"),
        ("nnsocketRecvMsg", "C recvmsg"),
        ("nnsocketSendMsg", "C sendmsg"),
        ("nnsocketShutdown", "C shutdown"),
        ("nnsocketGetAddrInfoWithOptions", "C address lookup options"),
        ("nnsocketGetAddrInfo", "C address lookup"),
        ("nnsocketFreeAddrInfo", "C address result"),
        ("nnsocketGAIStrError", "C address error text"),
    ):
        remove_line(path, f'HLE_FORCE("{name}"', why, optional=True)
    remove_line(path, 'HLE_FORCE("_ZN2nn4nifm19SetLocalNetworkModeEb"', "nifm local mode")
    remove_line(path, 'HLE_FORCE("_ZN2nn4nifm27SubmitNetworkRequestAndWaitEv"', "nifm local request")
    remove_line(path, 'HLE_FORCE("_ZN2nn4nifm26GetCurrentPrimaryIpAddressEP7in_addr"', "nifm SDK 10 address")
    remove_call(path, 'HLE_FORCE("_ZN2nn4nifm22GetCurrentIpConfigInfoEP7in_addr', "nifm IPv4 configuration")
    remove_call(path, 'HLE_FORCE("_ZN2nn4nifm22GetCurrentIpConfigInfoEPNS_6socket6InAddr', "nifm SDK 10 IPv4 configuration")
    remove_call(path, 'HLE_FORCE("_ZN2nn4nifm18GetCurrentIpConfigEPNS0_10Ipv4Config', "nifm SDK 21 IPv4 configuration")


def patch_socket_service(host):
    path = host / "hle_net.c"
    remove_line(path, 'HLE_FORCE("_ZN2nn6socket10InitializeERKNS0_6ConfigE"', "socket initialization")
    remove_line(path, 'HLE_FORCE("_ZN2nn6socket8internal10InitializeEi"', "socket internal initialization")
    remove_call(path, 'HLE_FORCE("_ZN2nn4nifm10InitializeEv"', "nifm initialization", optional=True)
    remove_line(path, 'HLE_FORCE("_ZN2nn4nifm20SubmitNetworkRequestEv"', "nifm request")
    remove_line(path, 'HLE_FORCE("_ZN2nn4nifm20CancelNetworkRequestEv"', "nifm cancellation")
    remove_call(path, 'HLE_FORCE("_ZN2nn4nifm22IsNetworkRequestOnHoldEv"', "nifm request query", optional=True)
    remove_line(path, 'HLE_FORCE("_ZN2nn4nifm18IsNetworkAvailableEv"', "offline nifm availability")
    remove_line(path, 'HLE_FORCE("_ZN2nn4nifm31HandleNetworkRequestErrorResultEv"', "nifm error result")
    remove_line(path, 'HLE_FORCE("_ZN2nn4nifm26GetCurrentPrimaryIpAddressEPNS_6socket6InAddrE"', "nifm address")
    remove_line(path, 'HLE_FORCE("_ZN2nn4nifm22GetCurrentProxySettingEPNS0_12ProxySettingE"', "nifm proxy")
    text = path.read_text()
    if "// ---------- BSD service:" in text:
        cut_block(path, "// ---------- BSD service:", "// ---------- ssl:", "BSD socket service")
    elif "// ---------- socket:" in text:
        cut_block(path, "// ---------- socket:", "// ---------- ssl:", "BSD socket service")
    elif 'HLE_FORCE("_ZN2nn6socket' in text:
        cut_block(path, 'HLE_FORCE("_ZN2nn6socket', "// ---------- ssl:", "BSD socket service")
    elif (f"{MARK} moved BSD socket service" not in text and
          "BSD socket service moved to hle_lan_socket.c" not in text):
        sys.exit(f"{path}: no BSD socket service block")


def patch_error_reporting(host):
    path = host / "hle_offline.c"
    text = path.read_text()
    old_variant = ('HLE_FORCE("_ZN2nn3err9ShowErrorERKNS0_18ErrorResultVariantE", '
                   '"error display applet; the host only logs it", void, h_err_ShowVar, const void *v) '
                   '{ DM_APPLET("error"); (void)v; LOG("game asks to show an error (ErrorResultVariant)"); }')
    current_variant = ('HLE_FORCE("_ZN2nn3err9ShowErrorERKNS0_18ErrorResultVariantE", '
                       '"error display applet; the host logs its words", void, h_err_ShowVar, const void *v) '
                       '{ DM_APPLET("error"); const uint32_t *w = v; '
                       'LOG("[lan] ErrorResultVariant %08x %08x %08x %08x %08x %08x %08x %08x", '
                       'w ? w[0] : 0, w ? w[1] : 0, w ? w[2] : 0, w ? w[3] : 0, '
                       'w ? w[4] : 0, w ? w[5] : 0, w ? w[6] : 0, w ? w[7] : 0); }   // (switch2mac LAN)')
    new_variant = ('HLE_FORCE_BIG("_ZN2nn3err9ShowErrorERKNS0_18ErrorResultVariantE", '
                   '"error display applet; the host logs its words and caller", void, h_err_ShowVar, const void *v) '
                   '{ DM_APPLET("error"); const uint32_t *w = v; '
                   'void *lr = dm_bigstack_caller(__builtin_return_address(0)); module_t *m = module_of(lr); '
                   'LOG("[lan] ErrorResultVariant %08x %08x %08x %08x %08x %08x %08x %08x from %s+%#llx", '
                   'w ? w[0] : 0, w ? w[1] : 0, w ? w[2] : 0, w ? w[3] : 0, '
                   'w ? w[4] : 0, w ? w[5] : 0, w ? w[6] : 0, w ? w[7] : 0, '
                   'm ? m->name : "?", m ? (unsigned long long)((const uint8_t *)lr - m->base) : (unsigned long long)(uintptr_t)lr); '
                   'if (w) LOG("[lan] Nintendo result %04u-%04u (word1 %08x)", '
                   '2000u + (w[1] & 0x1ffu), (w[1] >> 9) & 0x1fffu, w[1]); } '
                   '// (switch2mac LAN caller)')
    old_app = ('HLE_FORCE("_ZN2nn3err20ShowApplicationErrorERKNS0_19ApplicationErrorArgE", '
               '"application error applet; the host only logs it", void, h_err_ShowApp, const void *arg) '
               '{ DM_APPLET("error"); (void)arg; LOG("game asks to show an application error (ApplicationErrorArg)"); }')
    current_app = ('HLE_FORCE("_ZN2nn3err20ShowApplicationErrorERKNS0_19ApplicationErrorArgE", '
                   '"application error applet; the host logs its words", void, h_err_ShowApp, const void *arg) '
                   '{ DM_APPLET("error"); const uint32_t *w = arg; '
                   'LOG("[lan] ApplicationErrorArg %08x %08x %08x %08x %08x %08x %08x %08x", '
                   'w ? w[0] : 0, w ? w[1] : 0, w ? w[2] : 0, w ? w[3] : 0, '
                   'w ? w[4] : 0, w ? w[5] : 0, w ? w[6] : 0, w ? w[7] : 0); }   // (switch2mac LAN)')
    new_app = ('HLE_FORCE_BIG("_ZN2nn3err20ShowApplicationErrorERKNS0_19ApplicationErrorArgE", '
               '"application error applet; the host logs its words and caller", void, h_err_ShowApp, const void *arg) '
               '{ DM_APPLET("error"); const uint32_t *w = arg; '
               'void *lr = dm_bigstack_caller(__builtin_return_address(0)); module_t *m = module_of(lr); '
               'LOG("[lan] ApplicationErrorArg %08x %08x %08x %08x %08x %08x %08x %08x from %s+%#llx", '
               'w ? w[0] : 0, w ? w[1] : 0, w ? w[2] : 0, w ? w[3] : 0, '
               'w ? w[4] : 0, w ? w[5] : 0, w ? w[6] : 0, w ? w[7] : 0, '
               'm ? m->name : "?", m ? (unsigned long long)((const uint8_t *)lr - m->base) : (unsigned long long)(uintptr_t)lr); } '
               '// (switch2mac LAN caller)')
    if "HLE_FORCE_BIG" not in (host / "hle.h").read_text(errors="replace"):
        new_variant = (
            'HLE_FORCE("_ZN2nn3err9ShowErrorERKNS0_18ErrorResultVariantE", '
            '"error display applet; the host logs its words", void, h_err_ShowVar, const void *v) '
            '{ DM_APPLET("error"); const uint32_t *w = v; '
            'LOG("[lan] ErrorResultVariant %08x %08x %08x %08x %08x %08x %08x %08x", '
            'w ? w[0] : 0, w ? w[1] : 0, w ? w[2] : 0, w ? w[3] : 0, '
            'w ? w[4] : 0, w ? w[5] : 0, w ? w[6] : 0, w ? w[7] : 0); '
            'if (w) LOG("[lan] Nintendo result %04u-%04u (word1 %08x)", '
            '2000u + (w[1] & 0x1ffu), (w[1] >> 9) & 0x1fffu, w[1]); } '
            '// (switch2mac LAN caller)'
        )
        new_app = (
            'HLE_FORCE("_ZN2nn3err20ShowApplicationErrorERKNS0_19ApplicationErrorArgE", '
            '"application error applet; the host logs its words", void, h_err_ShowApp, const void *arg) '
            '{ DM_APPLET("error"); const uint32_t *w = arg; '
            'LOG("[lan] ApplicationErrorArg %08x %08x %08x %08x %08x %08x %08x %08x", '
            'w ? w[0] : 0, w ? w[1] : 0, w ? w[2] : 0, w ? w[3] : 0, '
            'w ? w[4] : 0, w ? w[5] : 0, w ? w[6] : 0, w ? w[7] : 0); } '
            '// (switch2mac LAN caller)'
        )
    changed = False
    if "// (switch2mac LAN caller)" not in text:
        for old in (old_variant, current_variant):
            if old in text:
                text = text.replace(old, new_variant, 1)
                changed = True
                break
        for old in (old_app, current_app):
            if old in text:
                text = text.replace(old, new_app, 1)
                changed = True
                break
    if changed:
        path.write_text(text)
        print("  hle_offline.c: LAN error result words")


def patch_device_identity(host):
    path = host / "hle_oe.c"
    text = path.read_text()
    if '#include "dm_lan.h"' not in text:
        anchor = '#include "hle.h"'
        if anchor not in text:
            sys.exit(f"{path}: no hle.h include")
        text = text.replace(anchor, anchor + '\n#include "dm_lan.h"', 1)
    old = (
        'HLE_FORCE("_ZN2nn2oe17GetPseudoDeviceIdEPNS_4util4UuidE", '
        '"pseudo device ID; a fixed host value", void, h_oe_GetDevId, uint8_t *uuid) {\n'
        '    static const uint8_t k[16] = {0x78, 0x62, 0x6c, 0x00, 0x53, 0x57, 0x4e, 0x41, 0x54, 0x49, 0x56, 0x45, 0x31, 0x30, 0x30, 0x31};\n'
        '    memcpy(uuid, k, 16);\n'
        '}'
    )
    new = (
        'HLE_FORCE("_ZN2nn2oe17GetPseudoDeviceIdEPNS_4util4UuidE", '
        '"pseudo device ID; stable for this LAN host", void, h_oe_GetDevId, uint8_t *uuid) {\n'
        '    static const uint8_t k[16] = {0x78, 0x62, 0x6c, 0x00, 0x53, 0x57, 0x4e, 0x41, 0x54, 0x49, 0x56, 0x45, 0x00, 0x00, 0x00, 0x00};\n'
        '    uint32_t ip = 0, mask = 0; dm_lan_interface(&ip, &mask);\n'
        '    memcpy(uuid, k, 16);\n'
        '    uuid[12] ^= (uint8_t)(ip >> 24); uuid[13] ^= (uint8_t)(ip >> 16);\n'
        '    uuid[14] ^= (uint8_t)(ip >> 8); uuid[15] ^= (uint8_t)ip;\n'
        '    uuid[6] = (uint8_t)((uuid[6] & 0x0f) | 0x40); uuid[8] = (uint8_t)((uuid[8] & 0x3f) | 0x80);\n'
        '}   // (switch2mac LAN identity)'
    )
    if '// (switch2mac LAN identity)' in text:
        text = text.replace(
            '"pseudo device ID; unique per LAN host and test instance"',
            '"pseudo device ID; stable for this LAN host"',
        ).replace(
            '    int instance = dm_lan_test_instance(); if (instance < 0) instance = 0;\n',
            '',
        ).replace(
            'uuid[15] ^= (uint8_t)(ip ^ (unsigned)instance);',
            'uuid[15] ^= (uint8_t)ip;',
        )
        path.write_text(text)
        return
    if old not in text:
        sys.exit(f"{path}: no pseudo device ID anchor")
    path.write_text(text.replace(old, new, 1))
    print("  hle_oe.c: LAN pseudo device identity")


def patch_account_identity(host):
    path = host / "hle_account.c"
    text = path.read_text()
    changed = False
    if '#include "dm_lan.h"' not in text:
        anchor = '#include "hle.h"'
        if anchor not in text:
            sys.exit(f"{path}: no hle.h include")
        text = text.replace(anchor, anchor + '\n#include "dm_lan.h"', 1)
        changed = True

    old_uids = (
        'static const Uid k_uid = '
        '{{0x78626c0000000001ull, 0x53574e4154495645ull}};   // Non-zero means valid\n',
        'static const Uid k_uid = {{DM_UID0, DM_UID1}};\n'
        'static Uid user_uid(int i) { return (Uid){{DM_UID0 + (uint64_t)i, DM_UID1}}; }\n',
    )
    new_uid = (
        'static Uid h_acc_local_uid(void) {   // (switch2mac LAN uid)\n'
        '    Uid uid = {{0x78626c0000000001ull, 0x53574e4154495645ull}};\n'
        '    uid.v[0] ^= dm_lan_identity_u64(0x6163636f756e7421ull);\n'
        '    uid.v[1] ^= dm_lan_identity_u64(0x757365722d756964ull);\n'
        '    if (!(uid.v[0] | uid.v[1])) uid.v[0] = 1;\n'
        '    return uid;\n'
        '}\n'
        '#define k_uid h_acc_local_uid()\n'
        'static Uid user_uid(int i) {\n'
        '    Uid uid = h_acc_local_uid();\n'
        '    uid.v[0] += (uint64_t)i;\n'
        '    return uid;\n'
        '}\n'
    )
    if '#include "account_users.h"' in text:
        # Current nxnative persists users and saves by their stable account slot.
        # A LAN build must keep those UIDs, or the game sees a different user and
        # ignores the save made by the ordinary build. Restore trees patched by an
        # older Hermit version before continuing.
        if new_uid in text:
            text = text.replace(new_uid, old_uids[1], 1)
            changed = True
    elif '// (switch2mac LAN uid)' not in text:
        old_uid = next((candidate for candidate in old_uids if candidate in text), None)
        if old_uid is None:
            sys.exit(f"{path}: no fixed account UID anchor")
        text = text.replace(old_uid, new_uid, 1)
        changed = True
    else:
        updated = text.replace(
            'static const Uid k_uid = h_acc_local_uid();',
            '#define k_uid h_acc_local_uid()',
        )
        if updated != text:
            text = updated
            changed = True

    text = text.replace(
        '// Environment switch: DM_NICK=nickname (default Player).',
        '// Environment switch: DM_NICK=nickname (default IT_K).',
        1,
    )
    text = text.replace(
        'const char *e = getenv("DM_NICK");\n'
        '    memset(nick, 0, 33); strncpy(nick, e ? e : "Player", 32);',
        'const char *e = getenv("DM_NICK");\n'
        '    memset(nick, 0, 33); strncpy(nick, e && *e ? e : "IT_K", 32);',
        1,
    )
    text = text.replace(
        '"network service account ID; unique per LAN host and test instance, so Pia constant IDs differ"',
        '"network service account ID; stable for this LAN host, so Pia constant IDs differ"',
    )
    users_path = host / "hle_account_users.c"
    if users_path.is_file():
        users = users_path.read_text()
        users = users.replace(
            'else if (user == 0) strlcpy(out, "Player", cap);\n'
            '    else snprintf(out, cap, "Player %d", user + 1);',
            'else if (user == 0) strlcpy(out, "IT_K", cap);\n'
            '    else snprintf(out, cap, "IT_K-%d", user + 1);',
            1,
        )
        users_path.write_text(users)
    else:
        print("  hle_account_users.c: absent in this engine; account names stay in hle_account.c")

    if 'open_user(h, &k_uid)' in text and 'open_preselected_user' not in text:
        anchor = ('HLE_FORCE("_ZN2nn7account22TryOpenPreselectedUserEPNS0_10UserHandleE"')
        helper = (
            'static Result open_preselected_user(UserHandle *h) {\n'
            '    Uid uid = k_uid;\n'
            '    return open_user(h, &uid);\n'
            '}\n'
        )
        if anchor not in text:
            sys.exit(f"{path}: no preselected-user account anchor")
        text = text.replace(anchor, helper + anchor, 1)
        text = text.replace('open_user(h, &k_uid)', 'open_preselected_user(h)')

    replacements = (
        (
            (
                'HLE_FORCE("_ZN2nn7account36EnsureNetworkServiceAccountAvailableERKNS0_10UserHandleE", '
                '"network service account, out of scope; cut: always unavailable", Result, h_acc_EnsureNsa, '
                'const UserHandle *h) { (void)h; return RES_FAIL; }',
                'HLE_FORCE("_ZN2nn7account36EnsureNetworkServiceAccountAvailableERKNS0_10UserHandleE", '
                '"offline network account check returns applet cancellation", Result, h_acc_EnsureNsa, '
                'const UserHandle *h) { (void)h; return RES_ACC_CANCELED; }',
                'HLE_FORCE("_ZN2nn7account36EnsureNetworkServiceAccountAvailableERKNS0_10UserHandleE", '
                '"LAN local play has a host-owned network account; online accounts stay cut", Result, h_acc_EnsureNsa, '
                'const UserHandle *h) { (void)h; return dm_lan_enabled() ? RES_OK : RES_FAIL; } '
                '// (switch2mac LAN account)',
            ),
            'HLE_FORCE("_ZN2nn7account36EnsureNetworkServiceAccountAvailableERKNS0_10UserHandleE", '
            '"online network service account, out of scope; cut: always unavailable (LAN needs no friend service)", '
            'Result, h_acc_EnsureNsa, const UserHandle *h) { (void)h; return RES_FAIL; } '
            '// (switch2mac LAN account)',
        ),
        (
            (
                'HLE_FORCE("_ZN2nn7account26GetNetworkServiceAccountIdEPNS0_23NetworkServiceAccountIdERKNS0_10UserHandleE", '
                '"network service account, out of scope; cut", Result, h_acc_GetNsaId, void *id, const UserHandle *h) '
                '{ (void)id; (void)h; return RES_FAIL; }',
            ),
            'HLE_FORCE("_ZN2nn7account26GetNetworkServiceAccountIdEPNS0_23NetworkServiceAccountIdERKNS0_10UserHandleE", '
            '"network service account ID; stable for this LAN host, so Pia constant IDs differ", Result, '
            'h_acc_GetNsaId, void *id, const UserHandle *h) { (void)h; '
            'if (!dm_lan_enabled() || !id) return RES_FAIL; '
            'uint64_t account = dm_lan_identity_u64(0x4e53412d2d6964ull); '
            'memcpy(id, &account, sizeof account); return RES_OK; } // (switch2mac LAN account)',
        ),
        (
            (
                'HLE_FORCE("_ZN2nn7account32IsNetworkServiceAccountAvailableEPbRKNS0_10UserHandleE", '
                '"network service account, out of scope; always unavailable", Result, h_acc_NsaAvail, '
                'uint8_t *out, const UserHandle *h) { (void)h; *out = 0; return RES_OK; }',
                'HLE_FORCE("_ZN2nn7account32IsNetworkServiceAccountAvailableEPbRKNS0_10UserHandleE", '
                '"LAN local play reports its host-owned network account available", Result, h_acc_NsaAvail, '
                'uint8_t *out, const UserHandle *h) { (void)h; *out = (uint8_t)dm_lan_enabled(); return RES_OK; } '
                '// (switch2mac LAN account)',
            ),
            'HLE_FORCE("_ZN2nn7account32IsNetworkServiceAccountAvailableEPbRKNS0_10UserHandleE", '
            '"online network service account, out of scope; always unavailable (LAN keeps cloud and friends cut)", '
            'Result, h_acc_NsaAvail, uint8_t *out, const UserHandle *h) { (void)h; *out = 0; return RES_OK; } '
            '// (switch2mac LAN account)',
        ),
    )
    if '// (switch2mac Nextendo account)' not in text:
        for candidates, new in replacements:
            if new in text:
                continue
            old = next((candidate for candidate in candidates if candidate in text), None)
            if old is None:
                sys.exit(f"{path}: no network service account hook anchor")
            text = text.replace(old, new, 1)
            changed = True

    path.write_text(text)
    if changed:
        print("  hle_account.c: LAN network service account identity")


def patch_friends_lan(host):
    path = host / "hle_friends.c"
    if not path.is_file():
        return
    text = path.read_text()
    changed = False
    include = '#include "hle.h"'
    lan_include = '#include "dm_lan.h"'
    if lan_include not in text:
        if include not in text:
            sys.exit(f"{path}: no hle.h include for LAN network mode")
        text = text.replace(include, include + "\n" + lan_include, 1)
        changed = True
    old_key = "if (!dm_net_enabled() || !k) return RES_FAIL;"
    new_key = "if (!(dm_net_enabled() || dm_lan_enabled()) || !k) return RES_FAIL;"
    if old_key in text:
        text = text.replace(old_key, new_key, 1)
        changed = True
    old_history = "return dm_net_enabled() ? RES_OK : RES_FAIL;"
    new_history = "return (dm_net_enabled() || dm_lan_enabled()) ? RES_OK : RES_FAIL;"
    if old_history in text:
        text = text.replace(old_history, new_history, 1)
        changed = True
    if changed:
        path.write_text(text)
        print("  hle_friends.c: LAN play-history hooks enabled")


def patch_nextendo_account(host):
    path = host / "hle_account.c"
    text = path.read_text()
    include = '#include "dm_lan.h"\n'
    nextendo = '#include "dm_nextendo.h"\n'
    changed = False
    if nextendo not in text:
        if include not in text:
            sys.exit(f"{path}: no LAN account include for Nextendo")
        text = text.replace(include, include + nextendo, 1)
        changed = True

    nick_old = (
        '    const char *e = getenv("DM_NICK");\n'
        '    memset(nick, 0, 33); strncpy(nick, e && *e ? e : "IT_K", 32);\n'
        '    return RES_OK;\n'
    )
    nick_new = (
        '    if (dm_nextendo_enabled()) {   // (switch2mac Nextendo account)\n'
        '        memset(nick, 0, 33);\n'
        '        (void)dm_nextendo_username(nick, 33);\n'
        '        return RES_OK;\n'
        '    }\n' + nick_old
    )
    if nick_new not in text:
        if nick_old not in text:
            sys.exit(f"{path}: no nickname anchor for Nextendo")
        text = text.replace(nick_old, nick_new, 1)
        changed = True

    def replace_hle_line(source, mangled, new):
        prefix = f'HLE_FORCE("{mangled}"'
        lines = source.splitlines(True)
        for i, line in enumerate(lines):
            if line.startswith(prefix):
                if line == new:
                    return source, False
                lines[i] = new
                return "".join(lines), True
        sys.exit(f"{path}: no single-line HLE anchor for {mangled}")

    single_lines = (
        (
            "_ZN2nn7account36EnsureNetworkServiceAccountAvailableERKNS0_10UserHandleE",
            'HLE_FORCE("_ZN2nn7account36EnsureNetworkServiceAccountAvailableERKNS0_10UserHandleE", '
            '"Nextendo or host-owned LAN network account; other modes stay unavailable", Result, h_acc_EnsureNsa, '
            'const UserHandle *h) { (void)h; return (dm_nextendo_enabled() || dm_lan_enabled()) ? RES_OK : RES_FAIL; } '
            '// (switch2mac Nextendo account)\n',
        ),
        (
            "_ZN2nn7account26GetNetworkServiceAccountIdEPNS0_23NetworkServiceAccountIdERKNS0_10UserHandleE",
            'HLE_FORCE("_ZN2nn7account26GetNetworkServiceAccountIdEPNS0_23NetworkServiceAccountIdERKNS0_10UserHandleE", '
            '"Nextendo account ID; LAN keeps its stable host identity", Result, h_acc_GetNsaId, void *id, '
            'const UserHandle *h) { (void)h; if (!id) return RES_FAIL; if (dm_nextendo_enabled()) { '
            'uint64_t account = dm_nextendo_account_id(); memcpy(id, &account, sizeof account); return RES_OK; } '
            'if (!dm_lan_enabled()) return RES_FAIL; uint64_t account = dm_lan_identity_u64(0x4e53412d2d6964ull); '
            'memcpy(id, &account, sizeof account); return RES_OK; } // (switch2mac Nextendo account)\n',
        ),
        (
            "_ZN2nn7account32IsNetworkServiceAccountAvailableEPbRKNS0_10UserHandleE",
            'HLE_FORCE("_ZN2nn7account32IsNetworkServiceAccountAvailableEPbRKNS0_10UserHandleE", '
            '"Nextendo or LAN network account availability", Result, h_acc_NsaAvail, uint8_t *out, '
            'const UserHandle *h) { (void)h; *out = (uint8_t)(dm_nextendo_enabled() || dm_lan_enabled()); '
            'return RES_OK; } // (switch2mac Nextendo account)\n',
        ),
    )
    for mangled, line in single_lines:
        text, yes = replace_hle_line(text, mangled, line)
        changed |= yes

    load_old = (
        'HLE_FORCE("_ZN2nn7account37LoadNetworkServiceAccountIdTokenCacheEPmPcmRKNS0_10UserHandleE", '
        '"network service account token, out of scope; cut", Result, h_acc_LoadTok, uint64_t *n, char *buf, uint64_t sz, const UserHandle *h) {\n'
        '    (void)buf; (void)sz; (void)h; if (n) *n = 0; return RES_FAIL;\n'
        '}'
    )
    load_new = (
        'HLE_FORCE("_ZN2nn7account37LoadNetworkServiceAccountIdTokenCacheEPmPcmRKNS0_10UserHandleE", '
        '"Nextendo account token; offline and LAN modes keep the cut", Result, h_acc_LoadTok, uint64_t *n, char *buf, uint64_t sz, const UserHandle *h) {\n'
        '    (void)h;\n'
        '    if (dm_nextendo_enabled()) {   // (switch2mac Nextendo account)\n'
        '        size_t size = dm_nextendo_id_token(buf, (size_t)sz);\n'
        '        if (n) *n = size;\n'
        '        return size ? RES_OK : RES_FAIL;\n'
        '    }\n'
        '    if (n) *n = 0; (void)buf; (void)sz; return RES_FAIL;\n'
        '}'
    )
    if load_new not in text:
        if load_old not in text:
            sys.exit(f"{path}: no account token anchor for Nextendo")
        text = text.replace(load_old, load_new, 1)
        changed = True

    async_lines = (
        (
            "_ZN2nn7account44EnsureNetworkServiceAccountIdTokenCacheAsyncEPNS0_12AsyncContextERKNS0_10UserHandleE",
            'HLE_FORCE("_ZN2nn7account44EnsureNetworkServiceAccountIdTokenCacheAsyncEPNS0_12AsyncContextERKNS0_10UserHandleE", '
            '"Nextendo account token renewal; other modes keep the cut", Result, h_acc_EnsureTokAsync, void *ctx, '
            'const UserHandle *h) { (void)ctx; (void)h; return dm_nextendo_enabled() ? RES_OK : RES_FAIL; } '
            '// (switch2mac Nextendo account)\n',
        ),
        (
            "_ZN2nn7account12AsyncContext9GetResultEv",
            'HLE_FORCE("_ZN2nn7account12AsyncContext9GetResultEv", "Nextendo async result; other modes keep the cut", '
            'Result, h_acc_AcGetRes, void *self) { (void)self; return dm_nextendo_enabled() ? RES_OK : RES_FAIL; } '
            '// (switch2mac Nextendo account)\n',
        ),
        (
            "_ZN2nn7account40ShowLicenseRequirementsForNetworkServiceERKNS0_10UserHandleE",
            'HLE_FORCE("_ZN2nn7account40ShowLicenseRequirementsForNetworkServiceERKNS0_10UserHandleE", '
            '"Nextendo does not use a Nintendo membership; other modes keep the cut", Result, h_acc_ShowLic, '
            'const UserHandle *h) { (void)h; return dm_nextendo_enabled() ? RES_OK : RES_FAIL; } '
            '// (switch2mac Nextendo account)\n',
        ),
    )
    for mangled, line in async_lines:
        text, yes = replace_hle_line(text, mangled, line)
        changed |= yes

    if changed:
        path.write_text(text)
        print("  hle_account.c: isolated Nextendo account token")


def patch_nextendo_time(host):
    def add_include(path):
        text = path.read_text()
        include = '#include "hle.h"\n'
        nextendo = '#include "dm_nextendo.h"\n'
        if nextendo in text:
            return
        if include not in text:
            sys.exit(f"{path}: no hle.h include for Nextendo time")
        path.write_text(text.replace(include, include + nextendo, 1))

    def replace_function(path, mangled, new):
        text = path.read_text()
        prefix = f'HLE_FORCE("{mangled}"'
        lines = text.splitlines(True)
        for i, line in enumerate(lines):
            if line.startswith(prefix):
                if line == new:
                    return False
                lines[i] = new
                path.write_text("".join(lines))
                return True
        sys.exit(f"{path}: no time HLE anchor for {mangled}")

    sdk = host / "hle_sdk16.c"
    timing = host / "hle_time.c"
    add_include(sdk)
    add_include(timing)

    changed = False
    changed |= replace_function(
        sdk,
        "_ZN2nn4time26StandardNetworkSystemClock14GetCurrentTimeEPNS0_9PosixTimeE",
        'HLE_FORCE("_ZN2nn4time26StandardNetworkSystemClock14GetCurrentTimeEPNS0_9PosixTimeE", '
        '"Nextendo network clock: host time; other modes keep the offline cut", Result, '
        'h_time_NetNow, int64_t *out) { if (!dm_nextendo_enabled() || !out) return RES_FAIL; '
        '*out = time(NULL); return RES_OK; } // (switch2mac Nextendo time)\n',
    )
    changed |= replace_function(
        sdk,
        "_ZN2nn4time39AsyncEnsureNetworkClockAvailabilityTask9GetResultEv",
        'HLE_FORCE("_ZN2nn4time39AsyncEnsureNetworkClockAvailabilityTask9GetResultEv", '
        '"Nextendo network clock is ready; other modes keep the offline failure", Result, '
        'h_time_NcResult, void *self) { (void)self; '
        'if (!dm_nextendo_enabled()) return RES_FAIL; '
        'if (dm_nextendo_trace()) LOG("[nextendo] network clock -> ready"); '
        'return RES_OK; } // (switch2mac Nextendo time)\n',
    )
    changed |= replace_function(
        timing,
        "_ZN2nn4time26StandardNetworkSystemClock20IsAccuracySufficientEv",
        'HLE_FORCE("_ZN2nn4time26StandardNetworkSystemClock20IsAccuracySufficientEv", '
        '"Nextendo uses the host clock; other modes keep the offline answer", unsigned, '
        'h_time_NetAccurate, void) { return dm_nextendo_enabled() ? 1u : 0u; } '
        '// (switch2mac Nextendo time)\n',
    )

    old_snapshot = (
        '    h_time_ToCalendarTime((CalendarTime *)(s + 0x50), '
        '(CalendarAdditionalInfo *)(s + 0x60), &now);\n'
        '    memcpy(s + 0x90, tp, 0x18);\n'
    )
    new_snapshot = (
        old_snapshot +
        '    if (dm_nextendo_enabled()) {   // (switch2mac Nextendo time)\n'
        '        memcpy(s + 0x20, s, 0x20);\n'
        '        memcpy(s + 0x48, &now, 8);\n'
        '        h_time_ToCalendarTime((CalendarTime *)(s + 0x58), '
        '(CalendarAdditionalInfo *)(s + 0x78), &now);\n'
        '    }\n'
    )
    text = timing.read_text()
    if new_snapshot not in text:
        if old_snapshot not in text:
            sys.exit(f"{timing}: no clock snapshot anchor for Nextendo")
        timing.write_text(text.replace(old_snapshot, new_snapshot, 1))
        changed = True

    if changed:
        print("  hle_sdk16.c / hle_time.c: isolated Nextendo network clock")


def patch_nextendo_nsd(host):
    path = host / "hle_misc.c"
    text = path.read_text()
    include = '#include "hle.h"\n'
    if include not in text:
        sys.exit(f"{path}: no hle.h include for Nextendo nsd")
    if '#include "dm_nextendo_route.h"' not in text:
        text = text.replace(
            include,
            include + '#include "dm_nextendo.h"\n#include "dm_nextendo_route.h"\n',
            1,
        )

    def replace_line(source, mangled, new):
        prefix = f'HLE_FORCE("{mangled}"'
        lines = source.splitlines(True)
        for i, line in enumerate(lines):
            if line.startswith(prefix):
                if line == new:
                    return source, False
                lines[i] = new
                return "".join(lines), True
        sys.exit(f"{path}: no nsd anchor for {mangled}")

    changed = False
    for mangled in (
        "_ZN2nn3nsd7ResolveEPNS0_4FqdnERKS1_",
        "_ZN2nn3nsd9ResolveExEPNS0_4FqdnERKS1_",
    ):
        new = (
            f'HLE_FORCE("{mangled}", '
            '"Nextendo Nintendo host routing; other modes keep the cut", Result, '
            + ("h_nsd_Resolve" if "7Resolve" in mangled else "h_nsd_ResolveEx")
            + ', void *out, const void *in) { (void)out; (void)in; '
              'if (!dm_nextendo_enabled() || !out || !in || '
              'dm_nextendo_route_host(in, out, 256)) return RES_FAIL; '
              'LOG("[nextendo] nsd %s -> %s", (const char *)in, (const char *)out); '
              'return RES_OK; } // (switch2mac Nextendo route)\n'
        )
        text, yes = replace_line(text, mangled, new)
        changed |= yes
    if changed:
        path.write_text(text)
        print("  hle_misc.c: isolated Nextendo nsd routing")


def patch_nextendo_fs_overlay(host):
    path = host / "hle_fs.c"
    text = path.read_text()
    include = '#include "hle.h"\n'
    if include not in text:
        sys.exit(f"{path}: no hle.h include for Nextendo filesystem overlay")
    if '#include "dm_nextendo.h"' not in text:
        text = text.replace(include, include + '#include "dm_nextendo.h"\n', 1)

    old = ('const char *overlay = !strcmp(name, "rom") ? '
           'getenv("DM_ROMFS_OVERLAY") : NULL;')
    new = (
        'const char *overlay = (!strcmp(name, "rom") || '
        '(!strcmp(name, "_npln") && dm_nextendo_enabled())) ? '
        'getenv("DM_ROMFS_OVERLAY") : NULL;  // (switch2mac Nextendo)'
    )
    if new not in text:
        if old not in text:
            sys.exit(f"{path}: no RomFS overlay anchor for Nextendo")
        text = text.replace(old, new, 1)
        print("  hle_fs.c: Nextendo _npln config overlay")
    path.write_text(text)


def patch_nextendo_friends(host):
    path = host / "hle_friends.c"
    text = path.read_text()
    include = '#include "hle.h"\n'
    if include not in text:
        sys.exit(f"{path}: no hle.h include for Nextendo friends")
    if '#include "dm_nextendo.h"' not in text:
        text = text.replace(include, include + '#include "dm_nextendo.h"\n', 1)
    old = (
        'HLE_FORCE("_ZNK2nn7friends12AsyncContext9GetResultEv", '
        '"async result always fails (cut)", Result, h_fr_AcResult, '
        'const void *self) { (void)self; return RES_FAIL; }'
    )
    new = (
        'HLE_FORCE("_ZNK2nn7friends12AsyncContext9GetResultEv", '
        '"Nextendo async result; other modes keep the cut", Result, '
        'h_fr_AcResult, const void *self) { (void)self; '
        'return dm_nextendo_enabled() ? RES_OK : RES_FAIL; } '
        '// (switch2mac Nextendo friends)'
    )
    if new not in text:
        if old not in text:
            sys.exit(f"{path}: no friends async result anchor for Nextendo")
        text = text.replace(old, new, 1)
    path.write_text(text)


def patch_makefile(host):
    path = host / "Makefile"
    text = path.read_text()
    anchor = "$(sort $(wildcard hle_*.c))"
    if anchor not in text:
        sys.exit(f"{path}: no host source wildcard")
    names = [
        "dm_lan.c", "dm_lan_auth.m", "dm_lan_config.c",
        "dm_nextendo.c", "dm_nextendo_route.c", "dm_nextendo_dns.c",
        NO_NEXTENDO_STUB,
        "dm_eglantine.c", "dm_lan_socket.c",
        "third_party/enet/src/callbacks.c", "third_party/enet/src/compress.c",
        "third_party/enet/src/host.c", "third_party/enet/src/list.c",
        "third_party/enet/src/packet.c", "third_party/enet/src/peer.c",
        "third_party/enet/src/protocol.c", "third_party/enet/src/unix.c",
        "third_party/zstd/zstd.c",
    ]
    if lan_game()["nextendo"]:
        names.remove(NO_NEXTENDO_STUB)
        names.append("dm_nextendo_auth.m")
        names.append("hle_nextendo_ssl.m")
        text = text.replace(f" {NO_NEXTENDO_STUB}", "")
    else:
        before = text
        for name in NEXTENDO_FEATURE:
            text = text.replace(f" {name}", "")
        if text != before:
            print("  Makefile: Nextendo auth and TLS sources left out of this LAN build")
    additions = "".join(f" {name}" for name in names if f" {name}" not in text)
    if not additions:
        pass
    else:
        text = text.replace(anchor, anchor + additions, 1)
        print("  Makefile: LAN transport sources join the host")
    if "-Ithird_party/enet/include -Ithird_party/zstd" not in text:
        cflags = "CFLAGS=-O2 -g -Wall -Wno-unused-function -mmacosx-version-min=$(MACOS_MIN)\n"
        if cflags not in text:
            sys.exit(f"{path}: no host CFLAGS line")
        text = text.replace(
            cflags,
            cflags + "CFLAGS += -Wno-unused-parameter -Ithird_party/enet/include -Ithird_party/zstd\n",
            1,
        )
        print("  Makefile: ENet and Zstandard headers")
    if "-DDM_LAN_RELEASE=1" not in text:
        anchor = "CFLAGS += -Wno-unused-parameter -Ithird_party/enet/include -Ithird_party/zstd\n"
        if anchor not in text:
            sys.exit(f"{path}: no host LAN CFLAGS line")
        text = text.replace(
            anchor,
            anchor + "CFLAGS += -g0 -DNDEBUG -DDM_LAN_RELEASE=1\n",
            1,
        )
        print("  Makefile: release-only LAN build")
    if "-framework Security" not in text:
        framework = "-framework Metal"
        if framework not in text:
            sys.exit(f"{path}: no Metal framework link")
        text = text.replace(framework, "-framework Security " + framework, 1)
        print("  Makefile: Security framework for LAN authorization")
    if "-framework CoreFoundation" not in text:
        framework = "-framework Security"
        if framework not in text:
            sys.exit(f"{path}: no Security framework link")
        text = text.replace(
            framework, "-framework CoreFoundation " + framework, 1)
        print("  Makefile: CoreFoundation for Nextendo token signing")
    if lan_game()["nextendo"] and "-framework Network" not in text:
        framework = "-framework Security"
        if framework not in text:
            sys.exit(f"{path}: no Security framework link")
        text = text.replace(framework, "-framework Network " + framework, 1)
        print("  Makefile: Network framework for the Nextendo TLS bridge")
    elif not lan_game()["nextendo"] and "-framework Network " in text:
        text = text.replace("-framework Network ", "")
        print("  Makefile: Network framework left out of this LAN build")
    path.write_text(text)


def patch_nextendo_ssl_bridge(host):
    path = host / "hle_net.c"
    text = path.read_text()
    marker = "// (switch2mac Nextendo) C SSL connections; hle_nextendo_ssl.m serves them\n"
    had_marker = marker in text
    c_names = (
        "nnsslConnectionCreate", "nnsslConnectionDestroy",
        "nnsslConnectionDoHandshakeWithCertBuffer",
        "nnsslConnectionGetConnectionId", "nnsslConnectionGetNextAlpnProto",
        "nnsslConnectionGetVerifyCertError", "nnsslConnectionPeek",
        "nnsslConnectionPending", "nnsslConnectionRead",
        "nnsslConnectionSetHostName", "nnsslConnectionSetIoMode",
        "nnsslConnectionSetNextAlpnProto", "nnsslConnectionSetOption",
        "nnsslConnectionSetSessionCacheMode",
        "nnsslConnectionSetSocketDescriptor", "nnsslConnectionSetVerifyOption",
        "nnsslConnectionWrite", "nnsslContextDestroy",
        "nnsslContextGetContextId",
    )
    cpp_names = (
        "_ZN2nn3ssl10Connection6CreateEPNS0_7ContextE",
        "_ZN2nn3ssl10Connection7DestroyEv",
        "_ZN2nn3ssl10Connection11DoHandshakeEv",
        "_ZN2nn3ssl10Connection11SetHostNameEPKcj",
        "_ZN2nn3ssl10Connection9SetIoModeENS1_6IoModeE",
        "_ZN2nn3ssl10Connection19SetSessionCacheModeENS1_16SessionCacheModeE",
        "_ZN2nn3ssl10Connection19SetSocketDescriptorEi",
        "_ZN2nn3ssl10Connection12GetLastErrorEPNS_6ResultE",
        "_ZN2nn3ssl10Connection18GetVerifyCertErrorEPNS_6ResultE",
        "_ZN2nn3ssl10Connection4PeekEPcPij",
        "_ZN2nn3ssl10Connection4PollEPNS1_9PollEventES3_j",
        "_ZN2nn3ssl10Connection4ReadEPcj",
        "_ZN2nn3ssl10Connection5WriteEPKcj",
    )
    prefixes = tuple(f'SSC("{name}"' for name in c_names) + tuple(
        prefix + f'"{name}"' for name in cpp_names for prefix in ("SSF(", "HLE_FORCE(")
    )
    removed = 0
    lines = []
    for line in text.splitlines(True):
        if any(line.startswith(prefix) for prefix in prefixes):
            removed += 1
            continue
        lines.append(line)
    if not removed:
        if had_marker:
            return
        sys.exit(f"{path}: no SSL stub block for Nextendo")
    if not had_marker:
        lines.insert(0, marker)
    path.write_text("".join(lines))
    print(f"  hle_net.c: {removed} C SSL stubs moved to the Nextendo bridge")


def patch_channel_trace(nx):
    if game_setting("DM_GAME", "0400C3F00006E000") != "0400C3F00006E000":
        print("  loader.c: Mario Kart World channel-trace offsets not applied")
        return
    path = nx / "dm/host/loader.c"
    text = path.read_text()
    if "default_trace_memory" in text:
        return
    anchor = (
        "// Seal the code area immediately after copying into anonymous pages "
        "(16 KB pages): [0, text_end) and the patch area are read-only+execute"
    )
    if anchor not in text:
        sys.exit(f"{path}: no loader map_image anchor")
    helper = (
        "static void patch_lan_main(module_t *m) {\n"
        "    if (!strcmp(m->name, \"main\")) {\n"
        "        const char *nextendo = getenv(\"DM_NEXTENDO\");\n"
        "        if (nextendo && !strcmp(nextendo, \"1\")) {\n"
        "            uint32_t *grpc_install = (uint32_t *)(m->base + 0x1110CD0);\n"
        "            if (*grpc_install == 0xAD000500u) {\n"
        "                *grpc_install = 0xD503201Fu;\n"
        "                LOG(\"[lan] Nextendo kept its serialized gRPC allocator table\");\n"
        "            }\n"
        "            uint32_t *global_install = (uint32_t *)(m->base + 0x122E178);\n"
        "            if (global_install[0] == 0xA9000500u &&\n"
        "                global_install[1] == 0xF9000902u) {\n"
        "                global_install[0] = 0xD503201Fu;\n"
        "                global_install[1] = 0xD503201Fu;\n"
        "                LOG(\"[lan] Nextendo kept its serialized global allocator table\");\n"
        "            }\n"
        "        }\n"
        "        uint32_t *default_trace_memory = (uint32_t *)(m->base + 0x10F4828);\n"
        "        if (*default_trace_memory == 0x52820001u) {\n"
        "            *default_trace_memory = 0x52800001u;   // mov w1,#0x1000 -> mov w1,#0\n"
        "            LOG(\"[lan] gRPC channel trace history disabled\");\n"
        "        }\n"
        "        uint32_t *grpc_shutdown = (uint32_t *)(m->base + 0x10AC8D4);\n"
        "        if (*grpc_shutdown == 0xB50006A8u) {\n"
        "            *grpc_shutdown = 0xB50005C8u;   // duplicate callback already finalized the operation: unwind without running it twice\n"
        "            LOG(\"[lan] duplicate gRPC channel shutdown returns without double finalization\");\n"
        "        }\n"
        "    }\n"
        "}\n\n"
    )
    text = text.replace(anchor, helper + anchor, 1)
    replacements = (
        (
            "        free(raw); install_key_page(m);\n"
            "        if (bl && mprotect(m->base + m->back_off, bl, PROT_READ | PROT_EXEC))",
            "        free(raw); install_key_page(m);\n"
            "        patch_lan_main(m);\n"
            "        if (bl && mprotect(m->base + m->back_off, bl, PROT_READ | PROT_EXEC))",
        ),
        (
            "    memcpy(m->base, raw, sz); free(raw); install_key_page(m);\n"
            "    uint64_t rx = (m->text_end + 0x3FFF) & ~0x3FFFull;",
            "    memcpy(m->base, raw, sz); free(raw); install_key_page(m);\n"
            "    patch_lan_main(m);\n"
            "    uint64_t rx = (m->text_end + 0x3FFF) & ~0x3FFFull;",
        ),
    )
    for old, new in replacements:
        if new not in text:
            if old not in text:
                sys.exit(f"{path}: no channel trace patch call anchor")
            text = text.replace(old, new, 1)
    path.write_text(text)
    print("  loader.c: gRPC channel trace history disabled")


def patch_settings(nx):
    path = nx / "dm/games/settings.tsv"
    text = path.read_text()
    if "\nDM_LDN\t" in text:
        return
    anchor = next((line for line in text.splitlines(True) if line.startswith("DM_METAL_HUD\t")), "")
    if not anchor:
        sys.exit(f"{path}: no Performance HUD row")
    row = ("DM_LDN\ttoggle\t-\t0\tplatform:mac\tGame\t局域网联机\t"
           "只与同一局域网、相同游戏版本和相同局域网构建的 Mac 联机；不使用公网或 Nintendo 服务。\n")
    path.write_text(text.replace(anchor, row + anchor, 1))
    print("  settings.tsv: LAN local-play row")


def patch_pack_app(nx):
    path = nx / "dm/mac/pack_app.py"
    text = path.read_text()
    game = lan_game()
    new_description = (
        "'与同一局域网或 Eglantine 房间中的其他玩家联机，"
        f"用于发现和加入{game['name']}游戏。'"
    )
    changed = False
    if not game["nextendo"]:
        before = text
        for key in ("DMNextendoClientID", "DMNextendoOrigin", "DMNextendoReady"):
            text = re.sub(rf"(?m)^\s*'{key}':.*\n?", "", text)
        if text != before:
            changed = True
    local_net = re.compile(r"(?m)^(\s*)'NSLocalNetworkUsageDescription':.*\n")
    if local_net.search(text):
        updated = local_net.sub(
            lambda m: f"{m.group(1)}'NSLocalNetworkUsageDescription': {new_description},\n",
            text, count=1)
        if updated != text:
            text = updated
            changed = True
    at = text.find("'NSBluetoothAlwaysUsageDescription':")
    if at < 0:
        sys.exit(f"{path}: no Info.plist anchor")
    start = text.rfind("\n", 0, at) + 1
    lines = []
    if "NSLocalNetworkUsageDescription" not in text:
        lines.append("         'NSLocalNetworkUsageDescription': " + new_description + ",\n")
    if "'DMLanUI':" not in text:
        lines.append("         'DMLanUI': '1', 'DMLobbyURL': 'https://api.ynet-fun.xyz/lobby',\n")
    if "'DMLanLicenseURL':" not in text:
        lines.append("         'DMLanLicenseURL': 'https://auth.gamex.de5.net',\n")
    def identity_field(key, value):
        nonlocal text, changed
        pattern = re.compile(rf"(?m)^(\s*)'{key}':[^\n]*\n")
        match = pattern.search(text)
        added = f"         '{key}': {value},\n"
        if match:
            replacement = f"{match.group(1)}'{key}': {value},\n"
            if match.group(0) != replacement:
                text = text[:match.start()] + replacement + text[match.end():]
                changed = True
        elif not any(line.strip().startswith(f"'{key}':") for line in lines):
            lines.append(added)

    identity_field("DMBuildFamily", repr(game["build_family"]))
    identity_field(
        "DMReleaseID",
        "os.environ.get('S2M_RELEASE_ID', " + repr(game["build_family"]) + ")",
    )
    identity_field("DMGameName", repr(game["name"]))
    identity_field("DMGameSSID", repr(game["ssid"]))
    identity_field("DMGameMatchNames", repr(game["match_names"]))
    identity_field(
        "DMEGlantineGameID",
        "os.environ.get('S2M_LAN_EGLANTINE_GAME_ID', "
        + repr(game["eglantine_id"]) + ")",
    )
    if game["nextendo"] and "'DMNextendoClientID':" not in text:
        lines.append("         'DMNextendoClientID': os.environ.get('S2M_NEXTENDO_CLIENT_ID', ''),\n")
    if game["nextendo"] and "'DMNextendoOrigin':" not in text:
        lines.append("         'DMNextendoOrigin': 'https://nextendo.network',\n")
    if game["nextendo"] and "'DMNextendoReady':" not in text:
        lines.append("         'DMNextendoReady': os.environ.get('S2M_NEXTENDO_READY', '0'),\n")
    if lines:
        text = text[:start] + "".join(lines) + text[start:]
        changed = True
    if changed:
        path.write_text(text)
        print("  pack_app.py: local-network permission and room UI")
    patch_pack_launcher(path)
    patch_pack_policy(path)
    patch_launcher_alert(nx)
    patch_launcher_auth_env(nx)


def patch_pack_launcher(path):
    text = path.read_text()
    if "def lan_probe_inputs():" in text:
        return
    if "def launcher_sources():" in text:
        anchor = "def build_launcher(out, minos, clang, swiftc, sdk):"
        if anchor not in text:
            sys.exit(f"{path}: no current build_launcher")
        helper = (
            "def lan_probe_inputs():   # (switch2mac LAN) the start window's real Eglantine room test\n"
            "    host = HERE.parent / 'host'\n"
            "    return [HERE / 'lan_probe.c', host / 'dm_eglantine.c',\n"
            "            host / 'dm_eglantine.h',\n"
            "            *sorted((host / 'third_party/enet/src').glob('*.c')),\n"
            "            *sorted((host / 'third_party/enet/include/enet').glob('*.h')),\n"
            "            *sorted((host / 'third_party/zstd').glob('*.h')),\n"
            "            host / 'third_party/zstd/zstd.c']\n\n\n"
        )
        text = text.replace(anchor, helper + anchor, 1)
        old_return = (
            "    return [HERE / 'launcher.c', host / 'romfs_image.h', "
            "host / 'input_map.h', host / 'dm_input.h', host / 'save_sync.c', "
            "host / 'save_sync.h', host / 'save_sync_apple.m',\n"
            "            host / 'hle_account_users.c', host / 'account_users.h',\n"
            "            host / 'session_events.c', host / 'session_events.h', "
            "host / 'lan_discovery.m', host / 'dm_lan_peers.h', host / 'net_socket.h']\n"
        )
        if old_return not in text:
            sys.exit(f"{path}: no current launcher source list")
        text = text.replace(
            old_return,
            old_return.removesuffix("]\n") + "] + lan_probe_inputs()\n",
            1,
        )
        old_flags = "'-I', HERE.parent / 'host', '-c'"
        if old_flags not in text:
            sys.exit(f"{path}: no current launcher include flags")
        text = text.replace(
            old_flags,
            "'-I', HERE.parent / 'host', "
            "'-I', HERE.parent / 'host/third_party/enet/include', "
            "'-I', HERE.parent / 'host/third_party/zstd', '-c'",
            1,
        )
        path.write_text(text)
        print("  pack_app.py: Eglantine room probe in the launcher")
        return
    old = '''def build_launcher(out, minos, clang, swiftc, sdk):   # launcher.c's main and the host's cloud-save code (its send after the host exits), linked by swiftc with the settings window (no Swift main: -parse-as-library)
    with tempfile.TemporaryDirectory(dir=out.parents[3]) as t:
        objs = [Path(t) / 'launcher.o', Path(t) / 'save_sync.o']
        for obj, src in zip(objs, (HERE / 'launcher.c', HERE.parent / 'host/save_sync.c')):
            run([clang, '-isysroot', sdk, '-arch', 'arm64', f'-mmacosx-version-min={minos}', '-O2', '-Wall', '-I', HERE.parent / 'host', '-c', '-o', obj, src])
        run([swiftc, '-sdk', sdk, '-target', f'arm64-apple-macos{minos}', '-O', '-swift-version', '5', '-parse-as-library', '-module-cache-path', Path(t) / 'module-cache',
             '-o', out, *swift_sources(), *objs, '-framework', 'CoreFoundation', '-framework', 'AppKit', '-framework', 'SwiftUI'])
'''
    new = '''def lan_probe_inputs():   # (switch2mac LAN) the start window's real Eglantine room test
    host = HERE.parent / 'host'
    return [HERE / 'lan_probe.c', host / 'dm_eglantine.c', host / 'dm_eglantine.h',
            *sorted((host / 'third_party/enet/src').glob('*.c')),
            *sorted((host / 'third_party/enet/include/enet').glob('*.h')),
            *sorted((host / 'third_party/zstd').glob('*.h')),
            host / 'third_party/zstd/zstd.c']


def build_launcher(out, minos, clang, swiftc, sdk):   # launcher.c's main, cloud-save code and the Eglantine room probe (no Swift main: -parse-as-library)
    with tempfile.TemporaryDirectory(dir=out.parents[3]) as t:
        host = HERE.parent / 'host'
        sources = [HERE / 'launcher.c', host / 'save_sync.c', HERE / 'lan_probe.c',
                   host / 'dm_eglantine.c',
                   *sorted((host / 'third_party/enet/src').glob('*.c')),
                   host / 'third_party/zstd/zstd.c']
        objs = []
        for index, src in enumerate(sources):
            obj = Path(t) / f'launcher-{index}.o'
            run([clang, '-isysroot', sdk, '-arch', 'arm64', f'-mmacosx-version-min={minos}', '-O2', '-Wall',
                 '-Wno-unused-parameter', '-I', host, '-I', host / 'third_party/enet/include',
                 '-I', host / 'third_party/zstd', '-c', '-o', obj, src])
            objs.append(obj)
        run([swiftc, '-sdk', sdk, '-target', f'arm64-apple-macos{minos}', '-O', '-swift-version', '5', '-parse-as-library', '-module-cache-path', Path(t) / 'module-cache',
             '-o', out, *swift_sources(), *objs, '-framework', 'CoreFoundation',
             '-framework', 'AppKit', '-framework', 'SwiftUI'])
'''
    if old not in text:
        sys.exit(f"{path}: no build_launcher function of the known form")
    text = text.replace(old, new, 1)
    old_sources = "        sources = [Path(__file__).resolve(), HERE / 'launcher.c', HERE.parent / 'host/romfs_image.h', HERE.parent / 'host/save_sync.c', HERE.parent / 'host/save_sync.h', HERE.parent / 'tools/romfs.py'] + swift_sources()\n"
    new_sources = "        sources = [Path(__file__).resolve(), HERE / 'launcher.c', HERE.parent / 'host/romfs_image.h', HERE.parent / 'host/save_sync.c', HERE.parent / 'host/save_sync.h', HERE.parent / 'tools/romfs.py'] + swift_sources() + lan_probe_inputs()\n"
    if old_sources not in text:
        sys.exit(f"{path}: no pack input source list")
    path.write_text(text.replace(old_sources, new_sources, 1))
    print("  pack_app.py: Eglantine room probe in the launcher")


def patch_pack_policy(path):
    text = path.read_text()
    if "def lan_policy_files():" not in text:
        anchor = "def lan_probe_inputs():"
        if anchor not in text:
            sys.exit(f"{path}: no LAN probe inputs")
        helper = (
            "def lan_policy_files():\n"
            "    return [HERE / 'AI_USAGE_POLICY.md', HERE / 'LAN_EULA.md']\n\n\n"
        )
        text = text.replace(anchor, helper + anchor, 1)
    old_return = "            host / 'third_party/zstd/zstd.c']"
    new_return = ("            host / 'third_party/zstd/zstd.c',\n"
                  "            *lan_policy_files()]")
    if "*lan_policy_files()]" not in text:
        if old_return not in text:
            sys.exit(f"{path}: no LAN policy input list")
        text = text.replace(old_return, new_return, 1)
    copy_anchor = "c = tmp / 'Contents'; mac, res = c / 'MacOS', c / 'Resources'; dm = res / 'dm'\n"
    mkdir = re.search(
        r"(?m)^([ \t]*)for d in \(mac, dm / 'font'\): d\.mkdir\(parents=True\)\n",
        text,
    )
    if copy_anchor not in text or mkdir is None:
        sys.exit(f"{path}: no app resource setup")
    # Keep the copy at the indentation of this builder's mkdir line, which is
    # 4 spaces in newer hosts and 8 inside older try blocks.
    indent = mkdir.group(1)
    copy_line = (
        f"{indent}for policy in lan_policy_files(): "
        "shutil.copyfile(policy, res / policy.name)\n"
    )
    text = re.sub(
        r"(?m)^[ \t]*for policy in lan_policy_files\(\): "
        r"shutil\.copyfile\(policy, res / policy\.name\)\n?",
        "",
        text,
        count=1,
    )
    text = text.replace(mkdir.group(0), mkdir.group(0) + copy_line, 1)
    path.write_text(text)
    print("  pack_app.py: LAN policy and terms resources")


def patch_launcher_alert(nx):
    path = nx / "dm/mac/launcher.c"
    text = path.read_text()
    if "lan-last-error.txt" in text:
        return
    before = "    char *host_argv[] = {host, dm, NULL};\n"
    if before not in text:
        sys.exit(f"{path}: no host launch anchor")
    text = text.replace(
        before,
        "    snprintf(p, sizeof p, \"%s/lan-last-error.txt\", sup); unlink(p);   // (switch2mac LAN) a new room error only\n"
        + before,
        1,
    )
    after = "    while (waitpid(g_child, &status, 0) < 0) if (errno != EINTR) return 1;\n"
    if after not in text:
        sys.exit(f"{path}: no host wait anchor")
    notice = (
        "    // (switch2mac LAN) show the room error that stopped the host, now that the game window is gone\n"
        "    snprintf(p, sizeof p, \"%s/lan-last-error.txt\", sup);\n"
        "    FILE *lan_error = fopen(p, \"r\");\n"
        "    if (lan_error) {\n"
        "        char lan_message[1024] = \"\";\n"
        "        (void)fgets(lan_message, sizeof lan_message, lan_error);\n"
        "        fclose(lan_error); unlink(p);\n"
        "        lan_message[strcspn(lan_message, \"\\r\\n\")] = 0;\n"
        "        if (*lan_message) alert(name, lan_message);\n"
        "    }\n"
    )
    path.write_text(text.replace(after, after + notice, 1))
    print("  launcher.c: Eglantine failure alert after the game exits")


def patch_launcher_auth_env(nx):
    path = nx / "dm/mac/launcher.c"
    text = path.read_text()
    if "DM_LAN_GAME_NAME" in text:
        return
    anchors = (
        '    setenv("DM_ROOT", sup, 0); setenv("DM_ROMFS", romfs, 0); '
        'setenv("DM_SAVE", save, 0); setenv("DM_TEMP", temp, 0);\n',
        '    setenv("DM_ROOT", sup, 0); setenv("DM_ROMFS", romfs, 0); '
        'setenv("DM_TEMP", temp, 0);\n',
    )
    anchor = next((candidate for candidate in anchors if candidate in text), None)
    if anchor is None:
        sys.exit(f"{path}: no host environment anchor")
    block = (
        "    // (switch2mac LAN auth) the host verifies a game-scoped Session Grant\n"
        "    char lan_auth[512] = \"https://auth.gamex.de5.net\", "
        "lan_build[160] = \"\", lan_game[128] = \"\", lan_ssid[128] = \"\", "
        "lan_matches[512] = \"\", lan_eglantine[32] = \"\";\n"
        "    info_string(\"DMLanLicenseURL\", lan_auth, sizeof lan_auth);\n"
        "    info_string(\"DMBuildFamily\", lan_build, sizeof lan_build);\n"
        "    info_string(\"DMGameName\", lan_game, sizeof lan_game);\n"
        "    info_string(\"DMGameSSID\", lan_ssid, sizeof lan_ssid);\n"
        "    info_string(\"DMGameMatchNames\", lan_matches, sizeof lan_matches);\n"
        "    info_string(\"DMEGlantineGameID\", lan_eglantine, sizeof lan_eglantine);\n"
        "    setenv(\"DM_GAME_ID\", id, 0);\n"
        "    setenv(\"DM_LAN_AUTH_URL\", lan_auth, 0);\n"
        "    setenv(\"DM_LAN_BUILD_FAMILY\", lan_build, 0);\n"
        "    setenv(\"DM_LAN_GAME_NAME\", lan_game, 0);\n"
        "    setenv(\"DM_LAN_GAME_SSID\", lan_ssid, 0);\n"
        "    setenv(\"DM_LAN_GAME_MATCH_NAMES\", lan_matches, 0);\n"
        "    setenv(\"DM_EGLANTINE_GAME_ID\", lan_eglantine, 0);\n"
    )
    path.write_text(text.replace(anchor, anchor + block, 1))
    print("  launcher.c: LAN authorization environment")


def patch_host_auth_tool(host):
    path = host / "main.c"
    text = path.read_text()
    if "dm_lan_auth_tool" in text:
        if "--lan-auth-check" not in text:
            anchor = "    return -1;\n}\n\nint main(int argc, char **argv) {\n"
            check = (
                "    if (argc >= 2 && !strcmp(argv[1], \"--lan-auth-check\")) {\n"
                "        if (argc < 5) return 2;\n"
                "        char direct[DM_LAN_AUTH_JSON_SIZE];\n"
                "        int direct_valid = dm_lan_auth_validate_token(argv[2], argv[3],\n"
                "            argv[4], NULL, direct, sizeof direct);\n"
                "        fprintf(stderr, \"[lan-auth] direct token check: %s\\n\",\n"
                "                direct_valid ? \"invalid\" : \"valid\");\n"
                "        setenv(\"DM_LAN_SESSION\", argv[2], 1);\n"
                "        setenv(\"DM_GAME_ID\", argv[3], 1);\n"
                "        setenv(\"DM_LAN_BUILD_FAMILY\", argv[4], 1);\n"
                "        int active = dm_lan_auth_host_enabled();\n"
                "        puts(active ? \"active\" : \"inactive\");\n"
                "        fflush(stdout);\n"
                "        _exit(active ? 0 : 1);\n"
                "    }\n"
                "    return -1;\n"
                "}\n\nint main(int argc, char **argv) {\n"
            )
            if anchor not in text:
                sys.exit(f"{path}: no LAN auth tool return anchor")
            path.write_text(text.replace(anchor, check, 1))
            print("  main.c: LAN authorization check mode")
        old_exit = (
            "        puts(active ? \"active\" : \"inactive\");\n"
            "        return active ? 0 : 1;\n"
        )
        new_exit = (
            "        puts(active ? \"active\" : \"inactive\");\n"
            "        fflush(stdout);\n"
            "        _exit(active ? 0 : 1);\n"
        )
        if old_exit in path.read_text():
            path.write_text(path.read_text().replace(old_exit, new_exit, 1))
            print("  main.c: LAN authorization check exits with its result")
        check_head = (
            "    if (argc >= 2 && !strcmp(argv[1], \"--lan-auth-check\")) {\n"
            "        if (argc < 5) return 2;\n"
            "        setenv(\"DM_LAN_SESSION\", argv[2], 1);\n"
        )
        direct = (
            "    if (argc >= 2 && !strcmp(argv[1], \"--lan-auth-check\")) {\n"
            "        if (argc < 5) return 2;\n"
            "        char direct[DM_LAN_AUTH_JSON_SIZE];\n"
            "        int direct_valid = dm_lan_auth_validate_token(argv[2], argv[3],\n"
            "            argv[4], NULL, direct, sizeof direct);\n"
            "        fprintf(stderr, \"[lan-auth] direct token check: %s\\n\",\n"
            "                direct_valid ? \"invalid\" : \"valid\");\n"
            "        setenv(\"DM_LAN_SESSION\", argv[2], 1);\n"
        )
        if check_head in path.read_text():
            path.write_text(path.read_text().replace(check_head, direct, 1))
            print("  main.c: LAN authorization direct token check")
        return
    include = '#include "../gfx/nvn/dmsh_chain.h"\n'
    anchor = include if include in text else '#include "dm.h"\n'
    if anchor not in text:
        sys.exit(f"{path}: no include anchor for LAN authorization")
    if '#include "dm_lan_auth.h"\n' not in text:
        text = text.replace(
            anchor,
            anchor + '#include "dm_lan_auth.h"\n',
            1,
        )
    main = "int main(int argc, char **argv) {\n"
    if main not in text:
        sys.exit(f"{path}: no main anchor")
    tool = (
        "static int dm_lan_auth_tool(int argc, char **argv) {\n"
        "    char result[DM_LAN_AUTH_JSON_SIZE];\n"
        "    int status;\n"
        "    if (argc >= 2 && !strcmp(argv[1], \"--lan-auth-refresh\")) {\n"
        "        if (argc < 6) return 2;\n"
        "        status = dm_lan_auth_refresh_json(argv[2], argv[3], argv[4], argv[5],\n"
        "                                          result, sizeof result);\n"
        "        if (!status) puts(result);\n"
        "        return status ? 1 : 0;\n"
        "    }\n"
        "    if (argc >= 2 && !strcmp(argv[1], \"--lan-auth-start\")) {\n"
        "        if (argc < 5) return 2;\n"
        "        status = dm_lan_auth_start_json(argv[2], argv[3], argv[4],\n"
        "                                        result, sizeof result);\n"
        "        if (!status) puts(result);\n"
        "        return status ? 1 : 0;\n"
        "    }\n"
        "    if (argc >= 2 && !strcmp(argv[1], \"--lan-auth-check\")) {\n"
        "        if (argc < 5) return 2;\n"
        "        char direct[DM_LAN_AUTH_JSON_SIZE];\n"
        "        int direct_valid = dm_lan_auth_validate_token(argv[2], argv[3],\n"
        "            argv[4], NULL, direct, sizeof direct);\n"
        "        fprintf(stderr, \"[lan-auth] direct token check: %s\\n\",\n"
        "                direct_valid ? \"invalid\" : \"valid\");\n"
        "        setenv(\"DM_LAN_SESSION\", argv[2], 1);\n"
        "        setenv(\"DM_GAME_ID\", argv[3], 1);\n"
        "        setenv(\"DM_LAN_BUILD_FAMILY\", argv[4], 1);\n"
        "        int active = dm_lan_auth_host_enabled();\n"
        "        puts(active ? \"active\" : \"inactive\");\n"
        "        fflush(stdout);\n"
        "        _exit(active ? 0 : 1);\n"
        "    }\n"
        "    return -1;\n"
        "}\n\n"
    )
    text = text.replace(main, tool + main, 1)
    entry = (
        "int main(int argc, char **argv) {\n"
        "    { int auth = dm_lan_auth_tool(argc, argv); if (auth >= 0) return auth; }\n"
    )
    text = text.replace(main, entry, 1)
    path.write_text(text)
    print("  main.c: LAN authorization tool mode")


def patch_nextendo_auth_tool(host):
    path = host / "main.c"
    text = path.read_text()
    include = '#include "dm_lan_auth.h"\n'
    nextendo = '#include "dm_nextendo_auth.h"\n'
    if nextendo not in text:
        if include not in text:
            sys.exit(f"{path}: no LAN auth include for Nextendo")
        text = text.replace(include, include + nextendo, 1)
    if "--nextendo-login" in text:
        path.write_text(text)
        return
    anchor = "    return -1;\n}\n\nint main(int argc, char **argv) {\n"
    if anchor not in text:
        sys.exit(f"{path}: no Nextendo auth tool anchor")
    block = (
        "    if (argc >= 2 && !strcmp(argv[1], \"--nextendo-login\")) {\n"
        "        if (argc < 5) return 2;\n"
        "        char result[DM_NEXTENDO_AUTH_JSON_SIZE];\n"
        "        int status = dm_nextendo_auth_login_json(argv[2], argv[3], argv[4],\n"
        "                                                result, sizeof result);\n"
        "        if (!status) fputs(result, stdout);\n"
        "        return status ? 1 : 0;\n"
        "    }\n"
        "    if (argc >= 2 && !strcmp(argv[1], \"--nextendo-status\")) {\n"
        "        if (argc < 5) return 2;\n"
        "        char result[DM_NEXTENDO_AUTH_JSON_SIZE];\n"
        "        int status = dm_nextendo_auth_status_json(argv[2], argv[3], argv[4],\n"
        "                                                  result, sizeof result);\n"
        "        if (!status) fputs(result, stdout);\n"
        "        return status ? 1 : 0;\n"
        "    }\n"
        "    if (argc >= 2 && !strcmp(argv[1], \"--nextendo-prepare\")) {\n"
        "        if (argc < 6) return 2;\n"
        "        char result[DM_NEXTENDO_AUTH_JSON_SIZE];\n"
        "        int status = dm_nextendo_auth_prepare_json(argv[2], argv[3], argv[4],\n"
        "                                                   argv[5], result, sizeof result);\n"
        "        if (!status) fputs(result, stdout);\n"
        "        return status ? 1 : 0;\n"
        "    }\n"
        "    if (argc >= 2 && !strcmp(argv[1], \"--nextendo-logout\")) {\n"
        "        if (argc < 5) return 2;\n"
        "        char result[DM_NEXTENDO_AUTH_JSON_SIZE];\n"
        "        int status = dm_nextendo_auth_logout_json(argv[2], argv[3], argv[4],\n"
        "                                                  result, sizeof result);\n"
        "        if (!status) fputs(result, stdout);\n"
        "        return status ? 1 : 0;\n"
        "    }\n"
        "    return -1;\n"
        "}\n\n"
        "int main(int argc, char **argv) {\n"
    )
    text = text.replace(anchor, block, 1)
    path.write_text(text)
    print("  main.c: Nextendo account and session tool")


def patch_nextendo_crash_recovery(host):
    path = host / "crash.c"
    text = path.read_text()
    if "duplicate gRPC refcounted destructor" in text:
        return
    grpc_recovery = (
        "        module_t *lr_module = module_of((void *)uc->uc_mcontext->__ss.__lr);\n"
        "        uint64_t lr_offset = lr_module\n"
        "            ? uc->uc_mcontext->__ss.__lr - (uint64_t)lr_module->base : UINT64_MAX;\n"
        "        if (sig == SIGSEGV && nextendo && !strcmp(nextendo, \"1\") &&\n"
        "            !pc_module && lr_module && !strcmp(lr_module->name, \"main\") &&\n"
        "            lr_offset == 0x108C1F0u) {\n"
        "            static const char recovered[] =\n"
        "                \"[lan] ignored a duplicate gRPC refcounted destructor during Nextendo teardown\\n\";\n"
        "            if (write(STDERR_FILENO, recovered, sizeof recovered - 1) < 0) {}\n"
        "            uc->uc_mcontext->__ss.__pc = (uint64_t)lr_module->base + 0x108C200u;\n"
        "            return;\n"
        "        }\n"
    )
    if "truncated NPLN continuation" in text:
        anchor = "        uint64_t control = uc->uc_mcontext->__ss.__x[20];\n"
        if anchor not in text:
            sys.exit(f"{path}: no Nextendo crash recovery declarations")
        path.write_text(text.replace(anchor, anchor + grpc_recovery, 1))
        print("  crash.c: Nextendo duplicate gRPC destructor recovery")
        return
    anchor = (
        "    if (sig == SIGSEGV || sig == SIGBUS) {\n"
        "        int is_write = (int)((uc->uc_mcontext->__es.__esr >> 6) & 1);"
    )
    if anchor not in text:
        sys.exit(f"{path}: no crash recovery anchor")
    recovery = (
        "    if (sig == SIGSEGV || sig == SIGBUS) {\n"
        "        const char *nextendo = getenv(\"DM_NEXTENDO\");\n"
        "        module_t *pc_module = module_of((void *)uc->uc_mcontext->__ss.__pc);\n"
        "        uint64_t pc_offset = pc_module\n"
        "            ? uc->uc_mcontext->__ss.__pc - (uint64_t)pc_module->base : UINT64_MAX;\n"
        "        uint64_t control = uc->uc_mcontext->__ss.__x[20];\n"
        + grpc_recovery +
        "        if (sig == SIGSEGV && nextendo && !strcmp(nextendo, \"1\") &&\n"
        "            pc_module && !strcmp(pc_module->name, \"main\") &&\n"
        "            pc_offset == 0x1313F14u && (control >> 32) == 0) {\n"
        "            static const char recovered[] =\n"
        "                \"[lan] ignored a truncated NPLN continuation during group exit\\n\";\n"
        "            if (write(STDERR_FILENO, recovered, sizeof recovered - 1) < 0) {}\n"
        "            uc->uc_mcontext->__ss.__pc = (uint64_t)pc_module->base + 0x1313F34u;\n"
        "            return;\n"
        "        }\n"
        "        int is_write = (int)((uc->uc_mcontext->__es.__esr >> 6) & 1);"
    )
    path.write_text(text.replace(anchor, recovery, 1))
    print("  crash.c: Nextendo group-exit continuation recovery")


def patch_nextendo_thread_scheduler(host):
    path = host / "hle_thread.c"
    text = path.read_text()
    if "Nextendo: core preemption off" in text:
        return
    include = '#include "dm.h"\n'
    nextendo = '#include "dm_nextendo.h"\n'
    if nextendo not in text:
        if include not in text:
            sys.exit(f"{path}: no dm.h include for Nextendo scheduler")
        text = text.replace(include, include + nextendo, 1)
    old = (
        '    { const char *e = getenv("DM_PREEMPT"); '
        'g_core_preempt = e ? atoi(e) != 0 : DM_GAME_CORE_PREEMPT; }\n'
    )
    new = (
        "    {\n"
        '        const char *e = getenv("DM_PREEMPT");\n'
        "        g_core_preempt = e ? atoi(e) != 0 : DM_GAME_CORE_PREEMPT;\n"
        "        if (dm_nextendo_enabled()) {\n"
        "            g_core_preempt = 0;\n"
        '            LOG("Nextendo: core preemption off for gRPC worker cleanup");\n'
        "        }\n"
        "    }\n"
    )
    if old not in text:
        sys.exit(f"{path}: no core-preempt setting anchor")
    path.write_text(text.replace(old, new, 1))
    print("  hle_thread.c: Nextendo core preemption off")


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    nx = Path(sys.argv[1]).resolve()
    host = nx / "dm/host"
    patch_profile(nx)
    nextendo = lan_game()["nextendo"]
    names = (
        "dm_lan.c", "dm_lan.h", "dm_lan_auth.m", "dm_lan_auth.h",
        "dm_lan_config.c", "dm_lan_config.h",
        "dm_eglantine.c", "dm_eglantine.h", "dm_lan_socket.c", "dm_lan_socket.h",
        "hle_ldn.c", "hle_lan_socket.c",
        "third_party/enet/LICENSE", "third_party/enet/include/enet/callbacks.h",
        "third_party/enet/include/enet/enet.h", "third_party/enet/include/enet/list.h",
        "third_party/enet/include/enet/protocol.h", "third_party/enet/include/enet/time.h",
        "third_party/enet/include/enet/types.h", "third_party/enet/include/enet/unix.h",
        "third_party/enet/include/enet/utility.h", "third_party/enet/include/enet/win32.h",
        "third_party/enet/src/callbacks.c", "third_party/enet/src/compress.c",
        "third_party/enet/src/host.c", "third_party/enet/src/list.c",
        "third_party/enet/src/packet.c", "third_party/enet/src/peer.c",
        "third_party/enet/src/protocol.c", "third_party/enet/src/unix.c",
        "third_party/zstd/LICENSE", "third_party/zstd/zstd.c",
        "third_party/zstd/zstd.h", "third_party/zstd/zstd_errors.h",
    ) + NEXTENDO_CORE + (NEXTENDO_FEATURE if nextendo else (NO_NEXTENDO_STUB,))
    if not nextendo:
        for name in NEXTENDO_FEATURE:
            (host / name).unlink(missing_ok=True)
    for name in names:
        source = HERE / name
        destination = host / name
        destination.parent.mkdir(parents=True, exist_ok=True)
        data = source.read_bytes()
        if not destination.is_file() or destination.read_bytes() != data:
            shutil.copyfile(source, destination)
            print(f"  {name}: copied")
    source = HERE / "lan_probe.c"
    destination = nx / "dm/mac/lan_probe.c"
    data = source.read_bytes()
    if not destination.is_file() or destination.read_bytes() != data:
        shutil.copyfile(source, destination)
        print("  lan_probe.c: copied")
    for name in ("AI_USAGE_POLICY.md", "LAN_EULA.md"):
        source = ROOT / name
        destination = nx / "dm/mac" / name
        data = source.read_bytes()
        if not destination.is_file() or destination.read_bytes() != data:
            shutil.copyfile(source, destination)
            print(f"  {name}: copied to the Mac packer")
    patch_offline(host)
    patch_error_reporting(host)
    patch_device_identity(host)
    patch_account_identity(host)
    patch_friends_lan(host)
    patch_socket_service(host)
    patch_channel_trace(nx)
    if lan_game()["nextendo"]:
        patch_nextendo_account(host)
        patch_nextendo_time(host)
        patch_nextendo_nsd(host)
        patch_nextendo_fs_overlay(host)
        patch_nextendo_friends(host)
        patch_nextendo_ssl_bridge(host)
        patch_nextendo_crash_recovery(host)
        patch_nextendo_thread_scheduler(host)
    patch_makefile(host)
    patch_host_auth_tool(host)
    if lan_game()["nextendo"]:
        patch_nextendo_auth_tool(host)
    patch_settings(nx)
    patch_pack_app(nx)


if __name__ == "__main__":
    main()
