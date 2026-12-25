// caps_keys.c - Caps Word and Caps Lock on the left pinky and left thumb.
//   press the pinky by itself          nothing, or the desktop leader (config.h: LEADER_ON_LEFT_PINKY)
//   hold the thumb, strike the pinky   Caps Word
//   hold the pinky, strike the thumb   Caps Lock
//   any caps mode on, press the pinky  everything off, at the press
//   any caps mode on, tap the thumb    everything off, at the release
//   ... thumb + a symbol key           types the shifted symbol, caps stays on
//   ... thumb + any other key          everything off first, then ordinary Shift
// No timing: which key was already down decides. The thumb-alone case is
// .caps_drop on its CUSTOM_MOD_TAPS row.
#include QMK_KEYBOARD_H
#include "./custom_keycodes.h"

static bool caps_key_down;

// Keys that are not letters and have a shifted character of their own.
static bool caps_is_symbol(uint16_t keycode) {
    switch (keycode) {
        case KC_1 ... KC_0:       // ! @ # $ % ^ & * ( )
        case KC_MINS ... KC_SLSH: // _ + { } | : " ~ < > ?
        case KC_NUBS:             // the extra ISO key
            return true;
        default:
            return false;
    }
}

// What Caps Word survives: QMK's own list, plus every symbol typed with Shift.
bool caps_word_press_user(uint16_t keycode) {
    if ((keycode & 0xFF00) == QK_LSFT && caps_is_symbol(keycode & 0xFF)) return true; // already-shifted keycodes, like KC_EXLM
    if ((get_mods() & MOD_MASK_SHIFT) && caps_is_symbol(keycode)) return true;
    switch (keycode) {
        case KC_A ... KC_Z:
        case KC_MINS:
            add_weak_mods(MOD_BIT(KC_LSFT));
            return true;
        case KC_1 ... KC_0:
        case KC_BSPC:
        case KC_DEL:
            return true;
        default:
            return false;
    }
}

static void caps_all_off(void) {
    caps_word_off();
    custom_mod_tap_caps_lock_off();
}

// Called from process_record_user right after the early tap/hold hook. True = owned here.
static bool caps_keys_process(uint16_t keycode, keyrecord_t *record) {
    const bool pressed = record->event.pressed;
    if (keycode == CAPS_KEY) {
        caps_key_down = pressed;
        if (!pressed) return true;
        if (custom_mod_tap_caps_any()) {
            caps_all_off();
        } else if (custom_mod_tap_down(THUMB_DESKTOP)) {
            caps_word_on();
        } else if (LEADER_ON_LEFT_PINKY) {
            desktop_leader(keycode, record); // a thumb strike after this closes it again
        }
        return true;
    }
    if (pressed && keycode == THUMB_DESKTOP && caps_key_down) {
        // The thumb is only a strike here: no Shift, no leader. The tap/hold
        // machinery never sees the press, and ignores a release it does not know.
        if (custom_mod_tap_caps_any()) {
            caps_all_off();
        } else {
            custom_mod_tap_caps_toggle();
        }
        return true;
    }
    if (pressed && custom_mod_tap_met_caps(THUMB_DESKTOP) && custom_mod_tap_caps_any()) {
        uint16_t key = keycode;
        if (key >= QK_MOD_TAP && key <= QK_MOD_TAP_MAX) key = record->tap.count ? (key & 0xFF) : KC_NO; // the tap half only
        if (key >= KC_A && key <= 0xFF && !IS_MODIFIER_KEYCODE(key) && !caps_is_symbol(key)) caps_all_off();
    }
    return false;
}
