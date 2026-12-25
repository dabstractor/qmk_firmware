// The desktop leader end to end: the real tree, engine and window_mode.c, against a model of
// Hyprland's winmode.lua. The host sees keys at once and the wheel up to HOST_SKEW ms early,
// as two separate devices can deliver them.
#ifndef OTHER_FEEL
#define WINDOW_MODE_TIMEOUT 850
#define WINDOW_FAST_CARRY 1
#define WINDOW_REVERSE_LEFT_KNOB 0
#else
#define WINDOW_MODE_TIMEOUT 2500
#define WINDOW_FAST_CARRY 3
#define WINDOW_REVERSE_LEFT_KNOB 1
#endif
#define WINDOW_MODE_FIRST_TURN 3000
#define LEADER_MOUSE_TAP 200
#ifndef PINKIES
#define PINKIES 0
#endif
#define LEADER_ON_LEFT_PINKY PINKIES
#define LEADER_ON_RIGHT_PINKY PINKIES
#define WINDOW_FAST_RESIZE 10
#define WINDOW_FAST_NUDGE 2
#define WINDOW_FAST_SWAP 1
#define WINDOW_FAST_FLIP 2
#define WINDOW_REVERSE_RIGHT_KNOB 0
#define WINDOW_CHORD_SETTLE 20
#include "leader_harness.h"
#include "leader_stubs.h"
#include "leader_tables.inc"

// ---- the host ----
enum { H_NONE, H_RESIZE, H_SWAP, H_FOCUS, H_CARRY };
#define HOST_SKEW 10
static uint8_t  h_mode;
static uint32_t clock32, h_last, h_keys_at;  // h_keys_at: when a Super chord last went by
static bool     h_super;
static int      did[5], scrolled, workspace, flips, chords_seen, splits, evens, nudged[4];
static uint16_t last_out;
static void host_time(void) { if (h_mode != H_NONE && clock32 - h_last >= 1000) h_mode = H_NONE; }
static void host_chord(uint16_t kc) {
    host_time();
    uint8_t m = kc == LGUI(KC_W) ? H_RESIZE : kc == LALT(LGUI(KC_W)) ? H_SWAP : kc == LCTL(LGUI(KC_W)) ? H_FOCUS : kc == LSFT(LGUI(KC_W)) ? H_CARRY : 255;
    if (m != 255) { h_mode = (h_mode == m) ? H_NONE : m; h_last = clock32; h_keys_at = clock32; return; }
    if (kc == LGUI(KC_Z)) { ++evens; return; }
    if (kc >= LSFT(LGUI(KC_LEFT)) && kc <= LSFT(LGUI(KC_UP))) { ++nudged[(kc & 0xFF) - KC_LEFT]; return; } // left right down up
    if (kc == KC_BSLS && h_mode == H_RESIZE) { ++splits; h_mode = H_NONE; return; } // else it is typed: chords_seen
    if (h_super && (kc == KC_TAB || kc == KC_GRV)) { flips++; return; }
    if (h_super && (kc == LSFT(KC_TAB) || kc == LSFT(KC_GRV))) { flips--; return; }
    ++chords_seen; last_out = kc;
}
static void host_wheel(uint16_t kc) {
    host_time();
    const int by = (kc == MS_WHLR || kc == MS_WHLD) ? 1 : -1;
    if (h_super || (h_keys_at != 0 && clock32 - h_keys_at < HOST_SKEW)) { ++workspace; return; } // Super + wheel
    if (h_mode == H_NONE) { ++scrolled; return; }
    did[h_mode] += by; h_last = clock32;
}
void tap_code16(uint16_t kc) { if (kc >= MS_WHLU && kc <= MS_WHLR) host_wheel(kc); else host_chord(kc | (rmods ? 0x8000 : 0)); }
void register_code(uint8_t kc) { if (kc == KC_LGUI) h_super = true; }
void unregister_code(uint8_t kc) { if (kc == KC_LGUI) h_super = false; }

// ---- the keyboard ----
#define POWERSCROLL_LEVEL 10
#define PROGMEM
static uint8_t s_powerscroll_hold_count;
static bool powerscroll_process(uint16_t kc, keyrecord_t* r) { (void)kc; if (r->event.pressed) ++s_powerscroll_hold_count; else --s_powerscroll_hold_count; return true; }
static const uint16_t encoder_map[1][NUM_ENCODERS][2] = {{{MS_WHLR, MS_WHLL}, {MS_WHLD, MS_WHLU}}};  // [0] = clockwise
void layer_on(uint8_t l) { layer_state |= (layer_state_t)1 << l; }
void layer_off(uint8_t l) { layer_state &= ~((layer_state_t)1 << l); }
// Every key sits at (row 1..11, col) derived from its base keycode.
static uint16_t base_at[MATRIX_ROWS][256];
uint16_t keymap_key_to_keycode(uint8_t layer, keypos_t k) { (void)layer; return base_at[k.row][k.col]; }
#include "../window_mode.c"

static int typed; static uint16_t last_typed;
static bool numpad;
static void event(uint16_t kc, keypos_t pos, bool pressed, bool knob) {
    keyrecord_t r; memset(&r, 0, sizeof r);
    r.keycode = kc; r.event.key = pos; r.event.pressed = pressed; r.event.time = now; r.event.knob = knob;
    if (window_mode_pre_process(kc, &r)) return;
    pre_process_record_user(kc, &r);
    if (!process_record_super_leader(kc, &r)) return;
    if (leader_mouse_process(kc, &r)) return;
    if (kc == CAPS_KEY) { if (pressed && LEADER_ON_LEFT_PINKY) desktop_leader(kc, &r); return; }        // caps_keys.c
    if (kc == THUMB_DESKTOP) { if (!pressed) desktop_leader(kc, &r); return; }  // custom_mod_map.c
    if (pressed && knob) host_wheel(kc);
    else if (pressed) { ++typed; last_typed = kc; }
}
static void wait(uint16_t ms) { while (ms--) { ++clock32; tick(1); } }
static void down(uint16_t base) {
    const keypos_t p = {.col = (uint8_t)base, .row = (uint8_t)(1 + (base >> 12))};
    base_at[p.row][p.col] = base;
    event(numpad && base == KC_K ? KC_P5 : numpad && base == KC_M ? KC_P1 : base, p, true, false);
}
static void up(uint16_t base) { event(base, (keypos_t){.col = (uint8_t)base, .row = (uint8_t)(1 + (base >> 12))}, false, false); }
static void tap(uint16_t base) { down(base); wait(15); up(base); wait(15); }
static void turn(uint8_t knob, bool cw) {
    const keypos_t p = {.col = knob, .row = cw ? KEYLOC_ENCODER_CW : KEYLOC_ENCODER_CCW};
    const uint16_t kc = numpad ? KC_LEFT : encoder_map[0][knob][cw ? 0 : 1];
    event(kc, p, true, true); event(kc, p, false, true); wait(3);
}
static void fresh(void) {
    window_mode_end(); reset_all(); clock32 = 5000; now = 5000; h_mode = H_NONE; h_super = false; h_last = h_keys_at = 0;
    memset(did, 0, sizeof did); memset(nudged, 0, sizeof nudged); evens = splits = scrolled = workspace = flips = chords_seen = typed = 0; last_out = last_typed = 0; numpad = false; s_powerscroll_hold_count = 0;
    layer_state = (1u << _QWERTY) | (1u << _TERMINAL); late_node = NULL; window_closed_key = KC_NO;
}
#define CLEAN() CHECK(workspace == 0 && scrolled == 0 && typed == 0)
#define IDLE() CHECK(h_mode == H_NONE && !h_super && window_mode == WIN_NONE && !super_leader_sequence_active())

static int depth_of(const leader_node_t* n) { int d = 0; for (uint8_t i = 0; i < n->kid_count; ++i) { const int k = depth_of(&n->kids[i]); if (k > d) d = k; } return d + 1; }
static void no_dups(const leader_node_t* rows, uint8_t n) {
    for (uint8_t b = 0; b < n; ++b) {
        CHECK(rows[b].keys[1] == SUPER_LEADER_END);
        for (uint8_t a = 0; a < b; ++a) if (rows[a].keys[0] == rows[b].keys[0]) { ++fails; printf("  FAIL desktop leader: key 0x%02X is there twice\n", rows[a].keys[0]); }
        if (rows[b].kid_count) no_dups(rows[b].kids, rows[b].kid_count);
    }
}

#ifdef OTHER_FEEL
int main(void) {
    // Longer than the host's own second: it never notices, and nothing leaks out in between.
    for (uint16_t gap = 100; gap < 2400; gap += 13) {
        fresh(); tap(THUMB_DESKTOP); for (int i = 0; i < 3; ++i) { turn(0, false); wait(gap); }
        wait(60); CHECK(did[H_RESIZE] == 3); CLEAN(); CHECK(window_mode == WIN_RESIZE); wait(2600); IDLE();
    }
    fresh(); tap(THUMB_DESKTOP); turn(0, false); wait(1500); CHECK(h_mode == H_NONE); tap(KC_C); turn(0, false); wait(60); CHECK(did[H_CARRY] == 1); CLEAN(); // the cluster is there all along
    fresh(); tap(THUMB_DESKTOP); turn(0, false); wait(1500); down(KC_H); CHECK(typed == 1 && h_mode == H_NONE); IDLE();
    fresh(); tap(THUMB_DESKTOP); turn(0, true); wait(60); CHECK(did[H_RESIZE] == -1); turn(1, true); wait(60); CHECK(did[H_RESIZE] == 0); // left reversed, right not
    fresh(); tap(THUMB_DESKTOP); tap(KC_C); down(POWERSCROLL_HOLD); turn(0, false); wait(100); CHECK(did[H_CARRY] == 3); tap(KC_Z); turn(1, true); CHECK(nudged[2] == 2); tap(KC_V); turn(1, true); CHECK(flips == 2); up(POWERSCROLL_HOLD); CLEAN();
    printf(fails == 0 ? "ok: window mode with other settings\n" : "window mode with other settings: %d FAILURES\n", fails);
    return fails != 0;
}
#else
int main(void) {
    const uint8_t rows = sizeof leader_rows_desktop / sizeof leader_rows_desktop[0];
    no_dups(leader_rows_desktop, rows);
    for (uint8_t i = 0; i < rows; ++i) CHECK(depth_of(&leader_rows_desktop[i]) <= 2); // two keys after the leader, never three

    // All three leader keys, then a knob: resize, both axes, nothing else touched, over in a second.
    static const uint16_t keys[] = {THUMB_DESKTOP, CAPS_KEY, LEADER_MOUSE};
    enum { LEADERS = PINKIES ? 3 : 1 };
    for (int k = LEADERS; k < 3; ++k) { fresh(); tap(keys[k]); IDLE(); turn(0, true); CHECK(scrolled == 1 && did[H_RESIZE] == 0); tap(KC_T); CHECK(typed == 1 && chords_seen == 0); } // switched off: plain keys
    for (int k = 0; k < LEADERS; ++k) {
        fresh(); tap(keys[k]); CHECK(super_leader_sequence_active() && h_mode == H_NONE); CLEAN();
        turn(0, true); turn(0, true); turn(0, true); wait(100); CHECK(did[H_RESIZE] == 3); CHECK(h_mode == H_RESIZE);
        turn(1, false); wait(100); CHECK(did[H_RESIZE] == 2); CLEAN(); wait(1000); IDLE();
        turn(0, true); CHECK(scrolled == 1 && workspace == 0); // ordinary scrolling again
    }
    // Slow turning keeps it alive; the pause that ends it is ours, never the host's.
    fresh(); tap(THUMB_DESKTOP); for (int i = 0; i < 6; ++i) { turn(0, true); wait(800); } CHECK(did[H_RESIZE] == 6); CLEAN(); wait(200); IDLE();
    // ... and coming straight back works at every distance from the end.
    for (uint16_t gap = 700; gap < 1100; gap += 7) {
        fresh(); tap(THUMB_DESKTOP); turn(0, true); wait(gap); tap(THUMB_DESKTOP); 
        if (super_leader_sequence_active()) { turn(0, true); wait(60); CHECK(did[H_RESIZE] == 2); CHECK(h_mode == H_RESIZE); } else IDLE();
        CLEAN(); wait(1100); IDLE();
    }
    // The other modes, before the first turn and in the middle of turning.
    fresh(); tap(THUMB_DESKTOP); tap(KC_X); turn(0, true); wait(60); CHECK(did[H_SWAP] == 1 && did[H_RESIZE] == 0); CLEAN(); wait(1000); IDLE();
    fresh(); tap(THUMB_DESKTOP); tap(KC_C); turn(1, true); turn(1, true); wait(60); CHECK(did[H_CARRY] == 2); CLEAN(); wait(1000); IDLE();
    fresh(); tap(THUMB_DESKTOP); turn(0, true); wait(60); tap(KC_X); turn(0, true); wait(60); tap(KC_C); turn(0, true); wait(60);
    CHECK(did[H_RESIZE] == 1 && did[H_SWAP] == 1 && did[H_CARRY] == 1); CLEAN(); wait(1000); IDLE();
    fresh(); tap(THUMB_DESKTOP); tap(KC_X); turn(0, true); wait(60); tap(KC_X); turn(0, true); wait(60); CHECK(did[H_SWAP] == 1 && did[H_RESIZE] == 1); CLEAN(); // same key again: back to resize
    // Picked, then nothing: three seconds, no trace.
    fresh(); tap(THUMB_DESKTOP); tap(KC_X); wait(3100); IDLE(); CLEAN();
    // Flip: Super stays down for the whole list, back is back, F is the same app, never a workspace.
    fresh(); tap(THUMB_DESKTOP); tap(KC_V); turn(0, true); CHECK(h_super); turn(1, true); turn(0, false); CHECK(flips == 1); CLEAN(); wait(900); IDLE();
    fresh(); tap(THUMB_DESKTOP); tap(KC_RBRC); CHECK(window_mode == WIN_FLIP_APP); turn(0, true); CHECK(flips == 1 && h_super); CLEAN(); wait(900); IDLE();
    fresh(); tap(THUMB_DESKTOP); tap(KC_V); turn(0, true); tap(KC_RBRC); CHECK(window_mode == WIN_FLIP_APP); turn(0, true); CLEAN(); tap(KC_X); CHECK(!h_super); turn(0, true); wait(60); CHECK(did[H_SWAP] == 1); CLEAN();
    // Every knob mode: the same key straight after the leader and in the middle of turning, with nothing resized on the way.
    static const struct { uint16_t key; uint8_t mode; } picks[] = {{KC_X, WIN_SWAP}, {KC_C, WIN_CARRY}, {KC_V, WIN_FLIP}, {KC_RBRC, WIN_FLIP_APP}, {KC_Z, WIN_NUDGE}};
    for (int i = 0; i < 5; ++i) {
        fresh(); tap(THUMB_DESKTOP); tap(picks[i].key); CHECK(window_mode == picks[i].mode && chords_seen == 0 && h_mode == H_NONE); turn(0, true); wait(60); CHECK(did[H_RESIZE] == 0);
        CHECK(did[H_SWAP] + did[H_CARRY] + flips + nudged[1] == 1); CLEAN(); wait(1000); IDLE();
        fresh(); tap(THUMB_DESKTOP); turn(0, true); wait(60); tap(picks[i].key); CHECK(window_mode == picks[i].mode); turn(0, true); wait(60); CHECK(did[H_RESIZE] == 1 && did[H_SWAP] + did[H_CARRY] + flips + nudged[1] == 1);
        tap(picks[i].key); CHECK(window_mode == WIN_RESIZE && !h_super); turn(0, true); wait(60); CHECK(did[H_RESIZE] == 2 && chords_seen == 0); CLEAN(); wait(1000); IDLE();
        for (int k = 0; k < 5; ++k) if (k != i) { fresh(); tap(THUMB_DESKTOP); tap(picks[i].key); tap(picks[k].key); CHECK(window_mode == picks[k].mode && chords_seen == 0); CLEAN(); } // changed my mind, no turn yet
    }
    fresh(); tap(THUMB_DESKTOP); tap(KC_Z); turn(1, true); turn(1, false); turn(0, false); CHECK(nudged[2] == 1 && nudged[3] == 1 && nudged[0] == 1);
    // Twice before any turn: the app that letter is with Super. btop is a plain letter again.
    fresh(); tap(THUMB_DESKTOP); tap(KC_C); tap(KC_C); CHECK(chords_seen == 1 && last_out == LGUI(KC_C)); CLEAN(); IDLE();
    fresh(); tap(THUMB_DESKTOP); tap(KC_V); tap(KC_V); CHECK(chords_seen == 1 && last_out == LGUI(KC_V)); CLEAN(); IDLE();
    fresh(); tap(THUMB_DESKTOP); tap(KC_B); CHECK(chords_seen == 1 && last_out == LGUI(KC_B)); IDLE();
    // Even out: one press, on its own and in the middle of anything.
    fresh(); tap(THUMB_DESKTOP); tap(KC_LBRC); CHECK(evens == 1); CLEAN(); IDLE();
    fresh(); tap(THUMB_DESKTOP); tap(KC_EQL); CHECK(evens == 1); CLEAN(); IDLE();
    fresh(); tap(THUMB_DESKTOP); turn(0, true); wait(60); tap(KC_LBRC); CHECK(evens == 1); turn(0, true); wait(60); CHECK(did[H_RESIZE] == 2); CLEAN(); wait(1000); IDLE();
    // The powerscroll key: a tap flips the split; used with a knob, or held, it does not; and it never sticks.
    fresh(); tap(THUMB_DESKTOP); tap(POWERSCROLL_HOLD); CHECK(splits == 1 && chords_seen == 0 && s_powerscroll_hold_count == 0); CLEAN(); IDLE();
    fresh(); tap(THUMB_DESKTOP); turn(0, true); wait(60); tap(POWERSCROLL_HOLD); CHECK(splits == 1); turn(0, true); wait(60); CHECK(did[H_RESIZE] == 2); CLEAN(); wait(1000); IDLE();
    fresh(); tap(THUMB_DESKTOP); down(POWERSCROLL_HOLD); turn(0, true); wait(30); up(POWERSCROLL_HOLD); wait(60); CHECK(splits == 0 && did[H_RESIZE] == 10); CLEAN();
    fresh(); tap(THUMB_DESKTOP); down(POWERSCROLL_HOLD); wait(400); up(POWERSCROLL_HOLD); CHECK(splits == 0 && s_powerscroll_hold_count == 0 && super_leader_sequence_active());
    fresh(); down(POWERSCROLL_HOLD); up(POWERSCROLL_HOLD); CHECK(splits == 0); // outside window mode it is what it always was
    // Backslash flips the split once, from the leader and in the middle of any mode, and is never typed.
    fresh(); tap(THUMB_DESKTOP); tap(KC_BSLS); CHECK(splits == 1 && chords_seen == 0); CLEAN(); IDLE(); wait(50); tap(THUMB_DESKTOP); tap(KC_BSLS); CHECK(splits == 2 && chords_seen == 0); IDLE();
    fresh(); tap(THUMB_DESKTOP); turn(0, true); wait(60); tap(KC_BSLS); CHECK(splits == 1); turn(0, true); wait(60); CHECK(did[H_RESIZE] == 2 && chords_seen == 0); CLEAN(); wait(1000); IDLE();
    fresh(); tap(THUMB_DESKTOP); tap(KC_X); turn(0, true); wait(60); tap(KC_BSLS); turn(0, true); wait(60); CHECK(splits == 1 && did[H_SWAP] == 2 && chords_seen == 0); CLEAN(); wait(1000); IDLE();
    fresh(); tap(THUMB_DESKTOP); tap(KC_V); turn(0, true); tap(KC_BSLS); CHECK(splits == 1 && !h_super && chords_seen == 0); wait(1000); IDLE();
    fresh(); tap(THUMB_DESKTOP); turn(0, true); wait(1200); tap(KC_BSLS); CHECK(splits == 0 && typed == 1); // afterwards it is a backslash again
    // Any other key ends it first and then does its own job. Including one that is ours elsewhere.
    fresh(); tap(THUMB_DESKTOP); turn(0, true); wait(60); down(KC_H); CHECK(h_mode == H_NONE && typed == 1 && last_typed == KC_H); up(KC_H); IDLE();
    fresh(); tap(THUMB_DESKTOP); tap(KC_V); turn(0, true); down(KC_H); CHECK(!h_super && typed == 1); IDLE();
    // The leader key itself: out, and not straight back in. The next one opens it again.
    for (int k = 0; k < LEADERS; ++k) {
        fresh(); tap(keys[k]); turn(0, true); wait(60); tap(keys[k]); IDLE(); CLEAN(); tap(keys[k]); CHECK(super_leader_sequence_active());
        fresh(); tap(keys[k]); tap(keys[k]); IDLE(); tap(KC_T); CHECK(typed == 1 && chords_seen == 0);
    }
    // Powerscroll: ten steps for resize, one for everything else, and holding it ends nothing.
    fresh(); tap(THUMB_DESKTOP); down(POWERSCROLL_HOLD); turn(0, true); wait(100); CHECK(did[H_RESIZE] == 10); up(POWERSCROLL_HOLD); CHECK(s_powerscroll_hold_count == 0);
    tap(KC_C); down(POWERSCROLL_HOLD); turn(0, true); wait(60); CHECK(did[H_CARRY] == 1); up(POWERSCROLL_HOLD); CLEAN(); wait(1000); IDLE();
    // Turning back at once drops what is still on its way.
    fresh(); tap(THUMB_DESKTOP); down(POWERSCROLL_HOLD); turn(0, true); up(POWERSCROLL_HOLD); turn(0, false); wait(100); CHECK(did[H_RESIZE] == -1); CLEAN();
    // The numpad layer (calculator): knobs still resize, right-hand letters are still letters.
    fresh(); numpad = true; tap(THUMB_DESKTOP); turn(0, true); wait(60); CHECK(did[H_RESIZE] == 1); CLEAN();
    fresh(); numpad = true; tap(THUMB_DESKTOP); tap(KC_M); wait(300); CHECK(chords_seen == 1 && last_out == LGUI(KC_M)); CLEAN();
    fresh(); for (int i = 0; i < 2; ++i) { numpad = i; tap(THUMB_DESKTOP); tap(KC_C); tap(KC_C); IDLE(); } CHECK(chords_seen == 2 && last_out == LGUI(KC_C)); CLEAN(); // calculator: in, and away again

    // Rolls. Alone: after the pause, once. Second key: only the variation, at once.
    fresh(); tap(THUMB_DESKTOP); tap(KC_A); CHECK(chords_seen == 0); wait(200); CHECK(chords_seen == 1 && last_out == LGUI(KC_A)); wait(3000); CHECK(chords_seen == 1); CLEAN(); IDLE();
    fresh(); tap(THUMB_DESKTOP); down(KC_F); wait(40); down(KC_D); CHECK(chords_seen == 1 && last_out == LALT(LGUI(KC_SPC))); up(KC_F); up(KC_D); wait(500); CHECK(chords_seen == 1); IDLE(); // overlapping, as fingers roll
    fresh(); tap(THUMB_DESKTOP); tap(KC_S); tap(KC_S); wait(500); CHECK(chords_seen == 1 && last_out == LALT(LGUI(KC_S))); CLEAN();
    // Hesitate before the first key (reading the hints) and there is time for the second. A quick start stays quick.
    fresh(); tap(THUMB_DESKTOP); wait(700); tap(KC_R); wait(1500); CHECK(chords_seen == 0 && super_leader_sequence_active()); tap(KC_E); CHECK(chords_seen == 1 && last_out == LCTL(LGUI(KC_P))); CLEAN(); IDLE();
    fresh(); tap(THUMB_DESKTOP); wait(700); tap(KC_R); wait(2100); CHECK(chords_seen == 1 && last_out == LGUI(KC_P)); CLEAN(); IDLE();
    fresh(); tap(THUMB_DESKTOP); wait(300); tap(KC_R); wait(200); CHECK(chords_seen == 1 && last_out == LGUI(KC_P)); IDLE();
    fresh(); tap(THUMB_DESKTOP); wait(700); down(KC_T); CHECK(chords_seen == 1); IDLE(); // nothing behind it: still at the press
    // Something else inside the pause: the chord first, then that key (or knob) as usual.
    fresh(); tap(THUMB_DESKTOP); down(KC_E); down(KC_H); CHECK(chords_seen == 1 && last_out == LGUI(KC_N) && typed == 1 && last_typed == KC_H); IDLE();
    fresh(); tap(THUMB_DESKTOP); tap(KC_E); turn(0, true); CHECK(chords_seen == 1 && last_out == LGUI(KC_N) && scrolled == 1 && did[H_RESIZE] == 0); wait(500); CHECK(chords_seen == 1);
    // Without variations: at the press. Q alone never closes anything.
    fresh(); tap(THUMB_DESKTOP); down(KC_T); CHECK(chords_seen == 1 && last_out == LALT(LGUI(KC_T))); IDLE();
    fresh(); tap(THUMB_DESKTOP); tap(KC_Q); wait(3100); CHECK(chords_seen == 0); IDLE(); tap(KC_Q); CHECK(chords_seen == 0 && typed == 1);
    fresh(); tap(THUMB_DESKTOP); tap(KC_Q); tap(KC_Q); CHECK(chords_seen == 1 && last_out == LGUI(KC_Q)); IDLE();
    fresh(); tap(THUMB_DESKTOP); tap(KC_4); CHECK(last_out == LGUI(KC_4));
    fresh(); tap(THUMB_DESKTOP); tap(THUMB_ENTER); CHECK(last_out == LGUI(KC_ENT)); CLEAN();
    // Right pinky: held, it is the mouse layer and nothing more.
    fresh(); down(LEADER_MOUSE); CHECK(layer_state & (1u << _MOUSE)); wait(400); up(LEADER_MOUSE); CHECK(!(layer_state & (1u << _MOUSE))); IDLE();
    fresh(); down(LEADER_MOUSE); wait(20); tap(KC_S); up(LEADER_MOUSE); CHECK(typed == 1); IDLE();
    // The main leader is untouched by any of this: a knob closes it and scrolls, as before.
    fresh(); leader_toggle(); turn(0, true); CHECK(scrolled == 1 && did[H_RESIZE] == 0 && workspace == 0); IDLE();
    printf(fails == 0 ? "ok: window mode (desktop leader, knobs, rolls)\n" : "window mode: %d FAILURES\n", fails);
    return fails != 0;
}
#endif
