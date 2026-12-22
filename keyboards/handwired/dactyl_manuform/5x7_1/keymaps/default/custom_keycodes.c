#pragma once
#include QMK_KEYBOARD_H
#include "./qmk-vim/src/vim.h"
#include "./qmk-vim/src/modes.h"
#include "keycombo.h"
#include "utils/mods.c"
#include "./custom_keycodes.h"
#include "notifier.h"

extern os_variant_t detected_os;

void press(uint16_t key) {
    register_code(key);
    unregister_code(key);
}

void double_space(uint16_t keycode, keyrecord_t *record) {
    send_string("  ");
}

void toggle_vim(uint16_t keycode, keyrecord_t *record) {
    toggle_vim_mode();
}

void click_this_spot(uint16_t keycode, keyrecord_t *record) {
    tap_code(MS_LEFT);
    tap_code(MS_LEFT);
    tap_code(MS_LEFT);
    tap_code(MS_LEFT);
    tap_code(MS_UP);
    tap_code(MS_UP);
    tap_code(MS_UP);
    tap_code(MS_UP);
    register_code(MS_BTN1);
    tap_code(MS_RGHT);
    tap_code(MS_RGHT);
    tap_code(MS_RGHT);
    tap_code(MS_RGHT);
    tap_code(MS_DOWN);
    tap_code(MS_DOWN);
    tap_code(MS_DOWN);
    tap_code(MS_DOWN);
    register_code(MS_BTN1);
}

void mouse_to_corner(uint16_t keycode, keyrecord_t *record) {
    // Send the cursor to the bottom-left corner, assuming it starts near the
    // middle of the screen. Each tap is ~16px (MK_C_OFFSET_UNMOD); the counts
    // below (120 down, 180 left) cover up to a 4K display with margin. The
    // moves are interleaved (3 left, 2 down per round) so the cursor travels
    // diagonally rather than down-then-left. The 2ms gap keeps each tap in its
    // own USB report; ~300 taps total runs in ~0.6s.
    //   down: 120 * 16px = 1920px   left: 180 * 16px = 2880px
    uint8_t left = 180;
    uint8_t down = 120;
    while (left > 0 || down > 0) {
        for (uint8_t i = 0; i < 3 && left > 0; i++) {
            tap_code(MS_LEFT);
            wait_ms(2);
            left--;
        }
        for (uint8_t i = 0; i < 2 && down > 0; i++) {
            tap_code(MS_DOWN);
            wait_ms(2);
            down--;
        }
    }
}

void workspace_left(uint16_t keycode, keyrecord_t *record) {
    combo(KC_LGUI, KC_H);
}

void workspace_right(uint16_t keycode, keyrecord_t *record) {
    combo(KC_LGUI, KC_L);
}

void clear_all_options(uint16_t keycode, keyrecord_t *record) {
    // Leader SPACE — the escape hatch. Back to the default layer with every
    // intrusive state cleared: Vim mode, every custom tap/hold in flight, every
    // modifier the keyboard is reporting (real, weak, one-shot), Caps Word, and
    // the host's Caps Lock.
    to_default_layer(keycode, record);
    disable_vim_mode();
    custom_mod_tap_reset();
    clear_keyboard();
    caps_word_off();
    custom_mod_tap_caps_lock_off();
}

void to_default_layer(uint16_t keycode, keyrecord_t *record) {
    layer_move(biton32(default_layer_state));
}

void toggle_default_layer(int layer) {
    set_single_default_layer(default_layer_state == (1UL << layer) ? _QWERTY : layer);
}

void repeat_code(uint16_t keycode, uint8_t count) {
    for(int i = 0; i < count; i++) {
        register_code(keycode);
        unregister_code(keycode);
    }
}

void term_toggle(uint16_t keycode, keyrecord_t *record) {
    combo(KC_LALT, KC_SPC);
    disable_vim_mode(); // if I'm doing stuff in the terminal, I definitely don't want to be in vim mode anymore
}

void vim_buffers(uint16_t keycode, keyrecord_t *record) {
    press(KC_SPC);
    press(KC_SPC);
}

void activate_caps_word_toggle(uint16_t keycode, keyrecord_t *record) {
    caps_word_toggle();
}

void toggle_mouse_layer(uint16_t keycode, keyrecord_t *record) {
    layer_invert(_MOUSE);
}

void copy(uint16_t keycode, keyrecord_t *record) {
    combo(KC_LCTL, KC_C);
}

void paste(uint16_t keycode, keyrecord_t *record) {
    combo(KC_LCTL, KC_V);
}

void select_all(uint16_t keycode, keyrecord_t *record) {
    combo(KC_LCTL, KC_A);
}

void colon(uint16_t keycode, keyrecord_t *record) {
    combo(KC_LSFT, KC_SCLN);
}

void browser_url_bar(uint16_t keycode, keyrecord_t *record) {
    if (detected_os == OS_MACOS) {
        combo(KC_LGUI, KC_L);
        return;
    }

    combo(KC_LCTL, KC_L);
}

void tab_extract(uint16_t keycode, keyrecord_t *record) {
    combo(KC_LALT, KC_LSFT, KC_X);
}

void tab_combine(uint16_t keycode, keyrecord_t *record) {
    combo(KC_LALT, KC_LSFT, KC_Z);
}

void send_tmux_leader(void) {
    combo(KC_LCTL, KC_SPC);
}

void tmux_last_window(uint16_t keycode, keyrecord_t *record) {
    send_tmux_leader();
    combo(KC_LCTL, KC_V); // prefix+C-v
}

void tmux_last_session(uint16_t keycode, keyrecord_t *record) {
    send_tmux_leader();
    combo(KC_LSFT, KC_V); // prefix+V (session-history toggle)
}

void tmux_last_pane(uint16_t keycode, keyrecord_t *record) {
    send_tmux_leader();
    register_code(KC_V); // prefix+v
    unregister_code(KC_V);
}

void tmux_history_back(uint16_t keycode, keyrecord_t *record) {
    send_tmux_leader();
    combo(KC_LCTL, KC_F9);
}

void tmux_history_forward(uint16_t keycode, keyrecord_t *record) {
    send_tmux_leader();
    combo(KC_LCTL, KC_F10);
}

void tmux_yank_current_line(uint16_t keycode, keyrecord_t *record) {
    send_tmux_leader();
    send_string("a0v$y");
}

void tmux_search_reverse(uint16_t keycode, keyrecord_t *record) {
    send_tmux_leader();
    send_string("a?");
}

void tab_extract_combine(uint16_t keycode, keyrecord_t *record) {
    IF_MODS_ELSE(
        MOD_MASK_ALT,
        { tab_combine(keycode, record); },
        { tab_extract(keycode, record); }
    );
}

// Held modifier picks the tmux "last" action; first match in the order
// written, no modifier held → last session (MOD_DISPATCH, utils/mods.c).
void tmux_win_prev(uint16_t keycode, keyrecord_t *record) {
    MOD_DISPATCH(keycode, record,
        MOD_MASK_SHIFT, tmux_last_pane,
        MOD_MASK_ALT,   tmux_last_window,
        tmux_last_session);
}


void tmux_leader(uint16_t keycode, keyrecord_t *record) {
    send_tmux_leader();
}

void tmux_tab_next(uint16_t keycode, keyrecord_t *record) {
    send_tmux_leader();
    press(KC_N);
}

void tmux_tab_prev(uint16_t keycode, keyrecord_t *record) {
    send_tmux_leader();
    press(KC_P);
}

void tmux_zoom(uint16_t keycode, keyrecord_t *record) {
    send_tmux_leader();
    press(KC_Z);
}

void tmux_sessionx(uint16_t keycode, keyrecord_t *record) {
    send_tmux_leader();
    press(KC_O);
}

void tmux_copy_mode(uint16_t keycode, keyrecord_t *record) {
    send_tmux_leader();
    combo(KC_LSFT, KC_LBRC);
}

void tmux_copy_mode_head_start(uint16_t keycode, keyrecord_t *record) {
    send_tmux_leader();
    SEND_STRING("a{{{{{");
    // register_code(KC_LSFT); // to-do build a "detect non-bracket key" to turn this off automatically
}

void ctrl_c(uint16_t keycode, keyrecord_t *record) {
    combo(KC_LCTL, KC_C);
}

void ctrl_k(uint16_t keycode, keyrecord_t *record) {
    combo(KC_LCTL, KC_K);
}

void ctrl_w(uint16_t keycode, keyrecord_t *record) {
    combo(KC_LCTL, KC_W);
}

void matterhorn_prev(uint16_t keycode, keyrecord_t *record) {
    SEND_STRING("/left\n");
}

void matterhorn_next(uint16_t keycode, keyrecord_t *record) {
    SEND_STRING("/right\n");
}

void kill_run(uint16_t keycode, keyrecord_t *record) {
    combo(KC_LCTL, KC_C);
    combo(KC_LCTL, KC_K);
    press(KC_ENTER);
}

void term_kill_run(uint16_t keycode, keyrecord_t *record) {
    bool is_layer_off = IS_LAYER_OFF(_TERMINAL);

    if (is_layer_off) {
        term_toggle(keycode, record);
    }

    bool is_vim_enabled = vim_mode_enabled();
    vim_mode_t vim_mode = get_vim_mode();
    wait_ms(100);
    kill_run(keycode, record);

    if (is_vim_enabled) {
        enable_vim_mode();
        switch (vim_mode) {
            case NORMAL_MODE:
                normal_mode();
                break;
            case INSERT_MODE:
                insert_mode();
                break;
            case VISUAL_MODE:
                visual_mode();
                break;
            case VISUAL_LINE_MODE:
                visual_line_mode();
                break;
            default:
                break;
        }
    }

    if (is_layer_off) {
        term_toggle(keycode, record);
    }
}

void vim_tab_leader(uint16_t keycode, keyrecord_t *record) {
    IF_MODS_ELSE(
        MOD_MASK_ALT,
        { send_string(" sr"); },
        { combo(KC_LCTL, KC_T); }
    );
}

void vim_command(uint16_t keycode, keyrecord_t *record) {
    IF_MODS_ELSE(
        MOD_MASK_ALT,
        { press(KC_ESC); send_string(" :"); press(KC_UP); },
        { colon(keycode, record); }
    );
}

void vlc_start_stop(uint16_t keycode, keyrecord_t *record) {
    send_string(" ");
}

// Right thumb Shift/Enter as a custom mod-tap (CUSTOM_MOD_TAPS in keymap.c) so
// it can chord with the left thumb Shift: tap = Enter, hold = Shift.
void thumb_enter(uint16_t keycode, keyrecord_t *record) {
    tap_code(KC_ENT);
}

// Both thumb Shifts together: toggle Caps Lock. Sent directly so keyboard Vim
// mode cannot consume it; Caps Word is turned off first.
void caps_lock_chord(void) {
    caps_word_off();
    custom_mod_tap_caps_toggle(); // unshifted, whichever Shift is still held
}

void browser_move_tab_mod(uint16_t keycode, keyrecord_t *record) {
    press(KC_F6);
    press(KC_F6);
    activate_layer(_NUMPAD);
}


// ---- Leader callback bridges ----------------------------------------------
// The only leader trampolines that will ever exist: user_data carries the
// real handler, selected and type-checked at compile time by LEADER_BRIDGE
// (custom_keycodes.h). SL_FN/LL_FN never need a hand-written wrapper.
void leader_call_keycode_handler(void *user_data) {
    ((keycode_handler_t)user_data)(0, NULL);
}

void leader_call_plain_handler(void *user_data) {
    ((plain_handler_t)user_data)();
}

