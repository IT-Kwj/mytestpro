#!/usr/bin/env python3
"""Backport nxnative 7cae87bee4cd's iPad keyboard/touch fix to NX2Apple v1.5.4.

Usage: nx2apple_ios_input.py <NX2Apple engine checkout>

The old iOS input layer hid the virtual gamepad whenever GCKeyboard reported
a keyboard, including an attached Magic Keyboard or Smart Keyboard Folio even
when folded back. This patch hides it only after a mapped keyboard key is
pressed, restores it on the next direct screen touch, and clears the keyboard
hidden state when the last physical controller disconnects.

The script is idempotent.
"""

from pathlib import Path
import sys


def replace_once(text: str, old: str, new: str, label: str) -> str:
    count = text.count(old)
    if count != 1:
        raise SystemExit(f"{label}: expected 1 match, found {count}")
    return text.replace(old, new, 1)


def patch_gamepad(path: Path) -> bool:
    text = path.read_text(encoding="utf-8")
    if "BOOL _kbHidden;" in text:
        return False

    text = replace_once(
        text,
        """static void kbd_key(GCKeyCode code, BOOL pressed, BOOL shift) {
    int vk = kbd_gc_to_mac_vk(code);
    if (vk < 0) return;
    pthread_mutex_lock(&g_mu);
    if (!g_keymap_ready) kbd_load_keymap_locked();
    int changed = key_state_event(&g_kstate, &g_keymap, (unsigned)vk, pressed ? 1 : 0, shift ? 1 : 0);
    pthread_mutex_unlock(&g_mu);
    if (changed) publish();
}""",
        """static BOOL kbd_key(GCKeyCode code, BOOL pressed, BOOL shift) {
    int vk = kbd_gc_to_mac_vk(code);
    if (vk < 0) return NO;
    pthread_mutex_lock(&g_mu);
    if (!g_keymap_ready) kbd_load_keymap_locked();
    int changed = key_state_event(&g_kstate, &g_keymap, (unsigned)vk, pressed ? 1 : 0, shift ? 1 : 0);
    pthread_mutex_unlock(&g_mu);
    if (changed) publish();
    return changed != 0;
}""",
        "kbd_key return value",
    )

    text = replace_once(
        text,
        """    BOOL _padOff;                                  // a physical controller or keyboard is connected: every touch goes to the game
    BOOL _padConnected;                            // a physical controller is connected (GameController or Switch 2 Bluetooth)
    GCKeyboard *_keyboard;                         // coalesced physical keyboard (GameController)""",
        """    BOOL _padOff;                                  // virtual controls are hidden (physical controller connected, or hidden by keyboard use)
    BOOL _padConnected;                            // a physical controller is connected (GameController or Switch 2 Bluetooth)
    BOOL _kbHidden;                                // a mapped physical keyboard key hid the virtual controls until the next direct screen touch or keyboard disconnect
    GCKeyboard *_keyboard;                         // coalesced physical keyboard (GameController)""",
        "DmGamepad ivars",
    )

    text = replace_once(
        text,
        """- (void)touchesBegan:(NSSet<UITouch *> *)ts withEvent:(UIEvent *)e {
    BOOL game = NO;
    if (_menuMode == DmMenuModeFade) [self showMenu];
    for (UITouch *t in ts) {""",
        """static BOOL isDirectScreenTouch(UITouch *t) {
    if (![t respondsToSelector:@selector(type)]) return YES;
    return t.type != UITouchTypeIndirect && t.type != UITouchTypeIndirectPointer;
}
- (void)touchesBegan:(NSSet<UITouch *> *)ts withEvent:(UIEvent *)e {
    BOOL game = NO;
    if (_menuMode == DmMenuModeFade) [self showMenu];
    if (_kbHidden && !_padConnected) {
        for (UITouch *t in ts) {
            if (isDirectScreenTouch(t)) {
                _kbHidden = NO;
                [self updateControlsVisibility];
                break;
            }
        }
    }
    for (UITouch *t in ts) {""",
        "touchesBegan restore",
    )

    text = replace_once(
        text,
        """- (void)updateControlsVisibility {
    BOOL hidden = _padConnected || _keyboard != nil;
    BOOL changed = _padOff != hidden;
    _padOff = hidden;
    _controls.hidden = hidden;
    _menu.hidden = _menuMode == DmMenuModeOff || (_padOff && _layout.onTV);
    if (_menu.hidden || !_padConnected || _layout.onTV) [self hidePadHintNow];
    else if (changed) [self showMenu];
    if (changed) {
        [self reset];
        [self setNeedsLayout];   // recheck the movable gear against visible/hidden controls
    }
}""",
        """- (void)updateControlsVisibility {
    BOOL hidden = _padConnected || _kbHidden;
    BOOL changed = _padOff != hidden;
    _padOff = hidden;
    _controls.hidden = hidden;
    _menu.hidden = _menuMode == DmMenuModeOff || (_padOff && _layout.onTV);
    if (_menu.hidden || !_padConnected || _layout.onTV) [self hidePadHintNow];
    else if (changed) [self showMenu];
    if (changed) {
        if (hidden && !_tap) [self reset];
        [self setNeedsLayout];   // recheck the movable gear against visible/hidden controls
    }
}""",
        "updateControlsVisibility",
    )

    text = replace_once(
        text,
        """    BOOL shift = [keyboard buttonForKeyCode:GCKeyCodeLeftShift].isPressed || [keyboard buttonForKeyCode:GCKeyCodeRightShift].isPressed;
    kbd_key(keyCode, pressed, shift);
}""",
        """    BOOL shift = [keyboard buttonForKeyCode:GCKeyCodeLeftShift].isPressed || [keyboard buttonForKeyCode:GCKeyCodeRightShift].isPressed;
    if (kbd_key(keyCode, pressed, shift) && pressed && !_padConnected && !_kbHidden) {
        _kbHidden = YES;
        [self updateControlsVisibility];
    }
}""",
        "handleKeyboard hide on use",
    )

    text = replace_once(
        text,
        """    _keyboard = now;
    kbd_reset();""",
        """    _keyboard = now;
    if (now != was) _kbHidden = NO;
    kbd_reset();""",
        "keyboardChanged clear hidden",
    )

    text = replace_once(
        text,
        """        if (!s || atomic_load(&g_gamepad_gen) != gen || s != g_view) return;
        s->_padConnected = any; [s updateControlsVisibility]; front_ios_quit_controllers();
    });   // the touch gamepad hides while any controller or keyboard is in use; recheck the gear when controls return""",
        """        if (!s || atomic_load(&g_gamepad_gen) != gen || s != g_view) return;
        if (s->_padConnected && !any) s->_kbHidden = NO;
        s->_padConnected = any; [s updateControlsVisibility]; front_ios_quit_controllers();
    });   // the touch gamepad hides while any controller is connected or after a mapped keyboard key press; recheck the gear when controls return""",
        "padsChanged clear hidden",
    )

    path.write_text(text, encoding="utf-8")
    return True


def main() -> None:
    if len(sys.argv) != 2:
        raise SystemExit(__doc__)
    engine = Path(sys.argv[1]).resolve()
    gamepad = engine / "dm/ios/Sources/DmGamepad.m"
    if not gamepad.is_file():
        raise SystemExit(f"{gamepad}: no iOS input source")
    changed = patch_gamepad(gamepad)
    print(f"{gamepad}: {'patched' if changed else 'already patched'}")


if __name__ == "__main__":
    main()
