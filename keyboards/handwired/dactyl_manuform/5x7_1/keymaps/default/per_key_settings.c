#include "./layers.c"

// Per-key policy for NATIVE QMK tap/hold keys, generated from the single
// NATIVE_TAP_HOLD(X) declaration in keymap.c (the only edit surface). This
// file is lookup/callback plumbing only: an unlisted key gets QMK's default
// (base tapping term, every per-key option off), a listed key gets whatever
// its row states. Included after custom_mod_map.c for the shared tri-state
// policy primitives and the custom tapping-term lookup.

typedef struct {
    uint16_t  term;          // 0 = base TAPPING_TERM
    cmt_tri_t hold_on_press; // inherit = off
    cmt_tri_t permissive;    // inherit = off
    cmt_tri_t retro;         // inherit = off
    cmt_tri_t speculative;   // inherit = off
} native_tap_hold_settings_t;

typedef struct {
    uint16_t                   keycode;
    native_tap_hold_settings_t settings;
} native_tap_hold_t;

// Row: X(keycode, NTH_SET(…)) — a row exists only to state a nondefault setting.
#define NTH_SET(...) ((native_tap_hold_settings_t){ __VA_ARGS__ })
#define NTH_ROW(keycode_, settings_) { keycode_, settings_ }, // rows carry their own comma
#define NTH_CASE(keycode_, settings_) case keycode_:

#pragma GCC diagnostic push
#pragma GCC diagnostic error "-Wmissing-braces"
static const native_tap_hold_t NATIVE_TAP_HOLD_TABLE[] = { NATIVE_TAP_HOLD(NTH_ROW) };
#pragma GCC diagnostic pop
POLICY_DECLARE_UNIQUE(native_tap_hold_unique, NTH_CASE, NATIVE_TAP_HOLD)

static const native_tap_hold_settings_t *native_tap_hold_settings(uint16_t keycode) {
    for (size_t i = 0; i < sizeof(NATIVE_TAP_HOLD_TABLE) / sizeof(NATIVE_TAP_HOLD_TABLE[0]); i++) {
        if (NATIVE_TAP_HOLD_TABLE[i].keycode == keycode) return &NATIVE_TAP_HOLD_TABLE[i].settings;
    }
    return NULL;
}

uint16_t get_tapping_term(uint16_t keycode, keyrecord_t *record) {
    (void)record;
    uint16_t custom_term = custom_mod_tap_term(keycode);
    if (custom_term) return custom_term;
    const native_tap_hold_settings_t *settings = native_tap_hold_settings(keycode);
    return (settings != NULL && settings->term) ? settings->term : TAPPING_TERM;
}

// Check if a key should enable mod hold on key down instead of waiting for it to release first
bool get_hold_on_other_key_press(uint16_t keycode, keyrecord_t *record) {
    (void)record;
    const native_tap_hold_settings_t *s = native_tap_hold_settings(keycode);
    return s != NULL && cmt_tri(s->hold_on_press, false);
}

// Check if a key should use retro tapping
bool get_retro_tapping(uint16_t keycode, keyrecord_t *record) {
    (void)record;
    const native_tap_hold_settings_t *s = native_tap_hold_settings(keycode);
    return s != NULL && cmt_tri(s->retro, false);
}

bool get_permissive_hold(uint16_t keycode, keyrecord_t *record) {
    (void)record;
    const native_tap_hold_settings_t *s = native_tap_hold_settings(keycode);
    return s != NULL && cmt_tri(s->permissive, false);
}

bool get_speculative_hold(uint16_t keycode, keyrecord_t *record) {
    (void)record;
    const native_tap_hold_settings_t *s = native_tap_hold_settings(keycode);
    return s != NULL && cmt_tri(s->speculative, false);
}
