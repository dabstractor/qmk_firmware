// Fixed CUSTOM_MOD_TAPS policy for test_custom_mod_tap.c: exercises chords and caps_escape,
// which the live keymap no longer uses.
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
#define CUSTOM_MOD_TAP_CHORDS(X) \
    X(CAPS_WORD_TOGGLE, THUMB_ENTER, caps_lock_chord, 90)
#define NATIVE_TAP_HOLD(X) \
    X(RCTL_T(KC_SPC), NTH_SET(.term = TAPPING_TERM + 150, .speculative = CMT_ON)) \
    X(RGUI_T(KC_BSPC), NTH_SET(.term = TAPPING_TERM + 150))
