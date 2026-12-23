#include QMK_KEYBOARD_H
#include "./qmk-vim/src/vim.h"
#include "notifier.h"
#include "./qmk-field-kit/field_kit.h"
#include "./secrets.h"
#include "./layers.c" // layer indices first: handlers and policy tables name them
#include "./custom_keycodes.c"
#include "./custom_keycodes.h"
#include "./powerscroll.h"
#include "./powerscroll.c"
#include "./encoder_pairs.h"
#include "./encoder_pairs.c"
#include "./macros.c"
#include "./tap_dance.c"
#include "./leader_layers.c"
#include "./serial_command.c"

// Each layer gets a name for readability, which is then used in the keymap matrix below.
// The underscores don't mean anything - you can have a layer called STUFF or any other name.
// Layer names don't all need to be of the same length, obviously, and you can also skip them
// entirely and just use numbers.

const uint16_t PROGMEM keymaps[][MATRIX_ROWS][MATRIX_COLS] = {
    [_QWERTY] = LAYOUT_5x7_1(
        // left hand
        KC_GRV,           KC_1,              KC_2,     KC_3,   KC_4,   KC_5,   KC_HOME,
        KC_TAB,           KC_Q,              KC_W,     KC_E,   KC_R,   KC_T,   KC_END,
        KC_ESC,           KC_A,              KC_S,     KC_D,   KC_F,   KC_G,   KC_PGUP,
        MO(_MOUSE),       KC_Z,              KC_X,     KC_C,   KC_V,   KC_B,   KC_PGDN,
        KC_ENT,           POWERSCROLL_HOLD,  KC_LBRC,  KC_RBRC,
                                             CAPS_WORD_TOGGLE,  TMUX_LEADER,
                                             KC_LALT,           TERM_TOGGLE,
                                             MO(_NUMPAD),       MO(_FN),
                                             MS_BTN4,

        // right hand
        MS_BTN2,  KC_6,  KC_7,   KC_8,     KC_9,    KC_0,              KC_DEL,
        MS_BTN1,  KC_Y,  KC_U,   KC_I,     KC_O,    KC_P,              KC_BSLS,
        KC_UP,    KC_H,  KC_J,   KC_K,     KC_L,    KC_SCLN,           KC_QUOT,
        KC_DOWN,  KC_N,  KC_M,   KC_COMM,  KC_DOT,  KC_SLSH,           MO(_MOUSE),
                                 KC_MINS,  KC_EQL,  POWERSCROLL_HOLD,  KC_TAB,
        CTL_T(KC_SPC),    THUMB_ENTER,
        RGUI_T(KC_BSPC),  KC_RALT,
        TD(TD_LEAD_FN),   MO(_NUMPAD),
        MS_BTN5
    ),

    [_NEOVIM] = LAYOUT_5x7_1(
        // left hand
        _______,  _______,  _______,  _______,  _______,  _______,  KC_F19,
        _______,  _______,  _______,  _______,  _______,  _______,  KC_F20,
        _______,  _______,  _______,  _______,  _______,  _______,  KC_F21,
        _______,  _______,  _______,  _______,  _______,  _______,  KC_F22,
        _______,  _______,  _______,  _______,
                                                          _______,        CTRL_W,
                                                          VIM_TAB_LEADER, _______,
                                                          _______,        _______,
                                                          _______,
        // right hand
        _______,  _______,  _______,  _______,  _______,  _______,  _______,
        _______,  _______,  _______,  _______,  _______,  _______,  _______,
        _______,  _______,  _______,  _______,  _______,  _______,  _______,
        _______,  _______,  _______,  _______,  _______,  _______,  _______,
                                      _______,  _______,  _______,  _______,
        _______,  _______,
        _______,  VIM_COMMAND,
        _______,  _______,
        _______
    ),

    [_BROWSER] = LAYOUT_5x7_1(
        // left hand
        _______,  _______,  _______,  _______,  _______,  _______,  _______,
        _______,  _______,  _______,  _______,  _______,  _______,  _______,
        _______,  _______,  _______,  _______,  _______,  _______,  KC_EQL,
        _______,  _______,  _______,  _______,  _______,  _______,  KC_MINS,
        _______,  _______,  _______,  _______,
                                                          _______,  BROWSER_URL_BAR,
                                                          CTRL_K,   _______,
                                                          _______,  _______,
                                                          MS_BTN4,
        // right hand
        _______,  _______,  _______,  _______,  _______,  _______,  _______,
        _______,  _______,  _______,  _______,  _______,  _______,  _______,
        _______,  _______,  _______,  _______,  _______,  _______,  _______,
        _______,  _______,  _______,  _______,  _______,  _______,  _______,
                                      _______,  _______,  _______,  _______,
        _______,  _______,
        _______,  TAB_EXTRACT,
        _______,  _______,
        MS_BTN5
    ),

    [_TERMINAL] = LAYOUT_5x7_1(
        // left hand
        _______,  _______,  _______,  _______,  _______,  _______,  _______,
        _______,  _______,  _______,  _______,  _______,  _______,  _______,
        _______,  _______,  _______,  _______,  _______,  _______,  _______,
        _______,  _______,  _______,  _______,  _______,  _______,  _______,
        _______,  _______,  _______,  _______,
                                                          _______,        TMUX_LEADER,
                                                          TMUX_ZOOM,      _______,
                                                          _______,        _______,
                                                          TMUX_HISTORY_BACK,
        // right hand
        _______,  _______,  _______,  _______,  _______,  _______,  _______,
        _______,  _______,  _______,  _______,  _______,  _______,  _______,
        _______,  _______,  _______,  _______,  _______,  _______,  _______,
        _______,  _______,  _______,  _______,  _______,  _______,  _______,
                                      _______,  _______,  _______,  _______,
        _______,  _______,
        _______,  TMUX_LAST_SESSION,
        _______,  _______,
        TMUX_HISTORY_FORWARD
    ),

    [_INKSCAPE] = LAYOUT_5x7_1(
        // left hand
        _______,  _______,  _______,  _______,  _______,  _______,  KC_DELETE,
        _______,  _______,  _______,  _______,  _______,  _______,  _______,
        _______,  _______,  _______,  _______,  _______,  _______,  _______,
        _______,  _______,  _______,  _______,  _______,  _______,  KC_N,
        _______,  _______,  _______,  _______,
                                                          _______,  _______,
                                                          _______,  _______,
                                                          _______,  _______,
                                                          _______,
        // right hand
        _______,  _______,  _______,  _______,  _______,  _______,  _______,
        _______,  _______,  _______,  _______,  _______,  _______,  _______,
        _______,  _______,  _______,  _______,  _______,  _______,  _______,
        _______,  _______,  _______,  _______,  _______,  _______,  _______,
                                      _______,  _______,  _______,  _______,
        _______,  _______,
        _______,  _______,
        _______,  _______,
        _______
    ),

    [_BLENDER] = LAYOUT_5x7_1(
        // left hand
        _______,  _______,  _______,  _______,  _______,  _______,  _______,
        _______,  _______,  _______,  _______,  _______,  _______,  _______,
        _______,  _______,  _______,  _______,  _______,  _______,  _______,
        _______,  _______,  _______,  _______,  _______,  _______,  KC_PDOT,
        _______,  _______,  _______,  _______,
                                                          _______,  _______,
                                                          _______,  _______,
                                                          _______,  _______,
                                                          _______,
        // right hand
        _______,  _______,  _______,  _______,  _______,  _______,  _______,
        _______,  _______,  _______,  _______,  _______,  _______,  _______,
        _______,  _______,  _______,  _______,  _______,  _______,  _______,
        _______,  _______,  _______,  _______,  _______,  _______,  _______,
                                      _______,  _______,  _______,  _______,
        _______,  _______,
        _______,  _______,
        _______,  _______,
        _______
    ),

    [_GAMING] = LAYOUT_5x7_1(
        // left hand
        _______,  _______,  _______,  _______,  _______,  _______,  _______,
        _______,  _______,  KC_R,     KC_W,     KC_E,     _______,  _______,
        _______,  KC_G,     KC_A,     KC_S,     KC_D,     KC_F,     _______,
        KC_LSFT,  _______,  _______,  _______,  _______,  _______,  _______,
        _______,  _______,  _______,  _______,
                                                          KC_LSFT,  KC_SPACE,
                                                          _______,  KC_LCTL,
                                                          _______,  KC_LGUI,
                                                          _______,
        // right hand
        _______,  _______,  _______,  _______,  _______,  _______,  _______,
        _______,  _______,  _______,  _______,  _______,  _______,  _______,
        _______,  _______,  _______,  _______,  _______,  _______,  _______,
        _______,  _______,  _______,  _______,  _______,  _______,  _______,
                                      _______,  _______,  _______,  _______,
        _______,  _______,
        _______,  _______,
        _______,  _______,
        _______
    ),

    [_VLC] = LAYOUT_5x7_1(
        // left hand
        _______,  _______,  _______,  _______,  _______,  _______,  _______,
        _______,  _______,  _______,  _______,  _______,  _______,  KC_M,
        _______,  _______,  _______,  _______,  _______,  _______,  KC_P,
        _______,  _______,  _______,  _______,  _______,  _______,  KC_N,
        _______,  _______,  _______,  _______,
                                                          _______,  LCTL_T(KC_SPACE),
                                                          _______,  _______,
                                                          _______,  _______,
                                                          _______,
        // right hand
        _______,  _______,  _______,  _______,  _______,  _______,  _______,
        _______,  _______,  _______,  _______,  _______,  _______,  _______,
        _______,  _______,  _______,  _______,  _______,  _______,  _______,
        _______,  _______,  _______,  _______,  _______,  _______,  _______,
                                      _______,  _______,  _______,  _______,
        _______,  _______,
        _______,  _______,
        _______,  _______,
        _______
    ),

   [_NUMPAD] = LAYOUT_5x7_1(
        // left hand
        _______,      _______,  _______,  _______,  _______,  _______,  TG(_NUMPAD),
        _______,      _______,  _______,  _______,  _______,  _______,  _______,
        _______,      _______,  _______,  _______,  _______,  _______,  _______,
        _______,      _______,  _______,  _______,  _______,  _______,  KC_SPACE,
        TG(_NUMPAD),  _______,  _______,  _______,
                                                    _______,      _______,
                                                    _______,      _______,
                                                    TG(_NUMPAD),  _______,
                                                    _______,
        // right hand
        KC_CALC,     _______,  _______,  _______,  _______,  KC_PSLS,  _______,
        SELECT_ALL,  KC_6,     KC_P7,    KC_P8,    KC_P9,    KC_PAST,  _______,
        COPY,        _______,  KC_P4,    KC_P5,    KC_P6,    KC_PMNS,  KC_PENT,
        PASTE,       _______,  KC_P1,    KC_P2,    KC_P3,    KC_PPLS,  _______,
                                         KC_P0,    KC_PDOT,  _______,  TG(_NUMPAD),
        _______,  KC_PENT,
        _______,  _______,
        _______,  TG(_NUMPAD),
        _______
    ),

    [_FN] = LAYOUT_5x7_1(
        // left hand
        QK_BOOT,  KC_F1,    KC_F2,    KC_F3,    KC_F4,    KC_F5,    KC_MUTE,
        _______,  KC_F1,    KC_F2,    KC_F3,    KC_F4,    KC_F5,    _______,
        _______,  _______,  _______,  KC_UP,    _______,  _______,  _______,
        _______,  _______,  KC_LEFT,  KC_DOWN,  KC_RGHT,  _______,  TERM_KILL_RUN,
        TG(_FN),  _______,  _______,  _______,
                                                                 _______, _______,
                                                                 _______, _______,
                                                                 _______, TG(_FN),
                                                                 _______,
        // right hand
        KC_F11,   KC_F6,       KC_F7,      KC_F8,    KC_F9,       KC_F10,    QK_BOOT,
        KC_F12,   KC_F6,       KC_F7,      KC_F8,    KC_F9,       KC_F10,    _______,
        KC_F13,   MS_BTN4,     _______,    KC_UP,    MS_BTN5,     _______,   _______,
        KC_F14,   _______,     KC_LEFT,    KC_DOWN,  KC_RGHT,     KC_F23,    KC_F24,
                                           KC_F21,   KC_F22,      _______,   TG(_FN),
        _______,  _______,
        KC_DEL,   _______,
        TG(_FN),  _______,
        _______
    ),

     [_CMD] = LAYOUT_5x7_1(
        // left hand
        _______,   KC_MSTP,  KC_MPLY,  KC_MPRV,  KC_MNXT,  _______,  _______,
        _______,   _______,  _______,  _______,  _______,  _______,  _______,
        _______,   _______,  _______,  _______,  _______,  _______,  _______,
        _______,   _______,  _______,  _______,  _______,  _______,  _______,
        TG(_CMD),  _______,  _______,  _______,
                                                          _______,  _______,
                                                          _______,  _______,
                                                          _______,  _______,
                                                          _______,
        // right hand
        _______,          _______,     _______,   _______,   _______,    _______,   _______,
        _______,          _______,     _______,   _______,   _______,    _______,   _______,
        _______,          MS_BTN4,     _______,   _______,   MS_BTN5,    _______,   _______,
        MOUSE_TO_CORNER,  _______,     _______,   _______,   _______,    _______,   _______,
                                       _______,   _______,   _______,    TG(_CMD),
        _______,        _______,
        _______,        _______,
        TD(TD_TG_VIM),  _______,
        _______
    ),

    [_MOUSE] = LAYOUT_5x7_1(
        // left hand
        _______,  _______,  _______,  _______,   _______,  _______,  _______,
        _______,  _______,  MS_BTN3,  MS_BTN2,  MS_BTN1,   _______,  QK_DYNAMIC_MACRO_RECORD_START_1,
        _______,  _______,  _______,  MS_UP,    _______,   _______,  QK_DYNAMIC_MACRO_RECORD_STOP,
        _______,  _______,  MS_LEFT,  MS_DOWN,  MS_RGHT,   _______,  QK_DYNAMIC_MACRO_PLAY_1,
        _______,  _______,  _______,  _______,
                                                                    _______,  _______,
                                                                    _______,  _______,
                                                                    _______,  _______,
                                                                    _______,
        _______,                          _______,     _______,     _______,     _______,      _______,  _______,
        QK_DYNAMIC_MACRO_RECORD_START_2,  _______,     MS_BTN1,  MS_BTN2,  MS_BTN3,   _______,  _______,
        QK_DYNAMIC_MACRO_RECORD_STOP,     MS_BTN4,  _______,     MS_UP,    MS_BTN5,   _______,  _______,
        QK_DYNAMIC_MACRO_PLAY_2,          _______,     MS_LEFT,  MS_DOWN,  MS_RGHT,  _______,  _______,
                                          _______,     _______,      _______,  _______,
        _______,  _______,
        _______,  _______,
        _______,  _______,
        _______
    ),
};

#if defined(ENCODER_MAP_ENABLE)
                          // left                           // right
#define DEFAULT_ENCODER { ENCODER_CCW_CW(MS_WHLL, MS_WHLR), ENCODER_CCW_CW(MS_WHLU, MS_WHLD) }
#define TRANS_ENCODER   { ENCODER_CCW_CW(_______, _______), ENCODER_CCW_CW(_______, _______) }

const uint16_t PROGMEM encoder_map[][NUM_ENCODERS][NUM_DIRECTIONS] = {
    [_QWERTY]      = DEFAULT_ENCODER,
    [_NEOVIM]      = TRANS_ENCODER,
    [_BROWSER]     = TRANS_ENCODER,
    [_TERMINAL]    = TRANS_ENCODER,
    [_INKSCAPE]    = TRANS_ENCODER,
    [_BLENDER]     = TRANS_ENCODER,
    [_GAMING]      = TRANS_ENCODER,
    [_VLC]         = TRANS_ENCODER,
                       // left                             // right
    [_NUMPAD]      = { ENCODER_CCW_CW(KC_UP, KC_DOWN),     ENCODER_CCW_CW(KC_LEFT, KC_RIGHT) },
    [_FN]          = { ENCODER_CCW_CW(KC_VOLD, KC_VOLU),   ENCODER_CCW_CW(TAB_L, TAB_R) },
    [_CMD]         = { ENCODER_CCW_CW(MS_WHLL, MS_WHLR),   ENCODER_CCW_CW(KC_BSPC, KC_SPC) },
    [_MOUSE]       = { ENCODER_CCW_CW(MS_UP, MS_DOWN),     ENCODER_CCW_CW(MS_LEFT, MS_RGHT) },
};
#endif

#if defined(ENCODER_MAP_ENABLE)
// ============================================================================
// Layer-pair encoder overlays — per-app encoder behavior for the utility
// layers (_FN/_NUMPAD/_CMD/_MOUSE), which otherwise always shadow app layers.
// Syntax/semantics: encoder_pairs.h. Index order reads as a possessive:
// [_NEOVIM][_FN] = "neovim's FN". Unwritten pair / `_______` slot = stock
// encoder_map behavior. [_QWERTY][_x] entries act as blanket defaults
// inherited by app layers without their own entry.
//
//                                        left                     right
// [_NEOVIM][_FN]     = { ENCODER_CCW_CW(KC_F7, KC_F8),          ENCODER_CCW_CW(TAB_L, TAB_R) },
// [_QWERTY][_FN]     = { ENCODER_CCW_CW(KC_VOLD, KC_VOLU),     ENCODER_CCW_CW(KC_MS_WHLL, MS_WHLR) }, // blanket default
// [_INKSCAPE][_CMD]  = { ENCODER_CCW_CW(KC_MS_WHLD, KC_MS_WHLU), ENCODER_CCW_CW(_______, _______) }, // right knob inherits stock
// ============================================================================
DEFINE_ENCODER_PAIRS({ });
#endif

// ============================================================================
// TAP/HOLD POLICY — the only place tap/hold behaviour is declared.
// (Machinery: custom_mod_map.c, per_key_settings.c — never edited.)
//
// Custom mod-taps, one row each:  X(name, hold modifier, tap handler[, CMT_SET(…)])
//   The layout still says `name`; tap runs the handler, hold registers the
//   modifier. Settings are optional; anything omitted keeps the legacy
//   default: hold on other key press ON, retro tap OFF, base TAPPING_TERM,
//   Ctrl/Shift live from key-down (eager), GUI/Alt registered only once the
//   hold is decided (lazy).
//     .term = TAPPING_TERM + 50       tapping term in ms
//     .hold_on_press = CMT_OFF        tap fires immediately BEFORE the other key
//     .permissive = CMT_ON            permissive hold, QMK's meaning: while this
//                                      key is pending, a real key pressed AND
//                                      released inside its tapping term commits
//                                      the HOLD at that release — it never taps
//                                      for that press. Limits: hold-on-press
//                                      wins (the default commits the hold at the
//                                      partner's press, so this only matters with
//                                      .hold_on_press = CMT_OFF), and which
//                                      partner goes out modified is QMK's call —
//                                      a native tap-hold (GUI/Backspace) is held
//                                      by QMK until it settles, so our hold is
//                                      live first and it goes out MODIFIED; an
//                                      ordinary key (a letter, Enter) goes out
//                                      the instant it is pressed, UNMODIFIED, and
//                                      the modifier applies only to what follows.
//                                      A key already down at this key's press,
//                                      and any modifier, never counts.
//     .retro = CMT_ON                 an isolated long press still taps on release
//     .eager = CMT_ON / CMT_OFF       real modifier live from key-down, or only on hold
//     .speculative = CMT_ON           modifier sent when the press is dispatched,
//                                      but not a real mod until hold. A tap cancels
//                                      it first (using QMK's modifier neutralizer).
//                                      Supersedes .eager; tap/hold timing is unchanged.
//     .caps_escape = CMT_ON           Caps Lock escape. With the host's Caps Lock
//                                      on at the press, this key released BY
//                                      ITSELF (no other key or click in between)
//                                      turns Caps Lock AND Caps Word off. A Shift
//                                      used WITH a key (Shift+1 = !) or a click
//                                      leaves Caps Lock alone. Nothing is sent:
//                                      hold past the tapping term, release, done.
//     .caps_escape_tap = CMT_ON        …and a QUICK tap escapes the same way
//                                      instead of running its tap action. Leave it
//                                      out when the tap must stay natural: Enter
//                                      stays Enter, and Caps Lock stays on for it
//                                      (multi-line CAPS). Hold the key alone to escape.
//
// Chords, one row per pair (CUSTOM_MOD_TAP_CHORDS below):
//   X(first, second, handler[, chord_term_ms])
//     both keys down together (the second pressed while the first is still
//     pending, within chord_term of the first press; default 90) run `handler`
//     once — no tap, no hold, either release order, either press order. Each
//     key may belong to at most one pair, and both must be CUSTOM_MOD_TAPS rows
//     or the build fails.
//   THUMB_ENTER (right thumb Shift/Enter) is a custom binding so it can chord
//   with the left thumb Shift; its tap is Enter, its hold right Shift.
//
// Global rules (machinery, not per key): touching any Shift key — a Shift hold
// here or a plain Shift key — turns the host's Caps Lock off when that Shift is
// released without any other real key having been used. Leader SPACE
// (clear_all_options) is the escape hatch: default layer, Vim off, Caps Word
// off, Caps Lock off, every custom hold and modifier released.
//   Every physical key record is seen at its press by pre_process_record_kb()
//   (bottom of this file), before QMK can buffer a tap-hold key: a partner
//   press counts at the moment it physically happens, and the Caps escape above
//   cannot be delayed into an accidental Enter.
//   A duplicate name, a non-modifier hold, an unknown setting, or true/false
//   where CMT_ON/CMT_OFF belongs fails the build.
//
// Native QMK mod-taps — nondefault settings only:  X(keycode, NTH_SET(…))
//   with .term, .hold_on_press, .permissive, .retro, .speculative.
//   Unlisted keys use QMK's defaults.
// ============================================================================
// CAPS_WORD_TOGGLE is the left thumb Shift: tap toggles Caps Word, hold left Shift.
#define CUSTOM_MOD_TAPS(X)                        \
    X(TERM_TOGGLE,       KC_LGUI, term_toggle, CMT_SET(.speculative = CMT_ON)) /* WM key — GUI report from key-down */ \
    X(TMUX_LEADER,       KC_LCTL, tmux_leader)     \
    X(CAPS_WORD_TOGGLE,  KC_LSFT, activate_caps_word_toggle, CMT_SET(.caps_escape = CMT_ON, .caps_escape_tap = CMT_ON)) \
    X(TOGGLE_MOUSE,      KC_RSFT, toggle_mouse_layer) \
    X(BROWSER_URL_BAR,   KC_LCTL, browser_url_bar)  \
    X(TAB_EXTRACT,       KC_RALT, tab_extract_combine) \
    X(CTRL_C,            KC_RALT, ctrl_c)          \
    X(CTRL_K,            KC_LALT, ctrl_k)          \
    X(CTRL_W,            KC_LCTL, ctrl_w)          \
    X(TMUX_LAST_SESSION, KC_RALT, tmux_win_prev)   \
    X(TMUX_SESSIONX,     KC_LALT, tmux_sessionx)   \
    X(TMUX_ZOOM,         KC_LALT, tmux_zoom)       \
    X(TMUX_COPY_MODE,    KC_LALT, tmux_copy_mode)  \
    X(VIM_COMMAND,       KC_LALT, vim_command)     \
    X(VIM_BUFFERS,       KC_LCTL, vim_buffers)     \
    X(VIM_TAB_LEADER,    KC_RALT, vim_tab_leader)  \
    X(VLC_START_STOP,    KC_LCTL, vlc_start_stop) \
    X(THUMB_ENTER,       KC_RSFT, thumb_enter, CMT_SET(.term = TAPPING_TERM - 25, .caps_escape = CMT_ON))

// Both thumb Shifts together: toggle Caps Lock (and turn Caps Word off first) —
// from Caps Lock ON that turns it off.
#define CUSTOM_MOD_TAP_CHORDS(X) \
    X(CAPS_WORD_TOGGLE, THUMB_ENTER, caps_lock_chord, 90)

#define NATIVE_TAP_HOLD(X) \
    X(RCTL_T(KC_SPC), NTH_SET(.term = TAPPING_TERM + 150, .speculative = CMT_ON)) \
    X(RGUI_T(KC_BSPC), NTH_SET(.term = TAPPING_TERM + 150))

// Machinery: builds the tables above into the custom dispatcher and QMK's
// per-key callbacks.
#include "./custom_mod_map.c"
#include "./per_key_settings.c"

// ============================================================================
// LEADER SEQUENCES — the ONLY leader surface. Everything leader-related is
// defined in this one section (machinery: leader_layers.c; engine:
// getreuer/super_leader — neither is ever edited).
//
// LEADER_GLOBAL entries run everywhere. L_LAYER blocks scope entries to a
// layer and L_APP blocks to a host window (class, or WT(class, title)); both
// are checked live at each key, so a layer held or toggled on mid-sequence
// counts. Exact key collisions, lowest to highest: global < L_LAYER (a higher
// layer wins) < L_APP(class) < L_APP(window). Don't make one table's sequence a
// strict prefix of the other's with a different output.
//   L_STR((keys), "string")   string; SS_* macros ok     L_PW(...) appends Enter
//   L_KEY((keys), keycode)     keycode re-enters process_record
//   L_FN((keys), handler)     any handler by name (declare in custom_keycodes.h)
//   L_BSPC(n)                 n backspaces before the text: L_STR((KC_T), L_BSPC(6) "x/")
//   L_BOL / L_EOL             line start / line end (Ctrl-A / Ctrl-E) inside a string
//   L_NVIM()                  child row: N opens the parent's path in nvim, then Enter
//   LEADER_INSERT_KEY(str)    the host's "insert mode" key; sent before a sequence's first text
// ============================================================================

// The "open it in nvim" child — always N, under whatever path the parent typed.
#define L_NVIM() L_STR((KC_N), L_BOL "nvim " L_EOL "\n")

// The host's "insert mode, please" key. Sent once right before the first text
// a sequence types, so a sequence fired from normal or visual mode lands as
// text. zsh-vi-mode binds Ctrl-O that way (keybindings.zsh): nothing to type
// in insert mode, and a plain control byte, so no ESC for its readkey engine
// to hold open.
LEADER_INSERT_KEY(SS_LCTL("o"));

LEADER_GLOBAL(
    L_FN((KC_SPC), clear_all_options),
    L_STR((KC_F14, KC_F14, KC_F14), TG(_GAMING)),
    // Usernames, passwords, paths
    L_STR((KC_U), USERNAME1),
    L_STR((KC_I), USERNAME2),
    L_STR((KC_O), USERNAME3),
    L_STR((KC_J), L_PW(PASSWORD1)),
    L_STR((KC_K), L_PW(PASSWORD2)),
    L_STR((KC_SCLN), L_PW(BITWARDENPW)),
    L_STR((KC_SLSH, KC_DOT, KC_COMM, KC_M), L_PW(CAMACHOPW)),
    L_STR((KC_D), "~/Downloads/"),
    L_STR((KC_P), "~/projects/", (
        L_STR((KC_A), "ai-scripts/", (
            L_STR((KC_P), "prd_pipeline/", (
                L_STR((KC_R), "run-prd.sh")
            )),
            L_STR((KC_S), L_BSPC(10) "sset-sandbox/staffily/"),
        )),
        L_STR((KC_H), "ha", (
            L_STR((KC_C), "ck"),
            L_STR((KC_P), "pax")
        )),
        L_STR((KC_L), "logos-sandbox/"),
        L_STR((KC_M), "mcpeepants"),
        L_STR((KC_P), "pi-", (
            L_STR((KC_A), "autocomplete/"),
            L_STR((KC_E), "editor.nvim/"),
            L_STR((KC_F), "file-injector/"),
            L_STR((KC_M), "mulligan/")
        )),
        L_STR((KC_Q), "qmk_firmware/", (
            L_STR((KC_K), "keyboards/handwired/dactyl_manuform/5x7_1/", (
                L_STR((KC_K), "keymaps/default/", (
                    L_STR((KC_K), "keymap\t")
                )),
            )),
            L_STR((KC_F), L_BSPC(10) "-field-kit/"),
            L_STR((KC_N), L_BSPC(10) "-notifier/"),
            L_STR((KC_O), L_BSPC(10) "onnect/"),
            L_STR((KC_S), L_BSPC(10) "-skill/"),
            L_STR((KC_V), L_BSPC(10) "-vim/")
        )),
        L_STR((KC_S), "staffily/", (
            L_STR((KC_B), "\b-boilerplate/"),
            L_STR((KC_F), "\b-feature/"),
            L_STR((KC_T), L_BSPC(6) "gecoach/" ),
            L_STR((KC_K), L_BSPC(8) "killdozer/")
        )),
        L_STR((KC_V), "voice-typing/"),
        L_STR((KC_W), "weave/")
    ))
)

LEADER_LAYERS(
    L_LAYER(_TERMINAL,
        // L_STR((KC_BSLS, KC_C), "\e belC | g \"\"" SS_TAP(X_LEFT)),
        L_STR((KC_C), "~/.config/", (          // parent: types now, then arms its children
            L_STR((KC_A), "alacritty/"),
            L_STR((KC_C), "claude-code-lite/", (
                L_STR((KC_S), "settings.json", (
                    L_STR((KC_E), L_BSPC(11) "ssions/"),
                    L_NVIM()
                )),
                L_STR((KC_H), "history.jsonl", (L_NVIM()))
            )),
            L_STR((KC_H), "hypr/"),
            L_STR((KC_I), "imv/imv_config", (L_NVIM())),
            L_STR((KC_L), "lazygit/", (
                L_STR((KC_D), L_BSPC(5) "docker/")
            )),
            L_STR((KC_N), "nvim/", (
                L_STR((KC_L), "lua/", (
                    L_STR((KC_I), "init.lua")
                )),
            )),
            L_STR((KC_Q), "quickshell/", (
                L_STR((KC_I), "ii")
            )),
            L_STR((KC_S), "stagecoach/", (
                L_STR((KC_C), "config.toml", (L_NVIM())),
                L_STR((KC_W), L_BSPC(10) "wayimg/", (
                    L_STR((KC_I), L_BOL "nv " L_EOL "init.lua\n"),
                    L_STR((KC_N), L_BOL "nv ")
                )),
            )),
            L_STR((KC_T), "tmux/", (
                L_STR((KC_P), "plugins/", (
                    L_STR((KC_T), "tmux-\t")
                )),
                L_NVIM()
            )),
            L_STR((KC_Y), "yadm/"),
            L_STR((KC_Z), "zsh/", (
                L_STR((KC_DOT), ".zshrc"),
                L_STR((KC_A), "aliases.zsh"),
                L_STR((KC_C), "completions/\t", (
                    L_STR((KC_L), "\e" L_BSPC(14) "lipboard.zsh"),
                )),
                L_STR((KC_E), "exec.zsh"),
                L_STR((KC_F), "functions.zsh"),
                L_STR((KC_H), "helpers.zsh"),
                L_STR((KC_I), "index.zsh"),
                L_STR((KC_K), "keybindings.zsh"),
                L_STR((KC_O), "options.zsh"),
                L_STR((KC_P), "path.zsh"),
                L_STR((KC_P), "plugins.zsh"),
                L_STR((KC_S), "sudo.zsh"),
                L_STR((KC_V), "vars.zsh")
            )),
        )),
        L_STR((KC_DOT), ".", (
            L_STR((KC_E), "env", (
                L_STR((KC_R), "rc")
            )),
            L_STR((KC_R), "envrc"),
            L_STR((KC_G), "gitignore", (
                L_STR((KC_C), L_BSPC(10) "~/.gitconfig"),
                L_STR((KC_GRV), L_BSPC(10) "~/.gitignore")
            )),
            L_STR((KC_P), "pi/", (
                L_STR((KC_A), L_BSPC(4) "~/.pi/agent/", (
                    L_STR((KC_S), L_BSPC(4) "~/.pi/agent/sessions/", (
                        L_STR((KC_T), L_BSPC(7) "ttings.json", (
                            L_NVIM()
                        )),
                    )),
                    L_NVIM()
                )),
                L_STR((KC_P), L_BSPC(4) "~/.pi/agent/prompts/"),
                L_STR((KC_S), L_BSPC(4) "~/.pi/agent/sessions/", (
                    L_STR((KC_T), L_BSPC(7) "ttings.json", (
                        L_NVIM()
                    )),
                    L_NVIM()
                )),
            )),
        )),
        L_STR((KC_G), "git ", (
            L_STR((KC_2), "\b@github.com:",(
                L_STR((KC_D), "dabstractor/"),
                L_STR((KC_M), "mulletware/")
            )),
            L_STR((KC_D), "diff"),
            L_STR((KC_S), "status"),
            L_STR((KC_C), "commit -m \"", (
                L_STR((KC_N), "\" -n" SS_TAP(X_LEFT) SS_TAP(X_LEFT) SS_TAP(X_LEFT) SS_TAP(X_LEFT))
            )),
            L_STR((KC_W), "show"),
            L_STR((KC_P), "push", (
                L_STR((KC_F), " --force")
            )),
            L_STR((KC_L), "log ", (
                L_STR((KC_P), "-p "),
                L_STR((KC_O), "--oneline ")
            )),
            L_STR((KC_R), "rebase --onto main "),
            L_STR((KC_H), "config core.hooksPath ", (
                L_STR((KC_N), "null"),
                L_STR((KC_G), "'.githooks'")
            ))
        )),
        L_STR((KC_GRV), "~/", (
            L_STR((KC_DOT), ".", (
                L_STR((KC_G), "git\t", (
                    L_STR((KC_C), "config"),
                    L_STR((KC_I), "ignore")
                )),
                L_STR((KC_P), "pi/agent/", (
                    L_STR((KC_A), "auth.json"),
                    L_STR((KC_S), "settings.json")
                )),
                L_STR((KC_S), "ssh/", (
                    L_STR((KC_C), "config")
                )),
                L_STR((KC_Z), "zsh_history")
            )),
            L_STR((KC_D), "Documents/", (
                L_STR((KC_M), "Models/"),
                L_STR((KC_O), L_BSPC(8) "wnloads/")
            )),
            L_STR((KC_G), "Games/"),
            L_STR((KC_S), "src/")
        )),
        L_STR((KC_H), "hyprctl ", (
            L_STR((KC_C), "clients\n"),
            L_STR((KC_R), "reload\n")
        )),
        L_STR((KC_L), "~/.local/", (
            L_STR((KC_H), "share/"),
            L_STR((KC_T), "state/", (
                L_STR((KC_S), "skilldozer/")
            )),
            L_STR((KC_S), "s", (
                L_STR((KC_H), "hare/"),
                L_STR((KC_T), "tate/", (
                    L_STR((KC_P), L_BSPC(5) "hare/tmux/plugins/"),
                    L_STR((KC_R), "strata/launch")
                )),
                L_STR((KC_S), "hare/skilldozer/skills/\t")
            )),
        )),
        L_STR((KC_M), "make ", (  // m also opens the password chord, so "make " types after the leader timeout (350 ms)
            L_STR((KC_C), "check"),
            L_STR((KC_U), "up"),
            L_STR((KC_D), "down"),
            L_STR((KC_T), "test"),
            L_STR((KC_S), "seed"),
            L_STR((KC_F), "format"),
            L_STR((KC_L), "lint")
        )),
        L_STR((KC_N), "nvim "),
        L_STR((KC_S), "staffily/", (
            L_STR((KC_F), "\b-feature")
        )),
        L_STR((KC_U, KC_C), "/usr/bin/cat"),
        L_FN((KC_Y), tmux_yank_current_line),
        L_STR((KC_Z), "cat ~/.zsh_history | g \""),
        L_FN((KC_SLSH), tmux_search_reverse),
        L_FN((KC_LBRC), tmux_copy_mode_head_start),
        // zk-kb number entries — all 110 digit sequences (codegen: leader_layers.c)
        L_ZK_ALL
    )
    L_LAYER(_NEOVIM,
        L_STR((KC_E), ":e!\n"),
        L_STR((KC_BSPC), ":%s/\\s\\+$//g\n"),
        L_STR((KC_W), ":w!"),
    )
    L_LAYER(_BROWSER,
        L_STR((KC_B), BROWSER_URL_BAR_STR "\b" "brave://", (
            L_STR((KC_B), "bookmarks/ "),
            L_STR((KC_E), "extensions/\n"),
            L_STR((KC_F), "flags/\n"),
            L_STR((KC_G), "gpu/\n"),
            L_STR((KC_H), "history/\n"),
            L_STR((KC_I), "inspect/\n"),
            L_STR((KC_K), "kill/\n"),
            L_STR((KC_S), "settings\n", (
                L_STR((KC_S), BROWSER_URL_BAR_STR SS_TAP(X_RIGHT) "/system\n"),
                L_STR((KC_Y), BROWSER_URL_BAR_STR SS_TAP(X_RIGHT) L_BSPC(7) "ystem\n")
            )),
            L_STR((KC_U), "usb-internals\n")
        )),
        L_STR((KC_F), SS_LCTL("f")),
        L_STR((KC_G), BROWSER_URL_BAR_STR "github.com/", (
            L_STR((KC_D), "dabstractor/", (
                L_STR((KC_S), "stagecoach\n")
            )),
            L_STR((KC_E), "edumacator/"),
            L_STR((KC_M), "mulletware/", (
                L_STR((KC_S), "staffily\n"),
                L_STR((KC_W), "web-app-boilerplate\n")
            )),
        )),
        L_FN((KC_Y), browser_move_tab_mod)
    )
    L_LAYER(_NUMPAD,
        L_STR((KC_P1), "ghost", (
            L_STR((KC_P3), ":39410")
        )),
        L_STR((KC_P2), "192.168.1.232", (
            L_STR((KC_P3), ":39410")
        )),
    )
    L_APP(WT("tty$", "*ssh*merika*"),                 // inside the thinkpad session
        L_STR((KC_P), "/home/dustin/projects/", (
            L_STR((KC_S), "staffily/")
        )),
        L_STR((KC_C), "termclip")      // shadows _TERMINAL's ~/.config/
    )

    // ---- L_APP: blocks keyed on the host's focused window instead of a layer.
    // The pattern is the same string DEFINE_SERIAL_LAYERS uses (serial_command.c):
    // a class glob, or WT(class, title) for one window of it. Nothing here spends
    // a layer. On a shared key, lowest to highest:
    //   LEADER_GLOBAL < L_LAYER < L_APP(class) < L_APP(class + title)
    // L_APP("tty$",                                   // any terminal window
    //     L_STR((KC_T), "tmux ", (                   // parent: types, then arms its children
    //         L_STR((KC_A), "attach -t "),
    //         L_STR((KC_K), L_BSPC(5) "kill-server"),  // edits "tmux " away
    //         L_STR((KC_L), "ls\n")
    //     ))
    // )
    // L_APP(WT("tty$", "^tmux attach*"),              // the tmux session chooser
    //     L_STR((KC_T), "thinkpad\n")                 // shadows the class block's "tmux "
    // )
    // L_APP(WT("tty$", "^thinkpad*"),                 // inside the thinkpad session
    //     L_STR((KC_R), "systemctl restart ", (
    //         L_STR((KC_S), "sshd"),
    //         L_STR((KC_N), "NetworkManager")
    //     )),
    //     L_STR((KC_C), "cat /etc/os-release\n")      // shadows _TERMINAL's ~/.config/
    // )
)


// Plain custom keys (no hold side). Custom mod-taps live in CUSTOM_MOD_TAPS
// above — their tap handler is part of that row, not a second table here.
KeyCallback CUSTOM_KEYS[] = {
    { DBL_SPACE, &double_space },
    { TOGGLE_VIM, &toggle_vim },
    { CLICK_THIS_SPOT, &click_this_spot },
    { WORKSPACE_LEFT, &workspace_left },
    { WORKSPACE_RIGHT, &workspace_right },
    { KILL_RUN, &kill_run },
    { TERM_KILL_RUN, &term_kill_run },
    { TMUX_TAB_NEXT, &tmux_tab_next },
    { TMUX_TAB_PREV, &tmux_tab_prev },
    { TMUX_HISTORY_BACK, &tmux_history_back },
    { TMUX_HISTORY_FORWARD, &tmux_history_forward },
    { SELECT_ALL, &select_all },
    { COPY, &copy },
    { PASTE, &paste },
    { MOUSE_TO_CORNER, &mouse_to_corner }
};

bool process_custom_key_user(uint16_t keycode, keyrecord_t *record) {
    for (size_t i = 0; i < sizeof(CUSTOM_KEYS) / sizeof(CUSTOM_KEYS[0]); ++i) {
        if (CUSTOM_KEYS[i].keycode == keycode) {
            if (record->event.pressed) {
                if (CUSTOM_KEYS[i].on_press != NULL) {
                    CUSTOM_KEYS[i].on_press(keycode, record);
                }
            } else {
                if (CUSTOM_KEYS[i].on_release != NULL) {
                    CUSTOM_KEYS[i].on_release(keycode, record);
                }
            }
            return true; // Keycode is owned by this keymap; caller must not propagate it.
        }
    }
    return false;
}

extern void check_vim_lazy_insert(void);

// Every physical key record at its PHYSICAL time, before QMK's tapping
// machinery can buffer it (a native tap-hold press may otherwise reach the
// keymap only when it settles, long after it was pressed). The custom tap/hold
// machinery settles its pending keys on a partner press right here, and a
// key opted into .caps_escape notes whether Caps Lock is on at its press.
// Never consumes: QMK processes the record as usual.
bool pre_process_record_kb(uint16_t keycode, keyrecord_t *record) {
    custom_mod_tap_observe(keycode, record);
    return pre_process_record_user(keycode, record); // keep the rest of the pre-process chain
}

bool process_record_user(uint16_t keycode, keyrecord_t *record) {
#ifdef CONSOLE_ENABLE // Logging
    uprintf("KL: kc: 0x%04X, col: %2u, row: %2u, pressed: %u, time: %5u, int: %u, count: %u\n", keycode, record->event.key.col, record->event.key.row, record->event.pressed, record->event.time, record->tap.interrupted, record->tap.count);
#endif

    check_vim_lazy_insert();

    // Powerscroll kill-switch: must run BEFORE the vim handler so keypresses
    // that vim mode consumes still halt running scrolls (only powerscroll's own
    // inputs are exempt inside the check: encoder turns and the
    // POWERSCROLL_HOLD multiplier, which only ever add to a stream).
    // Scheduling/multiplier logic stays
    // in powerscroll_process below — deliberately AFTER vim, so vim keeps
    // first claim on encoder turns bound to basic keycodes (e.g. _CMD's
    // KC_BSPC/KC_SPC) when powerscroll isn't engaged.
    powerscroll_halt_check(keycode, record);

    // Custom tap/hold machinery, integration point 1 of 2 (early): a release it
    // owns is settled here, before the keymap's vetoes below can hide it — a
    // held custom modifier must never depend on another handler's return
    // value. It never handles presses; it only notes a real key press for the
    // "Shift used alone turns Caps Lock off" rule, since this keymap may
    // consume the press before point 2.
    if (custom_mod_tap_process_early(keycode, record)) return false;

    if (!process_vim_mode(keycode, record)) return false;

    // Single integration point: powerscroll handler
    if (!powerscroll_process(keycode, record)) return false;

    // Layer-pair encoder overlays — runs only on the powerscroll passthrough
    // (multiplier wins while POWERSCROLL_HOLD is down). Claims encoder events
    // whose (context, top) layer pair has a table entry; everything else
    // falls through to the stock encoder_map dispatch.
    if (!encoder_pairs_process(keycode, record)) return false;

    // Custom keycode ownership: once either custom dispatcher claims an event, we
    // return false so it never leaks into downstream feature processors
    // (process_caps_word, key overrides, tap dance, leader, auto-shift, ...).
    // Those handlers don't recognize QK_KB-range keycodes and apply destructive
    // defaults — e.g. caps_word_press_user() returning false turned caps word
    // OFF on the press-half of a CAPS_WORD_TOGGLE tap, so the release-half toggle
    // re-enabled it and the key could never turn caps word off.
    //
    // Custom tap/hold machinery, integration point 2 of 2 (late): presses (and
    // anything point 1 left unowned). Adding a tap/hold key needs no change
    // here — declare it in CUSTOM_MOD_TAPS above.
    if (!custom_mod_tap_process(keycode, record)) {
        // Mod-tap machinery owns this event: the press of a CUSTOM_MOD_TAPS
        // key, its release when it resolved to hold-instead-of-tap, and the
        // tap itself (the machinery runs the row's handler).
        return false;
    }

    if (process_custom_key_user(keycode, record)) {
        // A CUSTOM_KEYS entry matched (handler ran, or binding is release-only).
        return false;
    }

    return true;
}


// Declare the detected_os variable at the top of the file for global access
os_variant_t detected_os;

// mac mode for vim and auto-select mac layer
bool process_detected_host_os_kb(os_variant_t os) {
    detected_os = os; // Hoist the value to the global variable

    if (!process_detected_host_os_user(detected_os)) {
        return false;
    }

    if (detected_os == OS_MACOS) {
        enable_vim_for_mac();
        /* set_single_default_layer(_MAC); */
    }

    return true;
}

void keyboard_post_init_user(void) {
    // Customise these values to desired behaviour
    debug_enable=true;
    debug_matrix=true;
    debug_keyboard=true;
    debug_mouse=true;

    // Initialize powerscroll conflicts from encoder map
    powerscroll_init_conflicts();
}

layer_state_t layer_state_set_user(layer_state_t state) {
    // when layers _FN and _NUMPAD are active, _CMD is active
    state = update_tri_layer_state(state, _FN, _NUMPAD, _CMD);

    // Control Numlock based on _NUMPAD layer state
    bool numpad_active = layer_state_cmp(state, _NUMPAD);
    bool numpad_was_active = layer_state_cmp(layer_state, _NUMPAD);

    if (numpad_active != numpad_was_active) {
        // _NUMPAD layer state changed
        bool numlock_currently_on = host_keyboard_led_state().num_lock;

        if (numpad_active && !numlock_currently_on) {
            // _NUMPAD activated and Numlock is OFF → Turn it ON
            register_code(KC_NUM_LOCK);
            unregister_code(KC_NUM_LOCK);
        } else if (!numpad_active && numlock_currently_on) {
            // _NUMPAD deactivated and Numlock is ON → Turn it OFF
            register_code(KC_NUM_LOCK);
            unregister_code(KC_NUM_LOCK);
        }
    }

    // Powerscroll: a layer change retires every running scroll stream — it is
    // still tapping the keycode the encoder had on the OLD layer. `layer_state`
    // still holds the outgoing state here, so a no-op re-set halts nothing.
    powerscroll_halt_check_layer(state, layer_state);

    return state;
}

// Same kill for default-layer switches (toggle_default_layer).
layer_state_t default_layer_state_set_user(layer_state_t state) {
    powerscroll_halt_check_layer(state, default_layer_state);
    return state;
}

// Raw HID dispatch. VIA is now disabled, so quantum/raw_hid.c's weak
// raw_hid_receive() is OURS to define — nothing else claims the pipe.
// Route the two co-resident Raw HID protocols to their handlers:
//   0x81 0x9F  -> qmk_notifier (community module)   [via hid_notify()]
//   0x82 0x9E  -> qmk-field-kit                     [via field_kit_process_message()]
// Both handlers self-filter on their own magic header, so each packet is acted
// on by at most one of them; unknown packets are simply ignored.
void raw_hid_receive(uint8_t *data, uint8_t length) {
    if (length >= 2) {
        if (data[0] == 0x81 && data[1] == 0x9F) {  // qmk_notifier
            hid_notify(data, length);
        } else if (data[0] == 0x82 && data[1] == 0x9E) {  // qmk-field-kit
            field_kit_process_message(data, length);
        }
    }
}



