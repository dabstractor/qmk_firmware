#include "leader.h"
#include "powerscroll.h"
#include "notifier.h" // qmk_notifier module — bare include is this keymap's style

extern void check_vim_lazy_insert(void); // keymap.c: vim_lazy_insert.c
#define MAX_MOD_KEYS 8

/* #define CUSTOM_SAFE_RANGE (SAFE_RANGE + 12) */
/* #define MOD_MASK 0xFF // 8 bits for modifiers (0–255) */

typedef void (*CallbackFn)(uint16_t keycode, keyrecord_t *record);

typedef struct {
    const uint16_t keycode;
    CallbackFn on_release;
    CallbackFn on_press;
} KeyCallback;

typedef struct {
    const uint16_t keycode;
    const uint16_t mod_code;
} CustomModMap;

typedef struct {
    bool is_active;
    bool was_other_key_pressed;
    bool is_held;
    uint32_t time_activated;
    uint16_t keycode;
    uint16_t mod_code;
} ModState;

ModState mod_states[MAX_MOD_KEYS];


void on_other_press(void) {
    for (int i = 0; i < MAX_MOD_KEYS; i++) {
        if (mod_states[i].is_active) {
            mod_states[i].was_other_key_pressed = true;
            mod_states[i].is_held = true;
            register_code(mod_states[i].mod_code);
        }
    }
}

// F18 Mod-Tap Assist (QMKonnect): the qmk_notifier module's weak hook, called
// from raw_hid_receive (master main loop — context-safe) when the host reports
// mouse wheel/button activity. Strong definition here replaces the module's
// weak no-op at link time, so the board acks 1.
void notifier_on_mouse_activity(uint8_t kind) {
    (void)kind;             // v1: any activity flushes identically
    on_other_press();       // ≡ an intervening keypress: cancel taps,
}                           // commit holds, register_code(mod)
// Companion (optional, keymap-local, NOT implemented): keyboard-originated
// scroll (the powerscroll/encoder handlers) may call on_other_press() directly
// so encoder scroll also flushes pending mod-taps — see MOD_TAP_ASSIST.md §5.2
// (qmkonnect spec). Host-reported activity needs nothing more than the hook above.

// Eager mods (Achordion pattern, getreuer.info/posts/keyboards/achordion):
// Ctrl and Shift register the instant the key goes down, so mouse chords
// (Ctrl+click, Ctrl/Shift+scroll) land modded even inside the tapping-term
// window. If the key settles as a tap, on_release() unregisters the mod
// before the tap fires — at worst a brief mod flash. Alt/GUI stay lazy,
// matching Achordion's default.
static bool is_eager_mod(uint16_t mod_code) {
    switch (mod_code) {
        case KC_LCTL:
        case KC_RCTL:
            return true;
        case KC_LSFT:
        case KC_RSFT:
            // NOTE: Achordion skips eager Shift while Caps Word is on; this
            // core's caps_word API exposes no state getter, so we don't. If
            // the CAPS_WORD_TOGGLE flash ever bites, track state next to
            // caps_word_toggle() in custom_keycodes.c and check it here.
            return true;
        default:
            return false;
    }
}

void on_press(uint16_t keycode, uint16_t mod_code) {
    int found_key = -1;

    // look for existing key
    for (int i = 0; i < MAX_MOD_KEYS; i++) {
        if (mod_states[i].keycode == keycode) {
            found_key = i;
            break;
        }
    }

    if (found_key == -1) {
        // look for next available slot
        for (int i = 0; i < MAX_MOD_KEYS; i++) {
            if (!mod_states[i].is_active && !mod_states[i].is_held) {
                found_key = i;
                break;
            }
        }
    }

    // activate any other mod keys that were waiting for another keypress
    for (int i = 0; i < MAX_MOD_KEYS; i++) {
        if (mod_states[i].is_active) {
            mod_states[i].was_other_key_pressed = true;
            mod_states[i].is_held = true;
            register_code(mod_states[i].mod_code);
        }
    }

    mod_states[found_key].is_active = true;
    mod_states[found_key].was_other_key_pressed = false;
    mod_states[found_key].is_held = false;
    mod_states[found_key].keycode = keycode;
    mod_states[found_key].mod_code = mod_code;
    mod_states[found_key].time_activated = timer_read();

    // Eager: the mod is live from the moment of keypress. Every later path
    // (matrix_scan timeout, on_other_press flush) re-registers idempotently,
    // and on_release() unregisters before the tap callback runs.
    if (is_eager_mod(mod_code)) {
        register_code(mod_code);
    }
}

bool on_release(uint16_t keycode, uint16_t mod_code) {
    for (int i = 0; i < MAX_MOD_KEYS; i++) {
        if (mod_states[i].keycode == keycode) {
            bool run_callback = !mod_states[i].was_other_key_pressed && !mod_states[i].is_held;
            mod_states[i].is_active = false;
            mod_states[i].is_held = false;
            mod_states[i].was_other_key_pressed = false;
            unregister_code(mod_states[i].mod_code);
            return run_callback;
        }
    }

    return false;
}

// runs every clock cycle
void matrix_scan_user(void) {
    for (int i = 0; i < MAX_MOD_KEYS; i++) {
        // Only act if the key is still active AND it has not already been triggered
        int tapping_term = get_tapping_term(mod_states[i].keycode, NULL);
        if (mod_states[i].is_active && timer_read() - mod_states[i].time_activated > tapping_term) {
            mod_states[i].is_held = true;
            register_code(mod_states[i].mod_code);
        }
    }

    // Add powerscroll processing
    powerscroll_matrix_scan();

    // Lazy-insert fire check: matrix-derived (self-healing), so arming vim
    // insert engages even if the user never touches another key after focus
    check_vim_lazy_insert();
}


