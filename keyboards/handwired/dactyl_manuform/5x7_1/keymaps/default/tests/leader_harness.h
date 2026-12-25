// Host harness shared by the leader tests: the real engine and machinery on a virtual
// clock, with everything typed logged in out[] and every re-entered key in ev[].
#pragma once
#include QMK_KEYBOARD_H  // host stand-in: tests/fake/leader (run_tests.sh)
#include "super_leader.h"
#include "../leader_layers.c"

bool process_record_super_leader(uint16_t keycode, keyrecord_t* record);
void housekeeping_task_super_leader(void);

// The engine's introspected table (super_leader.def) is a stub in firmware too.
#ifndef LEADER_REAL_WINDOW_MODE  // test_window_mode.c drives the real one and a base layer
static uint8_t window_started;
void window_mode_start(void* mode) { window_started = (uint8_t)(uintptr_t)mode; }
void window_mode_task(void) {}
void key_hints_task(void) {}  // test_key_hints.c drives the real one
uint16_t keymap_key_to_keycode(uint8_t layer, keypos_t key) { (void)layer; (void)key; return KC_NO; }
#endif
uint16_t                 super_leader_sequence_count(void) { return 0; }
super_leader_sequence_t* super_leader_sequence_get(uint16_t index) { (void)index; return NULL; }

// ---- fake runtime: a virtual clock, modifier bits, and two logs ----------------
// `out` is every string the engine typed, with SS_TAP shown as {Txx}. `ev` is
// every key event that re-entered process_record (a leaf L_KEY hold, a parent
// L_KEY tap).
static uint16_t      now;
static uint8_t       rmods, omods;
layer_state_t layer_state = 1u << _QWERTY;
layer_state_t default_layer_state = 1u << _QWERTY;
#include <ctype.h>
static const char* host_ctx = "";
#ifndef LEADER_REAL_NOTIFIER  // test_leader_windows.c links the real one
// Host stand-ins for the two qmk_notifier functions leader_layers.c calls. The
// real matcher has its own module tests; this is just enough glob (^, $, *, and
// the GS class/title split) to prove the right tier is consulted.
const char*       notifier_current_context(void) { return host_ctx; }
static bool glob_tail(const char* p, const char* s, bool anchor_end) {
    if (*p == '\0') return !anchor_end || *s == '\0';
    if (*p == '*') { for (;; ++s) { if (glob_tail(p + 1, s, anchor_end)) return true; if (!*s) return false; } }
    if (!*s || tolower((unsigned char)*p) != tolower((unsigned char)*s)) return false;
    return glob_tail(p + 1, s + 1, anchor_end);
}
static bool glob1(const char* p, const char* s) {
    const bool anchor_start = (*p == '^');
    p += anchor_start;
    const bool anchor_end = (*p && p[strlen(p) - 1] == '$');
    const size_t n = strlen(p) - anchor_end;
    char pat[64];
    if (n >= sizeof pat) return false;
    memcpy(pat, p, n);
    pat[n] = '\0';
    for (;; ++s) {
        if (glob_tail(pat, s, anchor_end)) return true;
        if (anchor_start || !*s) return false;
    }
}
bool match_pattern(const char* pattern, const char* message, bool case_sensitive) {
    (void)case_sensitive;
    const char* const pd = strstr(pattern, GS_DELIMITER);
    const char* const md = strstr(message, GS_DELIMITER);
    char cls[64] = "";
    if (md != NULL) { const size_t n = (size_t)(md - message); if (n >= sizeof cls) return false; memcpy(cls, message, n); cls[n] = '\0'; }
    if (pd == NULL) return (md != NULL) ? glob1(pattern, cls) : glob1(pattern, message);
    if (md == NULL) return false;   // a window pattern needs a title
    const size_t n = (size_t)(pd - pattern);
    char pc[64], pt[64];
    if (n >= sizeof pc || strlen(pd + 1) >= sizeof pt) return false;
    memcpy(pc, pattern, n);
    pc[n] = '\0';
    strcpy(pt, pd + 1);
    return glob1(pc, cls) && glob1(pt, md + 1);
}
#endif
static char          out[4096];
static char          ev[128][8];
static int           ev_n;

uint8_t get_mods(void) { return rmods; }
void    set_mods(uint8_t mods) { rmods = mods; }
void    clear_mods(void) { rmods = 0; }
uint8_t get_oneshot_mods(void) { return omods; }
void    set_oneshot_mods(uint8_t mods) { omods = mods; }
void    clear_oneshot_mods(void) { omods = 0; }
void    add_oneshot_mods(uint8_t mods) { omods |= mods; }
void    send_keyboard_report(void) {}
void    clear_keyboard(void) {}
void    set_oneshot_layer(uint8_t layer, uint8_t state) { (void)layer; (void)state; }
uint16_t timer_read(void) { return now; }
bool     timer_expired(uint16_t current, uint16_t deadline) { return (int16_t)(deadline - current) <= 0; }
uint8_t  get_highest_layer(layer_state_t state) {
    uint8_t layer = 0;
    while (state >>= 1) ++layer;
    return layer;
}

void process_record(keyrecord_t* record) {
    if (ev_n < 128) {
        snprintf(ev[ev_n++], sizeof ev[0], "%c%02X", record->event.pressed ? 'P' : 'R', record->keycode);
    }
}

const char* get_keycode_string(uint16_t keycode) {
    static char name[8];
    snprintf(name, sizeof name, "%04X", keycode);
    return name;
}

static void out_cat(char c) {
    const size_t n = strlen(out);
    if (n + 1 < sizeof out) {
        out[n]     = c;
        out[n + 1] = 0;
    }
}

void send_string_P(const char* s) {
    for (; *s; ++s) {
        if (*s != '\1') {
            out_cat(*s);
            continue;
        }
        if (s[1] == '\1') {  // SS_TAP: \1 \1 keycode
            char b[8];
            snprintf(b, sizeof b, "{T%02X}", (unsigned)(uint8_t)s[2]);
            for (const char* p = b; *p; ++p) out_cat(*p);
        }
        s += 2;
    }
}

void send_string(const char* s) { send_string_P(s); }
#ifndef LEADER_REAL_WINDOW_MODE
static uint16_t last_chord;  // tap_code16(): what L_CHORD rows send
static int      chords;
void tap_code16(uint16_t keycode) { last_chord = keycode; ++chords; }
#endif

// Same trampolines as custom_keycodes.c.
void leader_call_keycode_handler(void* user_data) { ((keycode_handler_t)user_data)(0, NULL); }
void leader_call_plain_handler(void* user_data) { ((plain_handler_t)user_data)(); }

// ---- harness -------------------------------------------------------------------
static int fails;
#define CHECK(cond)                                                                                                 \
    do {                                                                                                            \
        if (!(cond)) {                                                                                              \
            ++fails;                                                                                                \
            printf("  FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);                                                \
        }                                                                                                           \
    } while (0)

// What QMK's key pipeline calls. true = the key passes through to normal handling.
static bool feed(uint16_t keycode, bool pressed) {
    keyrecord_t rec;
    memset(&rec, 0, sizeof rec);
    rec.keycode       = keycode;
    rec.event.pressed = pressed;
    rec.event.time    = now;
    rec.event.key     = (keypos_t){ .col = 1, .row = (uint8_t)keycode };
    pre_process_record_user(keycode, &rec);
    return process_record_super_leader(keycode, &rec);
}
static bool press(uint16_t keycode) { return feed(keycode, true); }
static void tick(uint16_t ms) {
    now += ms;
    housekeeping_task_super_leader();
    housekeeping_task_user();
}
static void reset_all(void) {
    if (super_leader_sequence_active()) super_leader_cancel();
    now = 0;
    rmods = omods = 0;
    layer_state = 1u << _QWERTY;
    default_layer_state = 1u << _QWERTY;
    host_ctx = "";
    out[0] = 0;
    ev_n = 0;
    leader_tree_set_window_ms(2000);
}

