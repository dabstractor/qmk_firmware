#pragma once
#include QMK_KEYBOARD_H

// Shared custom keycodes enum so multiple compilation units can reference them
//
// VIA note: rebased to QK_KB_0 (0x7E00) instead of SAFE_RANGE (QK_USER,
// 0x7E40). The VIA app has only a QK_KB constant (0x7E00) — no QK_USER — so its
// definition `customKeycodes` array is indexed from 0x7E00. Starting this enum
// there makes each keycode line up with its label in via_definition.json.
// (default keymap is unchanged — this rebasing is via-only.)
enum custom_keycodes {
    DBL_SPACE = QK_KB_0,
    CLICK_THIS_SPOT,
    TOGGLE_VIM,
    WORKSPACE_LEFT,
    WORKSPACE_RIGHT,
    POWERSCROLL_HOLD,
    POWERSCROLL,
    TERM_TOGGLE,
    KILL_RUN,
    TERM_KILL_RUN,
    CAPS_WORD_TOGGLE,
    TMUX_LEADER,
    TMUX_TAB_NEXT,
    TMUX_TAB_PREV,
    TMUX_LAST_SESSION,
    TMUX_ZOOM,
    TMUX_COPY_MODE,
    TMUX_SESSIONX,
    TMUX_HISTORY_BACK,
    TMUX_HISTORY_FORWARD,
    VIM_BUFFERS,
    VIM_TAB_LEADER,
    VIM_COMMAND,
    TOGGLE_MOUSE,
    COLON,
    BROWSER_URL_BAR,
    TAB_EXTRACT,
    CTRL_C,
    CTRL_K,
    CTRL_W,
    MOUSE_TO_CORNER,
    VLC_START_STOP,
    THUMB_ENTER,
    THUMB_DESKTOP, // left thumb: hold Shift, tap desktop leader
    CAPS_KEY,      // left pinky: Caps Word / Caps Lock with the left thumb (caps_keys.c)
    LEADER_MOUSE   // right pinky: hold mouse layer; can be a leader too (window_mode.c)
};

// ---- Handler declarations --------------------------------------------------
// Every handler, declared once, here — the one canonical surface. Any
// compilation unit (keymap.c, super_leader.def, leader_layers.def) can
// reference any handler by name with zero glue: no local forward-decl
// shims, no commented-out prototypes, no "prototype is local because…".
void double_space(uint16_t keycode, keyrecord_t *record);
void toggle_vim(uint16_t keycode, keyrecord_t *record);
void click_this_spot(uint16_t keycode, keyrecord_t *record);
void mouse_to_corner(uint16_t keycode, keyrecord_t *record);
void workspace_left(uint16_t keycode, keyrecord_t *record);
void workspace_right(uint16_t keycode, keyrecord_t *record);
void to_default_layer(uint16_t keycode, keyrecord_t *record);
void term_toggle(uint16_t keycode, keyrecord_t *record);
void vim_buffers(uint16_t keycode, keyrecord_t *record);
void activate_caps_word_toggle(uint16_t keycode, keyrecord_t *record);
void toggle_mouse_layer(uint16_t keycode, keyrecord_t *record);
void copy(uint16_t keycode, keyrecord_t *record);
void paste(uint16_t keycode, keyrecord_t *record);
void select_all(uint16_t keycode, keyrecord_t *record);
void colon(uint16_t keycode, keyrecord_t *record);
void browser_url_bar(uint16_t keycode, keyrecord_t *record);
void tab_extract(uint16_t keycode, keyrecord_t *record);
void tab_combine(uint16_t keycode, keyrecord_t *record);
void tab_extract_combine(uint16_t keycode, keyrecord_t *record);
void tmux_leader(uint16_t keycode, keyrecord_t *record);
void tmux_last_window(uint16_t keycode, keyrecord_t *record);
void tmux_last_session(uint16_t keycode, keyrecord_t *record);
void tmux_last_pane(uint16_t keycode, keyrecord_t *record);
void tmux_win_prev(uint16_t keycode, keyrecord_t *record);
void tmux_tab_next(uint16_t keycode, keyrecord_t *record);
void tmux_tab_prev(uint16_t keycode, keyrecord_t *record);
void tmux_zoom(uint16_t keycode, keyrecord_t *record);
void tmux_sessionx(uint16_t keycode, keyrecord_t *record);
void tmux_copy_mode(uint16_t keycode, keyrecord_t *record);
void tmux_history_back(uint16_t keycode, keyrecord_t *record);
void tmux_history_forward(uint16_t keycode, keyrecord_t *record);
void tmux_yank_current_line(uint16_t keycode, keyrecord_t *record);
void tmux_search_reverse(uint16_t keycode, keyrecord_t *record);
void ctrl_c(uint16_t keycode, keyrecord_t *record);
void ctrl_k(uint16_t keycode, keyrecord_t *record);
void ctrl_w(uint16_t keycode, keyrecord_t *record);
void kill_run(uint16_t keycode, keyrecord_t *record);
void term_kill_run(uint16_t keycode, keyrecord_t *record);
void vim_tab_leader(uint16_t keycode, keyrecord_t *record);
void vim_command(uint16_t keycode, keyrecord_t *record);
void vlc_start_stop(uint16_t keycode, keyrecord_t *record);
void thumb_enter(uint16_t keycode, keyrecord_t *record);
void clear_all_options(uint16_t keycode, keyrecord_t *record);

// No-arg helper, callable by name from SL_FN/LL_FN like any handler.
void send_tmux_leader(void);

// Tap of TD_LEAD_FN (tap_dance.c): start the main leader's table, or cancel the
// running sequence. Machinery: leader_layers.c.
void leader_toggle(void);
// Chord action for CUSTOM_MOD_TAP_CHORDS rows in keymap.c: both thumb Shifts.
void caps_lock_chord(void);

// Caps Lock taps from the custom tap/hold machinery (custom_mod_map.c), sent
// with no Shift in the report. The toggle is what the chord handler wants; the
// off request does nothing while an earlier tap of ours is still unconfirmed.
void custom_mod_tap_caps_toggle(void);
bool custom_mod_tap_caps_lock_off(void);
bool custom_mod_tap_caps_any(void);              // Caps Lock or Caps Word is on
bool custom_mod_tap_down(uint16_t keycode);      // this custom tap/hold key is physically held
bool custom_mod_tap_met_caps(uint16_t keycode);  // …and a caps mode was on when it went down
// LEADER_NAMESPACE(desktop, ...) in leader_tree.c; its keys all go through desktop_leader.
void leader_start_desktop(uint16_t keycode, keyrecord_t *record);
void desktop_leader(uint16_t keycode, keyrecord_t *record);
// What the knobs do after the desktop leader (window_mode.c, L_WINDOW rows).
enum window_modes { WIN_NONE, WIN_RESIZE, WIN_SWAP, WIN_CARRY, WIN_FLIP, WIN_FLIP_APP, WIN_NUDGE, WIN_SPLIT, WIN_EVEN };
void window_mode_start(void *mode);
void window_mode_task(void);

// ---- Custom tap/hold machinery (custom_mod_map.c) ----------------------------
// Escape hatch used by clear_all_options() (leader SPACE): forget pending taps, release custom holds.
void custom_mod_tap_reset(void);
// Physical-press observer behind pre_process_record_kb() in keymap.c: sees every
// record at its physical time, before QMK's tapping machinery may buffer it.
// Never consumes; QMK processes the record as usual.
void custom_mod_tap_observe(uint16_t keycode, keyrecord_t *record);

// ---- Leader callback interface ---------------------------------------------
// SL_FN/LL_FN (super_leader.def / leader_layers.def) accept any handler by
// name. LEADER_BRIDGE picks the trampoline matching the handler's signature
// at compile time — a wrong-shaped function fails the build instead of
// silently being called through a mismatched type.
typedef void (*keycode_handler_t)(uint16_t keycode, keyrecord_t *record);
typedef void (*plain_handler_t)(void);

void leader_call_keycode_handler(void *user_data);  // calls fn(0, NULL)
void leader_call_plain_handler(void *user_data);    // calls fn()

#define LEADER_BRIDGE(fn_)                              \
    _Generic((fn_),                                     \
        keycode_handler_t: leader_call_keycode_handler, \
        plain_handler_t:   leader_call_plain_handler)
