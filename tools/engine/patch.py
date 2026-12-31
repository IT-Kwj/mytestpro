#!/usr/bin/env python3
"""Hermit's additions in another nxnative checkout (upstream nxnative for Donkey Kong Bananza, pokopia-native's for Pokémon Pokopia), as hermit.py build applies them:

  - Mario Kart World's overlay (key 1) and settings panel (key 2): tools/engine/s2m_ui.m copied in, with the shared shader list's offer (tools/engine/s2m_share.m, a copy of hermit-builds' dm/host/s2m_share.m), two calls in front_mac.m, the file in the host's Makefile
  - the overlay's data: mtl_cur_frame (nvn_mtl.m) and nvn_game_size (hle_nvn.c), when the checkout lacks them
  - the "Performance overlay" row in the app's settings list (dm/games/settings.py)

  tools/engine/patch.py <nxnative checkout>

Each change is found by a line of the pinned commit's source and made once (a second run changes nothing); a line that is not there stops it, naming the file.
"""
import re
import os
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
MARK = '(switch2mac)'   # every inserted block names it, so a second run sees its own work


def edit(path, after, add, why):   # add the text after the first line holding `after`, once
    s = path.read_text()
    if MARK in add and add.strip() in s: return
    i = s.find(after)
    if i < 0: sys.exit(f'{path}: no line with {after!r} ({why}): this engine version is not one Hermit knows')
    j = s.index('\n', i) + 1
    path.write_text(s[:j] + add + s[j:])
    print(f'  {path.name}: {why}')


def startup_cover(nx):
    host = nx / 'dm/host'
    fh = host / 'front.h'
    s = fh.read_text()
    if 'void front_loading_done(void);' not in s:
        anchor = 'extern void (*front_progress_hook)(const char *title, long done, long total);\n'
        if anchor not in s: print('  front.h: no front_progress_hook anchor; startup cover skipped'); return
        s = s.replace(anchor, anchor +
            '// (switch2mac) a dark cover from window creation until the first game frame\n'
            'void front_loading_done(void);\n', 1)
        fh.write_text(s); print('  front.h: startup cover')

    fm = host / 'front_mac.m'
    s = fm.read_text()
    if 'front_loading_done(void)' not in s:
        anchor = 'static NSWindow *g_win; static _Atomic int g_match_want;'
        if anchor not in s: print('  front_mac.m: no g_win anchor; startup cover skipped'); return
        block = anchor + '''   // the game's window; the frame rate to match (0 = not known yet), written by the present thread only
static NSView *g_boot_cover;   // (switch2mac) dark cover until the first game frame
static void boot_cover_show(void) {
    const char *e = getenv("DM_BOOT_COVER");
    if (e && !strcmp(e, "0")) return;
    NSView *cv = g_win.contentView;
    g_boot_cover = [[NSView alloc] initWithFrame:cv.bounds];
    g_boot_cover.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
    g_boot_cover.wantsLayer = YES;
    g_boot_cover.layer.backgroundColor = [NSColor colorWithWhite:0.035 alpha:1].CGColor;
    NSTextField *label = [NSTextField labelWithString:@"正在进入游戏"];
    label.frame = NSMakeRect(0, floor(cv.bounds.size.height / 2) + 24, cv.bounds.size.width, 28);
    label.autoresizingMask = NSViewWidthSizable | NSViewMinYMargin | NSViewMaxYMargin;
    label.alignment = NSTextAlignmentCenter;
    label.textColor = [NSColor colorWithWhite:0.92 alpha:1];
    label.font = [NSFont systemFontOfSize:18 weight:NSFontWeightMedium];
    NSProgressIndicator *spinner = [[NSProgressIndicator alloc] initWithFrame:NSMakeRect(floor((cv.bounds.size.width - 24) / 2), floor(cv.bounds.size.height / 2) - 24, 24, 24)];
    spinner.autoresizingMask = NSViewMinXMargin | NSViewMaxXMargin | NSViewMinYMargin | NSViewMaxYMargin;
    spinner.style = NSProgressIndicatorStyleSpinning;
    spinner.controlSize = NSControlSizeSmall;
    [spinner startAnimation:nil];
    [g_boot_cover addSubview:label];
    [g_boot_cover addSubview:spinner];
    [cv addSubview:g_boot_cover];
}
void front_loading_done(void) {
    if (!g_boot_cover) return;
    dispatch_async(dispatch_get_main_queue(), ^{
        [g_boot_cover removeFromSuperview];
        g_boot_cover = nil;
    });
}'''
        # replace only the declaration line, preserving the rest of its comment
        old = anchor + '   // the game\'s window; the frame rate to match (0 = not known yet), written by the present thread only'
        if old not in s: print('  front_mac.m: g_win line changed; startup cover skipped'); return
        s = s.replace(old, block, 1)
        old_show = ('        [win center];\n'
                    '        [win makeKeyAndOrderFront:nil];\n'
                    '        screen_refresh(win.screen ?: NSScreen.mainScreen);\n'
                    '        g_win = win;\n')
        new_show = ('        [win center];\n'
                    '        g_win = win;\n'
                    '        boot_cover_show();   // (switch2mac) hide the white startup backing\n'
                    '        [win makeKeyAndOrderFront:nil];\n'
                    '        screen_refresh(win.screen ?: NSScreen.mainScreen);\n')
        if old_show in s: s = s.replace(old_show, new_show, 1)
        else: print('  front_mac.m: window show block changed; cover may not appear')
        fm.write_text(s); print('  front_mac.m: startup cover')

    mtl = nx / 'dm/gfx/nvn/nvn_mtl.m'
    s = mtl.read_text()
    if 'front_loading_done(void)' not in s:
        anchor = '__attribute__((weak)) void front_progress(const char *title, long done, long total) { (void)title; (void)done; (void)total; }'
        if anchor not in s: print('  nvn_mtl.m: no front_progress weak anchor; startup cover skipped'); return
        line_end = s.find('\n', s.find(anchor)) + 1
        s = s[:line_end] + ('void front_loading_done(void);\n'
                            '__attribute__((weak)) void front_loading_done(void) {}   // (switch2mac) first-frame cover\n') + s[line_end:]
        start = s.find('static int present_now(')
        get = s.find('    if (!dr) return 0;\n', start)
        if start >= 0 and get >= 0:
            insert = get + len('    if (!dr) return 0;\n')
            s = s[:insert] + '    if (g_present_n == 1) front_loading_done();   // (switch2mac) first frame is about to be drawn\n' + s[insert:]
        else: print('  nvn_mtl.m: present_now drawable check changed; cover may stay visible')
        mtl.write_text(s); print('  nvn_mtl.m: remove startup cover at first present')


def main():
    if len(sys.argv) != 2: sys.exit(__doc__)
    nx = Path(sys.argv[1]).resolve(); host = nx / 'dm/host'; nvn = nx / 'dm/gfx/nvn'
    for f in (ROOT / 'tools/engine/s2m_ui.m', ROOT / 'tools/engine/s2m_share.m'):   # the overlay and panel; the shared shader list's offer (the same file as Mario Kart World's)
        src = f.read_bytes()
        if not (host / f.name).is_file() or (host / f.name).read_bytes() != src: (host / f.name).write_bytes(src); print(f'  {f.name} copied')
    mk = host / 'Makefile'; s = mk.read_text()
    if ' s2m_ui.m' not in s:
        if s.count('front_mac.m ') < 1: sys.exit(f'{mk}: no front_mac.m in the sources')
        mk.write_text(s.replace('front_mac.m ', 'front_mac.m s2m_ui.m s2m_share.m ', 1)); print('  Makefile: s2m_ui.m and s2m_share.m built with the host')
    gb = nx / 'dm/ios/tools/gen_build.py'
    if gb.is_file():
        s = gb.read_text()
        old = "if os.path.splitext(b)[0].endswith('_mac'): continue"
        new = "if os.path.splitext(b)[0].endswith('_mac') or b in ('s2m_ui.m', 's2m_share.m'): continue   # (switch2mac) macOS-only front end"
        if old in s and "b in ('s2m_ui.m', 's2m_share.m')" not in s:
            gb.write_text(s.replace(old, new, 1)); print('  gen_build.py: keep macOS-only switch2mac front end out of iOS')
    fm = host / 'front_mac.m'
    edit(fm, '#include "front.h"', '// (switch2mac) overlay and settings panel: s2m_ui.m\n'
         'void s2m_ui_attach(NSWindow *win, NSView *view, CAMetalLayer *layer, void (*release)(void), void (*resume)(void)); int s2m_ui_key(NSEvent *e);\n', 'declarations')
    # the settings panel takes the game's input while it is open: nxnative's own pair for that (since f0eea779, 2026-12-01: input_modal_begin / _end, as its text box
    # uses it), else the older input_release / input_resume (earlier nxnative, pokopia-native)
    hold = ('input_modal_begin', 'input_modal_end') if 'static void input_modal_begin(void)' in fm.read_text() else ('input_release', 'input_resume')
    edit(fm, 'v.layer = g_layer; [(DmGameView *)v fitDrawable];', f'        s2m_ui_attach(win, v, g_layer, {hold[0]}, {hold[1]});   // (switch2mac) the overlay and settings panel\n', 'overlay attached to the window')
    keys = ('if (e.type == NSEventTypeKeyDown && (e.modifierFlags & NSEventModifierFlagCommand)) return e;',   # nxnative's key monitor: ⌘ shortcuts go to the menu
            'if (cmd) return e;   // ⌘ shortcuts go to the menu')   # pokopia-native's (8c34a990: Shift, Control and Option as game keys, F1 its Settings window)
    edit(fm, next((k for k in keys if k in fm.read_text()), keys[0]),
         '            if (s2m_ui_key(e)) return nil;   // (switch2mac) keys 1 and 2, and every key while the settings panel is open\n', 'keys 1 and 2')
    mtl = nvn / 'nvn_mtl.m'
    if 's2m_fg_shown(void)' not in mtl.read_text():   # the overlay's shown frame rate with frame generation: the engine's count where it has one
        t = mtl.read_text()
        mtl.write_text(t.rstrip('\n') + '\nuint64_t s2m_fg_shown(void) { return %s; }   // (switch2mac) the overlay: pictures shown after a generated frame\n' % ('g_fg_shown' if 'static uint64_t g_fg_shown;' in t else '0'))
        print('  nvn_mtl.m: s2m_fg_shown')
    if 'mtl_cur_frame(void) {' not in mtl.read_text():
        edit(mtl, 'static _Atomic uint64_t g_cur_frame;', 'uint64_t mtl_cur_frame(void) { return atomic_load(&g_cur_frame); }   // (switch2mac) the overlay\'s frames per second\n', 'mtl_cur_frame')
    hn = nvn / 'hle_nvn.c'
    if 'void nvn_game_size(' not in hn.read_text():
        s = hn.read_text(); k = 'static const int *present_crop('
        if k not in s: sys.exit(f'{hn}: no present_crop')
        hn.write_text(s.replace(k, 'static _Atomic int g_game_w, g_game_h;   // (switch2mac) the size of the frame the game presents last (the overlay)\n'
                                   'void nvn_game_size(int *w, int *h) { *w = atomic_load(&g_game_w); *h = atomic_load(&g_game_h); }\n' + k, 1))
        edit(hn, 'const int *crop = present_crop(o->crop, (int)t->d.width, (int)t->d.height, lc);', '        atomic_store(&g_game_w, (int)t->d.width); atomic_store(&g_game_h, (int)t->d.height);   // (switch2mac)\n', 'nvn_game_size')
    s = hn.read_text()
    size_fn = 'void nvn_game_size(int *w, int *h) { *w = atomic_load(&g_game_w); *h = atomic_load(&g_game_h); }\n'
    if 'void nvn_game_size_set(' not in s:
        if size_fn not in s: sys.exit(f'{hn}: no nvn_game_size function')
        s = s.replace(size_fn, size_fn +
                      'void nvn_game_size_set(int w, int h) { atomic_store(&g_game_w, w); atomic_store(&g_game_h, h); }   // (switch2mac) other graphics layers report the presented size\n', 1)
        hn.write_text(s); print('  hle_nvn.c: nvn_game_size_set')
    vk = nx / 'dm/gfx/vk/hle_vk.m'
    if vk.is_file():
        s = vk.read_text(); before = s
        anchor = 'void dm_vi_layer_crop(int c[4]);   // hle_vi.c: x, y, w, h the game last cropped its layer to (all 0 = none)\n'
        if 'void nvn_game_size_set(int w, int h);' not in s:
            if anchor not in s: sys.exit(f'{vk}: no dm_vi_layer_crop declaration')
            s = s.replace(anchor, anchor + 'void nvn_game_size_set(int w, int h);   // (switch2mac) the overlay\'s game resolution\n', 1)
        line = '    *out = sc; return VK_SUCCESS;\n'
        call = '    nvn_game_size_set((int)ci->imageExtent.width, (int)ci->imageExtent.height);   // (switch2mac) the overlay\'s game resolution\n'
        if call not in s:
            if line not in s: sys.exit(f'{vk}: no swapchain success return')
            s = s.replace(line, call + line, 1)
        if s != before:
            vk.write_text(s); print('  hle_vk.m: Vulkan swapchain resolution for the overlay')
    bi = nx / 'scripts/build_ipa_from_nsp.py'   # a quick try (hermit.py --quick) also takes the game's shared shader list (S2M_SEEN), and builds a game whose profile has no shader_seen.tsv
    s = bi.read_text() if bi.is_file() else ''
    old = ("    return set(re.findall(r'^[0-9a-f]{16}\\b', g.table('shader_seen.tsv').read_text(errors='replace'), re.M))\n")
    if old in s:
        bi.write_text(s.replace(old, "    t = ''.join(f.read_text(errors='replace') for f in (g.table('shader_seen.tsv'), Path(os.environ.get('S2M_SEEN') or '/nonexistent')) if f.is_file())   # (switch2mac) and the shared list\n"
                                     "    return set(re.findall(r'^(?:[SC]\\t)?([0-9a-f]{16})(?:_[a-z]+)?\\b', t, re.M))\n", 1)); print('  build_ipa_from_nsp.py: quick tries take the shared shader list')
    elif s and 'S2M_SEEN' not in s: print('  build_ipa_from_nsp.py: no seen_listed of the known form: a quick try uses only the profile\'s own list')
    st = nx / 'dm/games/settings.py'
    s = st.read_text(); w = "    Path(sys.argv[4]).write_text(json.dumps(d,"
    if w not in s: sys.exit(f'{st}: no line with {w!r}')
    row = ("    # (switch2mac) platform-specific performance overlay\n"
           "    platform = os.environ.get('SETTINGS_PLATFORM') or 'ios'\n"
           "    if platform == 'mac':\n"
           "        # Mac: Hermit's compact / detailed / off overlay, after Fullscreen (s2m_ui.m reads DM_OVERLAY).\n"
           "        ov = {'env': 'DM_OVERLAY', 'kind': 'choice', 'section': 'Game', 'label': '性能悬浮层', 'default': 'compact', 'level': 'basic',\n"
           "              'note': '游戏中按 1 键循环切换：紧凑（FPS + 分辨率）→ 详细（图表、GPU、帧时间、CPU、内存）→ 关闭。',\n"
           "              'options': [['compact', '紧凑'], ['detailed', '详细'], ['off', '关闭']]}\n"
           "        at = next((i + 1 for i, r in enumerate(d['settings']) if r.get('env') == 'DM_FULLSCREEN'), 0)\n"
           "        if not any(r.get('env') == 'DM_OVERLAY' for r in d['settings']): d['settings'].insert(at, ov)\n"
           "    else:\n"
           "        # iOS has no key 1 or Mac overlay: use Apple's Metal HUD behind one real on / hide choice.\n"
           "        hud = next((r for r in d['settings'] if r.get('env') == 'DM_METAL_HUD'), None)\n"
           "        if hud is None:\n"
           "            hud = {'env': 'DM_METAL_HUD'}\n"
           "            d['settings'].insert(0, hud)\n"
           "        else:\n"
           "            d['settings'].remove(hud); d['settings'].insert(0, hud)\n"
           "        hud.update({'env': 'DM_METAL_HUD', 'kind': 'choice', 'section': 'Game', 'label': '性能悬浮层', 'note': '',\n"
           "                    'default': '0', 'options': [['1', '开启'], ['0', '隐藏']]})\n"
           "        hud.pop('on', None); hud.pop('off', None)\n")
    start = s.find("    # (switch2mac) the performance overlay's row")
    if start < 0: start = s.find("    # (switch2mac) platform-specific performance overlay")
    if start < 0:
        i = s.find(w)
        if i < 0: sys.exit(f'{st}: no write line for the performance overlay row')
        t = s[:i] + row + s[i:]
    else:
        end = s.find(w, start)
        if end < 0: sys.exit(f'{st}: performance overlay block has no write line after it')
        t = s[:start] + row + s[end:]
    if t != s:
        st.write_text(t); print('  settings.py: platform-specific performance overlay row')
    settings_zh(nx)
    settings_rows_zh(nx)
    picture_modes(nx)
    ios_pad_only(nx)
    game_marks_zh(nx)
    ios_launcher_zh(nx)
    mac_launcher_zh(nx)
    ios_permissions_zh(nx)
    ios_slim_shaders(nx)
    pokopia_language_zh(nx)
    fast_fusion_boost(nx)
    known_display_versions(nx)
    opt_out_prewarm_upload(nx)
    clone_chain_shader_image(nx)
    nvn_size_query_stub(nx)
    hid_service(nx)
    wonder_dlc_ounce(nx)
    if os.environ.get('S2M_LAN') == '1':
        lan_network(nx)
    else:
        raiders_mods(nx)
        hle_net_poll(nx)
    no_lag_pso_batch(nx)
    ea_fc27_f570(nx)
    cheats_bundle(nx)
    cheats_zh(nx)
    startup_cover(nx)


def hid_service(nx):   # IHidServer command 400: IsUsbFullKeyControllerEnabled, no input and an output bool
    """Answer the SDK query instead of returning the unimplemented HID result 0xf601.

    Splatoon 3's custom-room settings screen calls this on the statically linked
    HID proxy; without the case the SDK aborts the game (diag abort 0xf601).
    """
    path = nx / 'dm/host/hle_hid_sv.c'
    if not path.is_file():
        return
    s = path.read_text()
    if 'HID_CMD_IS_USB_FULL_KEY_CONTROLLER_ENABLED' in s or 'case 400:' in s:
        return
    enum = '    HID_CMD_STOP_JCMS = 0xc29,   // 3113\n'
    if enum not in s:
        print('  hle_hid_sv.c: command 400 enum anchor changed; skipped')
        return
    s = s.replace(enum, enum +
                  '    HID_CMD_IS_USB_FULL_KEY_CONTROLLER_ENABLED = 400,   // IsUsbFullKeyControllerEnabled\n', 1)
    server = s.find('static Result hid_server_answer')
    default = s.find('    default:\n', server)
    if server < 0 or default < 0:
        print('  hle_hid_sv.c: command 400 default anchor changed; skipped')
        return
    case = ('    case HID_CMD_IS_USB_FULL_KEY_CONTROLLER_ENABLED:\n'
            '        if (!hid_sv_no_bufs(r, 0)) return HID_BAD_REQUEST;\n'
            '        r->out[0] = 0;\n'
            '        r->out_len = 1;\n'
            '        return RES_OK;\n')
    path.write_text(s[:default] + case + s[default:])
    print('  hle_hid_sv.c: IsUsbFullKeyControllerEnabled (400) returns false')


def known_display_versions(nx):   # a dump has no NACP: profiles may name the display version of a main build the build rows do not list (Mario Kart World's 1.8.0)
    path = nx / 'dm/games/game.py'; s = path.read_text()
    if 'def display_versions(self):' in s: return
    marker = '    def build_modules(self):\n'
    if marker not in s: sys.exit(f'{path}: no build_modules method ({marker!r}): this engine version is not one Hermit knows')
    method = (
        "    def display_versions(self):   # (switch2mac) {main build ID: display version}, including profiles' known_display rows\n"
        "        out = {b['main'].lower(): b['display'] for b in self.builds().values() if 'main' in b}\n"
        "        for row in self.values('known_display'):\n"
        "            for item in row:\n"
        "                for pair in item.split():\n"
        "                    build, sep, display = pair.partition('=')\n"
        "                    if not sep or not re.fullmatch(r'[0-9a-fA-F]{32}', build) or not display:\n"
        "                        sys.exit(f'{self.dir / \"game.tsv\"}: known_display needs <32-digit main build ID>=<display version>: {pair}')\n"
        "                    out[build.lower()] = display\n"
        "        return out\n\n")
    s = s.replace(marker, method + marker, 1)
    old_vers = "    vers = ', '.join('{' + q(b['main']) + ', ' + q(b['display']) + '}' for b in g.builds().values() if 'main' in b)\n"
    new_vers = "    vers = ', '.join('{' + q(build) + ', ' + q(display) + '}' for build, display in g.display_versions().items())\n"
    if old_vers not in s: sys.exit(f'{path}: no display-version table of the known form')
    path.write_text(s.replace(old_vers, new_vers, 1))
    print('  game.py: known_display rows enter DM_GAME_DISPLAY_VERSIONS')


def opt_out_prewarm_upload(nx):   # switch2mac: never send pso_user.tsv to the nxnative Apps Script inbox without an explicit opt-in
    path = nx / 'dm/mac/launcher.c'; s = path.read_text()
    old = '    dm_prewarm_upload_schedule();\n'
    new = '    // (switch2mac) automatic prewarm upload is off; DM_PREWARM_UPLOAD_URL may opt a future diagnostic build in\n'
    if old in s:
        path.write_text(s.replace(old, new, 1)); print('  launcher.c: automatic prewarm upload off')

    path = nx / 'dm/mac/pack_app.py'; s = path.read_text()
    old_arg = ("    ap.add_argument('--prewarm-upload-url', default=os.environ.get('DM_PREWARM_UPLOAD_URL',\n"
               "                    endpoint.read_text(encoding='utf-8').strip() if endpoint.is_file() else None))\n")
    new_arg = ("    ap.add_argument('--prewarm-upload-url', default=os.environ.get('DM_PREWARM_UPLOAD_URL'))   "
               "# (switch2mac) upload endpoint only when explicitly requested\n")
    changed = False
    if old_arg in s: s = s.replace(old_arg, new_arg, 1); changed = True

    old_bt = "'NSBluetoothAlwaysUsageDescription': 'Connect Switch 2 Joy-Con and Pro Controllers over Bluetooth.',"
    new_bt = "'NSBluetoothAlwaysUsageDescription': '通过蓝牙连接 Switch 2 Joy-Con 和 Pro 手柄。',"
    if old_bt in s: s = s.replace(old_bt, new_bt); changed = True
    old_ln = "'NSLocalNetworkUsageDescription': 'Finds other players on this Wi-Fi for local play.',"
    new_ln = "'NSLocalNetworkUsageDescription': '用于在同一局域网中查找其他玩家，进行本地联机。',"
    if old_ln in s: s = s.replace(old_ln, new_ln); changed = True
    old_mic = "info['NSMicrophoneUsageDescription'] = f'{a.name} uses the microphone for in-game audio input.'"
    new_mic = "info['NSMicrophoneUsageDescription'] = f'{a.name} 使用麦克风进行游戏内音频输入。'"
    if old_mic in s: s = s.replace(old_mic, new_mic); changed = True
    if changed: path.write_text(s); print('  pack_app.py: prewarm upload opt-in; Chinese permission prompts')


def clone_chain_shader_image(nx):   # a finished b-<chain>.img is already a valid app library: clone it instead of writing a second ~40 GB image at pack time
    path = nx / 'dm/mac/pack_app.py'; s = path.read_text()
    old_copy = """def copy_msl(msl, msls, dst, clone):
    \"\"\"The shader libraries to dst, msl/<their name> in the app: an NVN game's as the one file dst.img, of what the host reads. Writing it costs the space of a copy, not a clone, as it leaves out the Mac build's sources\"\"\"
    if is_chain_library(msl): shader_lib.subset(msl, f'{dst}.img'); return
    dst.mkdir(parents=True); copy(msls, dst, clone)
"""
    new_copy = """def copy_msl(msl, msls, dst, clone):
    \"\"\"The shader libraries to dst, msl/<their name> in the app: an NVN game's as the one file dst.img, of what the host reads. A finished chain image is cloned; otherwise the app gets a filtered copy without the Mac build's sources.\"\"\"
    if is_chain_library(msl):
        image = Path(shader_lib.image_of(msl))
        if clone and image.is_file():
            dst.parent.mkdir(parents=True, exist_ok=True)
            run(['/bin/cp', '-c', image, f'{dst}.img'])
        else:
            shader_lib.subset(msl, f'{dst}.img')
        return
    dst.mkdir(parents=True); copy(msls, dst, clone)
"""
    old_clone = "    if is_chain_library(msl): clone['msl'] = False   # copy_msl writes it, which the free-space check below counts\n"
    new_clone = ("    if is_chain_library(msl):\n"
                 "            image = Path(shader_lib.image_of(msl))\n"
                 "            clone['msl'] = image.is_file() and can_clone(image, res)   # copy_msl clones the finished image when it can, otherwise writes a filtered one\n")
    changed = False
    if old_copy in s: s = s.replace(old_copy, new_copy, 1); changed = True
    if old_clone in s: s = s.replace(old_clone, new_clone, 1); changed = True
    if changed: path.write_text(s); print('  pack_app.py: clone a finished shader image instead of copying 40+ GB')


def nvn_size_query_stub(nx):
    """Keep a 3D texture's extent when the same NVN handle is also reflected as a 2D size query.

    Ace Combat 7's trueSKY cloud raytrace queries slot 131 as 2D while the bound texture is
    256x256x32.  The 1x1 zero fallback made get_width() return 1, which changes the cloud
    raymarch parameters and produces a moving rectangular hole.  The stand-in is zero if the
    slot is sampled, so an unbridgeable mismatch keeps its previous defined-zero behaviour.
    """
    path = nx / 'dm/gfx/nvn/nvn_mtl.m'
    s = path.read_text()
    if 'v = tex_fit_query_stub(' in s and 'static id<MTLTexture> tex_fit_query_stub(' in s: return
    anchors = (
        '// Whether single-slot encode_args replaces t with a typed zero dummy (tex_fit / buffer-texture fallback) rather than binding t or a view of it.\n',
        '// Single-slot texture fitting: returns a compatible view when one exists, or a typed zero texture for supported unbridgeable mismatches (otherwise nil so the caller reports tex_mis_note). Caller holds g_rmu\n',
    )
    anchor = next((candidate for candidate in anchors if candidate in s), None)
    helper = '''// (switch2mac) A size query and a sample of one NVN handle can be translated with different types. Metal has no 2D view of a 3D texture, but the query still needs the 3D texture's extent:
// a 1x1 zero dummy made get_width() 1, which Ace Combat 7's trueSKY cloud raytrace uses as a sampling parameter. Give such a slot a zero 2D texture of the queried extent.
// A shader that also samples it keeps the previous defined-zero behaviour; only the size it observes becomes right. Cached like tex_fit_view's compatible view.
static id<MTLTexture> tex_fit_query_stub(int tid, id<MTLTexture> t, MTLTextureType want, int dpf, uint64_t *rid) {
    if (t.textureType != MTLTextureType3D || (want != MTLTextureType2D && want != MTLTextureType2DArray)) return nil;
    if (tid < 0 || tid >= g_ntreg || !t.width || !t.height || t.width > 16384 || t.height > 16384) return nil;
    MTLPixelFormat pf = dpf == NVN_DPF_DEPTH ? MTLPixelFormatDepth32Float : dpf == NVN_DPF_UINT ? MTLPixelFormatR32Uint : dpf == NVN_DPF_SINT ? MTLPixelFormatR32Sint : MTLPixelFormatR8Unorm;
    uint64_t bytes = (uint64_t)t.width * t.height * (pf == MTLPixelFormatR8Unorm ? 1ull : 4ull);
    if (bytes > 4ull << 20) return nil;
    treg_t *r = &g_treg[tid];
    if (r->alt && r->alt_of == (__bridge void *)t && r->alt_type == (uint8_t)want) { *rid = r->alt_rid; return (__bridge id<MTLTexture>)r->alt; }
    if (r->alt) { defer_obj_unref((__bridge id)r->alt); CFRelease(r->alt); r->alt = r->alt_of = NULL; r->alt_rid = 0; }
    MTLTextureDescriptor *d = [MTLTextureDescriptor new];
    d.textureType = want; d.pixelFormat = pf; d.width = t.width; d.height = t.height; d.mipmapLevelCount = 1;
    if (want == MTLTextureType2DArray) d.arrayLength = 1;
    d.storageMode = MTLStorageModeShared; d.usage = MTLTextureUsageShaderRead;
    id<MTLTexture> v = [g_dev newTextureWithDescriptor:d];
    if (!v) { RED_ONCE(170, "cannot create a %lux%lu 2D size-query stub for a 3D texture: Metal format %lu", (unsigned long)t.width, (unsigned long)t.height, (unsigned long)pf); return nil; }
    res_add(v);
    r->alt = (void *)CFBridgingRetain(v); r->alt_of = (__bridge void *)t; r->alt_type = (uint8_t)want; r->alt_rid = v.gpuResourceID._impl;
    static int noted; if (noted++ < 8)
        MLOG("2D size-query stub: texture ID %d is 3D %lux%lux%lu; %lux%lu keeps its queried width and height (zero if sampled)", tid,
             (unsigned long)t.width, (unsigned long)t.height, (unsigned long)t.depth, (unsigned long)t.width, (unsigned long)t.height);
    *rid = r->alt_rid; return v;
}
'''
    if 'static id<MTLTexture> tex_fit_query_stub(' not in s:
        if not anchor:
            print('  nvn_mtl.m: no tex_fit fallback anchor; optional 3D size-query stub skipped for this engine')
            return
        s = s.replace(anchor, helper + anchor, 1)
    m = re.search(r'(static id<MTLTexture> tex_fit\(int tid.*?id<MTLTexture> v = tex_fit_view\(tid, t, want, rid\);\n    if \(v\) return v;\n)', s, re.S)
    if not m:
        print('  nvn_mtl.m: no tex_fit view call; optional 3D size-query stub skipped for this engine')
        return
    s = s[:m.end(1)] + '    v = tex_fit_query_stub(tid, t, want, dpf, rid);   // (switch2mac) keep a size query\'s 3D extent when Metal cannot make the declared 2D view\n' + s[m.end(1):]
    path.write_text(s); print('  nvn_mtl.m: 3D size-query stand-in keeps the queried extent')


def wonder_dlc_ounce(nx):   # the Switch 1 Wonder program only counts its add-on content when pl reports Switch 2
    if os.environ.get('DM_GAME') != '010015100B514000': return
    path = nx / 'dm/host/hle_sdk16.c'; s = path.read_text()
    old = 'HLE_FORCE("_ZN2nn2pl16IsRunningOnOunceEv", "running on Switch 2: no", unsigned, h_pl_IsOunce, void) { return 0; }'
    new = ('HLE_FORCE("_ZN2nn2pl16IsRunningOnOunceEv", "Switch 1 Wonder reports Switch 2 so its Bellabel Park add-on is listed", unsigned, h_pl_IsOunce, void) '
           '{ return 1; }   // (switch2mac)')
    if old in s:
        path.write_text(s.replace(old, new, 1)); print('  hle_sdk16.c: Wonder reports Switch 2 for its add-on content')


def raiders_mods(nx):
    """Splatoon Raiders host mods, keyed to the exact v65536 main build ID."""
    if os.environ.get('DM_GAME') != '0400380020056000': return
    src = ROOT / 'tools/engine/raiders'; host = nx / 'dm/host'
    for name in ('hle_raiders_mods.c', 'dm_raiders_mods.h', 'dm_raiders_weapons.inc'):
        data = (src / name).read_bytes()
        if not (host / name).is_file() or (host / name).read_bytes() != data:
            (host / name).write_bytes(data); print(f'  {name} copied')

    dmh = host / 'dm.h'; s = dmh.read_text()
    changed = False
    names = ('OBS_RAIDERS_INK', 'OBS_RAIDERS_SHOOTER', 'OBS_RAIDERS_MOVE', 'OBS_RAIDERS_SHOOT_READY', 'OBS_RAIDERS_FINISH')
    ids = {}
    for name in names:
        m = re.search(rf'\b{name}\s*=\s*(\d+)', s)
        if m: ids[name] = int(m.group(1))
    if len(ids) != len(names):
        m = re.search(r'(?m)^(\s*)OBS_MAX\s*=\s*(\d+)\s*\};', s)
        if not m: sys.exit(f'{dmh}: no OBS_MAX for Splatoon Raiders observation gates')
        base = int(m.group(2))
        if ids:   # upgrade an engine already carrying the first four Raiders gates
            finish = max(ids.values()) + 1
            ids[names[4]] = finish
            add = f'{m.group(1)}OBS_RAIDERS_FINISH = {finish},   // (switch2mac) player-position completion gate\n'
            s = s[:m.start()] + add + f'{m.group(1)}OBS_MAX = {max(base, finish + 1)} }};' + s[m.end():]
        else:
            ids = {name: base + i for i, name in enumerate(names)}
            add = (f'{m.group(1)}OBS_RAIDERS_INK = {ids[names[0]]}, OBS_RAIDERS_SHOOTER = {ids[names[1]]},\n'
                   f'{m.group(1)}OBS_RAIDERS_MOVE = {ids[names[2]]}, OBS_RAIDERS_SHOOT_READY = {ids[names[3]]},\n'
                   f'{m.group(1)}OBS_RAIDERS_FINISH = {ids[names[4]]},   // (switch2mac) Splatoon Raiders host mods\n')
            s = s[:m.start()] + add + f'{m.group(1)}OBS_MAX = {base + len(names)} }};' + s[m.end():]
        changed = True
    if 'int dm_guest_heap_readable(uint64_t addr, size_t len);' not in s:
        anchor = 'int dm_guest_heap_read(uint64_t addr, void *out, size_t len);'
        if anchor not in s: sys.exit(f'{dmh}: no guest heap read declaration for Splatoon Raiders mods')
        s = s.replace(anchor, 'int dm_guest_heap_readable(uint64_t addr, size_t len);   // (switch2mac) contiguous guest heap range check\n' + anchor, 1)
        changed = True
    if 'uint64_t dm_gate_nest_enter(void);' not in s:
        anchor = 'int dm_guest_heap_readable(uint64_t addr, size_t len);   // (switch2mac) contiguous guest heap range check\n'
        if anchor not in s: sys.exit(f'{dmh}: no Raiders heap declaration for nested gate calls')
        s = s.replace(anchor, anchor +
                      'uint64_t dm_gate_nest_enter(void);   // (switch2mac) temporary lower top for guest code called from an observation callback\n'
                      'void dm_gate_nest_leave(uint64_t saved_top);\n', 1)
        changed = True
    if changed: dmh.write_text(s); print('  dm.h: Splatoon Raiders observation gates and heap check')

    tc = host / 'thread.c'; s = tc.read_text()
    if 'uint64_t dm_gate_nest_enter(void)' not in s:
        anchor = 'void dm_gate_nested(uint64_t sp) { die("SVC gate entered on its own gate stack (sp %#llx): a gate handler ran guest code", (unsigned long long)sp); }\n'
        helper = '''
// (switch2mac) Let a Raiders observation callback call the game's own equipment
// function. The nested SVC uses a temporary top below the callback's C frames;
// the per-thread normal top is restored as soon as that guest call returns.
uint64_t dm_gate_nest_enter(void) {
    uintptr_t stub = (uintptr_t)pthread_getspecific(g_keygate);
    if (!stub) return 0;
    int64_t slot = (int64_t)((stub - (uintptr_t)dm_gate_stubs) / 16);
    if (slot < 0 || slot >= GATE_SLOTS) return 0;
    uintptr_t top = (uintptr_t)dm_gate_top[slot];
    uintptr_t here = (uintptr_t)__builtin_frame_address(0);
    const uintptr_t reserve = 256 << 10;
    if (!top || here >= top || top - here >= GATE_STACK_SIZE) return 0;
    if (here < top - GATE_STACK_SIZE + reserve + 0x10000) return 0;
    dm_gate_top[slot] = (uint64_t)((here - reserve) & ~15ull);
    return top;
}

void dm_gate_nest_leave(uint64_t saved_top) {
    uintptr_t stub = (uintptr_t)pthread_getspecific(g_keygate);
    if (!stub || !saved_top) return;
    int64_t slot = (int64_t)((stub - (uintptr_t)dm_gate_stubs) / 16);
    if (slot >= 0 && slot < GATE_SLOTS) dm_gate_top[slot] = saved_top;
}
'''
        if anchor not in s: sys.exit(f'{tc}: no dm_gate_nested anchor for Splatoon Raiders nested calls')
        tc.write_text(s.replace(anchor, anchor + helper, 1))
        print('  thread.c: temporary nested SVC gate top for Raiders weapon calls')

    patch = nx / 'dm/games/0400380020056000/patches.py'
    patch.parent.mkdir(parents=True, exist_ok=True)
    text = (src / 'patches.py.in').read_text()
    for name, value in ids.items(): text = text.replace(f'@{name}@', str(value))
    if '@OBS_RAIDERS_' in text: sys.exit(f'{src / "patches.py.in"}: unresolved observation gate')
    if not patch.is_file() or patch.read_text() != text:
        patch.write_text(text); print('  Splatoon Raiders: four v65536 observation gates')

    di = host / 'dm_input.h'; s = di.read_text()
    if 'void dm_input_current(' not in s:
        m = re.search(r'(?m)^uint64_t dm_input_samples\(void\);[^\n]*', s)
        if not m: sys.exit(f'{di}: no dm_input_samples anchor for Splatoon Raiders mods')
        s = s[:m.end()] + '\nvoid dm_input_current(uint64_t *buttons, int32_t *lx, int32_t *ly);   // (switch2mac) non-consuming player-1 input for host mods' + s[m.end():]
        di.write_text(s); print('  dm_input.h: dm_input_current for Splatoon Raiders mods')

    hid = host / 'hle_hid.c'; s = hid.read_text()
    if '#include "dm_raiders_mods.h"' not in s:
        anchor = '#include "dm_input.h"\n'
        if anchor not in s: sys.exit(f'{hid}: no dm_input.h include for Splatoon Raiders mods')
        s = s.replace(anchor, anchor + '#include "dm_raiders_mods.h"   // (switch2mac)\n', 1)
        hid.write_text(s)
    s = hid.read_text()
    if 'void dm_input_current(' not in s:
        anchor = 'static void fill(NpadState *s, uint32_t id, uint32_t style) {'
        helper = '''// (switch2mac) Current player-1 input without consuming a press latch: the
// Splatoon Raiders flight hook reads it while checking the player object.
void dm_input_current(uint64_t *buttons, int32_t *lx, int32_t *ly) {
    *buttons = atomic_load(&g_btn) | atomic_load(&g_sc_btn) | atomic_load(&g_pad_btn[0]);
    uint64_t k = atomic_load(&g_axes), p = atomic_load(&g_pad_axes[0]), c = atomic_load(&g_sc_axes);
    *lx = pick(pick(ax(k, 0), ax(p, 0)), ax(c, 0));
    *ly = pick(pick(ax(k, 1), ax(p, 1)), ax(c, 1));
}

'''
        if anchor not in s: sys.exit(f'{hid}: no fill() anchor for Splatoon Raiders input')
        s = s.replace(anchor, helper + anchor, 1)
        hid.write_text(s); print('  hle_hid.c: current input for Splatoon Raiders flight')
    s = hid.read_text()
    if 'dm_raiders_mods_filter_input(&b' not in s:
        anchor = '    if (atomic_load(&g_hold)) { b = 0; memset(a, 0, sizeof a); }   // an applet is in front: the game reads nothing (the latches were taken all the same)\n'
        if anchor not in s: sys.exit(f'{hid}: no held-input line for Splatoon Raiders filtering')
        s = s.replace(anchor, anchor + '    dm_raiders_mods_filter_input(&b, &a[0], &a[1]);   // (switch2mac) flight / swim input\n', 1)
        hid.write_text(s); print('  hle_hid.c: Splatoon Raiders flight input filtering')


def cheats_bundle(nx):   # seed bundled cheats into Application Support so the signed app itself is never modified
    launcher = nx / 'dm/mac/launcher.c'; original_launcher = launcher.read_text(); s = original_launcher
    if '#include <dirent.h>' not in s:
        anchor = '#include <CoreFoundation/CoreFoundation.h>\n'
        if anchor not in s: sys.exit(f'{launcher}: no CoreFoundation include for bundled cheats')
        s = s.replace(anchor, anchor + '#include <dirent.h>   // (switch2mac) seed bundled cheats\n', 1)
    helper_anchor = 'static void mkdirs(const char *path) {   // mkdir -p\n'
    helper = '''// (switch2mac) Copy bundled cheat definitions once into the writable Application Support folder.
// The host stores .enabled/.values/.cheats-off files beside them, so DM_CHEATS must never point into the signed app.
static void seed_cheats(const char *src, const char *dst) {
    DIR *d = opendir(src); if (!d) return;
    mkdir(dst, 0755);
    for (struct dirent *e; (e = readdir(d));) {
        const char *dot = strrchr(e->d_name, '.');
        if (e->d_name[0] == '.' || !dot || (strcmp(dot, ".txt") && strcmp(dot, ".cheats.toml"))) continue;
        char a[PATH_MAX], b[PATH_MAX];
        int na = snprintf(a, sizeof a, "%s/%s", src, e->d_name), nb = snprintf(b, sizeof b, "%s/%s", dst, e->d_name);
        if (na < 0 || (size_t)na >= sizeof a || nb < 0 || (size_t)nb >= sizeof b || access(b, F_OK) == 0) continue;
        int fi = open(a, O_RDONLY), fo = open(b, O_WRONLY | O_CREAT | O_EXCL, 0644);
        if (fi < 0 || fo < 0) { if (fi >= 0) close(fi); if (fo >= 0) close(fo); continue; }
        char buf[65536]; ssize_t n; int ok = 1;
        while ((n = read(fi, buf, sizeof buf)) > 0) if (write(fo, buf, (size_t)n) != n) { ok = 0; break; }
        if (n < 0) ok = 0;
        close(fi); if (close(fo) && ok) ok = 0;
        if (!ok) unlink(b);
    }
    closedir(d);
}

'''
    if 'static void seed_cheats(' not in s:
        if helper_anchor not in s: sys.exit(f'{launcher}: no mkdirs anchor for bundled cheats')
        s = s.replace(helper_anchor, helper + helper_anchor, 1)
    olds = (
        ('\n    setenv("DM_ROOT", sup, 0); setenv("DM_ROMFS", romfs, 0); setenv("DM_SAVE", save, 0); setenv("DM_TEMP", temp, 0);\n',
         '\n    setenv("DM_ROOT", sup, 0); setenv("DM_ROMFS", romfs, 0); setenv("DM_SAVE", save, 0); setenv("DM_TEMP", temp, 0);\n'
         '    snprintf(cheats, sizeof cheats, "%s/cheats", sup);   // (switch2mac) writable cheat state\n'
         '    snprintf(p, sizeof p, "%s/cheats", res); seed_cheats(p, cheats); setenv("DM_CHEATS", cheats, 0);\n'),
        ('\n    setenv("DM_ROOT", sup, 0); setenv("DM_ROMFS", romfs, 0); setenv("DM_TEMP", temp, 0);\n',
         '\n    setenv("DM_ROOT", sup, 0); setenv("DM_ROMFS", romfs, 0); setenv("DM_TEMP", temp, 0);\n'
         '    snprintf(cheats, sizeof cheats, "%s/cheats", sup);   // (switch2mac) writable cheat state\n'
         '    snprintf(p, sizeof p, "%s/cheats", res); seed_cheats(p, cheats); setenv("DM_CHEATS", cheats, 0);\n'),
    )
    if 'seed_cheats(p, cheats)' not in s:
        old, add = next(((a, b) for a, b in olds if a in s), (None, None))
        if not old: sys.exit(f'{launcher}: no DM_ROOT line for bundled cheats')
        s = s.replace(old, add, 1)
    old_decl = '    char contents[PATH_MAX], res[PATH_MAX], host[PATH_MAX], dm[PATH_MAX], romfs[PATH_MAX], p[PATH_MAX];\n'
    new_decl = '    char contents[PATH_MAX], res[PATH_MAX], host[PATH_MAX], dm[PATH_MAX], romfs[PATH_MAX], p[PATH_MAX], cheats[PATH_MAX];\n'
    if 'cheats[PATH_MAX]' not in s:
        if old_decl not in s: sys.exit(f'{launcher}: no path declarations for bundled cheats')
        s = s.replace(old_decl, new_decl, 1)
    if s != original_launcher and 'seed_cheats(p, cheats)' in s and 'static void seed_cheats(' in s:
        launcher.write_text(s); print('  launcher.c: seed bundled cheats into Application Support')

    pack = nx / 'dm/mac/pack_app.py'; s = pack.read_text()
    if "add_argument('--cheats'" not in s:
        anchor = "    ap.add_argument('--env-file', help='environment switches baked in (Resources/dm/env.txt)')\n"
        if anchor not in s: sys.exit(f'{pack}: no --env-file argument for --cheats')
        s = s.replace(anchor, anchor + "    ap.add_argument('--cheats', help='(switch2mac) an Atmosphère cheat .txt bundled as Resources/cheats/<build ID>.txt')\n", 1)
        pack.write_text(s); print('  pack_app.py: --cheats argument')
    s = pack.read_text()
    old = "        for name in ('out', 'host', 'patched', 'romfs', 'msl', 'tables', 'font', 'aoc', 'pso', 'pso_pairs', 'env_file', 'settings', 'icon', 'html'):\n"
    new = "        for name in ('out', 'host', 'patched', 'romfs', 'msl', 'tables', 'font', 'aoc', 'pso', 'pso_pairs', 'env_file', 'settings', 'icon', 'html', 'cheats'):\n"
    if "'cheats')" not in s and old in s:
        s = s.replace(old, new, 1); pack.write_text(s); print('  pack_app.py: resolve the cheats path')
    s = pack.read_text()
    anchor = "        mods, msls, pso, tables, pairs, fonts, files = selected_inputs(a)\n"
    add = ("        if a.cheats:\n"
           "            cheat = Path(a.cheats)\n"
           "            if not cheat.is_file(): raise SystemExit(f'no cheat file at {cheat}')\n"
           "            files.append(cheat)\n")
    if 'cheat = Path(a.cheats)' not in s:
        if anchor not in s: sys.exit(f'{pack}: no selected_inputs line for --cheats')
        s = s.replace(anchor, anchor + add, 1); pack.write_text(s); print('  pack_app.py: cheats in the reuse key')
    s = pack.read_text()
    if "res / 'cheats'" not in s:
        m = re.search(r"(?m)^( *)if a\.settings: shutil\.copyfile\(a\.settings, dm / 'launcher\.json'\)\n", s)
        if not m: sys.exit(f'{pack}: no settings copy line for --cheats')
        ind = m.group(1)
        add = (f"{ind}if a.cheats:\n"
               f"{ind}    step('cheats'); (res / 'cheats').mkdir(); shutil.copyfile(a.cheats, res / 'cheats' / Path(a.cheats).name)\n")
        s = s[:m.end()] + add + s[m.end():]; pack.write_text(s); print('  pack_app.py: copy cheats into the app')

    build = nx / 'scripts/build_ipa_from_nsp.py'; s = build.read_text()
    if 'def mac_app(' not in s: sys.exit(f'{build}: no mac_app for --cheats')
    if not re.search(r'(?m)^def mac_app\([^\n]*cheats=None\):', s):
        s, n = re.subn(r'(?m)^(def mac_app\([^\n]*?)(\):)$', r'\1, cheats=None\2', s, count=1)
        if n != 1: sys.exit(f'{build}: mac_app signature not understood for --cheats')
        build.write_text(s); print('  build_ipa_from_nsp.py: mac_app cheats parameter')
    s = build.read_text()
    anchor = "        if v: cmd += [opt, v]\n"
    if "cmd += ['--cheats'" not in s:
        if anchor not in s: sys.exit(f'{build}: no mac_app option loop for --cheats')
        s = s.replace(anchor, anchor + "    if cheats: cmd += ['--cheats', Path(os.path.expanduser(cheats)).resolve()]\n", 1)
        build.write_text(s); print('  build_ipa_from_nsp.py: pass cheats to pack_app')
    s = build.read_text()
    anchor = "    ap.add_argument('--env-file', help='environment switches for a diagnostic build (one KEY=VALUE per line)')\n"
    if "add_argument('--cheats'" not in s:
        if anchor not in s: sys.exit(f'{build}: no --env-file argument for --cheats')
        s = s.replace(anchor, anchor + "    ap.add_argument('--cheats', help='(switch2mac) an Atmosphère cheat .txt bundled in the Mac app')\n", 1)
        build.write_text(s); print('  build_ipa_from_nsp.py: --cheats argument')
    s = build.read_text()
    calls = (
        ("                gpu_opt, programs, control, prebake, runtime_python=runtime_python, romfs=romfs)\n",
         "                gpu_opt, programs, control, prebake, runtime_python=runtime_python, romfs=romfs, cheats=args.cheats)\n"),
        ("                gpu_opt, programs, control, prebake)\n",
         "                gpu_opt, programs, control, prebake, cheats=args.cheats)\n"),
        ("                (args.gpu or PSO_GPUS).strip(), programs, control)\n",
         "                (args.gpu or PSO_GPUS).strip(), programs, control, args.cheats)\n"),
        ("                (args.gpu or PSO_GPUS).strip(), programs, control, PREBAKE if args.prebake is None else args.prebake)\n",
         "                (args.gpu or PSO_GPUS).strip(), programs, control, PREBAKE if args.prebake is None else args.prebake, args.cheats)\n"),
        ("                (args.gpu or PSO_GPUS).strip(), programs, control, PREBAKE if args.prebake is None else args.prebake, runtime_python=runtime_python, romfs=romfs)\n",
         "                (args.gpu or PSO_GPUS).strip(), programs, control, PREBAKE if args.prebake is None else args.prebake, runtime_python=runtime_python, romfs=romfs, cheats=args.cheats)\n"),
        ("                (args.gpu or PSO_GPUS).strip(), programs, control, PREBAKE if args.prebake is None else args.prebake, runtime_python=runtime_python)\n",
         "                (args.gpu or PSO_GPUS).strip(), programs, control, PREBAKE if args.prebake is None else args.prebake, runtime_python=runtime_python, cheats=args.cheats)\n"),
        ("                gpu_opt, programs, control, PREBAKE if args.prebake is None else args.prebake, runtime_python=runtime_python, romfs=romfs)\n",
         "                gpu_opt, programs, control, PREBAKE if args.prebake is None else args.prebake, runtime_python=runtime_python, romfs=romfs, cheats=args.cheats)\n"),
        ("                gpu_opt, programs, control, prebake, runtime_python=runtime_python, romfs=romfs, romfs_overlay=overlay_spec)\n",
         "                gpu_opt, programs, control, prebake, runtime_python=runtime_python, romfs=romfs, romfs_overlay=overlay_spec, cheats=args.cheats)\n"),
    )
    for old, new in calls:
        if old in s:
            s = s.replace(old, new, 1); build.write_text(s); print('  build_ipa_from_nsp.py: pass args.cheats to mac_app'); break
    else:
        if not re.search(r'mac_app\([^;]*args\.cheats\)', s, re.S): print('  build_ipa_from_nsp.py: mac_app call does not take cheats')


def cheats_zh(nx):   # the upstream Cheats window and load report, in Chinese
    front = nx / 'dm/host/front_mac.m'; s = front.read_text(); n = 0
    for old, new in (
        ('@"Cheats"', '@"金手指"'),
        ('@"Show Cheats Window"', '@"显示金手指窗口"'),
        ('@"Cheats On"', '@"启用金手指"'),
        ('@"Restore Saved Cheats (safe mode)"', '@"恢复已保存的金手指（安全模式）"'),
        ('@"Cheats for %@ (another version of the game)"', '@"%@ 的金手指（游戏其他版本）"'),
        ('@"No cheats for %@"', '@"%@ 没有可用金手指"'),
        ('@"Reload cheats"', '@"重新加载金手指"'),
        ('@"Open cheats folder"', '@"打开金手指文件夹"'),
        ('@"Last run ended unexpectedly with cheats on: all are off."', '@"上次启用金手指后异常退出；本次全部关闭。"'),
        ('@"Restore"', '@"恢复"'),
        ('@"Select All"', '@"全选"'),
        ('@"Deselect All"', '@"取消全选"'),
        ('@"Search"', '@"搜索"'),
        ('@"Open Folder"', '@"打开文件夹"'),
        ('@"Reload"', '@"重新加载"'),
        ('@"Find Cheats…"', '@"查找金手指…"'),
        ('@"Report"', '@"报告"'),
        ('@"Looking…"', '@"正在查找…"'),
        ('@"Apply"', '@"应用"'),
        ('@"Copy Command"', '@"复制命令"'),
        ('@"Show what it writes now, and its note"', '@"显示当前将写入的内容和说明"'),
        ('@"Details"', '@"详情"'),
        ('@"Value (%s, %s)"', '@"数值（%s，%s）"'),
        ('@"Left out of this build: %@ — %@"', '@"此构建未包含：%@ — %@"'),
        ('@"Cheats for %@: another version of the game, its addresses do not fit this one"', '@"%@ 的金手指属于另一个游戏版本，地址不适用于当前版本"'),
        ('@"%@: anchored cheats, not compiled for this build yet"', '@"%@：锚定金手指尚未针对此构建编译"'),
        ('@"Copied (run it in the nxnative folder): "', '@"已复制（请在 nxnative 目录运行）："'),
        ('@"Cheats are off: no cheats folder (DM_CHEATS or DM_ROOT is not set)"', '@"金手指已关闭：没有金手指文件夹（未设置 DM_CHEATS 或 DM_ROOT）"'),
        ('@"%@: %d cheats, %d on%@"', '@"%@：共 %d 个金手指，已启用 %d 个%@"'),
        ('@", %d master"', '@"，%d 个主代码"'),
        ('@"No cheat files of this game in Ryujinx, the yuzu family or an SD card"', '@"未在 Ryujinx、yuzu 系列或 SD 卡中找到此游戏的金手指文件"'),
        ('@"Cancel"', '@"取消"'),
        ('@"Is “%@” for this version of the game?"', '@"“%@”适用于当前游戏版本吗？"'),
        ('@"Its name does not say which build it is for. It will be used as the cheats of %@."', '@"文件名没有标明游戏版本。将作为 %@ 的金手指使用。"'),
        ('@"Use for This Build"', '@"用于当前构建"'),
        ('@"Replace %@?"', '@"替换 %@？"'),
        ('@"The current one is kept as %@.bak (an older %@.bak is replaced)."', '@"当前文件将保留为 %@.bak（旧的 %@.bak 会被替换）。"'),
        ('@"Replace"', '@"替换"'),
        ('@" (apply once)"', '@"（单次应用）"'),
        ('@" — master code (always on)"', '@" — 主代码（始终启用）"'),
        ('@" (nxnative only)"', '@"（仅 nxnative）"'),
        ('@"\\nRun by nxnative itself: it keeps the highest value seen since it was turned on; other engines see an empty entry."', '@"\\n由 nxnative 自身执行：保留启用后见过的最高值；其他引擎会显示为空条目。"'),
        ('@"\\nApplied once: it writes one pass, then turns itself off."', '@"\\n只应用一次：写入一个周期后自动关闭。"'),
        ('@"\\nSwitching it off puts the game\'s original code back."', '@"\\n关闭时会恢复游戏原始代码。"'),
        ('@"\\nResolved weakly for this build: check its effect."', '@"\\n此构建使用弱锚点定位，请确认实际效果。"'),
        ('@"%@ (build %@)"', '@"%@（构建 %@）"'),
        ('@"build %@"', '@"构建 %@"'),
        ('@"Window"', '@"窗口"'),
        ('@"Enter Full Screen"', '@"进入全屏"'),
        ('@"Quit "', '@"退出 "'),
    ):
        if old in s: n += s.count(old); s = s.replace(old, new)
    if n: front.write_text(s); print(f'  front_mac.m: Chinese cheats window ({n} strings)')

    host = nx / 'dm/host/hle_cheats.c'; s = host.read_text(); n = 0
    for old, new in (
        ('Build %s%s%s%s: %d cheats (%d on, %d master, %d broken)', '构建 %s%s%s%s：%d 个金手指（%d 已启用，%d 主代码，%d 损坏）'),
        (', %d labels (%d sections)', '，%d 个标签（%d 个分区）'),
        ('Duplicate names (saved as \\"Name #2\\", …):', '重复名称（后续保存为「名称 #2」等）：'),
        ('%d lines that are not code words were ignored (the first: line %d)\\n', '%d 行不是金手指代码，已忽略（首个位于第 %d 行）\\n'),
        ('%d headers glued to a code line were split off\\n', '%d 个与代码写在同一行的标题已拆分\\n'),
        ('Toggles carried over from %s (no %s.enabled yet)\\n', '开关状态继承自 %s（尚无 %s.enabled）\\n'),
        ('Safe mode: the last run ended without a clean exit while cheats were on; every cheat starts off\\n', '安全模式：上次启用金手指后异常退出，本次所有金手指默认关闭\\n'),
        ('The master switch is off: no cheat runs\\n', '主开关已关闭：不会执行金手指\\n'),
        ('%d cheats were left out when this file was compiled\\n', '编译此文件时排除了 %d 个金手指\\n'),
        ("Over Atmosphère's limits (a Switch refuses them): %d cheats (0x80), %d cheats over 0x100 words, %d words enabled (0x400)\\n", '超过 Atmosphère 上限（Switch 会拒绝）：%d 个金手指（0x80），%d 个超过 0x100 字，启用的代码共 %d 字（0x400）\\n'),
        ('a label, not a cheat', '这是分组标签，不是金手指'),
        ('does not run:%s', '不会执行：%s'),
        ('%s: not mapped right now', '%s：当前尚未映射'),
        ('%s: %s now, kept at least %s (the highest seen)', '%s：当前为 %s，至少保持为 %s（启用后见过的最高值）'),
        ('%s: %s now; turned on, it never goes below the highest value it reaches', '%s：当前为 %s；启用后不会低于曾达到的最高值'),
        ('writes nothing right now (a condition is not met, or a patch\'s code is not the original any more)', '当前没有写入（条件未满足，或补丁目标已不是原始代码）'),
        (' (already)', '（已是该值）'),
    ):
        if old in s: n += s.count(old); s = s.replace(old, new)
    if n: host.write_text(s); print(f'  hle_cheats.c: Chinese cheats report ({n} strings)')


def hle_net_poll(nx):   # cap the offline poll/select idle wait at 100 ms: Mario Kart World otherwise stalls for ~14 s at "return to home" / before the course select (0 fps)
    path = nx / 'dm/host/hle_net.c'; s = path.read_text()
    old = "static int sk_idle(int64_t ms) { dm_guest_sleep_ns((ms < 0 ? 100 : ms) * 1000000); return 0; }"
    new = "static int sk_idle(int64_t ms) { if (ms > 100) ms = 100; dm_guest_sleep_ns((ms < 0 ? 100 : ms) * 1000000); return 0; }"
    if old in s:
        path.write_text(s.replace(old, new, 1)); print('  hle_net.c: poll idle capped at 100 ms')


def no_lag_pso_batch(nx):   # No Lag Kart's 1.8.0 archive: a 1000-base batch spent over an hour in metal-tt on this Mac; 200-base batches finish it in about 2 minutes
    marker = nx / 'mkw/pso/pso_manifest_merged_180.tsv'
    path = nx / 'dm/gfx/tools/pso_offline.py'
    if not marker.is_file() or not path.is_file(): return
    s = path.read_text()
    old = "BATCH = 1000   # bases per metal-tt run: Odyssey's largest compiler lifetime footprint at this size was 2.065 GiB on an 8 GB M2"
    new = "BATCH = 200   # (switch2mac) No Lag Kart's 1.8.0 archive: 1000-base batch 3 spent over an hour in metal-tt on this Mac"
    if old in s:
        path.write_text(s.replace(old, new, 1)); print('  pso_offline.py: No Lag Kart pipeline batches capped at 200 bases')


def ea_fc27_f570(nx):   # port codeVerine/nxnative PR #2's still-needed v524288 build row onto the newer dynamic-locator engine
    if os.environ.get('DM_GAME') != '0100C49025D3E000': return
    path = nx / 'dm/games/0100C49025D3E000/game.tsv'
    if not path.is_file(): return
    s = path.read_text()
    row = 'build\tv524288\t1.8d.f570\tmain=464512b32a94dd3b6517a5b5d711d0d0\tsdk=fed212d6e0963706f9f4b16ea5d65879\n'
    t = s
    if row not in t:
        lines = t.splitlines(True)
        at = next((i for i, line in enumerate(lines) if line.startswith('package\t')), None)
        if at is None: sys.exit(f'{path}: no package row for EA SPORTS FC 27 1.8d.f570')
        lines.insert(at, row)
        t = ''.join(lines)
    t = re.sub(r'(?m)^package\t[^\n]*$', 'package\tv524288', t, count=1)
    t = re.sub(r'(?m)^shader_versions\t[^\n]*$', 'shader_versions\tv524288', t, count=1)
    if t != s:
        path.write_text(t)
        print('  EA SPORTS FC 27: register update 1.8d.f570 (v524288)')


def lan_network(nx):
    path = ROOT / 'tools/engine/lan/patch.py'
    if not path.is_file(): sys.exit(f'{path}: no LAN host patch')
    import subprocess
    subprocess.run([sys.executable, str(path), str(nx)], check=True)


def settings_zh(nx):   # switch2mac's Chinese labels/notes for the generic rows a game's key-2 panel shows (idempotent: the English lines are gone after the first run)
    path = nx / 'dm/games/settings.tsv'; s = path.read_text(); changed = False
    for old, new in (
        ("DM_OPMODE\tchoice\t1=Docked,0=Handheld\tDM_GAME_OPMODE\talways\tGame\tConsole mode\t\tlevel=basic",
         "DM_OPMODE\tchoice\t1=底座模式,0=掌机模式\tDM_GAME_OPMODE\talways\tGame\t主机模式\t\tlevel=basic"),
        ("DM_PRESENT_UPSCALE\tchoice\toff=Standard,metalfx=MetalFX\toff\talways\tGame\tUpscaling\tUses more GPU time and can increase heat.",
         "DM_PRESENT_UPSCALE\tchoice\toff=标准,metalfx=MetalFX\toff\talways\tGame\t画面放大\t会占用更多 GPU 时间，可能增加发热。"),
        ("DM_PRESENT_UPSCALE\tchoice\toff=Standard,metalfx=MetalFX\tDM_GAME_PRESENT_UPSCALE\talways\tGame\tUpscaling\tUses more GPU time and can increase heat.",
         "DM_PRESENT_UPSCALE\tchoice\toff=标准,metalfx=MetalFX\tDM_GAME_PRESENT_UPSCALE\talways\tGame\t画面放大\t会占用更多 GPU 时间，可能增加发热。"),
        ("DM_LANG\tchoice\tlanguages\tbuild:DM_LANG\tlanguages>1\tGame\tGame language\t\tlevel=basic",
         "DM_LANG\tchoice\tlanguages\tbuild:DM_LANG\tlanguages>1\tGame\t游戏语言\t\tlevel=basic"),
        ("DM_FULLSCREEN\tchoice\t0=Window,1=Fullscreen\t0\tplatform:mac\tGame\tDisplay mode\t\tlevel=basic",
         "DM_FULLSCREEN\tchoice\t0=窗口,1=全屏\t0\tplatform:mac\tGame\t显示模式\t\tlevel=basic"),
        ("DM_FULLSCREEN\tchoice\t0=Window,1=Fullscreen\tDM_GAME_FULLSCREEN\tplatform:mac\tGame\tDisplay mode\t\tlevel=basic",
         "DM_FULLSCREEN\tchoice\t0=窗口,1=全屏\tDM_GAME_FULLSCREEN\tplatform:mac\tGame\t显示模式\t\tlevel=basic"),
        ("DM_UPSCALER\tchoice\tgame=Game's own,metalfx=MetalFX\tgame\tDM_GAME_UPSCALER_N!=0\tGame\tGame's upscaler",
         "DM_UPSCALER\tchoice\tgame=游戏自带,metalfx=MetalFX\tgame\tDM_GAME_UPSCALER_N!=0\tGame\t游戏内置升频器"),
        ("DM_RUMBLE\ttoggle\t-\t1\talways\tControls\tGame rumble\t\tlevel=basic",
         "DM_RUMBLE\ttoggle\t-\t1\talways\tControls\t手柄震动\t\tlevel=basic"),
        ("DM_RUMBLE_GAIN\trange\t0:3:0.1\t1.0\talways\tControls\tRumble strength\t\tneeds=DM_RUMBLE=1",
         "DM_RUMBLE_GAIN\trange\t0:3:0.1\t1.0\talways\tControls\t震动强度\t\tneeds=DM_RUMBLE=1"),
        ("DM_RUMBLE_MIN\trange\t0:0.9:0.05\t0\talways\tControls\tRumble cutoff",
         "DM_RUMBLE_MIN\trange\t0:0.9:0.05\t0\talways\tControls\t震动阈值"),
        ("DM_PRESENT_SNAP\ttoggle\t-\tDM_GAME_PRESENT_SNAP\tgfxapi:nvn\tPerformance\tFrame buffering\tUp to one frame more display latency.",
         "DM_PRESENT_SNAP\ttoggle\t-\tDM_GAME_PRESENT_SNAP\tgfxapi:nvn\tPerformance\t帧缓冲\t最多增加一帧显示延迟。"),
        ("DM_PSO_MTL4\ttoggle\t-\tDM_GAME_PSO_MTL4|1\tgfxapi:nvn\tPerformance\tMetal 4 pipelines\tKeeps a pipeline archive; uses more memory.",
         "DM_PSO_MTL4\ttoggle\t-\tDM_GAME_PSO_MTL4|1\tgfxapi:nvn\tPerformance\tMetal 4 管线\t保留管线归档；占用更多内存。"),
        ("DM_PSO_PREBUILD\ttoggle\t-\t1\tgfxapi:nvn\tPerformance\tPipeline prebuild\tThe first start waits a few minutes for it, once.\tneeds=DM_PSO_MTL4=1",
         "DM_PSO_PREBUILD\ttoggle\t-\t1\tgfxapi:nvn\tPerformance\t管线预构建\t首次启动会为此等待几分钟，仅一次。\tneeds=DM_PSO_MTL4=1"),
        ("DM_NVN_ENC_THREAD\ttoggle\t-\t1|DM_GAME_ENC_THREAD\tgfxapi:nvn\tPerformance\tEncode thread",
         "DM_NVN_ENC_THREAD\ttoggle\t-\t1|DM_GAME_ENC_THREAD\tgfxapi:nvn\tPerformance\t编码线程"),
        ("DM_NVN_ENC_THREAD\ttoggle\t-\tDM_GAME_ENC_THREAD_IOS|DM_GAME_ENC_THREAD\tgfxapi:nvn\tPerformance\tEncode thread",
         "DM_NVN_ENC_THREAD\ttoggle\t-\tDM_GAME_ENC_THREAD_IOS|DM_GAME_ENC_THREAD\tgfxapi:nvn\tPerformance\t编码线程"),
        ("DM_NVN_TBDR\ttoggle\t-\t0\tgfxapi:nvn\tPerformance\tTile memory (TBDR)\tFaster on iPhone; may show glitches in games with bindless textures.",
         "DM_NVN_TBDR\ttoggle\t-\t0\tgfxapi:nvn\tPerformance\t瓦片内存（TBDR）\tiPhone 上更快；带 bindless 纹理的游戏可能出现画面问题。"),
        ("DM_NVN_TEX_DROP\ttoggle\t-\t1|0\talways\tPerformance\tFree texture memory\tLets the system move the game's copy of textures the GPU already holds out of memory first: less stutter. Turning it on sets Render scale 65% and Medium textures.",
         "DM_NVN_TEX_DROP\ttoggle\t-\t1|0\talways\tPerformance\t释放纹理内存\t优先把 GPU 已持有的纹理副本移出内存：减少卡顿。开启时会把渲染比例设为 65%、纹理质量设为中。"),
        ("DM_METAL_HUD\ttoggle\t-\t0\talways\tPerformance\tPerformance HUD",
         "DM_METAL_HUD\ttoggle\t-\t0\talways\tPerformance\t性能 HUD"),
        ("DM_FPS_TARGET\tchoice\t30=30 fps,60=60 fps,120=120 fps?DM_GAME_FPS_MAX==120&platform:mac\tDM_GAME_FPS_TARGET\tDM_GAME_FPS_TARGET!=0\tGame\tFrame rate\t\tlevel=basic",
         "DM_FPS_TARGET\tchoice\t30=30 帧,60=60 帧,120=120 帧?DM_GAME_FPS_MAX==120&platform:mac\tDM_GAME_FPS_TARGET\tDM_GAME_FPS_TARGET!=0\tGame\t帧率\t\tlevel=basic"),
        ("DM_FPS_TARGET\tchoice\t30=30 fps,60=60 fps\tDM_GAME_FPS_TARGET\tDM_GAME_FPS_TARGET!=0\tGame\tFrame rate\t\tlevel=basic",
         "DM_FPS_TARGET\tchoice\t30=30 帧,60=60 帧\tDM_GAME_FPS_TARGET\tDM_GAME_FPS_TARGET!=0\tGame\t帧率\t\tlevel=basic"),
        ("DM_PRESET\tchoice\tcustom=Custom,full=Full,high=High,medium=Medium,low=Low\tmedium\tplatform:ios\tGame\tGraphics preset\tSets texture quality, render scale, frame rate, upscaling and the performance switches together; changing one of them makes it Custom.\tlevel=basic",
         "DM_PRESET\tchoice\tcustom=自定义,full=完整,high=高,medium=中,low=低\tmedium\tplatform:ios\tGame\t画面预设\t同时设置纹理质量、渲染比例、帧率、放大方式和性能开关；修改其中一项后会变为“自定义”。\tlevel=basic"),
        ("DM_FPS_LOCK\tchoice\t0=Game decides,30=Locked 30 fps,60=Locked 60 fps\t30|0\tfixups:FPS_LOCK\tGame\tFrame rate\t30 locks the game's step and removes the jumping between 30 and 60; 60 runs in slow motion where the phone cannot keep up.\tlevel=basic",
         "DM_FPS_LOCK\tchoice\t0=游戏决定,30=锁定 30 帧,60=锁定 60 帧\t30|0\tfixups:FPS_LOCK\tGame\t帧率锁定\t30 帧会锁定游戏步进，避免在 30 和 60 之间跳动；60 帧在设备跟不上时会变成慢动作。\tlevel=basic"),
        ("DM_DYNAMIC_RESOLUTION\ttoggle\t-\t0\tfixups:DYNAMIC_RESOLUTION\tGame\tDynamic resolution\tAdjusts resolution between 70% and 100% under load. Turn off to keep full resolution for the selected console mode.",
         "DM_DYNAMIC_RESOLUTION\ttoggle\t-\t0\tfixups:DYNAMIC_RESOLUTION\tGame\t动态分辨率\t在高负载时把分辨率调整到 70%–100%；关闭后保持所选主机模式的完整分辨率。"),
        ("DM_RENDER_SCALE\trange\t0.5:1.0:0.05\tDM_GAME_RENDER_SCALE_IOS|1.0\tfixups:RENDER_SCALE\tGame\tRender scale\t\tlevel=basic",
         "DM_RENDER_SCALE\trange\t0.5:1.0:0.05\tDM_GAME_RENDER_SCALE_IOS|1.0\tfixups:RENDER_SCALE\tGame\t渲染比例\t\tlevel=basic"),
        ("DM_NVN_TEX_FLOOR\tchoice\tauto=Automatic,0=Full,1024=High,512=Medium,256=Low\t512|0\talways\tGame\tTexture quality\tLower uses less memory (fewer stutters); surfaces look blurrier up close. The picture stays as sharp as Render scale.\tlevel=basic",
         "DM_NVN_TEX_FLOOR\tchoice\tauto=自动,0=完整,1024=高,512=中,256=低\t512|0\talways\tGame\t纹理质量\t越低越省内存（更少卡顿）；近看表面会更模糊，但清晰度和渲染比例一致。\tlevel=basic"),
        ("DM_FRAMEGEN\ttoggle\t-\t0\tgfxapi:nvn\tGame\tFrame generation (30 shown as 60)\tThe game draws 30 frames a second and MetalFX makes a frame between each two, so the screen shows 60. Sets Frame rate to 30 while it is on. A little more input delay than real 60; fast motion can smear.\tlevel=basic",
         "DM_FRAMEGEN\ttoggle\t-\t0\tgfxapi:nvn\tGame\t帧生成\t游戏每秒绘制 30 帧，MetalFX 在每两帧之间生成一帧，屏幕显示 60 帧；开启时会把帧率设为 30。输入延迟比真正 60 帧稍高，快速运动可能有拖影。\tlevel=basic"),
        ("DM_FAST_720\ttoggle\t-\t0\tfixups:RENDER_SCALE\tGame\tFast mode (720p + MetalFX)\tDraws the 3D picture at about 720p and lets MetalFX scale it up: faster, a little softer. Replaces Render scale and Game's upscaler while it is on.\tlevel=basic",
         "DM_FAST_720\ttoggle\t-\t0\tfixups:RENDER_SCALE\tGame\t快速模式\t3D 画面约 720p，由 MetalFX 放大：更快但稍软。开启时替代渲染比例和游戏内置升频器。\tlevel=basic"),
        ("DM_FULL_DOCKED\ttoggle\t-\t0\tfixups:RENDER_SCALE\tGame\tFull docked picture (1080p)\tDraws the 3D picture at the Switch 2's full docked size, 1920x1080 instead of 1536x864: sharper, about 2-3 ms slower a frame.",
         "DM_FULL_DOCKED\ttoggle\t-\t0\tfixups:RENDER_SCALE\tGame\t完整底座画面\t以 Switch 2 完整底座尺寸 1920x1080 绘制（而非 1536x864）：更清晰，每帧约慢 2-3 ms。"),
        ("DM_DYNAMIC_RESOLUTION\ttoggle\t-\t0\tfixups:DYNAMIC_RESOLUTION\tGame\tDynamic resolution\tLets the game lower its resolution under load. Turn off to keep full resolution for the selected console mode.",
         "DM_DYNAMIC_RESOLUTION\ttoggle\t-\t0\tfixups:DYNAMIC_RESOLUTION\tGame\t动态分辨率\t让游戏在高负载时降低分辨率；关闭后保持所选主机模式下的完整分辨率。"),
        ("DM_RENDER_SCALE\trange\t0.5:1.0:0.05\t1.0\tfixups:RENDER_SCALE\tGame\tRender scale\t\tlevel=basic",
         "DM_RENDER_SCALE\trange\t0.5:1.0:0.05\t1.0\tfixups:RENDER_SCALE\tGame\t渲染比例\t\tlevel=basic"),
        ("DM_PICTURE_FIT\tchoice\tfit=Fit,fill=Fill\tfit\tplatform:ios\tGame\tPicture\tFill crops the game's 16:9 picture to cover the screen. Health bars, subtitles or maps near the edges can be cut off. A full-screen picture without cropping needs a patch for each game.",
         "DM_PICTURE_FIT\tchoice\tfit=全屏（保持比例）,fill=平铺（裁切边缘）,stretch=拉伸（铺满屏幕）\tfit\tplatform:ios\tGame\t画面模式\t“全屏”会保留黑边；“平铺”保持画面比例并裁掉超出屏幕的边缘；“拉伸”会铺满屏幕，但画面比例会变化。\tlevel=basic"),
        ("DM_SHOW_FPS\ttoggle\t-\tbuild:DM_SHOW_FPS\tplatform:ios\tGame\tFrame-rate counter",
         "DM_SHOW_FPS\ttoggle\t-\tbuild:DM_SHOW_FPS\tplatform:ios\tGame\t帧率显示"),
        ("DM_TOUCH_HAPTICS\ttoggle\t-\t1\tplatform:ios\tControls\tTouch feedback",
         "DM_TOUCH_HAPTICS\ttoggle\t-\t1\tplatform:ios\tControls\t触摸反馈"),
        ("DM_PAD_PRESS_TO_JOIN\ttoggle\t-\t0\talways\tControls\tPress a button to join",
         "DM_PAD_PRESS_TO_JOIN\ttoggle\t-\t0\talways\tControls\t按键加入"),
        ("DM_SW2\ttoggle\t-\t0\tplatform:mac\tControls\tSwitch 2 controllers\tPlays Joy-Con 2 and Pro Controller 2 over Bluetooth: hold Sync on one during the game to pair it. macOS asks once for Bluetooth access.",
         "DM_SW2\ttoggle\t-\t0\tplatform:mac\tControls\tSwitch 2 手柄\t通过蓝牙使用 Joy-Con 2 和 Pro Controller 2：游戏中按住手柄上的 Sync 键配对。macOS 会请求一次蓝牙权限。"),
        ("DM_SCREEN_ASPECT\tchoice\tauto=Match screen?platform:ios,1.43=iPhone Duo screen (1.43:1),0=16:9 (Switch)\tauto|0\tDM_GAME_SCREEN_ASPECT!=0\tGame\tPicture shape\tRenders about a quarter more pixels: a little slower and warmer.",
         "DM_SCREEN_ASPECT\tchoice\tauto=匹配屏幕?platform:ios,1.43=iPhone Duo 屏幕 (1.43:1),0=16:9 (Switch)\tauto|0\tDM_GAME_SCREEN_ASPECT!=0\tGame\t画面形状\t渲染像素约多四分之一：会稍慢、稍热。"),
        ("DM_FPS_HOLD\ttoggle\ton/off\tDM_GAME_FPS_HOLD\tDM_GAME_FPS_TARGET!=0\tPerformance\tHold frames when late",
         "DM_FPS_HOLD\ttoggle\ton/off\tDM_GAME_FPS_HOLD\tDM_GAME_FPS_TARGET!=0\tPerformance\t掉帧时保持帧"),
    ):
        if old in s:
            s = s.replace(old, new); changed = True
    if changed: path.write_text(s); print('  settings.tsv: Chinese labels/notes')

    # the note a language list without control data shows (settings.py), and the language names in the DM_LANG menu (nacp.py)
    sp = nx / 'dm/games/settings.py'; t = sp.read_text()
    old_note = "UNKNOWN_LANGUAGES = 'This game\\'s files do not list its languages, so some of these may not be in the game. It may then show another one.'"
    new_note = "UNKNOWN_LANGUAGES = '此游戏文件未列出其语言，因此其中一些可能不在游戏中；游戏可能显示为另一种语言。'"
    if old_note in t:
        sp.write_text(t.replace(old_note, new_note)); print('  settings.py: Chinese language note')
    np_ = nx / 'dm/tools/nacp.py'; n = np_.read_text()
    table = re.search(r'^LANGUAGES = \[(.*?)\]\s*$', n, re.M | re.S)
    if table:
        names = {
            'en-US': '美式英语', 'en-GB': '英式英语', 'ja': '日语', 'fr': '法语',
            'de': '德语', 'es-419': '拉美西班牙语', 'es': '西班牙语', 'it': '意大利语',
            'nl': '荷兰语', 'fr-CA': '加拿大法语', 'pt': '葡萄牙语', 'ru': '俄语',
            'ko': '韩语', 'zh-Hant': '繁体中文', 'zh-Hans': '简体中文',
            'pt-BR': '巴西葡萄牙语', 'pl': '波兰语', 'th': '泰语',
        }
        block = table.group(1)
        shown = re.sub(r"\('([^']+)', '([^']+)'\)", lambda x: f"('{x[1]}', '{names.get(x[1], x[2])}')", block)
        if shown != block:
            np_.write_text(n[:table.start(1)] + shown + n[table.end(1):]); print('  nacp.py: Chinese language names')


def settings_rows_zh(nx):   # by variable, not by the whole line: nxnative's capitalization and conditions differ between ports
    path = nx / 'dm/games/settings.tsv'; s = path.read_text()
    labels = {
        'DM_FPS_TARGET': '帧率',
        'DM_VARIABLE_STEP': '可变帧率',
        'DM_PRESENT_INTERVAL': '帧率',
        'DM_DISPLAY_RES': '电视分辨率',
        'DM_FRAMEGEN': '帧生成',
        'DM_DYNAMIC_RESOLUTION': '动态分辨率',
        'DM_RENDER_SCALE': '渲染比例',
        'DM_WIDE_VIEW': '宽屏视野',
        'DM_OPMODE': '主机模式',
        'DM_HDR': 'HDR',
        'DM_PRESENT_UPSCALE': '画面放大',
        'DM_UPSCALER': '游戏内置升频器',
        'DM_LANG': '游戏语言',
        'DM_FULLSCREEN': '显示模式',
        'DM_PAUSE_ON_FOCUS_LOSS': '失焦时暂停',
        'DM_WINDOW_TOP': '窗口置顶',
        'DM_OVERLAY': '性能悬浮层',
        'DM_AUDIO_MUTE': '静音',
        'DM_AUDIO_MIX': '与其他 App 混合音频',
        'DM_MIC': '麦克风',
        'DM_MIC_BOOST': '麦克风灵敏度',
        'DM_LOOK_SCALE': '视角灵敏度',
        'DM_LOOK_INVERT_Y': '上下反转视角',
        'DM_RUMBLE': '手柄震动',
        'DM_RUMBLE_GAIN': '震动强度',
        'DM_RUMBLE_MIN': '震动阈值',
        'DM_PAD_PRESS_TO_JOIN': '按键加入',
        'DM_PAD_LETTERS': '按字母显示按键',
        'DM_KBD_PLAYER': '键盘模式',
        'DM_PAD_BACKGROUND': '后台控制器',
        'DM_STICK_DEADZONE_L': '左摇杆死区',
        'DM_STICK_DEADZONE_R': '右摇杆死区',
        'DM_VIEWPORT_CUSTOM': '自定义画面区域',
        'DM_VIEWPORT_SCALE': '画面大小',
        'DM_VIEWPORT_X': '水平位置',
        'DM_VIEWPORT_Y': '垂直位置',
        'DM_ROTATION': '屏幕方向',
        'DM_TOUCH_SIZE': '触控按键大小',
        'DM_TOUCH_STICK': '左摇杆位置',
        'DM_MENU_BUTTON': '菜单按钮',
        'DM_SW2': 'Switch 2 手柄',
        'DM_NETWORK': '局域网联机',
        'DM_PRESENT_SNAP': '帧缓冲',
        'DM_PSO_MTL4': 'Metal 4 管线',
        'DM_PSO_PREBUILD': '管线预构建',
        'DM_PSO_WARM_MAX': '启动着色器上限',
        'DM_NVN_ENC_THREAD': '编码线程',
        'DM_NVN_TEX_MIP_SKIP': '纹理内存节省',
        'DM_NVN_ANISO': '纹理过滤',
        'DM_NVN_PREFETCH': '着色器预取',
        'DM_BC6H_RGB9E5': 'HDR 纹理降采样',
        'DM_FPS_HOLD': '掉帧时保持帧',
        'DM_METAL_HUD': '性能信息',
        'DM_PICTURE_FIT': '画面模式',
        'DM_SHOW_FPS': '帧率显示',
        'DM_TOUCH_HAPTICS': '触摸反馈',
        'DM_PAD_THEME': '触屏控制样式',
        'DM_SCREEN_ASPECT': '画面形状',
        'DM_PRESET': '画面预设',
        'DM_FPS_LOCK': '帧率锁定',
        'DM_NVN_TEX_FLOOR': '纹理质量',
        'DM_FAST_720': '快速模式',
        'DM_FULL_DOCKED': '完整底座画面',
        'DM_MIC_GAIN': '麦克风灵敏度',
    }
    notes = {
        'DM_FPS_TARGET': '60 帧更流畅；30 帧更省电。',
        'DM_VARIABLE_STEP': '按每帧实际耗时推进游戏；高负载场景可在 30 到 60 帧之间运行。',
        'DM_DISPLAY_RES': '更高的分辨率会绘制更多像素：速度更慢，发热也更高。',
        'DM_FRAMEGEN': '游戏每秒绘制 30 帧，MetalFX 在每两帧之间生成一帧，因此屏幕显示 60 帧。它比真实 60 帧更省性能和发热，但输入延迟更高；快速运动可能出现拖影。',
        'DM_DYNAMIC_RESOLUTION': '让游戏在高负载时自动降低分辨率；关闭后保持所选主机模式的完整分辨率。',
        'DM_WIDE_VIEW': '以 iPhone 屏幕自身的比例铺满画面（约 19.5:9），视野更宽且没有黑边；3D 摄像机和界面会随屏幕形状调整，不会拉伸。渲染像素约增加五分之一，因此会稍慢、稍热。下一次启动游戏时生效。iPhone 默认开启；iPad 保持 16:9。',
        'DM_PRESENT_UPSCALE': '会使用更多 GPU 时间，可能增加发热。',
        'DM_HDR': '在支持 HDR（EDR）的屏幕上画面更亮。屏幕更亮会增加功耗。',
        'DM_OVERLAY': '游戏中按 1 键循环切换：紧凑（帧率 + 分辨率）→ 详细（图表、GPU、帧时间、CPU、内存）→ 关闭。',
        'DM_PAUSE_ON_FOCUS_LOSS': '游戏窗口失去焦点时暂停游戏、画面和声音，重新激活窗口后继续。',
        'DM_WINDOW_TOP': '游戏窗口保持在其他窗口上方；全屏仍可正常使用。',
        'DM_KBD_PLAYER': '共享：所有键盘和第一个手柄控制同一名玩家。独立：所有键盘共同控制另一名玩家，并在第一次按下映射按键时加入。每键盘：每个实体键盘都在第一次按下映射按键时加入为独立玩家。可配合“按键加入”决定键盘和手柄的玩家顺序。每键盘模式需要 macOS 的输入监控权限；授权后重新启动 App 生效，未授权时采用独立模式。',
        'DM_PAD_BACKGROUND': '其他窗口位于前台时，手柄仍可继续操作游戏；键盘和鼠标仍会停止。',
        'DM_PAD_LETTERS': '开启后，非任天堂手柄的面键按 Xbox 字母映射：手柄上的 A/B/X/Y 与游戏中的 Xbox 字母对应；关闭时按任天堂手柄的物理位置对应。',
        'DM_STICK_DEADZONE_L': '左摇杆移动幅度低于此值时不会输入游戏；数值越高越不容易触发漂移，但精细操作范围也会变小。',
        'DM_STICK_DEADZONE_R': '右摇杆移动幅度低于此值时不会输入游戏；数值越高越不容易触发漂移，但精细操作范围也会变小。',
        'DM_VIEWPORT_CUSTOM': '在横屏时调整画面的大小和位置，同时保持画面比例和触控按键位置不变。',
        'DM_VIEWPORT_SCALE': '相对于横屏适配大小。',
        'DM_VIEWPORT_X': '负值向左移动，正值向右移动。',
        'DM_VIEWPORT_Y': '负值向上移动，正值向下移动。',
        'DM_AUDIO_MIX': '让游戏声音与其他 App 同时播放，而不是停止其他 App。',
        'DM_TOUCH_SIZE': '屏幕触控按键的大小；如果当前尺寸放不下，会自动缩小到中等。',
        'DM_TOUCH_STICK': '屏幕触控按键中左摇杆的位置。',
        'DM_NVN_PREFETCH': '在后台加载每个程序的着色器库，无论当前绘制是否使用它们。',
        'DM_BC6H_RGB9E5': '在没有硬件 BC 纹理的设备上节省内存，但 HDR 纹理精度会略微降低。',
        'DM_MIC': '让需要听声音的游戏能够听到你，例如通过哼唱或吹口哨来演奏时之笛。系统只会询问一次麦克风权限；在 iPhone 上，游戏声音会通过同时录音的音频会话播放。推荐开启以使用语音演奏时之笛。',
        'DM_MIC_GAIN': '提高较轻微的麦克风输入；过高时也会更容易收入环境声。',
        'DM_MIC_BOOST': '提高房间里较轻微、但仍能被识别出的哼唱和口哨声。高灵敏度还能听到更轻的音符，但也会收入更多环境声和游戏自身声音；关闭时把原始麦克风输入交给游戏。',
        'DM_SW2': '通过蓝牙使用 Joy-Con 2 和 Pro Controller 2：游戏中按住手柄上的 Sync 键配对。系统会请求一次蓝牙权限。',
        'DM_NETWORK': '在同一 Wi-Fi 中查找其他玩家；有线网络请填写对方地址。开启时系统会请求本地网络权限。如果看不到玩家，可添加对方地址。',
        'DM_PRESENT_SNAP': '最多增加一帧显示延迟。',
        'DM_PSO_MTL4': '保留管线归档；占用更多内存。',
        'DM_PSO_PREBUILD': '首次启动会为此等待几分钟，仅一次。',
        'DM_PSO_WARM_MAX': '限制首帧前预备多少个着色器：先预热本设备列表，并在内存紧张时提前停止。数值越低，启动更快、占用更少，但游玩中会现场编译更多着色器。',
        'DM_NVN_TEX_MIP_SKIP': '大型纹理会省略最精细的层级：内存占用约为原来的四分之一，区域加载更短，近距离画面会稍软。iPhone 默认开启。',
        'DM_PICTURE_FIT': '“全屏”会保留黑边；“平铺”保持画面比例并裁掉超出屏幕的边缘；“拉伸”会铺满屏幕，但画面比例会变化。',
        'DM_PAD_THEME': '屏幕触控按键的颜色。',
        'DM_SCREEN_ASPECT': '渲染像素约多四分之一：会稍慢、稍热。',
        'DM_PRESET': '同时设置纹理质量、渲染比例、帧率、放大方式和性能开关；修改其中一项后会变为“自定义”。',
        'DM_FPS_LOCK': '30 帧会锁定游戏步进，避免在 30 和 60 之间跳动；60 帧在设备跟不上时会变成慢动作。',
        'DM_NVN_TEX_FLOOR': '越低越省内存（更少卡顿）；近看表面会更模糊，但清晰度和渲染比例一致。',
        'DM_NVN_ANISO': '斜视看到的地面和墙面会更清晰；在 Mac 上 16x 的性能开销很小。',
        'DM_FAST_720': '3D 画面约 720p，由 MetalFX 放大：更快但稍软。开启时替代渲染比例和游戏内置升频器。',
        'DM_FULL_DOCKED': '以 Switch 2 完整底座尺寸 1920x1080 绘制（而非 1536x864）：更清晰，每帧约慢 2-3 ms。',
    }
    options = (
        ('30 fps', '30 帧'), ('60 fps', '60 帧'), ('120 fps', '120 帧'),
        ('Docked', '底座模式'), ('Handheld', '掌机模式'),
        ("Game's own", '游戏自带'), ("Game's HDR", '游戏自带 HDR'), ('Standard', '标准'),
        ('Window', '窗口'), ('Fullscreen', '全屏'),
        ('Normal', '正常'), ('High', '高'), ('Off', '关闭'),
        ('Classic', '经典'), ('Forest', '森林'),
        ('Custom', '自定义'), ('Full', '完整'), ('Medium', '中'), ('Low', '低'),
        ('Landscape', '横屏'), ('Portrait', '竖屏'), ('Portrait full screen', '竖屏全屏'),
        ('Dimmed', '变暗'), ('Auto-hide', '自动隐藏'),
        ('Game decides', '游戏决定'), ('Locked 30 fps', '锁定 30 帧'), ('Locked 60 fps', '锁定 60 帧'),
        ('Match screen', '匹配屏幕'), ('iPhone Duo screen', 'iPhone Duo 屏幕'),
        ('Automatic', '自动'), ('Game default', '游戏默认'),
        ('Shared', '共享'), ('Separate', '独立'), ('Per keyboard', '每键盘'), ('Default', '默认'),
        ('No limit', '不限制'),
        ('Fit', '全屏'), ('Fill', '平铺'), ('Stretch', '拉伸'),
    )
    changed = False
    out = []
    for line in s.splitlines(True):
        ending = '\n' if line.endswith('\n') else ''
        body = line[:-1] if ending else line
        fields = body.split('\t')
        if len(fields) >= 7 and fields[0] in labels:
            fields[2] = fields[2]
            for old, new in options: fields[2] = fields[2].replace(old, new)
            fields[6] = labels[fields[0]]
            if fields[0] in notes:
                if len(fields) < 8: fields.extend([''] * (8 - len(fields)))
                fields[7] = notes[fields[0]]
            body = '\t'.join(fields)
        out.append(body + ending)
    t = ''.join(out)
    if t != s:
        path.write_text(t); print('  settings.tsv: Chinese labels, notes and options by variable')


def picture_modes(nx):   # switch2mac: iOS Fit / Fill / Stretch on the launcher and in the in-game menu
    row = ("DM_PICTURE_FIT\tchoice\tfit=全屏（保持比例）,fill=平铺（裁切边缘）,stretch=拉伸（铺满屏幕）"
           "\tfit\tplatform:ios\tGame\t画面模式\t"
           "“全屏”会保留黑边；“平铺”保持画面比例并裁掉超出屏幕的边缘；“拉伸”会铺满屏幕，但画面比例会变化。\tlevel=basic\n")
    path = nx / 'dm/games/settings.tsv'
    if path.is_file():
        s = path.read_text(); lines = s.splitlines(True)
        at = next((i for i, line in enumerate(lines) if line.startswith('DM_PICTURE_FIT\t')), None)
        if at is not None:
            lines[at] = row
        else:
            before = next((i for i, line in enumerate(lines)
                           if line.startswith(('DM_VIEWPORT_CUSTOM\t', 'DM_ROTATION\t', 'DM_MENU_BUTTON\t'))), None)
            if before is None:
                before = next((i + 1 for i, line in enumerate(lines) if line.startswith('DM_AUDIO_MUTE\t')), len(lines))
            lines.insert(before, row)
        t = ''.join(lines)
        if t != s:
            path.write_text(t); print('  settings.tsv: iOS picture modes Fit / Fill / Stretch')

    path = nx / 'dm/ios/Sources/DmLayout.h'
    if path.is_file():
        s = path.read_text(); t = s
        if '(switch2mac) Picture display modes' not in t:
            m = re.search(r'(?m)^#define DM_PICTURE_16_9 .*\n', t)
            if m:
                block = '''
// (switch2mac) Picture display modes: Fit keeps the whole picture with letterboxing, Fill keeps its
// proportions and crops the excess, and Stretch fills the screen with a changed aspect ratio.
enum { S2M_PICTURE_FIT = 0, S2M_PICTURE_FILL = 1, S2M_PICTURE_STRETCH = 2 };
static inline int s2m_picture_mode(const char *_Nullable value) {
    if (value && !strcmp(value, "fill")) return S2M_PICTURE_FILL;
    if (value && !strcmp(value, "stretch")) return S2M_PICTURE_STRETCH;
    return S2M_PICTURE_FIT;
}
static inline const char *s2m_picture_mode_name(int mode) {
    return mode == S2M_PICTURE_STRETCH ? "Stretch" : mode == S2M_PICTURE_FILL ? "Fill" : "Fit";
}

// (switch2mac) The smallest centered rectangle of the picture's shape that covers b.
static inline CGRect s2m_aspect_fill(CGRect b, CGFloat aspect) {
    CGFloat w = b.size.width, h = b.size.height;
    if (w <= 0 || h <= 0 || aspect <= 0) return CGRectZero;
    if (w / h > aspect) h = w / aspect; else w = h * aspect;
    return CGRectMake(CGRectGetMidX(b) - w / 2, CGRectGetMidY(b) - h / 2, w, h);
}
'''
                t = t[:m.end()] + block + t[m.end():]
        if 'static inline DmLayout s2m_layout_picture(' not in t:
            m = re.search(r'(?m)^static inline DmLayout dm_layout_pad_only\(.*\n', t)
            if m:
                block = '''
// (switch2mac) Landscape picture modes. Fill enlarges the game view past the screen so the normal
// aspect-preserving present crops its edges; Stretch makes the view match the whole screen and lets
// the present pass map the complete picture into it. Split/portrait layouts stay fitted.
static inline DmLayout s2m_layout_picture(DmLayout l, CGRect b, int mode, CGFloat aspect) {
    if (l.separated || CGRectIsEmpty(b)) return l;
    if (mode == S2M_PICTURE_STRETCH) l.game = b;
    else if (mode == S2M_PICTURE_FILL) l.game = s2m_aspect_fill(b, aspect);
    return l;
}
'''
                t = t[:m.end()] + block + t[m.end():]
        if t != s:
            path.write_text(t); print('  DmLayout.h: Fit / Fill / Stretch layout')

    path = nx / 'dm/ios/Sources/front_ios.m'
    if path.is_file():
        s = path.read_text(); t = s
        if '(switch2mac) picture display mode:' not in t:
            m = re.search(r'(?m)^@property \(nonatomic\) BOOL launched;.*\n', t)
            if m:
                t = t[:m.end()] + '@property (nonatomic) int pictureMode;   // (switch2mac) picture display mode: Fit, Fill or Stretch\n' + t[m.end():]
        if '(switch2mac) picture startup mode' not in t:
            m = re.search(r'(?m)^[ \t]*dm_rotation_set\(NULL\);.*\n', t)
            if m:
                add = ('    // (switch2mac) picture startup mode\n'
                       '    self.pictureMode = s2m_picture_mode(getenv("DM_PICTURE_FIT"));\n'
                       '    self.view.clipsToBounds = YES;   // Fill uses a view larger than the screen; Stretch uses the whole screen\n'
                       '    if (self.pictureMode) LOG("front end: picture mode %s (DM_PICTURE_FIT)", s2m_picture_mode_name(self.pictureMode));\n')
                t = t[:m.end()] + add + t[m.end():]
        old_expr = 'onTV ? dm_layout_pad_only(b) : dm_layout(b, gameInsets, self.partiallyOpen, division, g_picture_aspect);'
        new_expr = ('onTV ? dm_layout_pad_only(b) : s2m_layout_picture('
                    'dm_layout(b, gameInsets, self.partiallyOpen, division, g_picture_aspect), '
                    'b, self.pictureMode, g_picture_aspect);   // (switch2mac) picture layout')
        fill_expr = ('onTV ? dm_layout_pad_only(b) : dm_layout_picture('
                     'dm_layout(b, gameInsets, self.partiallyOpen, division, g_picture_aspect), '
                     'b, self.fill, g_picture_aspect);')
        if old_expr in t:
            t = t.replace(old_expr, new_expr, 1)
        elif fill_expr in t:
            t = t.replace(fill_expr, new_expr, 1)
        elif new_expr not in t and 's2m_layout_picture(dm_layout' not in t:
            print('  front_ios.m: layout expression not recognized; picture-mode layout not patched')
        t = t.replace('if (!onTV && self.customPicture)\n',
                      'if (!onTV && self.customPicture && self.pictureMode == S2M_PICTURE_FIT)\n', 1)
        layout_h = nx / 'dm/ios/Sources/DmLayout.h'
        has_custom = layout_h.is_file() and 'customPicture' in layout_h.read_text()
        old_log = 'layout.separated ? @"split" : layout.customPicture ? @"overlay, Custom" : @"overlay"'
        new_log = ('layout.separated ? @"split" : self.pictureMode == S2M_PICTURE_STRETCH ? @"overlay, Stretch" : '
                   'self.pictureMode == S2M_PICTURE_FILL ? @"overlay, Fill" : '
                   + ('layout.customPicture ? @"overlay, Custom" : ' if has_custom else '') + '@"overlay"')
        old_fill_log = 'layout.separated ? @"split" : self.fill ? @"overlay, Fill" : @"overlay"'
        wrong_custom_log = ('layout.separated ? @"split" : self.pictureMode == S2M_PICTURE_STRETCH ? @"overlay, Stretch" : '
                            'self.pictureMode == S2M_PICTURE_FILL ? @"overlay, Fill" : '
                            'layout.customPicture ? @"overlay, Custom" : @"overlay"')
        if old_log in t:
            t = t.replace(old_log, new_log, 1)
        elif old_fill_log in t:
            t = t.replace(old_fill_log, new_log, 1)
        elif not has_custom and wrong_custom_log in t:
            t = t.replace(wrong_custom_log, new_log, 1)
        anchor = 'bool dm_setting_live(const char *env, const char *value) {'
        if anchor in t and 'int front_picture_stretch(void)' not in t:
            fn = ('// (switch2mac) The present pass asks whether the displayed picture should be stretched to the drawable.\n'
                  'int front_picture_stretch(void) { return g_root && g_root.pictureMode == S2M_PICTURE_STRETCH; }\n\n')
            t = t.replace(anchor, fn + anchor, 1)
        live_anchor = ('bool dm_setting_live(const char *env, const char *value) {\n'
                       '    if (!env || !g_root.game) return false;\n')
        if live_anchor in t and '(switch2mac) picture mode live setting' not in t:
            add = ('    // (switch2mac) picture mode live setting\n'
                   '    if (!strcmp(env, "DM_PICTURE_FIT")) {\n'
                   '        if (value) {\n'
                   '            g_root.pictureMode = s2m_picture_mode(value);\n'
                   '            [g_root.view setNeedsLayout];\n'
                   '            LOG("front end: picture mode %s (in-game menu)", s2m_picture_mode_name(g_root.pictureMode));\n'
                   '        }\n'
                   '        return true;\n'
                   '    }\n')
            t = t.replace(live_anchor, live_anchor + add, 1)
        if t != s:
            path.write_text(t); print('  front_ios.m: Fit / Fill / Stretch layout and live setting')

    path = nx / 'dm/ios/Sources/LauncherRow.swift'
    if path.is_file():
        s = path.read_text(); t = s
        if '"DM_PICTURE_FIT":' not in t:
            m = re.search(r'(?m)^([ \t]*)"DM_VIEWPORT_CUSTOM":.*\n', t)
            if m is None: m = re.search(r'(?m)^([ \t]*)"DM_SCREEN_ASPECT":.*\n', t)
            if m:
                t = t[:m.start()] + m.group(1) + '"DM_PICTURE_FIT": "aspectratio",\n' + t[m.start():]
        if t != s:
            path.write_text(t); print('  LauncherRow.swift: picture mode symbol')

    path = nx / 'dm/gfx/nvn/nvn_mtl.m'
    if path.is_file():
        s = path.read_text(); t = s
        anchor = 'static MTLViewport present_viewport(double pw, double ph, double dw, double dh) {'
        if anchor in t and 'front_picture_stretch(void) {' not in t:
            weak = '__attribute__((weak)) int front_picture_stretch(void) { return 0; }   // (switch2mac) front_ios.m: Stretch picture mode\n'
            t = t.replace(anchor, weak + anchor, 1)
        if anchor in t and '(switch2mac) stretch the complete picture' not in t:
            line = ('    if (front_picture_stretch()) return (MTLViewport){0, 0, dw, dh, 0, 1};   '
                    '// (switch2mac) stretch the complete picture into the drawable\n')
            t = t.replace(anchor + '\n', anchor + '\n' + line, 1)
        if t != s:
            path.write_text(t); print('  nvn_mtl.m: Stretch present viewport')


def ios_pad_only(nx):   # switch2mac: optional iOS controller + virtual-pad-only input mode (DM_PAD_ONLY=1)
    path = nx / 'dm/ios/Sources/DmGamepad.m'
    if not path.is_file(): return
    s = path.read_text(); t = s
    if 'static BOOL s2m_pad_only(void)' not in t:
        anchor = 'static __weak DmGamepad *g_kbd_owner;\n'
        if anchor not in t:
            print('  DmGamepad.m: no g_kbd_owner anchor; optional pad-only input mode skipped for this engine')
            return
        helper = '''
// (switch2mac) Special single-player input: controllers and the on-screen gamepad only.
// Physical keyboards and direct game touch input are ignored, Tap mode is disabled, and all
// physical controllers feed player 1. The normal controller-connect visibility rule is kept.
static BOOL s2m_pad_only(void) {
    const char *e = getenv("DM_PAD_ONLY");
    return e && atoi(e) != 0;
}
'''
        t = t.replace(anchor, anchor + helper, 1)
    tap = '        _tap = l == 2 && dm_opmode() == 0;   // Tap only in handheld mode (env.txt\'s DM_OPMODE may have changed it)\n'
    if 'if (s2m_pad_only()) _tap = NO;' not in t:
        if tap not in t: sys.exit(f'{path}: no Tap-mode initialisation for the pad-only input mode')
        t = t.replace(tap, tap + '        if (s2m_pad_only()) _tap = NO;   // (switch2mac) pad-only never enters Tap mode\n', 1)
    if '(switch2mac) pad-only keyboard observers' not in t:
        old = ('        [nc addObserver:self selector:@selector(keyboardChanged:) name:GCKeyboardDidConnectNotification object:nil];\n'
               '        [nc addObserver:self selector:@selector(keyboardChanged:) name:GCKeyboardDidDisconnectNotification object:nil];\n'
               '        [nc addObserver:self selector:@selector(windowResignedKey:) name:UIWindowDidResignKeyNotification object:nil];\n'
               '        for (NSNotificationName name in @[UITextFieldTextDidBeginEditingNotification, UITextFieldTextDidEndEditingNotification,\n'
               '                                           UITextViewTextDidBeginEditingNotification, UITextViewTextDidEndEditingNotification])\n'
               '            [nc addObserver:self selector:@selector(keyboardTextChanged:) name:name object:nil];\n')
        new = ('        if (!s2m_pad_only()) {   // (switch2mac) pad-only keyboard observers: ignore every physical keyboard\n'
               '            [nc addObserver:self selector:@selector(keyboardChanged:) name:GCKeyboardDidConnectNotification object:nil];\n'
               '            [nc addObserver:self selector:@selector(keyboardChanged:) name:GCKeyboardDidDisconnectNotification object:nil];\n'
               '        }\n'
               '        [nc addObserver:self selector:@selector(windowResignedKey:) name:UIWindowDidResignKeyNotification object:nil];\n'
               '        if (!s2m_pad_only())\n'
               '            for (NSNotificationName name in @[UITextFieldTextDidBeginEditingNotification, UITextFieldTextDidEndEditingNotification,\n'
               '                                               UITextViewTextDidBeginEditingNotification, UITextViewTextDidEndEditingNotification])\n'
               '                [nc addObserver:self selector:@selector(keyboardTextChanged:) name:name object:nil];\n')
        if old not in t: sys.exit(f'{path}: no keyboard observer block for the pad-only input mode')
        t = t.replace(old, new, 1)
    old = '        [self keyboardChanged:nil];\n'
    if '(switch2mac) pad-only initial keyboard state' not in t:
        if old not in t: sys.exit(f'{path}: no keyboardChanged call for the pad-only input mode')
        t = t.replace(old, '        if (!s2m_pad_only()) [self keyboardChanged:nil];   // (switch2mac) pad-only initial keyboard state\n', 1)
    old = '    BOOL want = on && dm_opmode() == 0;\n'
    if old in t and '!s2m_pad_only() && on' not in t:
        t = t.replace(old, '    BOOL want = !s2m_pad_only() && on && dm_opmode() == 0;\n', 1)
    old = '        if (_padOff) { game |= [self gameBegin:t]; continue; }\n'
    if old in t:
        t = t.replace(old, '        if (_padOff) { if (!s2m_pad_only()) game |= [self gameBegin:t]; continue; }\n', 1)
    old = '        if (_layout.separated && !CGRectContainsPoint(_layout.controls, p)) { game |= [self gameBegin:t]; continue; }\n'
    if old in t:
        t = t.replace(old, '        if (_layout.separated && !CGRectContainsPoint(_layout.controls, p)) { if (!s2m_pad_only()) game |= [self gameBegin:t]; continue; }\n', 1)
    old = '        if (_tap) { game |= [self gameBegin:t]; continue; }\n'
    if old in t:
        t = t.replace(old, '        if (_tap) { if (!s2m_pad_only()) game |= [self gameBegin:t]; continue; }\n', 1)
    old = '        else game |= [self gameBegin:t];\n'
    if old in t:
        t = t.replace(old, '        else if (!s2m_pad_only()) game |= [self gameBegin:t];   // (switch2mac) pad-only has no direct game touch\n', 1)
    old = '    if (![self keyboardAllowed]) { kbd_reset(); return; }\n'
    if old in t and 'if (s2m_pad_only()) { kbd_reset(); return; }' not in t:
        t = t.replace(old, '    if (s2m_pad_only()) { kbd_reset(); return; }   // (switch2mac) pad-only ignores physical keyboards\n' + old, 1)
    old = '    if (g_view != self) return;\n    GCKeyboard *gone ='
    if old in t and '(switch2mac) pad-only keyboardChanged guard' not in t:
        t = t.replace(old, '    if (g_view != self) return;\n    if (s2m_pad_only()) { _keyboard = nil; _kbHidden = NO; kbd_reset(); [self updateControlsVisibility]; return; }   // (switch2mac) pad-only keyboardChanged guard\n    GCKeyboard *gone =', 1)
    old = '    const char *e = getenv("DM_PAD_MERGE"); g_merge = e && atoi(e);\n'
    if old in t and 's2m_pad_only() ||' not in t:
        t = t.replace(old, '    const char *e = getenv("DM_PAD_MERGE"); g_merge = s2m_pad_only() || (e && atoi(e));   // (switch2mac) pad-only merges every controller into player 1\n', 1)
    old = 'bool dm_pad_tap_offered(void) { return dm_opmode() == 0; }\n'
    if old in t and '!s2m_pad_only() && dm_opmode' not in t:
        t = t.replace(old, 'bool dm_pad_tap_offered(void) { return !s2m_pad_only() && dm_opmode() == 0; }   // (switch2mac) pad-only has no Tap mode\n', 1)
    if t != s:
        path.write_text(t); print('  DmGamepad.m: optional pad-only input mode')


def game_marks_zh(nx):   # the render-scale preset name lives in each game profile, not settings.tsv
    for path in nx.glob('dm/games/*/game.tsv'):
        s = path.read_text()
        t = s.replace('0.25=Ultra Potato Mode 🥔', '0.25=超低画质模式 🥔')
        if t != s:
            path.write_text(t); print(f'  {path.parent.name}/game.tsv: Chinese render-scale mark')


def ios_launcher_zh(nx):   # switch2mac's Chinese iOS launch screen, cloud-save dialogs and in-game menu (idempotent)
    src = nx / 'dm/ios/Sources'
    if not src.is_dir(): return
    literal = re.compile(r'"(?:\\.|[^"\\])*"')

    def translate(path, table):
        if not path.is_file(): return 0
        s = path.read_text(encoding='utf-8')
        count = 0
        def one(match):
            nonlocal count
            body = match.group(0)[1:-1]
            if body not in table: return match.group(0)
            count += 1
            return '"' + table[body] + '"'
        t = literal.sub(one, s)
        if count: path.write_text(t, encoding='utf-8')
        return count

    def replace_visible(path, table):
        if not path.is_file(): return 0
        s = path.read_text(encoding='utf-8')
        count = 0
        for old, new in table.items():
            count += s.count(old)
            s = s.replace(old, new)
        if count: path.write_text(s, encoding='utf-8')
        return count

    launcher = {
        "Cloud saves enabled": "已启用云存档",
        "Cloud saves": "云存档",
        "Choose a folder in iCloud Drive, and the same one in the Mac app's Cloud saves. The save comes in when the game starts and goes out after each save; a save that is replaced is kept in save-backups.":
            "在 iCloud Drive 中选择一个文件夹，并在 Mac App 的“云存档”中选择同一个文件夹。游戏启动时会载入云存档，每次保存后会同步到云端；被替换的存档会保留在 save-backups 中。",
        "Choose Folder…": "选择文件夹…",
        "Change…": "更改…",
        "Choose Another Folder…": "选择其他文件夹…",
        "Choose a folder in iCloud Drive…": "在 iCloud Drive 中选择文件夹…",
        "Choose a different folder…": "选择其他文件夹…",
        "Turn Off Cloud Saves": "关闭云存档",
        "Turn off cloud saves": "关闭云存档",
        "Saved. The game uses this folder when you press Play.": "已保存。开始游戏后将使用此文件夹。",
        "That folder could not be remembered — try a different one.": "无法记住此文件夹，请选择其他文件夹。",
        "That folder could not be opened — try a different one.": "无法打开此文件夹，请选择其他文件夹。",
        "The folder you chose before is no longer readable. Please choose it again.": "之前选择的文件夹已无法读取，请重新选择。",
        "iPhone": "本机",
        "Cancel": "取消",
        "Play This iPhone's Save": "使用本机存档",
        "Try Again": "重试",
        "Play Without Sending": "不发送，直接开始",
        "Game": "游戏",
        "Off": "关闭",
        "Ver.": "版本",
        "Memory available": "可用内存",
        "Back": "返回",
        "Back to game settings": "返回游戏设置",
        "Advanced settings": "高级设置",
        "Play": "开始游戏",
        "Checking the cloud save…": "正在检查云存档…",
        "Play Without It": "不使用云存档开始",
        "Reset to tested defaults": "恢复已测试默认值",
        "Brings back all settings this game was tested with.": "恢复此游戏已测试的全部设置。",
    }

    row = {
        "Set at launch": "启动参数已固定",
        "Set by an env file": "环境文件已固定",
        "Recommended for this iPhone": "推荐在当前设备使用",
        "On": "开启",
        "Off": "关闭",
        "Reset": "重置",
        "Advanced settings": "高级设置",
        "1 changed": "已修改 1 项",
        "\\(changed) changed": "已修改 \\(changed) 项",
        "Opens advanced settings": "打开高级设置",
        "Custom LAN peer addresses set": "已设置自定义局域网玩家地址",
        "Players on this network": "局域网中的玩家",
        "Addresses of the other players, separated by commas, when they do not appear on their own. Each must be on this Wi-Fi or Ethernet.":
            "当其他玩家没有自动出现时，可填写他们的地址，用逗号分隔。每台设备都必须位于同一 Wi-Fi 或以太网。",
        "Update": "更新",
        "Checking GitHub…": "正在检查 GitHub…",
        "Updated (\\(n.formatted()) pipelines). New pipelines prepare on next launch.": "已更新（\\(n.formatted()) 条管线）。新管线会在下次启动时准备。",
        "Already up to date (\\(n.formatted()) pipelines).": "已是最新（\\(n.formatted()) 条管线）。",
        "Already up to date.": "已是最新。",
        "No online prewarm list for this game yet.": "此游戏暂时没有在线预热列表。",
        "Update failed: \\(message)": "更新失败：\\(message)",
        "Network": "网络",
        "Env file": "环境文件",
        "Env files": "环境文件",
        "Show in Finder": "在访达中显示",
        "Reset to Tested Defaults": "恢复已测试默认值",
        "Every setting goes back to what this game was tested with. Your choices are forgotten when you press Play.":
            "所有设置都会恢复为此游戏的已测试值。开始游戏后，当前选择将被忘记。",
        "Changed. Tested default: \\(defaultLabel)": "已修改。已测试默认值：\\(defaultLabel)",
        "Tested default: \\(defaultLabel)": "已测试默认值：\\(defaultLabel)",
        "Reset \\(s.label) to its tested default, \\(defaultLabel)": "将\\(s.label)重置为已测试默认值\\(defaultLabel)",
        "About \\(title)": "关于\\(title)",
        "Packed into the app (Contents/Resources": "已打包到 App（Contents/Resources",
        "Packed into the app (dm/env.txt)": "已打包到 App（dm/env.txt）",
    }

    users = {
        "Game": "游戏",
        "User": "用户",
        "Chooses who plays when the game starts. Each user keeps separate account save data and cloud sync; games that show an in-game user picker see all users together.":
            "选择开始游戏时使用哪名用户。每个用户都有独立的账号存档和云同步；游戏内显示用户选择时，会列出全部用户。",
        "Set at launch or by an env file (User \\(selectedSlot + 1))": "已由启动参数或环境文件固定（用户 \\(selectedSlot + 1)）",
        "Set in env.txt (User \\(selectedSlot + 1))": "已在 env.txt 中固定（用户 \\(selectedSlot + 1)）",
        "User list could not be read; using User 1.": "无法读取用户列表，当前使用用户 1。",
        "User \\(selectedSlot + 1) of \\(users.count)": "用户 \\(selectedSlot + 1)，共 \\(users.count) 个",
        "Add User…": "添加用户…",
        "Rename…": "重命名…",
        "Show Save in Finder": "在访达中显示存档",
        "Add User": "添加用户",
        "Name (optional)": "名称（可选）",
        "Add": "添加",
        "Cancel": "取消",
        "Up to 32 UTF-8 bytes. Leave blank for Player \\(nextFreeNumber()).": "最多 32 个 UTF-8 字节。留空则使用“玩家 \\(nextFreeNumber())”。",
        "Rename User \\(selectedSlot + 1)": "重命名用户 \\(selectedSlot + 1)",
        "Name (blank for default)": "名称（留空使用默认名称）",
        "Save": "保存",
        "Up to 32 UTF-8 bytes. Leave blank for \\(selectedSlot == 0 ? \"Player\" : \"Player \\(selectedSlot + 1)\").":
            "最多 32 个 UTF-8 字节。留空则使用\\(selectedSlot == 0 ? \"“玩家”\" : \"“玩家 \\(selectedSlot + 1)”\")。",
        " DM_NICK in the environment currently overrides User 1.": " 当前环境变量 DM_NICK 会覆盖用户 1 的名称。",
        "Optional nickname (up to 32 UTF-8 bytes). Leave blank for Player \\(nextFreeNumber()).": "可选昵称（最多 32 个 UTF-8 字节）。留空则使用“玩家 \\(nextFreeNumber())”。",
        "Player \\(nextFreeNumber())": "玩家 \\(nextFreeNumber())",
        "\\(entry.name) (User \\(entry.number))": "\\(entry.name)（用户 \\(entry.number)）",
        "Player \\(entry.number)": "玩家 \\(entry.number)",
        "The user could not be saved.": "无法保存用户。",
        "The name could not be saved.": "无法保存名称。",
        "Invalid name": "名称无效",
        "Names must be 1 to 32 UTF-8 bytes without control characters.": "名称必须为 1 至 32 个 UTF-8 字节，且不能包含控制字符。",
        "Could not add user": "无法添加用户",
        "The user list could not be saved.": "无法保存用户列表。",
        "Rename User \\(entry.number)": "重命名用户 \\(entry.number)",
        "Player": "玩家",
        "Could not rename user": "无法重命名用户",
        "Non-default user selected": "已选择非默认用户",
    }

    save = {
        "another device": "另一台设备",
        "This \\(here)'s: \\(Self.when(localSaved)), \\(Self.size(localSize))": "本机存档：\\(Self.when(localSaved))，\\(Self.size(localSize))",
        "The \\(cloudDeviceKind)'s in iCloud: \\(Self.when(cloudSaved)), \\(Self.size(cloudSize))": "iCloud 中\\(cloudDeviceKind)的存档：\\(Self.when(cloudSaved))，\\(Self.size(cloudSize))",
        "Which save do you want to play?": "要使用哪一份存档？",
        "Both this \\(here)'s save and the one in iCloud changed since they were last the same. The newer one is not always the one with more progress: ":
            "本机存档和 iCloud 存档在上次同步后都发生了变化。时间较新的存档不一定进度更多：",
        "a new game saved a minute later is newer. The one you don't pick is kept in the save's backups folder.":
            "刚创建一分钟的新游戏也可能更新时间更晚。未被选中的存档会保留在存档备份文件夹中。",
        "No cloud save found": "没有找到云存档",
        "This \\(here) synced a save here before, but iCloud shows none now: not listed yet (often after choosing the folder again), or removed. ":
            "本机之前同步过存档，但 iCloud 当前没有显示：可能尚未列出（重新选择文件夹后常见），也可能已被删除。",
        "Sending replaces any save iCloud has not shown yet.": "发送会替换 iCloud 尚未显示的任何存档。",
        "Send This \\(here)'s Save": "发送本机存档",
        "The cloud save didn't come": "云存档未能载入",
        "iCloud didn't deliver this game's save in \\(Self.waitMs / 1000) seconds. If you play this \\(here)'s save now, it is not sent to iCloud ":
            "iCloud 未能在 \\(Self.waitMs / 1000) 秒内提供此游戏的存档。现在使用本机存档开始，本次进度不会发送到 iCloud，",
        "until it has been compared with the cloud's at a later start.": "直到之后启动并与云存档比较后才会同步。",
    }

    prewarm = {
        "Contribute prewarm lists automatically": "自动贡献预热列表",
        "Downloads the latest GitHub prewarm list and sends only added pso_user.tsv rows, the game title ID, and version to the nxnative inbox.":
            "从 GitHub 下载最新预热列表，并仅将新增的 pso_user.tsv 行、游戏 Title ID 和版本发送到 nxnative 收集端。",
        "Sends pso_user.tsv, the game title ID, and version to the nxnative inbox.": "将 pso_user.tsv、游戏 Title ID 和版本发送到 nxnative 收集端。",
        "Update prewarm list": "更新预热列表",
        "Download the latest community prewarm list from GitHub.": "从 GitHub 下载最新社区预热列表。",
        "Downloaded list active (\\(count.formatted()) pipelines).": "已启用下载的预热列表（\\(count.formatted()) 条管线）。",
        "Downloaded prewarm list active.": "已启用下载的预热列表。",
        "Prewarm list location is unavailable.": "预热列表位置不可用。",
        "Downloaded file is not a valid prewarm list.": "下载的文件不是有效的预热列表。",
        "Unexpected server response.": "服务器响应异常。",
        "Already up to date.": "已是最新。",
        "Already up to date (\\(n.formatted()) pipelines).": "已是最新（\\(n.formatted()) 条管线）。",
        "No online prewarm list for this game yet.": "此游戏暂时没有在线预热列表。",
        "Could not save prewarm list: \\(error.localizedDescription)": "无法保存预热列表：\\(error.localizedDescription)",
        "Server returned HTTP \\(http.statusCode).": "服务器返回 HTTP \\(http.statusCode)。",
        "Updated (\\(n.formatted()) pipelines). New pipelines prepare on next launch.":
            "已更新（\\(n.formatted()) 条管线）。新管线会在下次启动时准备。",
        "Update failed: \\(message)": "更新失败：\\(message)",
        "Checking GitHub…": "正在检查 GitHub…",
    }

    game_menu = {
        "More settings on the start screen": "更多设置请在启动页修改",
        "Controller layout": "手柄按键布局",
        "Tap": "点按",
        "Set in env.txt": "已在 env.txt 中设置",
        "Take Screenshot": "截图",
        "Touch controls": "触屏控制",
        "Size": "大小",
        "Opacity": "透明度",
        "Swap A/B and X/Y": "交换 A/B 和 X/Y",
        "Left stick": "左摇杆",
        "D-pad": "方向键",
        "Right stick": "右摇杆",
        "Reset": "重置",
    }

    total = 0
    total += translate(src / 'Launcher.swift', launcher)
    total += translate(src / 'LauncherRow.swift', row)
    total += translate(src / 'LauncherUsers.swift', users)
    total += translate(src / 'SaveSyncReport.swift', save)
    total += translate(src / 'PrewarmUpload.swift', prewarm)
    total += translate(src / 'GameMenu.swift', game_menu)
    total += translate(src / 'LauncherSettings.swift', {'Game': '游戏'})
    total += replace_visible(src / 'Launcher.swift', {'"Ver. \\(': '"版本 \\(',
                                                       '"Version \\(': '"版本 \\('})
    total += replace_visible(src / 'LauncherUsers.swift', {
        '"Up to 32 UTF-8 bytes. Leave blank for': '"最多 32 个 UTF-8 字节。留空则使用',
        '? "Player" : "Player \\("': '? "玩家" : "玩家 \\("',
    })
    total += replace_visible(src / 'LauncherRow.swift', {
        'Text(section).font(.headline)':
            'Text((["Game": "游戏", "Controls": "控制", "Performance": "性能", "Network": "网络"][section] ?? section)).font(.headline)',
    })
    if total: print(f'  iOS launcher: Chinese strings ({total})')


def mac_launcher_zh(nx):   # switch2mac: Chinese Mac launcher for kid-with-sword-remake's own home views (idempotent)
    literal = re.compile(r'"(?:\\.|[^"\\])*"')

    def translate(path, table):
        if not path.is_file(): return 0
        s = path.read_text(encoding='utf-8')
        count = 0
        def one(match):
            nonlocal count
            body = match.group(0)[1:-1]
            if body not in table: return match.group(0)
            count += 1
            return '"' + table[body] + '"'
        t = literal.sub(one, s)
        if count: path.write_text(t, encoding='utf-8')
        return count

    def replace_visible(path, table):
        if not path.is_file(): return 0
        s = path.read_text(encoding='utf-8')
        count = 0
        for old, new in table.items():
            count += s.count(old)
            s = s.replace(old, new)
        if count: path.write_text(s, encoding='utf-8')
        return count

    mac = {
        "Try Again": "重试",
        "Play Without Sending": "不发送，直接开始",
        "Play This Mac's Save": "使用此 Mac 的存档",
        "Checking the cloud save…": "正在检查云存档…",
        "Checking the Cloud Save…": "正在检查云存档…",
        "Waiting for iCloud to deliver this game's save.": "正在等待 iCloud 提供此游戏的存档。",
        "Play Without It": "不使用云存档开始",
        "Quit": "退出",
        "Cancel": "取消",
        "Frame Limit": "帧率",
        "Display Mode": "显示模式",
        "Frame Generation": "帧生成",
        "Wide View": "宽屏视野",
        "Ocarina Mic": "麦克风",
        "Performance HUD": "性能信息",
        "Cloud Saves On": "云存档已开启",
        "Continue Your Journey": "准备开玩",
        "All Settings": "全部设置",
        "All Settings (⌘,)": "全部设置（⌘,）",
        "Show this window at launch": "启动时显示此窗口",
        "Off: the game starts at once. Hold Option while opening the app to see this window again.":
            "关闭后：打开 App 会直接进入游戏。启动时按住 Option 键可再次显示此窗口。",
        "Frame Limit: click to switch": "帧率：点击切换",
        ": click to turn on or off": "：点击开启或关闭",
        "Display Mode: a window or full screen": "显示模式：窗口或全屏",
        "Play (Return)": "开始游戏（Return）",
        "Play": "开始游戏",
        "Cloud saves": "云存档",
        "Off": "关闭",
        "Choose a folder…": "选择文件夹…",
        "Choose a different folder…": "选择其他文件夹…",
        "Turn off": "关闭",
        "Choose the iCloud Drive folder the iPhone app uses for this game. The save comes in when the game starts and goes out after each save; a save that is replaced is kept in the save's -backups folder.":
            "选择 iPhone 版 App 为此游戏使用的 iCloud Drive 文件夹。开始游戏时会载入存档，每次保存后会同步回云端；被替换的存档会保留在存档的 -backups 文件夹中。",
        "Use for Cloud Saves": "设为云存档文件夹",
        "The folder the iPhone app chose in its launcher's Cloud saves":
            "iPhone 版 App 在其启动器“云存档”中选择的文件夹",
        "iCloud Drive": "iCloud 云盘",
        "Close Window": "关闭窗口",
        "Quit \\(name)": "退出 \\(name)",
        "Game": "游戏",
    }
    home = {
        "Continue Your Journey": "准备开玩",
        "Version \\(v) · \\(c)": "版本 \\(v) · \\(c)",
        "Version \\(v)": "版本 \\(v)",
        "Build \\(c)": "构建 \\(c)",
        "Resolution Scale": "渲染比例",
        "Set at launch.": "启动参数已固定。",
        "Set by an env file.": "环境文件已固定。",
        "Frame Generation works with the 30 fps limit: it shows 60 frames a second by making one between each two the game draws.":
            "帧生成需要将帧率设为 30：游戏每秒绘制 30 帧，在每两帧之间生成一帧，从而显示 60 帧。",
        "Not used with the current settings.": "当前设置下不会使用此项。",
        "On": "开启",
        "Off": "关闭",
        "OK": "确定",
        "Choose a Different Picture": "选择其他图片",
        "Choose Picture": "选择图片",
        "Choose a File…": "选择文件…",
        "Back to the default background.": "已恢复默认背景。",
        "Use Default Background": "使用默认背景",
        "Background": "背景",
        "A picture from your library behind the launcher. It stays on this \\(launcherDevice).":
            "用作启动页背景的图片。它会保留在当前设备上。",
        "Saved.": "已保存。",
        "That picture couldn't be used. Try another one.": "无法使用这张图片，请尝试其他图片。",
        "Use as Background": "设为背景",
        "All Settings": "全部设置",
        "Close": "关闭",
        "Test Microphone": "测试麦克风",
        "Hum or whistle and see whether the game would hear a note, and which one.":
            "哼唱或吹口哨，查看游戏能否识别音符以及识别结果。",
        "Memory Available": "可用内存",
        "Reset to Tested Defaults": "恢复已测试默认值",
        "Brings back all settings this game was tested with.": "恢复此游戏已测试的全部设置。",
        "Last Played ": "上次游玩：",
    }
    mac_path = nx / 'dm/mac/Launcher.swift'
    home_path = nx / 'dm/ios/Sources/LauncherHome.swift'
    pack = nx / 'dm/mac/pack_app.py'
    if not home_path.is_file() or not pack.is_file() or 'LauncherHome.swift' not in pack.read_text(errors='replace'):
        return   # other engines use their own launcher or Hermit's replacement window
    total = translate(mac_path, mac)
    total += translate(home_path, home)
    total += replace_visible(home_path, {
        '?? "Game"': '?? "游戏"',
        'Text(t).font(.caption.weight(.semibold))':
            'Text((["Game": "游戏", "Controls": "控制", "Performance": "性能", "Saves": "存档", "Look": "外观"][t] ?? t)).font(.caption.weight(.semibold))',
    })
    if total: print(f'  Mac launcher: Chinese strings ({total})')


def ios_permissions_zh(nx):   # switch2mac: Chinese iOS permission prompts (strings shown by the system, outside the SwiftUI launcher)
    path = nx / 'dm/ios/project.yml'
    if not path.is_file(): return
    s = path.read_text()
    t = s
    for old, new in (
        ('Plays Nintendo Switch 2 controllers over Bluetooth while you hold Sync on one.',
         '通过蓝牙连接 Switch 2 手柄：配对时按住手柄上的 Sync 键。'),
        ('Finds other players on this Wi-Fi for local play.',
         '用于在同一局域网中查找其他玩家，进行本地联机。'),
        ('Saves the screenshots you take in the game to your photo library.',
         '用于将游戏内截图保存到照片图库。'),
    ):
        t = t.replace(old, new, 1)
    if t != s:
        path.write_text(t); print('  dm/ios/project.yml: Chinese permission prompts')


def ios_slim_shaders(nx):   # switch2mac: slim IPAs leave msl/ to Documents/msl/b-<chain>.img
    path = nx / 'dm/ios/tools/build_ipa.sh'
    if not path.is_file(): return
    s = path.read_text()
    if '(switch2mac slim)' in s: return
    anchor = 'if [ -n "${DM_ENV_FILE:-}" ]; then cp "$DM_ENV_FILE" Gen/dm/env.txt'
    if anchor not in s:
        print('  build_ipa.sh: no DM_ENV_FILE line; optional slim shader patch skipped for this engine')
        return
    i = s.find(anchor)
    j = s.index('\n', i) + 1
    block = (
        '# (switch2mac slim) DM_SHADERS_IN_DOCS=1 leaves msl out of the IPA; the app loads Documents/msl/b-<chain>.img\n'
        'if [ "${DM_SHADERS_IN_DOCS:-0}" = 1 ]; then\n'
        '  [ -z "${PROGRAMS_TSV:-}" ] || die "DM_SHADERS_IN_DOCS=1 does not support PROGRAMS_TSV"\n'
        '  mkdir -p Gen/dm && printf \'\\nDM_MSL_DIR=msl\\n\' >> Gen/dm/env.txt || die "write DM_MSL_DIR=msl"\n'
        '  t "shader library: external Documents/msl (DM_SHADERS_IN_DOCS=1)"\n'
        'fi\n'
    )
    s = s[:j] + block + s[j:]
    old_map = 'if [ "$MSLDIR" != none ]; then MAPS+=("$P/msl/$MSLDIR=$MSL_IOS/$MSLDIR"); fi\n'
    new_map = 'if [ "${DM_SHADERS_IN_DOCS:-0}" != 1 ] && [ "$MSLDIR" != none ]; then MAPS+=("$P/msl/$MSLDIR=$MSL_IOS/$MSLDIR"); fi   # (switch2mac slim)\n'
    if old_map not in s:
        print('  build_ipa.sh: no single-program msl mapping; optional slim shader patch skipped for this engine')
        return
    s = s.replace(old_map, new_map, 1)
    old_gl = 'if [ "$GFXAPI" = nvn ] && [ -s "$GD/gl_capture.tsv" ]; then MAPS+=("$P/msl/gl=$MSL_IOS/gl"); fi\n'
    new_gl = 'if [ "${DM_SHADERS_IN_DOCS:-0}" != 1 ] && [ "$GFXAPI" = nvn ] && [ -s "$GD/gl_capture.tsv" ]; then MAPS+=("$P/msl/gl=$MSL_IOS/gl"); fi   # (switch2mac slim)\n'
    if old_gl in s: s = s.replace(old_gl, new_gl, 1)
    path.write_text(s)
    print('  build_ipa.sh: DM_SHADERS_IN_DOCS=1 slim IPA')


def pokopia_language_zh(nx):   # Pokopia's generated control data lists only English; expose the game's language choices and default to Chinese
    path = nx.parent / 'nxs2.py'
    if not path.is_file(): return
    s = path.read_text()
    if '(switch2mac) Pokopia\'s generated control lists only English' in s: return
    old = ("    run([PY, NX / 'dm/games/settings.py', TITLE, b.patched, b.extract / 'control.nacp', settings], b.logs / 'settings.log',\n"
           "        env=b.env(GFXAPI='nvn', SETTINGS_PLATFORM='mac', DM_LANG='en-US'))\n")
    new = ("    run([PY, NX / 'dm/games/settings.py', TITLE, b.patched, b.extract / 'control.nacp', settings], b.logs / 'settings.log',\n"
           "        env=b.env(GFXAPI='nvn', SETTINGS_PLATFORM='mac', DM_LANG='zh-Hans'))\n"
           "    # (switch2mac) Pokopia's generated control lists only English, so settings.py omits\n"
           "    # DM_LANG. The game itself has the standard language list; expose it and default to Chinese.\n"
           "    data = json.loads(settings.read_text())\n"
           "    if not any(s.get('env') == 'DM_LANG' for s in data['settings']):\n"
           "        lang = {'env': 'DM_LANG', 'kind': 'choice', 'section': 'Game', 'label': '游戏语言',\n"
           "                'default': 'zh-Hans', 'level': 'basic',\n"
           "                'options': [['zh-Hans', '简体中文'], ['zh-Hant', '繁体中文'],\n"
           "                            ['en-US', '美式英语'], ['ja', '日语'], ['ko', '韩语'],\n"
           "                            ['fr', '法语'], ['de', '德语'], ['es', '西班牙语'],\n"
           "                            ['it', '意大利语'], ['pt', '葡萄牙语'], ['ru', '俄语']]}\n"
           "        at = next((i + 1 for i, s in enumerate(data['settings']) if s.get('env') == 'DM_OPMODE'), 0)\n"
           "        data['settings'].insert(at, lang)\n"
           "        settings.write_text(json.dumps(data, indent=1, ensure_ascii=False) + '\\n')\n")
    if old in s:
        s = s.replace(old, new, 1)
        s = s.replace("'--lang', 'en-US', '--sign'", "'--lang', 'zh-Hans', '--sign'", 1)
        path.write_text(s); print('  nxs2.py: Pokopia language list and default Simplified Chinese')


def fast_fusion_boost(nx):   # FAST Fusion 1.4: optional Unlimited Boost, controlled by DM_FUSION_UNLIMITED_BOOST=1 at launch
    fs = nx / 'dm/host/hle_fs.c'
    s = fs.read_text()
    if '(switch2mac) Fast Fusion unlimited boost' not in s:
        anchor = 'HLE_FORCE("_ZN2nn2fs8ReadFileEPmNS0_10FileHandleElPvm"'
        if anchor not in s: sys.exit(f'{fs}: no ReadFile hook for Fast Fusion unlimited boost')
        fn = '''// (switch2mac) Fast Fusion unlimited boost: refill phaseEnergy in the human path of processBoost
// (ROM script scripts.vma, code offset 0x81480, same patch as FASTFusion-Recomp). Only when DM_FUSION_UNLIMITED_BOOST=1.
static void fusion_unlimited_boost_patch(void *buf, int64_t off, size_t got) {
    const char *e = getenv("DM_FUSION_UNLIMITED_BOOST");
    if (!e || strcmp(e, "1") != 0) return;
    if (off != 0 || got != 2812656) return;   // scripts.vma is 2,812,656 bytes: skip every other SHN! file
    uint8_t *p = (uint8_t *)buf;
    if (memcmp(p, "SHN!D\\0\\0\\0", 8) != 0) return;
    uint8_t *code = p + 0x81480;
    uint64_t h = UINT64_C(14695981039346656037);
    for (size_t k = 0; k < 0x1a8; k++) h = (h ^ code[k]) * UINT64_C(1099511628211);
    if (h != UINT64_C(0xc799268460b41274)) {
        LOG("[RED] (switch2mac) Fast Fusion unlimited boost: unknown scripts.vma (fnv %016llx)", (unsigned long long)h);
        return;
    }
    memmove(code + 0x1e, code + 0x25, 28);
    static const uint8_t refill[] = { 0x06, 0, 0, 0x8b, 0,  0x26, 0, 0, 0, 0, 128, 63,  0x31, 0, 0, 4, 0, 96, 1 };
    memcpy(code + 0x3a, refill, sizeof refill);
    code[0xe2] = 8;
    LOG("(switch2mac) Fast Fusion unlimited boost armed (DM_FUSION_UNLIMITED_BOOST=1)");
}
'''
        s = s.replace(anchor, fn + anchor, 1)
        old = '    *out = got;\n    if (g_fslog) { pthread_mutex_lock(&g_fslog_lock);'
        call = '    *out = got;\n    fusion_unlimited_boost_patch(buf, off, got);   // (switch2mac) Fast Fusion unlimited boost\n    if (g_fslog) { pthread_mutex_lock(&g_fslog_lock);'
        if old not in s: sys.exit(f'{fs}: no ReadFile return line for Fast Fusion unlimited boost')
        s = s.replace(old, call, 1)
        fs.write_text(s); print('  hle_fs.c: Fast Fusion unlimited boost hook')
    st = nx / 'dm/games/settings.py'
    s = st.read_text()
    if 'DM_FUSION_UNLIMITED_BOOST' not in s:
        anchor = "    Path(sys.argv[4]).write_text(json.dumps(d,"
        if anchor not in s: sys.exit(f'{st}: no write line for the Fast Fusion unlimited boost row')
        block = '''    # (switch2mac) FAST Fusion 1.4: optional unlimited boost (host hook in hle_fs.c; next launch)
    if d.get('game') == '040041E0212AE000':
        fb = {'env': 'DM_FUSION_UNLIMITED_BOOST', 'kind': 'toggle', 'section': 'Game', 'label': '无限加速',
              'default': '0', 'on': '1', 'off': '0', 'level': 'basic',
              'note': '开启后进入比赛按住 R 加速时，加速槽会持续回满；关闭后恢复正常。在游戏中按 2 的设置面板修改后，下次启动游戏生效。'}
        if not any(r.get('env') == 'DM_FUSION_UNLIMITED_BOOST' for r in d['settings']):
            at = next((i + 1 for i, r in enumerate(d['settings']) if r.get('env') == 'DM_FPS_TARGET'), 0)
            d['settings'].insert(at, fb)
'''
        s = s.replace(anchor, block + anchor, 1)
        st.write_text(s); print('  settings.py: Fast Fusion unlimited boost row')


if __name__ == '__main__':
    main()
