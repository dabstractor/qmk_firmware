// Adversarial traces: same machinery, with synthetic declarations for edge
// terms and verbatim Caps Lock/escape callbacks from custom_keycodes.c.
#include "cmt_fakes.h"
#include "../custom_keycodes.h"

enum { EDGE_ONE = QK_KB_0 + 0x40, EDGE_MAX, EDGE_MAX_PARTNER, EDGE_ALT, EDGE_CAPS_WORD, EDGE_COMBO, EDGE_ENTER, EDGE_LSHIFT, EDGE_RETRO, EDGE_PERM, EDGE_PERM_SFT, EDGE_PERM_RETRO, EDGE_PERM_HOP };

TAP_STUB(tab_extract_combine)
TAP_STUB(ctrl_k)
TAP_STUB(ctrl_w)
TAP_STUB(vim_command)

static void record_chord(void);
// The two production thumbs, with adversarial terms: the right one opts out of
// hold-on-press and opts into retro tap, so an escape press must survive BOTH
// early-tap paths. EDGE_ENTER / EDGE_LSHIFT are the same keys without
// .caps_escape: the generic Shift rules, exercised off the escape path.
#define CUSTOM_MOD_TAPS(X) \
    X(CAPS_WORD_TOGGLE, KC_LSFT, tab_extract_combine, CMT_SET(.term = 0, .caps_escape = CMT_ON, .caps_escape_tap = CMT_ON)) \
    X(THUMB_ENTER, KC_RSFT, thumb_enter, CMT_SET(.hold_on_press = CMT_OFF, .retro = CMT_ON, .caps_escape = CMT_ON)) \
    X(EDGE_ONE, KC_LALT, ctrl_k, CMT_SET(.term = 1, .hold_on_press = CMT_OFF)) \
    X(EDGE_MAX, KC_LCTL, ctrl_w, CMT_SET(.term = 65535, .retro = CMT_ON)) \
    X(EDGE_MAX_PARTNER, KC_LALT, vim_command, CMT_SET(.term = 65535, .hold_on_press = CMT_OFF)) \
    X(EDGE_ALT, KC_LALT, vim_command, CMT_SET(.term = 0, .hold_on_press = CMT_OFF)) \
    X(EDGE_CAPS_WORD, KC_LALT, activate_caps_word_toggle) \
    X(EDGE_COMBO, KC_RALT, ctrl_c) \
    X(EDGE_ENTER, KC_RSFT, thumb_enter, CMT_SET(.hold_on_press = CMT_OFF, .retro = CMT_ON)) \
    X(EDGE_LSHIFT, KC_LSFT, ctrl_k) \
    X(EDGE_RETRO, KC_RALT, ctrl_w, CMT_SET(.retro = CMT_ON)) \
    X(EDGE_PERM, KC_LALT, ctrl_k, CMT_SET(.hold_on_press = CMT_OFF, .permissive = CMT_ON)) \
    X(EDGE_PERM_SFT, KC_LSFT, ctrl_w, CMT_SET(.hold_on_press = CMT_OFF, .permissive = CMT_ON, .eager = CMT_ON)) \
    X(EDGE_PERM_RETRO, KC_LALT, ctrl_k, CMT_SET(.hold_on_press = CMT_OFF, .permissive = CMT_ON, .retro = CMT_ON)) \
    X(EDGE_PERM_HOP, KC_LALT, vim_command, CMT_SET(.term = 0, .permissive = CMT_ON))
#define CUSTOM_MOD_TAP_CHORDS(X) \
    X(CAPS_WORD_TOGGLE, THUMB_ENTER, record_chord) \
    X(EDGE_MAX, EDGE_MAX_PARTNER, record_chord, 65535)

#include "../custom_mod_map.c"
#include "cmt_harness.h"

void powerscroll_matrix_scan(void) {}
void check_vim_lazy_insert(void) {}

// Minimal dependencies of the verbatim callbacks. QMK clear_keyboard clears
// real/weak mods and sends a report; it does not clear one-shot mods directly.
static uint32_t default_layer_state = 1;
static void layer_move(uint8_t layer) { CHECK(layer == 0); }
static uint8_t biton32(uint32_t state) { CHECK(state == 1); return 0; }
static void disable_vim_mode(void) {}
static void clear_keyboard(void) { fake_mods = fake_weak_mods = 0; }
// QMK's caps_word_on(): clears real and queued mods without an immediate report.
static void caps_word_toggle(void) {
    if (fake_caps_word) {
        caps_word_off();
    } else {
        fake_caps_word = true;
        fake_mods = 0;
        clear_oneshot_mods();
    }
}
#include "../utils/mods.c" // MOD_DISPATCH lives next to IF_MODS_ELSE; the extracted tmux_win_prev uses it
#include "../keycombo.h"
static bool window_mode_pre_process(uint16_t keycode, keyrecord_t *record) { return false; } // test_window_mode.c covers these
static bool leader_mouse_process(uint16_t keycode, keyrecord_t *record) { return false; }
static bool caps_keys_process(uint16_t keycode, keyrecord_t *record) { return false; } // test_caps_keys.c covers it
#include "review_handlers.inc"

// Exercise the verbatim routing with a controllable early consumer. This
// models the boundary, not the unavailable Vim/encoder implementations.
static bool veto_release, veto_press;
static bool process_vim_mode(uint16_t keycode, keyrecord_t *record) { return record->event.pressed ? !veto_press : !veto_release; }
void powerscroll_halt_check(uint16_t keycode, keyrecord_t *record) {}
bool powerscroll_process(uint16_t keycode, keyrecord_t *record) { return true; }
static bool encoder_pairs_process(uint16_t keycode, keyrecord_t *record) { return true; }
static bool process_custom_key_user(uint16_t keycode, keyrecord_t *record) { return false; }
// The weak QMK default the extracted pre-process hook chains to.
bool pre_process_record_user(uint16_t keycode, keyrecord_t *record) { return true; }
#include "review_dispatch.inc"

static void record_chord(void) {
    cmt_chord_count++;
    cmt_mods_at_chord = get_mods();
    caps_lock_chord();
}

static void no_custom_mods(void) {
    for (unsigned i = 0; i < 8; i++) CHECK(cmt_mod_refs[i] == 0);
}

// The physical event through the REAL pre-process hook (extracted from
// keymap.c), at wall clock `time`. Logs nothing itself.
static void cmt_phys(uint16_t keycode, bool pressed, uint8_t row, uint8_t col, uint32_t time) {
    keyrecord_t r = { 0 };
    r.event.key     = (keypos_t){ col, row };
    r.event.time    = time;
    r.event.type    = KEY_EVENT;
    r.event.pressed = pressed;
    uint32_t scan_clock = fake_now;
    fake_now = time;
    pre_process_record_kb(keycode, &r);
    fake_now = scan_clock;
}
#define PHYS(kc_, row_, col_, dt_) cmt_phys((kc_), true, (row_), (col_), fake_now + (dt_))
#define PHYS_UP(kc_, row_, col_, dt_) cmt_phys((kc_), false, (row_), (col_), fake_now + (dt_))

// A record routed through the REAL process_record_user (both CMT integration
// points, with the early consumer), with QMK core's modifier bookkeeping for
// whatever it lets through. Independent event time and wall clock.
static bool cmt_route(uint16_t keycode, bool pressed, uint8_t row, uint8_t col, uint32_t event_time, uint32_t wall) {
    keyrecord_t r = { 0 };
    r.event.key     = (keypos_t){ col, row };
    r.event.time    = event_time;
    r.event.type    = KEY_EVENT;
    r.event.pressed = pressed;
    uint32_t scan_clock = fake_now;
    fake_now = wall;
    bool pass = process_record_user(keycode, &r);
    fake_now = scan_clock;
    if (pass) {
        uint16_t mapped = keycode_config(keycode);
        if (IS_MODIFIER_KEYCODE(mapped)) fake_mods = pressed ? (fake_mods | MOD_BIT(mapped)) : (fake_mods & ~MOD_BIT(mapped));
        cmt_logf("KEY 0x%04X %s", keycode, pressed ? "down" : "up");
    }
    return pass;
}
#define ROUTE(kc_, row_, col_, dt_) cmt_route((kc_), true, (row_), (col_), fake_now + (dt_), fake_now + (dt_))
#define ROUTE_UP(kc_, row_, col_, dt_) cmt_route((kc_), false, (row_), (col_), fake_now + (dt_), fake_now + (dt_))
#define ROUTE_LATE(kc_, row_, col_, event_dt_, wall_dt_) cmt_route((kc_), true, (row_), (col_), fake_now + (event_dt_), fake_now + (wall_dt_))
#define ROUTE_LATE_UP(kc_, row_, col_, event_dt_, wall_dt_) cmt_route((kc_), false, (row_), (col_), fake_now + (event_dt_), fake_now + (wall_dt_))

static cmt_slot_t *live_slot(uint16_t keycode) {
    for (uint8_t i = 0; i < CUSTOM_MOD_TAP_SLOTS; i++) {
        if (cmt_slots[i].state != CMT_FREE && cmt_slots[i].binding->keycode == keycode) return &cmt_slots[i];
    }
    return NULL;
}

static void test_duplicate_press(void) {
    cmt_reset();
    CHECK(!PRESS(EDGE_MAX, 0, 0, 0));
    CHECK(!PRESS(EDGE_MAX, 0, 0, 2));
    CHECK(!RELEASE(EDGE_MAX, 0, 0, 3));
    LOG_EQUAL("MOD+0x01", "MOD-0x01", "TAP:ctrl_w");
    no_custom_mods();

    // A changed lookup at an already-owned position must not escape or turn
    // the original short tap into a hold. A settled tap still owes a release.
    cmt_reset();
    CHECK(!PRESS(EDGE_ALT, 0, 0, 0));
    CHECK(!PRESS(KC_A, 0, 0, 1));
    CHECK(PRESS(KC_S, 0, 1, 2));
    CHECK(!PRESS(EDGE_ALT, 0, 0, 3));
    CHECK(!RELEASE(EDGE_ALT, 0, 0, 4));
    LOG_EQUAL("TAP:vim_command", "KEY 0x0016 down");

    // Already HELD: chatter must not start a second pending lifecycle.
    cmt_reset();
    CHECK(!PRESS(EDGE_ALT, 0, 0, 0));
    cmt_scan(TAPPING_TERM);
    CHECK(!PRESS(EDGE_ALT, 0, 0, 1));
    CHECK(!RELEASE(EDGE_ALT, 0, 0, 2));
    cmt_scan(TAPPING_TERM);
    LOG_EQUAL("MOD+0x04", "MOD-0x04");
    no_custom_mods();
}

static void fill_slots(unsigned n) {
    for (unsigned i = 0; i < n; i++) CHECK(!PRESS(EDGE_MAX, 1 + i, 0, i));
}

static void test_exhausted_tap_owns_position(void) {
    cmt_reset();
    fill_slots(8);
    CHECK(!PRESS(EDGE_ALT, 0, 0, 10));
    CHECK(!PRESS(EDGE_ALT, 0, 0, 11));
    CHECK(!RELEASE(KC_A, 0, 0, 12));
    CHECK(cmt_tap_count == 1);
    for (unsigned i = 0; i < 8; i++) CHECK(!RELEASE(EDGE_MAX, 1 + i, 0, 20 + i));
    no_custom_mods();
    CHECK(PRESS(KC_A, 0, 0, 30));
}

static void test_chord_at_capacity(void) {
    cmt_reset();
    fill_slots(7);
    CHECK(!PRESS(CAPS_WORD_TOGGLE, 0, 0, 10));
    CHECK(!PRESS(THUMB_ENTER, 0, 1, 11)); // no lifecycle slot for this half
    CHECK(cmt_chord_count == 1 && cmt_mods_at_chord == 0x01);
    CHECK(!PRESS(THUMB_ENTER, 0, 1, 12));
    CHECK(!RELEASE(KC_A, 0, 1, 13));
    CHECK(!RELEASE(KC_S, 0, 0, 14));
    CHECK(cmt_tap_count == 0);
    for (unsigned i = 0; i < 7; i++) CHECK(!RELEASE(EDGE_MAX, 1 + i, 0, 20 + i));
    no_custom_mods();
    CHECK(fake_mods == 0);

    // If the would-be first half had no slot, its fallback tap already won.
    cmt_reset();
    fill_slots(8);
    CHECK(!PRESS(CAPS_WORD_TOGGLE, 0, 0, 10));
    CHECK(cmt_tap_count == 1);
    CHECK(!RELEASE(EDGE_MAX, 1, 0, 11));
    CHECK(!PRESS(THUMB_ENTER, 0, 1, 12));
    CHECK(!RELEASE(THUMB_ENTER, 0, 1, 13));
    CHECK(cmt_chord_count == 0);
    CHECK(!RELEASE(KC_S, 0, 0, 14));
}

static void test_chord_releases_and_reuse(void) {
    cmt_reset();
    fake_now = 0xFFF0;
    CHECK(!PRESS(CAPS_WORD_TOGGLE, 4, 4, 0));
    CHECK(!PRESS(THUMB_ENTER, 10, 2, 90)); // default chord term, across wrap
    LOG_EQUAL("MOD+0x02", "MOD-0x02", "TAPCODE 0x39");
    CHECK(cmt_chord_count == 1 && caps_word_off_count == 1 && fake_caps_lock);
    CHECK(!PRESS(CAPS_WORD_TOGGLE, 4, 4, 91)); // chatter while CHORDED
    CHECK(!RELEASE(KC_A, 4, 4, 92));
    CHECK(!RELEASE(KC_LSFT, 10, 2, 93));
    LOG_EQUAL("MOD+0x02", "MOD-0x02", "TAPCODE 0x39");
    CHECK(!PRESS(THUMB_ENTER, 10, 2, 94)); // opposite order, retro and no-hop enabled
    CHECK(!PRESS(CAPS_WORD_TOGGLE, 4, 4, 95));
    CHECK(!RELEASE(KC_S, 10, 2, 96));
    CHECK(!RELEASE(KC_A, 4, 4, 97));
    LOG_EQUAL("MOD+0x02", "MOD-0x02", "TAPCODE 0x39", "MOD+0x20", "MOD-0x20", "TAPCODE 0x39");
    CHECK(cmt_chord_count == 2 && caps_word_off_count == 2 && !fake_caps_lock);
    no_custom_mods();
}

static void test_chord_while_another_is_down(void) {
    cmt_reset();
    CHECK(!PRESS(CAPS_WORD_TOGGLE, 4, 4, 0));
    CHECK(!PRESS(THUMB_ENTER, 10, 2, 1));
    CHECK(!PRESS(EDGE_MAX, 0, 0, 2));
    CHECK(!PRESS(EDGE_MAX_PARTNER, 0, 1, 3));
    CHECK(cmt_chord_count == 2 && cmt_tap_count == 0);
    CHECK(!RELEASE(KC_A, 0, 0, 4));
    CHECK(!RELEASE(KC_A, 4, 4, 5));
    CHECK(!RELEASE(KC_A, 10, 2, 6));
    CHECK(!RELEASE(KC_A, 0, 1, 7));
    no_custom_mods();
}

static void test_chord_vs_timeout(void) {
    for (unsigned scan = 0; scan < 2; scan++) {
        cmt_reset();
        CHECK(!PRESS(EDGE_MAX, 0, 0, 0));
        if (scan) cmt_scan(65535);
        CHECK(!PRESS(EDGE_MAX_PARTNER, 0, 1, scan ? 0 : 65535));
        CHECK(cmt_chord_count == 0);
        CHECK(!RELEASE(EDGE_MAX, 0, 0, scan ? 1 : 65536));
        CHECK(cmt_tap_count == 0); // partner press cancels isolated retro
        CHECK(!RELEASE(EDGE_MAX_PARTNER, 0, 1, scan ? 2 : 65537));
        CHECK(cmt_tap_count == 1 && cmt_last_tap_keycode == EDGE_MAX_PARTNER);
        no_custom_mods();
    }

    cmt_reset();
    fake_now = 0xFFF0;
    CHECK(!PRESS(EDGE_MAX, 0, 0, 0));
    CHECK(!PRESS(EDGE_MAX_PARTNER, 0, 1, 65534));
    CHECK(cmt_chord_count == 1);
}

static void test_no_chord_after_tap_or_mouse(void) {
    cmt_reset();
    CHECK(!PRESS(THUMB_ENTER, 10, 2, 0));
    CHECK(PRESS(KC_A, 4, 0, 20)); // settles no-hop thumb tap, not a hold
    CHECK(!PRESS(CAPS_WORD_TOGGLE, 4, 4, 30));
    LOG_EQUAL("MOD+0x20", "MOD-0x20", "TAPCODE 0x28", "KEY 0x0004 down", "MOD+0x02");
    CHECK(cmt_chord_count == 0);
    CHECK(!RELEASE(THUMB_ENTER, 10, 2, 40));

    cmt_reset();
    CHECK(!PRESS(THUMB_ENTER, 10, 2, 0));
    notifier_on_mouse_activity(0);
    CHECK(!PRESS(CAPS_WORD_TOGGLE, 4, 4, 30));
    CHECK(!RELEASE(THUMB_ENTER, 10, 2, 40));
    LOG_EQUAL("MOD+0x20", "MOD+0x02", "MOD-0x20");
    CHECK(cmt_chord_count == 0);
}

static void test_reset_pending_and_chord(void) {
    cmt_reset();
    CHECK(!PRESS(EDGE_MAX, 0, 0, 0));
    custom_mod_tap_reset();
    CHECK(fake_mods == 0);
    CHECK(!RELEASE(KC_A, 0, 0, 1));
    CHECK(!RELEASE(EDGE_MAX, 0, 0, 2)); // stale, unchanged keycode
    LOG_EQUAL("MOD+0x01", "MOD-0x01");
    no_custom_mods();
    CHECK(PRESS(KC_A, 0, 0, 3));

    cmt_reset();
    CHECK(!PRESS(THUMB_ENTER, 10, 2, 0));
    CHECK(!PRESS(CAPS_WORD_TOGGLE, 4, 4, 30));
    CHECK(fake_caps_lock);
    clear_all_options(0, NULL); // Leader+Space escape hatch
    CHECK(!fake_caps_lock && fake_mods == 0 && caps_word_off_count == 2);
    CHECK(!RELEASE(KC_S, 10, 2, 31));
    CHECK(!RELEASE(KC_A, 4, 4, 32));
    LOG_EQUAL("MOD+0x20", "MOD-0x20", "TAPCODE 0x39", "TAPCODE 0x39");
    no_custom_mods();
}

static void test_term_release_and_partner_wrap(void) {
    cmt_reset();
    fake_now = 0xFFF0;
    CHECK(!PRESS(EDGE_ALT, 0, 0, 0));
    CHECK(!RELEASE(EDGE_ALT, 0, 0, TAPPING_TERM - 1));
    LOG_EQUAL("TAP:vim_command");
    cmt_log_clear();
    CHECK(!PRESS(EDGE_ALT, 0, 0, 0));
    CHECK(!RELEASE(EDGE_ALT, 0, 0, TAPPING_TERM));
    LOG_EQUAL("MOD+0x04", "MOD-0x04");

    for (unsigned dt = 0; dt <= 1; dt++) {
        cmt_reset();
        fake_now = 0xFFFF;
        CHECK(!PRESS(EDGE_ONE, 0, 0, 0));
        CHECK(!RELEASE(EDGE_ONE, 0, 0, dt));
        CHECK(cmt_tap_count == (dt == 0));
        cmt_log_clear();
        CHECK(!PRESS(EDGE_ONE, 0, 0, 0));
        CHECK(PRESS(KC_A, 0, 1, dt));
        if (dt == 0) LOG_EQUAL("TAP:ctrl_k", "KEY 0x0004 down");
        else LOG_EQUAL("MOD+0x04", "KEY 0x0004 down");
    }

    for (uint32_t dt = 65534; dt <= 65536; dt++) {
        cmt_reset();
        fake_now = 0xFFFF;
        CHECK(!PRESS(EDGE_MAX_PARTNER, 0, 0, 0));
        CHECK(!RELEASE(EDGE_MAX_PARTNER, 0, 0, dt));
        if (dt == 65534) LOG_EQUAL("TAP:vim_command");
        else LOG_EQUAL("MOD+0x04", "MOD-0x04");
    }
}

static void test_term_scan_wrap(void) {
    cmt_reset();
    fake_now = 0xFFFF;
    CHECK(!PRESS(EDGE_ONE, 0, 0, 0));
    cmt_scan(0);
    LOG_EMPTY();
    cmt_scan(1);
    LOG_EQUAL("MOD+0x04");

    for (uint32_t step = 1; step <= 2; step++) {
        cmt_reset();
        fake_now = 0xFFFFFFF0; // wrap both time widths
        CHECK(!PRESS(EDGE_MAX_PARTNER, 0, 0, 0));
        cmt_scan(65534);
        LOG_EMPTY();
        cmt_scan(step); // exact deadline / jumped over it and the 16-bit epoch
        LOG_EQUAL("MOD+0x04");
        CHECK(!RELEASE(EDGE_MAX_PARTNER, 0, 0, 1));
        LOG_EQUAL("MOD+0x04", "MOD-0x04");
    }
}

static void test_two_plain_modifier_positions(void) {
    cmt_reset();
    CHECK(PRESS(KC_LALT, 0, 0, 0));
    CHECK(PRESS(KC_LALT, 0, 1, 1));
    CHECK(!PRESS(EDGE_ALT, 0, 2, 2));
    cmt_scan(TAPPING_TERM + 2);
    CHECK(!RELEASE(KC_LALT, 0, 0, 1));
    CHECK(!RELEASE(EDGE_ALT, 0, 2, 2));
    CHECK(fake_mods == MOD_BIT(KC_LALT));
    CHECK(RELEASE(KC_LALT, 0, 1, 3));
    CHECK(fake_mods == 0);

    // Press-time physical modifier is pinned even if the release lookup changes.
    cmt_reset();
    CHECK(PRESS(KC_LALT, 0, 0, 0));
    CHECK(!PRESS(EDGE_ALT, 0, 2, 1));
    cmt_scan(TAPPING_TERM + 1);
    CHECK(!RELEASE(KC_A, 0, 0, 1));
    CHECK(!RELEASE(EDGE_ALT, 0, 2, 2));
    CHECK(fake_mods == 0 && cmt_physical_mods == 0);
}

static void test_plain_modifier_remap(void) {
    cmt_reset();
    fake_swap_lalt_lgui = true;
    CHECK(PRESS(KC_LGUI, 0, 0, 0)); // QMK registers left Alt, not GUI
    CHECK(!PRESS(EDGE_ALT, 0, 2, 1));
    cmt_scan(TAPPING_TERM + 1);
    CHECK(!RELEASE(KC_LGUI, 0, 0, 1));
    CHECK(fake_mods == MOD_BIT(KC_LALT));
    CHECK(!RELEASE(EDGE_ALT, 0, 2, 2));
    CHECK(fake_mods == 0);
}

static void test_record_event_namespaces(void) {
    cmt_reset();
    CHECK(!PRESS(EDGE_MAX, 0, 0, 0));
    keyrecord_t event = {.event = {.key = {0, 0}, .type = COMBO_EVENT, .time = fake_now + 1}};
    CHECK(custom_mod_tap_process(KC_A, &event)); // synthetic release, unrelated matrix position
    CHECK(fake_mods == MOD_BIT(KC_LCTL));
    event.event.type = TICK_EVENT;
    CHECK(custom_mod_tap_process(KC_NO, &event));
    CHECK(fake_mods == MOD_BIT(KC_LCTL));
    event.event.key.row = KEYLOC_ENCODER_CW;
    event.event.type = ENCODER_CW_EVENT;
    event.event.pressed = true;
    fake_now++;
    CHECK(custom_mod_tap_process(KC_A, &event));
    event.event.pressed = false;
    CHECK(custom_mod_tap_process(KC_A, &event));
    CHECK(!RELEASE(EDGE_MAX, 0, 0, 1));
    LOG_EQUAL("MOD+0x01", "MOD-0x01"); // encoder press held it; no tap
}

// The generic Shift rules, on keys that did NOT opt into the Caps escape.
static void test_caps_off_preserves_already_held_shift(void) {
    cmt_reset();
    CHECK(PRESS(KC_LSFT, 0, 0, 0));
    fake_caps_lock = true;
    CHECK(!PRESS(EDGE_LSHIFT, 4, 4, 1));
    cmt_scan(TAPPING_TERM + 1);
    LOG_EQUAL("KEY 0x00E1 down", "MOD+0x02"); // hold commit: Caps Lock is left alone
    CHECK(!RELEASE(EDGE_LSHIFT, 4, 4, 1)); // custom Shift used alone: Caps Lock off; its bit stays with the plain Shift
    CHECK(cmt_mods_at_tapcode == 0 && !fake_caps_lock && fake_mods == MOD_BIT(KC_LSFT));
    LOG_EQUAL("KEY 0x00E1 down", "MOD+0x02", "TAPCODE 0x39");
    CHECK(RELEASE(KC_LSFT, 0, 0, 2)); // left Shift alone as well: the same request, not a second toggle
    LOG_EQUAL("KEY 0x00E1 down", "MOD+0x02", "TAPCODE 0x39", "KEY 0x00E1 up");
    CHECK(fake_mods == 0);
}

static void test_caps_off_masks_weak_shift(void) {
    cmt_reset();
    CHECK(!PRESS(EDGE_LSHIFT, 4, 4, 0));
    // Caps Word can leave weak Shift in the report on a scan or mouse callback;
    // unlike a regular key press, those paths don't run action_exec().
    fake_weak_mods = MOD_BIT(KC_LSFT);
    fake_caps_lock = true;
    cmt_scan(TAPPING_TERM);
    CHECK(!RELEASE(EDGE_LSHIFT, 4, 4, 1));
    CHECK(cmt_mods_at_tapcode == 0 && !fake_caps_lock); // no weak Shift on the Caps tap
    CHECK(fake_weak_mods == MOD_BIT(KC_LSFT) && fake_mods == 0);
}

static void test_caps_word_callback_keeps_other_holds(void) {
    cmt_reset();
    CHECK(!PRESS(EDGE_MAX, 0, 0, 0)); // eager Ctrl; next press commits its hold
    CHECK(!PRESS(EDGE_CAPS_WORD, 0, 1, 1));
    CHECK(!RELEASE(EDGE_CAPS_WORD, 0, 1, 2));
    CHECK(fake_mods == MOD_BIT(KC_LCTL)); // Caps Word must not strand its reference
    CHECK(!RELEASE(EDGE_MAX, 0, 0, 3));
    CHECK(fake_mods == 0);
    no_custom_mods();
}

static void test_oneshot_caps_off_and_reset(void) {
    cmt_reset();
    fake_caps_lock = true;
    fake_oneshot_mods = MOD_BIT(KC_LSFT) | MOD_BIT(KC_LCTL);
    CHECK(PRESS(KC_RSFT, 0, 0, 0));
    CHECK(RELEASE(KC_RSFT, 0, 0, 1));
    CHECK(cmt_mods_at_tapcode == 0); // no shifted Caps or consumed next-key modifiers
    CHECK(fake_oneshot_mods == (MOD_BIT(KC_LSFT) | MOD_BIT(KC_LCTL)));
    CHECK(!fake_caps_lock);

    cmt_log_clear();
    fake_oneshot_mods = MOD_BIT(KC_LCTL);
    fake_locked_mods = MOD_BIT(KC_RALT);
    clear_all_options(0, NULL); // LED already off; the reset itself must clear one-shots
    CHECK(fake_oneshot_mods == 0);
    CHECK(fake_locked_mods == 0 && fake_mods == 0);
    LOG_EMPTY(); // no Caps tap needed
}

// ---------------------------------------------------------------------------
// Caps Lock escape at the PRESS of either thumb (operator rule, 2026-12-03),
// through the physical-press observer.
// ---------------------------------------------------------------------------
static void test_caps_lock_on_thumb_rules(void) {
    // Right thumb (no hold-on-press, retro tap in this fixture): tapped under
    // Caps Lock it is an ordinary Enter, and Caps Lock and Caps Word stay on.
    cmt_reset();
    fake_caps_lock = fake_caps_word = fake_defer_led = true;
    OBSERVE(THUMB_ENTER, 10, 2, 0);
    LOG_EMPTY(); // nothing at the press: the Shift may still be used with a key
    CHECK(!PRESS(THUMB_ENTER, 10, 2, 0));
    OBSERVE_UP(THUMB_ENTER, 10, 2, 50);
    CHECK(!RELEASE(THUMB_ENTER, 10, 2, 50));
    LOG_EQUAL("MOD+0x20", "MOD-0x20", "TAPCODE 0x28");
    CHECK(cmt_mods_at_tapcode == 0 && fake_caps_lock && fake_caps_word && fake_mods == 0);
    // Held alone past its term with Caps Lock on at the press: everything off,
    // and the retro tap this key would otherwise give is suppressed.
    cmt_reset();
    fake_caps_lock = fake_caps_word = fake_defer_led = true;
    OBSERVE(THUMB_ENTER, 10, 2, 0);
    CHECK(!PRESS(THUMB_ENTER, 10, 2, 0));
    cmt_scan(300);
    OBSERVE_UP(THUMB_ENTER, 10, 2, 10);
    CHECK(!RELEASE(THUMB_ENTER, 10, 2, 10));
    LOG_EQUAL("MOD+0x20", "MOD-0x20", "TAPCODE 0x39");
    CHECK(cmt_mods_at_tapcode == 0 && fake_caps_lock && caps_word_off_count == 1 && fake_mods == 0); // tapped once; the stale LED is not believed
    // The same isolated hold with Caps Lock OFF at the press is the retro tap.
    cmt_reset();
    CHECK(!PRESS(THUMB_ENTER, 10, 2, 0));
    cmt_scan(300);
    CHECK(!RELEASE(THUMB_ENTER, 10, 2, 10));
    LOG_EQUAL("MOD+0x20", "MOD-0x20", "TAPCODE 0x28");
    // Left thumb tapped under Caps Lock: everything off, no Caps Word toggle.
    cmt_reset();
    fake_caps_lock = fake_caps_word = fake_defer_led = true;
    OBSERVE(CAPS_WORD_TOGGLE, 4, 4, 0);
    LOG_EMPTY();
    CHECK(!PRESS(CAPS_WORD_TOGGLE, 4, 4, 0));
    OBSERVE_UP(CAPS_WORD_TOGGLE, 4, 4, 50);
    CHECK(!RELEASE(CAPS_WORD_TOGGLE, 4, 4, 50));
    LOG_EQUAL("MOD+0x02", "MOD-0x02", "TAPCODE 0x39");
    CHECK(cmt_tap_count == 0 && cmt_mods_at_tapcode == 0 && fake_caps_lock && caps_word_off_count == 1 && fake_mods == 0); // tapped once; the stale LED is not believed
    // Left thumb held with a key: untouched, however long the hold.
    cmt_reset();
    fake_caps_lock = fake_caps_word = true;
    OBSERVE(CAPS_WORD_TOGGLE, 4, 4, 0);
    CHECK(!PRESS(CAPS_WORD_TOGGLE, 4, 4, 0));
    CHECK(PRESS(KC_A, 9, 9, 30));
    CHECK(fake_mods == MOD_BIT(KC_LSFT)); // shifted
    CHECK(RELEASE(KC_A, 9, 9, 40));
    cmt_scan(300);
    OBSERVE_UP(CAPS_WORD_TOGGLE, 4, 4, 10);
    CHECK(!RELEASE(CAPS_WORD_TOGGLE, 4, 4, 10));
    LOG_EQUAL("MOD+0x02", "KEY 0x0004 down", "KEY 0x0004 up", "MOD-0x02");
    CHECK(fake_caps_lock && fake_caps_word && fake_mods == 0);
    // …and with a click: untouched too.
    cmt_reset();
    fake_caps_lock = true;
    OBSERVE(CAPS_WORD_TOGGLE, 4, 4, 0);
    CHECK(!PRESS(CAPS_WORD_TOGGLE, 4, 4, 0));
    notifier_on_mouse_activity(0);
    CHECK(!RELEASE(CAPS_WORD_TOGGLE, 4, 4, 40));
    LOG_EQUAL("MOD+0x02", "MOD-0x02");
    CHECK(fake_caps_lock);
    // Left thumb held alone: everything off.
    cmt_reset();
    fake_caps_lock = fake_caps_word = true;
    OBSERVE(CAPS_WORD_TOGGLE, 4, 4, 0);
    CHECK(!PRESS(CAPS_WORD_TOGGLE, 4, 4, 0));
    cmt_scan(300);
    CHECK(!RELEASE(CAPS_WORD_TOGGLE, 4, 4, 10));
    LOG_EQUAL("MOD+0x02", "MOD-0x02", "TAPCODE 0x39");
    CHECK(!fake_caps_lock && !fake_caps_word && cmt_tap_count == 0);
    // Both thumbs under Caps Lock, inside the window: the real chord handler
    // turns Caps Lock off — no Enter, no toggle.
    cmt_reset();
    fake_caps_lock = fake_caps_word = true;
    OBSERVE(THUMB_ENTER, 10, 2, 0);
    CHECK(!PRESS(THUMB_ENTER, 10, 2, 0));
    OBSERVE(CAPS_WORD_TOGGLE, 4, 4, 40);
    CHECK(!PRESS(CAPS_WORD_TOGGLE, 4, 4, 40));
    OBSERVE_UP(CAPS_WORD_TOGGLE, 4, 4, 100);
    CHECK(!RELEASE(CAPS_WORD_TOGGLE, 4, 4, 100));
    OBSERVE_UP(THUMB_ENTER, 10, 2, 110);
    CHECK(!RELEASE(THUMB_ENTER, 10, 2, 110));
    LOG_EQUAL("MOD+0x20", "MOD-0x20", "TAPCODE 0x39");
    CHECK(cmt_chord_count == 1 && cmt_tap_count == 0 && !fake_caps_lock && !fake_caps_word && fake_mods == 0);
    // Caps Lock off: both thumbs exactly as before — Enter, and the Caps Word toggle.
    cmt_reset();
    fake_caps_word = true;
    OBSERVE(THUMB_ENTER, 10, 2, 0);
    CHECK(!PRESS(THUMB_ENTER, 10, 2, 0));
    OBSERVE_UP(THUMB_ENTER, 10, 2, 50);
    CHECK(!RELEASE(THUMB_ENTER, 10, 2, 50));
    OBSERVE(CAPS_WORD_TOGGLE, 4, 4, 60);
    CHECK(!PRESS(CAPS_WORD_TOGGLE, 4, 4, 60));
    OBSERVE_UP(CAPS_WORD_TOGGLE, 4, 4, 100);
    CHECK(!RELEASE(CAPS_WORD_TOGGLE, 4, 4, 100));
    LOG_EQUAL("MOD+0x20", "MOD-0x20", "TAPCODE 0x28", "MOD+0x02", "MOD-0x02", "TAP:tab_extract_combine");
    CHECK(cmt_tap_count == 1);
}

static void test_caps_lock_state_is_pinned_at_the_press(void) {
    // Through the real hook and routing. QMK holds a left-thumb press back
    // behind a tap-hold key; a tap that met Caps Lock at its press is still
    // "everything off, no Caps Word toggle" when routed late — even if Caps
    // Lock went off by other means in the meantime.
    cmt_reset();
    fake_caps_lock = fake_caps_word = true;
    PHYS(CAPS_WORD_TOGGLE, 4, 4, 0);
    LOG_EMPTY();
    fake_caps_lock = false; // the host turned Caps Lock off meanwhile
    CHECK(!ROUTE_LATE(CAPS_WORD_TOGGLE, 4, 4, 0, 100));
    CHECK(!ROUTE_LATE_UP(CAPS_WORD_TOGGLE, 4, 4, 120, 120));
    LOG_EQUAL("MOD+0x02", "MOD-0x02"); // the toggle is swallowed; nothing left to turn off
    CHECK(cmt_tap_count == 0 && !fake_caps_word && fake_mods == 0);
    // A right-thumb tap routed late is still an Enter; the same press released
    // after its term is the way out instead.
    cmt_reset();
    fake_caps_lock = fake_defer_led = true;
    PHYS(THUMB_ENTER, 10, 2, 0);
    CHECK(!ROUTE_LATE(THUMB_ENTER, 10, 2, 0, 100));
    CHECK(!ROUTE_LATE_UP(THUMB_ENTER, 10, 2, 120, 120));
    LOG_EQUAL("MOD+0x20", "MOD-0x20", "TAPCODE 0x28");
    CHECK(fake_caps_lock && fake_mods == 0);
    // The same press, released after its term, is the way out instead.
    cmt_reset();
    fake_caps_lock = fake_caps_word = true;
    PHYS(THUMB_ENTER, 10, 2, 0);
    CHECK(!ROUTE_LATE(THUMB_ENTER, 10, 2, 0, 100));
    CHECK(!ROUTE_LATE_UP(THUMB_ENTER, 10, 2, 200, 200));
    LOG_EQUAL("MOD+0x20", "MOD-0x20", "TAPCODE 0x39");
    CHECK(!fake_caps_lock && !fake_caps_word && fake_mods == 0);
    // Rapid repeats while deliveries are queued: each press is judged by the
    // Caps Lock state at ITS OWN press — and until the first release is
    // routed, Caps Lock is still on.
    cmt_reset();
    fake_caps_lock = fake_caps_word = true;
    PHYS(CAPS_WORD_TOGGLE, 4, 4, 0);  // press #1 at 0: Caps Lock on → escapes
    PHYS(CAPS_WORD_TOGGLE, 4, 4, 50); // press #2 at 50: Caps Lock still on → escapes too
    CHECK(!ROUTE_LATE(CAPS_WORD_TOGGLE, 4, 4, 0, 90));
    CHECK(!ROUTE_LATE_UP(CAPS_WORD_TOGGLE, 4, 4, 30, 91));
    CHECK(!ROUTE_LATE(CAPS_WORD_TOGGLE, 4, 4, 50, 92));
    CHECK(!ROUTE_LATE_UP(CAPS_WORD_TOGGLE, 4, 4, 80, 93));
    LOG_EQUAL("MOD+0x02", "MOD-0x02", "TAPCODE 0x39", "MOD+0x02", "MOD-0x02");
    CHECK(cmt_tap_count == 0 && !fake_caps_lock && !fake_caps_word);
    // At capacity (no slot to track the press): the right thumb taps
    // naturally; the left thumb still escapes instead of toggling.
    cmt_reset();
    fake_caps_lock = fake_caps_word = true;
    fill_slots(8);
    cmt_log_clear();
    OBSERVE(THUMB_ENTER, 10, 2, 10);
    CHECK(!PRESS(THUMB_ENTER, 10, 2, 10));
    CHECK(!RELEASE(THUMB_ENTER, 10, 2, 20));
    LOG_EQUAL("TAPCODE 0x28");
    CHECK(fake_caps_lock && fake_caps_word);
    cmt_reset();
    fake_caps_lock = fake_caps_word = true;
    fill_slots(8);
    cmt_log_clear();
    OBSERVE(CAPS_WORD_TOGGLE, 4, 4, 10);
    CHECK(!PRESS(CAPS_WORD_TOGGLE, 4, 4, 10));
    CHECK(!RELEASE(CAPS_WORD_TOGGLE, 4, 4, 20));
    LOG_EQUAL("TAPCODE 0x39");
    CHECK(cmt_tap_count == 0 && !fake_caps_lock && !fake_caps_word);
    // The escape hatch while a left-thumb press is still queued: the reset
    // must not let it surface as a Caps Word toggle when QMK finally routes it.
    cmt_reset();
    fake_caps_lock = fake_caps_word = true;
    PHYS(CAPS_WORD_TOGGLE, 4, 4, 0);
    clear_all_options(0, NULL);
    CHECK(!fake_caps_lock && !fake_caps_word);
    CHECK(!ROUTE_LATE(CAPS_WORD_TOGGLE, 4, 4, 0, 60));
    CHECK(!ROUTE_LATE_UP(CAPS_WORD_TOGGLE, 4, 4, 70, 71));
    LOG_EQUAL("TAPCODE 0x39", "MOD+0x02", "MOD-0x02"); // swallowed; nothing left to turn off
    CHECK(cmt_tap_count == 0 && !fake_caps_word && fake_mods == 0);
    // A press QMK loses (observed, never routed) must not hand its identity
    // over to a later press at the same position: only the timestamp tells
    // them apart, and the later one met Caps Lock.
    cmt_reset();
    OBSERVE(CAPS_WORD_TOGGLE, 4, 4, 0); // Caps Lock off: an ordinary press… never routed
    fake_caps_lock = true;
    OBSERVE(CAPS_WORD_TOGGLE, 4, 4, 50); // …then one that met Caps Lock, same position
    CHECK(!ROUTE_LATE(CAPS_WORD_TOGGLE, 4, 4, 50, 60));
    CHECK(!ROUTE_LATE_UP(CAPS_WORD_TOGGLE, 4, 4, 80, 61));
    LOG_EQUAL("MOD+0x02", "MOD-0x02", "TAPCODE 0x39");
    CHECK(cmt_tap_count == 0 && !fake_caps_lock && fake_mods == 0);
}

static void test_plain_shift_alone_turns_caps_off(void) {
    cmt_reset();
    fake_caps_lock = fake_defer_led = true;
    CHECK(PRESS(KC_LSFT, 0, 0, 0));
    LOG_EQUAL("KEY 0x00E1 down"); // nothing at the press: the Shift may still be used with a key
    CHECK(RELEASE(KC_LSFT, 0, 0, 80));
    LOG_EQUAL("KEY 0x00E1 down", "TAPCODE 0x39", "KEY 0x00E1 up");
    CHECK(cmt_mods_at_tapcode == 0 && fake_mods == 0);

    // Both plain Shifts held together, host LED still stale: one toggle, not two.
    cmt_reset();
    fake_caps_lock = fake_defer_led = true;
    CHECK(PRESS(KC_LSFT, 0, 0, 0));
    CHECK(PRESS(KC_RSFT, 0, 1, 10));
    CHECK(RELEASE(KC_LSFT, 0, 0, 20));
    CHECK(RELEASE(KC_RSFT, 0, 1, 30));
    LOG_EQUAL("KEY 0x00E1 down", "KEY 0x00E5 down", "TAPCODE 0x39", "KEY 0x00E1 up", "KEY 0x00E5 up");
    // Our own tap is believed until the LED confirms it — and only for a
    // bounded time: a host that never reports it (lost tap) gets a retry.
    cmt_log_clear();
    fake_now += 170; // 155 ms after the tap at t=20
    CHECK(PRESS(KC_RSFT, 0, 1, 0));
    CHECK(RELEASE(KC_RSFT, 0, 1, 5));
    LOG_EQUAL("KEY 0x00E5 down", "TAPCODE 0x39", "KEY 0x00E5 up");
}

static void test_shift_with_real_key_keeps_caps_on(void) {
    // Plain Shift + a letter (Shift+5 has the same shape): Caps Lock stays on.
    cmt_reset();
    fake_caps_lock = true;
    CHECK(PRESS(KC_LSFT, 0, 0, 0));
    CHECK(PRESS(KC_A, 1, 1, 10));
    CHECK(RELEASE(KC_A, 1, 1, 20));
    CHECK(RELEASE(KC_LSFT, 0, 0, 30));
    LOG_EQUAL("KEY 0x00E1 down", "KEY 0x0004 down", "KEY 0x0004 up", "KEY 0x00E1 up");
    CHECK(fake_caps_lock && fake_mods == 0);
    // A real key the keymap itself consumes (Vim mode) still counts: it is
    // noted before that veto, though the hold-on-press logic never sees it.
    cmt_reset();
    fake_caps_lock = veto_press = true;
    CHECK(PRESS(KC_LSFT, 0, 0, 0));
    keyrecord_t key = {.event = {.key = {1, 1}, .type = KEY_EVENT, .time = fake_now, .pressed = true}};
    CHECK(!process_record_user(KC_A, &key));
    veto_press = false;
    CHECK(RELEASE(KC_LSFT, 0, 0, 30));
    LOG_EQUAL("KEY 0x00E1 down", "KEY 0x00E1 up");
    CHECK(fake_caps_lock);
    // A custom hold-on-press Shift: the letter commits the hold and is shifted.
    cmt_reset();
    fake_caps_lock = true;
    CHECK(!PRESS(EDGE_LSHIFT, 4, 4, 0));
    CHECK(PRESS(KC_A, 1, 1, 50));
    CHECK(RELEASE(KC_A, 1, 1, 60));
    CHECK(!RELEASE(EDGE_LSHIFT, 4, 4, 70));
    LOG_EQUAL("MOD+0x02", "KEY 0x0004 down", "KEY 0x0004 up", "MOD-0x02");
    CHECK(fake_caps_lock && fake_mods == 0);
    // A custom key TAPPED under a plain Shift is a real key too (Shift+Enter).
    cmt_reset();
    fake_caps_lock = true;
    CHECK(PRESS(KC_LSFT, 0, 0, 0));
    CHECK(!PRESS(EDGE_ENTER, 10, 2, 10));
    CHECK(!RELEASE(EDGE_ENTER, 10, 2, 20));
    cmt_log_clear();
    CHECK(RELEASE(KC_LSFT, 0, 0, 30));
    LOG_EQUAL("KEY 0x00E1 up");
    CHECK(fake_caps_lock);
    // Modifier presses are not "another key": Shift+Ctrl, then released, is still alone.
    cmt_reset();
    fake_caps_lock = true;
    CHECK(PRESS(KC_LSFT, 0, 0, 0));
    CHECK(PRESS(KC_LCTL, 0, 1, 10));
    CHECK(RELEASE(KC_LCTL, 0, 1, 20));
    CHECK(RELEASE(KC_LSFT, 0, 0, 30));
    LOG_EQUAL("KEY 0x00E1 down", "KEY 0x00E0 down", "KEY 0x00E0 up", "TAPCODE 0x39", "KEY 0x00E1 up");
    CHECK(!fake_caps_lock && fake_mods == 0);
    // Host mouse activity while a Shift is down (Shift+click): left alone.
    cmt_reset();
    fake_caps_lock = true;
    CHECK(PRESS(KC_LSFT, 0, 0, 0));
    notifier_on_mouse_activity(0);
    CHECK(RELEASE(KC_LSFT, 0, 0, 30));
    LOG_EQUAL("KEY 0x00E1 down", "KEY 0x00E1 up");
    CHECK(fake_caps_lock);
    // A custom Shift held in isolation turns Caps Lock off at its release;
    // a quick tap of the same kind of key (Enter) is not a Shift use at all.
    cmt_reset();
    fake_caps_lock = true;
    CHECK(!PRESS(EDGE_ENTER, 10, 2, 0));
    CHECK(!RELEASE(EDGE_ENTER, 10, 2, 20));
    CHECK(fake_caps_lock);
    CHECK(!PRESS(EDGE_LSHIFT, 4, 4, 0));
    cmt_scan(300);
    CHECK(fake_caps_lock);
    CHECK(!RELEASE(EDGE_LSHIFT, 4, 4, 10)); // held alone: Caps Lock off
    CHECK(!fake_caps_lock && fake_mods == 0);
    no_custom_mods();
}

static void test_caps_intent_survives_led_latency(void) { // review #14
    cmt_reset();
    fake_caps_lock = fake_defer_led = true;
    CHECK(PRESS(KC_LSFT, 0, 0, 0));
    CHECK(PRESS(KC_RSFT, 0, 1, 1));
    LOG_EQUAL("KEY 0x00E1 down", "KEY 0x00E5 down"); // no Caps tap at a press
    CHECK(RELEASE(KC_LSFT, 0, 0, 2));
    CHECK(RELEASE(KC_RSFT, 0, 1, 3));
    LOG_EQUAL("KEY 0x00E1 down", "KEY 0x00E5 down", "TAPCODE 0x39", "KEY 0x00E1 up", "KEY 0x00E5 up");
    // A deliberate toggle right after our off is a real toggle (back on)…
    CHECK(!PRESS(CAPS_WORD_TOGGLE, 4, 4, 20));
    CHECK(!PRESS(THUMB_ENTER, 10, 2, 21));
    CHECK(!RELEASE(THUMB_ENTER, 10, 2, 22));
    CHECK(!RELEASE(CAPS_WORD_TOGGLE, 4, 4, 23));
    // …and a Shift used alone right after that turns it off again: no stale belief.
    CHECK(PRESS(KC_LSFT, 0, 0, 100));
    CHECK(RELEASE(KC_LSFT, 0, 0, 110));
    LOG_EQUAL("KEY 0x00E1 down", "KEY 0x00E5 down", "TAPCODE 0x39", "KEY 0x00E1 up", "KEY 0x00E5 up", "MOD+0x02", "MOD-0x02", "TAPCODE 0x39", "KEY 0x00E1 down", "TAPCODE 0x39", "KEY 0x00E1 up");
    // A host Caps press we see is folded into the belief as well.
    cmt_reset();
    fake_caps_lock = fake_defer_led = true;
    CHECK(PRESS(KC_CAPS, 1, 1, 0)); // host turns Caps Lock OFF; LED report deferred
    CHECK(RELEASE(KC_CAPS, 1, 1, 10));
    CHECK(PRESS(KC_LSFT, 0, 0, 20));
    CHECK(RELEASE(KC_LSFT, 0, 0, 30));
    LOG_EQUAL("KEY 0x0039 down", "KEY 0x0039 up", "KEY 0x00E1 down", "KEY 0x00E1 up"); // nothing to turn off
}

static void test_chord_toggles_caps_without_shift(void) { // review #13
    cmt_reset();
    CHECK(PRESS(KC_LSFT, 0, 0, 0));
    CHECK(!PRESS(CAPS_WORD_TOGGLE, 4, 4, 1));
    CHECK(!PRESS(THUMB_ENTER, 10, 2, 2));
    CHECK(cmt_chord_count == 1 && caps_word_off_count == 1);
    CHECK(cmt_mods_at_tapcode == 0); // the physical Shift is masked around the chord's tap
    CHECK(fake_caps_lock && fake_mods == MOD_BIT(KC_LSFT));
    // The chord was real key activity: the plain Shift's release changes nothing.
    cmt_log_clear();
    CHECK(RELEASE(KC_LSFT, 0, 0, 3));
    LOG_EQUAL("KEY 0x00E1 up");
    CHECK(fake_caps_lock);
    CHECK(!RELEASE(KC_S, 10, 2, 4));
    CHECK(!RELEASE(KC_A, 4, 4, 5));
    LOG_EQUAL("KEY 0x00E1 up");
    no_custom_mods();
}

static void test_owned_release_beats_earlier_veto(void) { // review #18
    cmt_reset();
    keyrecord_t event = {.event = {.key = {0, 0}, .type = KEY_EVENT, .time = fake_now, .pressed = true}};
    CHECK(!process_record_user(EDGE_MAX, &event));
    CHECK(fake_mods == MOD_BIT(KC_LCTL));
    veto_release = true;
    event.event.pressed = false;
    CHECK(!process_record_user(KC_A, &event)); // changed lookup, and the early consumer vetoes releases
    CHECK(fake_mods == 0);
    no_custom_mods();
    // Unowned releases keep their place in the chain: the veto still applies to them.
    CHECK(!process_record_user(KC_A, &event));
    veto_release = false;
    event.event.key.row = 1;
    CHECK(process_record_user(KC_A, &event));
    // A plain Shift's release is owned the same way: its Caps Lock decision
    // is made before the veto, and QMK still gets the release afterwards.
    fake_caps_lock = veto_release = true;
    event.event = (keyevent_t){.key = {2, 2}, .type = KEY_EVENT, .time = fake_now, .pressed = true};
    CHECK(process_record_user(KC_LSFT, &event));
    event.event.pressed = false;
    CHECK(!process_record_user(KC_LSFT, &event));
    veto_release = false;
    CHECK(!fake_caps_lock);
}

static void test_early_hook_matches_dispatcher(void) {
    // Through the real routing: a plain Shift under a tapped custom key is
    // accompanied (Shift+Enter)…
    cmt_reset();
    fake_caps_lock = true;
    keyrecord_t key = {.event = {.key = {0, 0}, .type = KEY_EVENT, .time = fake_now, .pressed = true}};
    CHECK(process_record_user(KC_LSFT, &key));
    key.event = (keyevent_t){.key = {2, 10}, .type = KEY_EVENT, .time = fake_now, .pressed = true};
    CHECK(!process_record_user(EDGE_ENTER, &key));
    key.event.pressed = false;
    CHECK(!process_record_user(EDGE_ENTER, &key));
    key.event = (keyevent_t){.key = {0, 0}, .type = KEY_EVENT, .time = fake_now, .pressed = false};
    CHECK(process_record_user(KC_LSFT, &key));
    CHECK(fake_caps_lock);
    // …while a custom Shift held alone (its press is not a real key) turns
    // Caps Lock off at its release, exactly as through the dispatcher alone.
    cmt_log_clear();
    key.event = (keyevent_t){.key = {4, 4}, .type = KEY_EVENT, .time = fake_now, .pressed = true};
    CHECK(!process_record_user(EDGE_LSHIFT, &key));
    cmt_scan(300);
    key.event.pressed = false;
    CHECK(!process_record_user(EDGE_LSHIFT, &key));
    LOG_EQUAL("MOD+0x02", "MOD-0x02", "TAPCODE 0x39");
    CHECK(!fake_caps_lock && fake_mods == 0);
    no_custom_mods();
}

static void test_combo_keeps_independently_held_mod(void) { // review #16
    cmt_reset();
    CHECK(!PRESS(EDGE_MAX, 0, 0, 0)); // eager left Ctrl, committed by Ctrl+C's press
    CHECK(!PRESS(EDGE_COMBO, 0, 1, 1));
    cmt_log_clear();
    CHECK(!RELEASE(EDGE_COMBO, 0, 1, 2)); // real ctrl_c -> combo(KC_LCTL, KC_C)
    LOG_EQUAL("CODE+0x06", "CODE-0x06"); // Ctrl was already down: no transient release
    CHECK(fake_mods == MOD_BIT(KC_LCTL));
    CHECK(!RELEASE(EDGE_MAX, 0, 0, 3));
    CHECK(fake_mods == 0);
    cmt_log_clear();
    // A combo still adds — and then drops — exactly the modifiers nobody held,
    // at every arity, leaving the held ones live for the whole key tap.
    fake_mods = MOD_BIT(KC_LSFT);
    ctrl_c(0, NULL);
    LOG_EQUAL("MOD+0x01", "CODE+0x06", "CODE-0x06", "MOD-0x01");
    cmt_log_clear();
    combo_impl_3(KC_LALT, KC_LSFT, KC_C);
    LOG_EQUAL("MOD+0x04", "CODE+0x06", "CODE-0x06", "MOD-0x04");
    cmt_log_clear();
    combo_impl_4(KC_LCTL, KC_LALT, KC_LSFT, KC_C);
    LOG_EQUAL("MOD+0x05", "CODE+0x06", "CODE-0x06", "MOD-0x05");
    cmt_log_clear();
    combo_impl_5(KC_LCTL, KC_LALT, KC_LSFT, KC_LGUI, KC_C);
    LOG_EQUAL("MOD+0x0D", "CODE+0x06", "CODE-0x06", "MOD-0x0D");
    CHECK(fake_mods == MOD_BIT(KC_LSFT));
    cmt_log_clear();
    fake_mods = 0;
    combo(KC_LGUI, KC_C);
    LOG_EQUAL("MOD+0x08", "CODE+0x06", "CODE-0x06", "MOD-0x08");
    CHECK(fake_mods == 0);
}

// ---------------------------------------------------------------------------
// MOD_DISPATCH (utils/mods.c): held modifier → action, first match wins.
// ---------------------------------------------------------------------------

// Fake handlers record the call in order, with the keycode/record they were
// given and the modifiers they saw while running.
static void md_note(const char *tag, uint16_t keycode, keyrecord_t *record) {
    cmt_logf("MD:%s kc=0x%04X rec=%d mods=0x%02X", tag, keycode, record != NULL, get_mods());
}
static void md_shift(uint16_t kc, keyrecord_t *r) { md_note("shift", kc, r); }
static void md_alt(uint16_t kc, keyrecord_t *r) { md_note("alt", kc, r); }
static void md_ctrl_gui(uint16_t kc, keyrecord_t *r) { md_note("ctrl_gui", kc, r); }
static void md_default(uint16_t kc, keyrecord_t *r) { md_note("default", kc, r); }
#define MD_FN(n_) static void md_##n_(uint16_t kc, keyrecord_t *r) { md_note(#n_, kc, r); }
MD_FN(1)
MD_FN(2)
MD_FN(3)
MD_FN(4)
MD_FN(5)
MD_FN(6)
MD_FN(7)
MD_FN(8)

#define MD_TWO(kc_, rec_)          MOD_DISPATCH(kc_, rec_, MOD_MASK_SHIFT, md_shift, MOD_MASK_ALT, md_alt, md_default)
#define MD_TWO_REVERSED(kc_, rec_) MOD_DISPATCH(kc_, rec_, MOD_MASK_ALT, md_alt, MOD_MASK_SHIFT, md_shift, md_default)
#define MD_THREE(kc_, rec_)        MOD_DISPATCH(kc_, rec_, MOD_MASK_SHIFT, md_shift, (MOD_MASK_CTRL | MOD_MASK_GUI), md_ctrl_gui, MOD_MASK_ALT, md_alt, md_default)
#define MD_EIGHT(kc_, rec_)        MOD_DISPATCH(kc_, rec_, 0x01, md_1, 0x02, md_2, 0x04, md_3, 0x08, md_4, 0x10, md_5, 0x20, md_6, 0x40, md_7, 0x80, md_8, md_default)

static void test_mod_dispatch(void) {
    cmt_reset();
    keyrecord_t rec = { 0 };
    const uint16_t kc = TMUX_TAB_PREV; // any value: the handler must get it unchanged
    const uint8_t    lsft = MOD_BIT(KC_LSFT), lalt = MOD_BIT(KC_LALT);

    // Both held → first match wins: exactly one handler. Its mask's held
    // Shift is suspended while it runs (Alt, not in its mask, stays) and is
    // restored afterwards.
    fake_mods = lsft | lalt;
    MD_TWO(kc, &rec);
    LOG_EQUAL("MOD-0x02", "MD:shift kc=0x7E0D rec=1 mods=0x04", "MOD+0x02");
    CHECK(fake_mods == (lsft | lalt));
    // Only the second mask → its handler, with nothing of its own left held.
    cmt_log_clear();
    fake_mods = lalt;
    MD_TWO(kc, &rec);
    LOG_EQUAL("MOD-0x04", "MD:alt kc=0x7E0D rec=1 mods=0x00", "MOD+0x04");
    CHECK(fake_mods == lalt);
    // Nothing held → the default, which runs with the modifiers as they are.
    cmt_log_clear();
    fake_mods = 0;
    MD_TWO(kc, &rec);
    LOG_EQUAL("MD:default kc=0x7E0D rec=1 mods=0x00");
    cmt_log_clear();
    fake_mods = MOD_BIT(KC_LCTL);
    MD_TWO(kc, &rec);
    LOG_EQUAL("MD:default kc=0x7E0D rec=1 mods=0x01");
    CHECK(fake_mods == MOD_BIT(KC_LCTL));
    // A mask suspends exactly the bits held: right Shift alone, and Shift next
    // to an unrelated Ctrl that stays live inside the handler.
    cmt_log_clear();
    fake_mods = MOD_BIT(KC_RSFT);
    MD_TWO(kc, &rec);
    LOG_EQUAL("MOD-0x20", "MD:shift kc=0x7E0D rec=1 mods=0x00", "MOD+0x20");
    CHECK(fake_mods == MOD_BIT(KC_RSFT));
    cmt_log_clear();
    fake_mods = lsft | MOD_BIT(KC_LCTL);
    MD_TWO(kc, &rec);
    LOG_EQUAL("MOD-0x02", "MD:shift kc=0x7E0D rec=1 mods=0x01", "MOD+0x02");
    CHECK(fake_mods == (lsft | MOD_BIT(KC_LCTL)));
    // The order written decides, not the mask.
    cmt_log_clear();
    fake_mods = lsft | lalt;
    MD_TWO_REVERSED(kc, &rec);
    LOG_EQUAL("MOD-0x04", "MD:alt kc=0x7E0D rec=1 mods=0x02", "MOD+0x04");
    CHECK(fake_mods == (lsft | lalt));
    // Three pairs, one of them a composite mask: both of its groups go.
    cmt_log_clear();
    fake_mods = MOD_BIT(KC_LCTL) | MOD_BIT(KC_LGUI) | lalt;
    MD_THREE(kc, &rec);
    LOG_EQUAL("MOD-0x09", "MD:ctrl_gui kc=0x7E0D rec=1 mods=0x04", "MOD+0x09");
    CHECK(fake_mods == (MOD_BIT(KC_LCTL) | MOD_BIT(KC_LGUI) | lalt));
    cmt_log_clear();
    fake_mods = lalt;
    MD_THREE(kc, &rec);
    LOG_EQUAL("MOD-0x04", "MD:alt kc=0x7E0D rec=1 mods=0x00", "MOD+0x04");
    CHECK(fake_mods == lalt);
    // The bound: eight pairs, the last one reachable.
    cmt_log_clear();
    fake_mods = 0x80;
    MD_EIGHT(kc, &rec);
    LOG_EQUAL("MOD-0x80", "MD:8 kc=0x7E0D rec=1 mods=0x00", "MOD+0x80");
    CHECK(fake_mods == 0x80);
    cmt_log_clear();
    fake_mods = 0x10;
    MD_EIGHT(kc, &rec);
    LOG_EQUAL("MOD-0x10", "MD:5 kc=0x7E0D rec=1 mods=0x00", "MOD+0x10");
    CHECK(fake_mods == 0x10);
    cmt_log_clear();
    fake_mods = 0;
    MD_EIGHT(kc, &rec);
    LOG_EQUAL("MD:default kc=0x7E0D rec=1 mods=0x00");
    // The arguments reach the handler as given, NULL record included (the
    // leader bridge calls handlers as (0, NULL)).
    cmt_log_clear();
    MD_TWO(0, NULL);
    LOG_EQUAL("MD:default kc=0x0000 rec=0 mods=0x00");

    // The real tmux_win_prev, compiled verbatim from custom_keycodes.c: one
    // tmux action per press, chosen by the held modifier, the user's own
    // modifier untouched afterwards.
    cmt_log_clear();
    tmux_win_prev(0, NULL); // nothing held → last session
    LOG_EQUAL("MOD+0x01", "CODE+0x2C", "CODE-0x2C", "MOD-0x01", "MOD+0x02", "CODE+0x19", "CODE-0x19", "MOD-0x02");
    CHECK(fake_mods == 0);
    cmt_log_clear();
    fake_mods = MOD_BIT(KC_RSFT); // Shift → last pane, sent without that Shift
    tmux_win_prev(0, NULL);
    LOG_EQUAL("MOD-0x20", "MOD+0x01", "CODE+0x2C", "CODE-0x2C", "MOD-0x01", "CODE+0x19", "CODE-0x19", "MOD+0x20");
    CHECK(fake_mods == MOD_BIT(KC_RSFT));
    cmt_log_clear();
    fake_mods = lalt; // Alt → last window
    tmux_win_prev(0, NULL);
    LOG_EQUAL("MOD-0x04", "MOD+0x01", "CODE+0x2C", "CODE-0x2C", "MOD-0x01", "MOD+0x01", "CODE+0x19", "CODE-0x19", "MOD-0x01", "MOD+0x04");
    CHECK(fake_mods == lalt);
    cmt_log_clear();
    fake_mods = MOD_BIT(KC_RSFT) | lalt; // both → Shift's action, once
    tmux_win_prev(0, NULL);
    LOG_EQUAL("MOD-0x20", "MOD+0x01", "CODE+0x2C", "CODE-0x2C", "MOD-0x01", "CODE+0x19", "CODE-0x19", "MOD+0x20");
    CHECK(fake_mods == (MOD_BIT(KC_RSFT) | lalt));
    fake_mods = 0;
}

// ---------------------------------------------------------------------------
// #15: a native tap-hold press is observed at its PHYSICAL time, before QMK's
// tapping machinery delivers it.
// ---------------------------------------------------------------------------
static void test_buffered_partner_is_settled_at_its_press(void) {
    const uint16_t bspc = RGUI_T(KC_BSPC);
    // .hold_on_press = CMT_OFF: Alt tapped at t=10, before the partner, with
    // no Alt on it. The scan at t=200 has nothing left to commit; the partner's
    // late delivery repeats nothing.
    cmt_reset();
    CHECK(!PRESS(EDGE_ALT, 0, 0, 0));
    OBSERVE(bspc, 1, 0, 10); // QMK makes it tapping_key and may hold it for 350 ms
    LOG_EQUAL("TAP:vim_command");
    CHECK(cmt_mods_at_tap == 0 && cmt_last_tap_record.event.time == fake_now + 10 && cmt_last_tap_record.event.pressed == false);
    cmt_scan(190);
    LOG_EQUAL("TAP:vim_command");
    CHECK(DELIVER_LATE(bspc, 1, 0, 10, 210)); // settled as a tap at t=210, event time 10
    LOG_EQUAL("TAP:vim_command", "KEY 0x382A down");
    CHECK(fake_mods == 0);
    CHECK(!RELEASE(EDGE_ALT, 0, 0, 10)); // the physical release is consumed
    LOG_EQUAL("TAP:vim_command", "KEY 0x382A down");
    // Hold-on-press ON (lazy Alt): the hold is committed at the physical
    // partner press, once; the modifier precedes the partner.
    cmt_reset();
    CHECK(!PRESS(EDGE_CAPS_WORD, 0, 1, 0));
    OBSERVE(bspc, 1, 0, 10);
    LOG_EQUAL("MOD+0x04");
    cmt_scan(190);
    CHECK(DELIVER_LATE(bspc, 1, 0, 10, 210));
    LOG_EQUAL("MOD+0x04", "KEY 0x382A down");
    CHECK(fake_mods == MOD_BIT(KC_LALT));
    CHECK(!RELEASE(EDGE_CAPS_WORD, 0, 1, 230));
    LOG_EQUAL("MOD+0x04", "KEY 0x382A down", "MOD-0x04");
    CHECK(cmt_tap_count == 0 && fake_mods == 0); // nothing tapped in this scenario (each scenario resets the counter)
    // Retro tap: a partner seen inside the term makes the release a hold only,
    // before or after the scan committed the hold.
    for (unsigned scanned = 0; scanned < 2; scanned++) {
        cmt_reset();
        CHECK(!PRESS(EDGE_RETRO, 2, 0, 0));
        if (scanned) cmt_scan(200); // "MOD+0x40"
        OBSERVE(KC_A, 1, 1, scanned ? 210 : 50);
        CHECK(!RELEASE(EDGE_RETRO, 2, 0, 300));
        CHECK(cmt_tap_count == 0 && fake_mods == 0);
        LOG_EQUAL("MOD+0x40", "MOD-0x40");
    }
}

static void test_older_custom_press_delivered_after_observation(void) {
    // A custom key pressed BEFORE the partner but routed after it (both held
    // back behind a tap-hold key): the partner's observation found no slot,
    // so its delivery — not its observation — settles the late slot, by
    // physical press order.
    cmt_reset();
    OBSERVE(EDGE_ALT, 0, 0, 0); // physically first, no slot yet
    OBSERVE(KC_A, 1, 1, 10);    // the partner: nothing to settle at t=10
    LOG_EMPTY();
    CHECK(!DELIVER_LATE(EDGE_ALT, 0, 0, 0, 100)); // routed at t=100
    LOG_EMPTY();
    cmt_scan(0);
    CHECK(DELIVER_LATE(KC_A, 1, 1, 10, 100)); // routed right after it
    LOG_EQUAL("TAP:vim_command", "KEY 0x0004 down"); // tapped first, at the partner's physical time
    CHECK(cmt_mods_at_tap == 0 && cmt_last_tap_record.event.time == fake_now + 10);
    // Same shape with hold-on-press ON: the hold is committed before the partner.
    cmt_reset();
    OBSERVE(EDGE_CAPS_WORD, 0, 1, 0);
    OBSERVE(KC_A, 1, 1, 10);
    CHECK(!DELIVER_LATE(EDGE_CAPS_WORD, 0, 1, 0, 100));
    LOG_EMPTY(); // lazy Alt: nothing until a decision
    CHECK(DELIVER_LATE(KC_A, 1, 1, 10, 100));
    LOG_EQUAL("MOD+0x04", "KEY 0x0004 down");
    CHECK(fake_mods == MOD_BIT(KC_LALT));
    CHECK(!RELEASE(EDGE_CAPS_WORD, 0, 1, 120));
    LOG_EQUAL("MOD+0x04", "KEY 0x0004 down", "MOD-0x04");
}

static void test_late_partner_leaves_newer_keys_alone(void) {
    // A NEWER custom key gets its slot between the partner's observation and
    // its delivery: the stale partner must not interrupt or accompany it.
    cmt_reset();
    fake_caps_lock = true;
    CHECK(!PRESS(EDGE_ALT, 0, 0, 0)); // order 1 (unobserved delivery)
    OBSERVE(KC_A, 1, 1, 10);          // order 2: settles the first key now
    LOG_EQUAL("TAP:vim_command");
    CHECK(!RELEASE(EDGE_ALT, 0, 0, 15));
    CHECK(!PRESS(EDGE_LSHIFT, 4, 4, 20)); // order 3, reusing the freed slot
    cmt_log_clear();
    CHECK(DELIVER_LATE(KC_A, 1, 1, 10, 60));
    LOG_EQUAL("KEY 0x0004 down");
    cmt_slot_t *newer = live_slot(EDGE_LSHIFT);
    CHECK(newer && newer->state == CMT_PENDING && !newer->interrupted && !newer->accompanied);
    cmt_scan(400); // its own term decides it: an isolated hold
    OBSERVE_UP(EDGE_LSHIFT, 4, 4, 0);
    CHECK(!RELEASE(EDGE_LSHIFT, 4, 4, 10));
    LOG_EQUAL("KEY 0x0004 down", "MOD-0x02", "TAPCODE 0x39"); // alone after all: Caps Lock off
    CHECK(cmt_mods_at_tapcode == 0 && !fake_caps_lock && fake_mods == 0);
    // Two different presses on the same tick: physical order, not the timestamp, decides.
    for (unsigned partner_first = 0; partner_first < 2; partner_first++) {
        cmt_reset();
        if (partner_first) {
            OBSERVE(KC_A, 1, 1, 0);
            CHECK(!PRESS(EDGE_ALT, 0, 0, 0)); // unobserved delivery: a fresh, later order
            CHECK(DELIVER_LATE(KC_A, 1, 1, 0, 5));
            cmt_slot_t *alt = live_slot(EDGE_ALT);
            CHECK(alt && !alt->interrupted && alt->state == CMT_PENDING);
            OBSERVE_UP(EDGE_ALT, 0, 0, 0);
            CHECK(!RELEASE(EDGE_ALT, 0, 0, 20));
            LOG_EQUAL("KEY 0x0004 down", "TAP:vim_command");
        } else {
            OBSERVE(EDGE_ALT, 0, 0, 0);
            CHECK(!PRESS(EDGE_ALT, 0, 0, 0));
            OBSERVE(KC_A, 1, 1, 0);
            CHECK(DELIVER_LATE(KC_A, 1, 1, 0, 5));
            LOG_EQUAL("TAP:vim_command", "KEY 0x0004 down");
        }
    }
    // Press order wraps like the timers do: an older buffered press is still
    // the older one across the counter's wrap.
    cmt_reset();
    cmt_press_order = 0xFFFE;
    OBSERVE(EDGE_ALT, 0, 0, 0); // order 0xFFFF
    OBSERVE(KC_A, 1, 1, 10);    // order 0
    CHECK(!DELIVER_LATE(EDGE_ALT, 0, 0, 0, 100));
    CHECK(DELIVER_LATE(KC_A, 1, 1, 10, 100));
    LOG_EQUAL("TAP:vim_command", "KEY 0x0004 down");
}

static void test_observation_matches_delivery(void) {
    const uint16_t bspc = RGUI_T(KC_BSPC);
    // Observed AND delivered: one settlement, whichever kind of key.
    const uint16_t kinds[3] = { KC_A, bspc, KC_BSPC };
    for (unsigned i = 0; i < 3; i++) {
        cmt_reset();
        CHECK(!PRESS(EDGE_CAPS_WORD, 0, 1, 0));
        OBSERVE(kinds[i], 1, 0, 10);
        CHECK(PRESS(kinds[i], 1, 0, 10));
        char down[24];
        snprintf(down, sizeof down, "KEY 0x%04X down", kinds[i]);
        LOG_EQUAL("MOD+0x04", down); // logged as the plain keycode it is
        CHECK(fake_mods == MOD_BIT(KC_LALT));
        CHECK(!RELEASE(EDGE_CAPS_WORD, 0, 1, 30));
        LOG_EQUAL("MOD+0x04", down, "MOD-0x04");
    }
    // An encoder press, observed then delivered, holds pending keys once.
    cmt_reset();
    CHECK(!PRESS(EDGE_CAPS_WORD, 0, 1, 0));
    keyrecord_t enc = { 0 };
    enc.event.key = (keypos_t){ 0, 254 };
    enc.event.type = ENCODER_CW_EVENT;
    enc.event.pressed = true;
    enc.event.time = fake_now + 20;
    fake_now += 20;
    custom_mod_tap_observe(KC_A, &enc);
    CHECK(custom_mod_tap_process(KC_A, &enc));
    LOG_EQUAL("MOD+0x04");
    CHECK(!RELEASE(EDGE_CAPS_WORD, 0, 1, 0));
    LOG_EQUAL("MOD+0x04", "MOD-0x04");
    // Unobserved deliveries keep the delivery-time rule: an observed press
    // consumes its ticket; a replay with the same identity gets none.
    cmt_reset();
    CHECK(!PRESS(EDGE_ALT, 0, 0, 0));
    OBSERVE(KC_A, 1, 1, 10);
    CHECK(PRESS(KC_A, 1, 1, 10));
    LOG_EQUAL("TAP:vim_command", "KEY 0x0004 down");
    CHECK(PRESS(KC_A, 1, 1, 10)); // same position and time as the consumed ticket
    CHECK(!cmt_replay_delivery());
    LOG_EQUAL("TAP:vim_command", "KEY 0x0004 down", "KEY 0x0004 down");
    CHECK(!RELEASE(EDGE_ALT, 0, 0, 15)); // the early-tapped key's physical release
    cmt_log_clear();
    CHECK(!PRESS(EDGE_ALT, 0, 0, 20));
    CHECK(PRESS(KC_A, 1, 1, 30)); // no ticket: the plain delivery-time pass
    LOG_EQUAL("TAP:vim_command", "KEY 0x0004 down");
    // Ticks are ignored, and a ticket that is never routed ages out.
    cmt_reset();
    keyrecord_t tick = {.event = {.key = {1, 1}, .type = TICK_EVENT, .time = fake_now, .pressed = true}};
    CHECK(!PRESS(EDGE_ALT, 0, 0, 0));
    custom_mod_tap_observe(KC_A, &tick);
    LOG_EMPTY();
    cmt_scan(TAPPING_TERM);
    LOG_EQUAL("MOD+0x04"); // held by its own term: the tick settled nothing
    OBSERVE(KC_A, 1, 1, 0);
    fake_now += 2500;
    CHECK(PRESS(KC_A, 1, 1, 0)); // a different press at the same position and time: no stale ticket
    LOG_EQUAL("MOD+0x04", "KEY 0x0004 down");
}

static void test_vetoed_press_still_settles_at_observation(void) {
    // A key the keymap consumes before the late hook (Vim mode) still counts
    // as a partner — at its physical press.
    cmt_reset();
    CHECK(!PRESS(EDGE_ALT, 0, 0, 0));
    veto_press = true;
    PHYS(KC_A, 1, 1, 10);
    CHECK(!ROUTE(KC_A, 1, 1, 10)); // vetoed downstream: never reaches the late hook
    veto_press = false;
    LOG_EQUAL("TAP:vim_command");
    CHECK(!RELEASE(EDGE_ALT, 0, 0, 20));
    LOG_EQUAL("TAP:vim_command");
    // The ticket was consumed at routing entry even though the press was vetoed.
    CHECK(PRESS(KC_A, 1, 1, 10)); // a replay of the same identity: no ticket left
    LOG_EQUAL("TAP:vim_command", "KEY 0x0004 down");
}

static void test_chord_intact_under_observation(void) {
    // Observing a CUSTOM press logs nothing and settles nothing: the chord
    // check still runs first at delivery.
    for (unsigned right_first = 0; right_first < 2; right_first++) {
        cmt_reset();
        fake_caps_word = true;
        uint16_t first = right_first ? THUMB_ENTER : CAPS_WORD_TOGGLE, second = right_first ? CAPS_WORD_TOGGLE : THUMB_ENTER;
        uint8_t fr = right_first ? 10 : 4, fc = right_first ? 2 : 4, sr = right_first ? 4 : 10, sc = right_first ? 4 : 2;
        char minus[16];
        snprintf(minus, sizeof minus, "MOD-0x%02X", right_first ? 0x20 : 0x02);
        OBSERVE(first, fr, fc, 0);
        LOG_EMPTY();
        CHECK(!PRESS(first, fr, fc, 0));
        OBSERVE(second, sr, sc, 60);
        cmt_log_clear();
        CHECK(!PRESS(second, sr, sc, 60));
        LOG_EQUAL(minus, "TAPCODE 0x39");
        CHECK(cmt_mods_at_chord == 0 && cmt_chord_count == 1 && !fake_caps_word);
        OBSERVE_UP(second, sr, sc, 100);
        CHECK(!RELEASE(second, sr, sc, 100));
        OBSERVE_UP(first, fr, fc, 110);
        CHECK(!RELEASE(first, fr, fc, 110));
        CHECK(cmt_tap_count == 0 && fake_mods == 0);
    }
    // The edge pair, with its declared 65535 ms term, across the timer wrap.
    cmt_reset();
    fake_now = 0xFFF0;
    OBSERVE(EDGE_MAX, 0, 0, 0);
    CHECK(!PRESS(EDGE_MAX, 0, 0, 0));
    OBSERVE(EDGE_MAX_PARTNER, 0, 1, 65534);
    CHECK(!PRESS(EDGE_MAX_PARTNER, 0, 1, 65534));
    CHECK(cmt_chord_count == 1);
}

// ---------------------------------------------------------------------------
// Permissive hold (.permissive = CMT_ON): while the key is pending, a real
// partner pressed AND released inside the term commits the HOLD at that
// release — never a tap for that press. Physical (observed) releases are what
// make it work without an event queue.
// ---------------------------------------------------------------------------
static void test_permissive_hold(void) {
    const uint16_t bspc = RGUI_T(KC_BSPC);
    CHECK(cmt_permissive(custom_mod_tap_lookup(EDGE_PERM)) && cmt_permissive(custom_mod_tap_lookup(EDGE_PERM_SFT)));
    CHECK(cmt_permissive(custom_mod_tap_lookup(EDGE_PERM_RETRO)) && cmt_permissive(custom_mod_tap_lookup(EDGE_PERM_HOP)));

    // 1. Nested, ordinary partner: no tap at its press (the partner goes out
    //    unmodified), the hold commits when the partner comes up, inside the term.
    cmt_reset();
    CHECK(!PRESS(EDGE_PERM, 0, 0, 0));
    OBSERVE(KC_A, 1, 1, 10);
    LOG_EMPTY();
    CHECK(PRESS(KC_A, 1, 1, 10));
    LOG_EQUAL("KEY 0x0004 down");
    CHECK(fake_mods == 0);
    cmt_log_clear();
    OBSERVE_UP(KC_A, 1, 1, 60);
    LOG_EQUAL("MOD+0x04");
    CHECK(cmt_tap_count == 0);
    cmt_slot_t *a = live_slot(EDGE_PERM);
    CHECK(a && a->state == CMT_HELD && a->hold == CMT_HOLD_OTHER_PRESS && !a->partner_down);
    CHECK(RELEASE(KC_A, 1, 1, 60));
    CHECK(!RELEASE(EDGE_PERM, 0, 0, 80));
    LOG_EQUAL("MOD+0x04", "KEY 0x0004 up", "MOD-0x04");
    CHECK(cmt_tap_count == 0 && fake_mods == 0);

    // 2. Roll is still a tap: this key's own release first, with no Alt on it.
    cmt_reset();
    CHECK(!PRESS(EDGE_PERM, 0, 0, 0));
    OBSERVE(KC_A, 1, 1, 10);
    LOG_EMPTY();
    CHECK(!RELEASE(EDGE_PERM, 0, 0, 60));
    LOG_EQUAL("TAP:ctrl_k");
    CHECK(cmt_mods_at_tap == 0 && cmt_last_tap_record.event.time == fake_now + 60);
    OBSERVE_UP(KC_A, 1, 1, 70);
    CHECK(RELEASE(KC_A, 1, 1, 70));
    LOG_EQUAL("TAP:ctrl_k", "KEY 0x0004 up");
    CHECK(fake_mods == 0);

    // 3. A key already down when this key was pressed is no partner: its
    //    release commits nothing — an ordinary key and a plain Shift alike.
    for (unsigned shift = 0; shift < 2; shift++) {
        cmt_reset();
        uint16_t earlier = shift ? KC_LSFT : KC_A;
        CHECK(PRESS(earlier, 1, 1, 0));
        CHECK(!PRESS(EDGE_PERM, 0, 0, 10));
        cmt_log_clear();
        OBSERVE_UP(earlier, 1, 1, 60);
        LOG_EMPTY();
        CHECK(DELIVER_LATE_UP(earlier, 1, 1, 60, 61)); // observed, then routed: passes through
        char up[24];
        snprintf(up, sizeof up, "KEY 0x%04X up", earlier);
        LOG_EQUAL(up);
        CHECK(!RELEASE(EDGE_PERM, 0, 0, 80));
        LOG_EQUAL(up, "TAP:ctrl_k");
        CHECK(cmt_tap_count == 1 && fake_mods == 0);
    }

    // 4. Native tap-hold partner (QMK parity): QMK holds its press back; our
    //    hold is live at its PHYSICAL release, so when QMK later sends the tap
    //    it goes out modified.
    cmt_reset();
    CHECK(!PRESS(EDGE_PERM, 0, 0, 0));
    OBSERVE(bspc, 1, 0, 10);
    LOG_EMPTY();
    OBSERVE_UP(bspc, 1, 0, 60);
    LOG_EQUAL("MOD+0x04");
    CHECK(DELIVER_LATE(bspc, 1, 0, 10, 70)); // settled as a tap at wall 70
    CHECK(fake_mods == MOD_BIT(KC_LALT));
    LOG_EQUAL("MOD+0x04", "KEY 0x382A down");
    CHECK(DELIVER_LATE_UP(bspc, 1, 0, 60, 71));
    LOG_EQUAL("MOD+0x04", "KEY 0x382A down", "KEY 0x382A up");
    CHECK(!RELEASE(EDGE_PERM, 0, 0, 80));
    LOG_EQUAL("MOD+0x04", "KEY 0x382A down", "KEY 0x382A up", "MOD-0x04");
    CHECK(cmt_tap_count == 0 && fake_mods == 0);

    // 5. Older custom press routed late: the slot appears after both of the
    //    partner's edges were observed. Its press delivery leaves the slot
    //    pending; its RELEASE delivery — with the observed ticket — commits the
    //    hold, before the key goes up: the same observation rule as the press.
    cmt_reset();
    OBSERVE(EDGE_PERM, 0, 0, 0); // physically first, no slot yet
    OBSERVE(bspc, 1, 0, 10);    // nothing to settle
    OBSERVE_UP(bspc, 1, 0, 60); // nothing to settle yet
    LOG_EMPTY();
    CHECK(!DELIVER_LATE(EDGE_PERM, 0, 0, 0, 100));
    LOG_EMPTY();
    CHECK(DELIVER_LATE(bspc, 1, 0, 10, 100));
    LOG_EQUAL("KEY 0x382A down");
    CHECK(fake_mods == 0);
    a = live_slot(EDGE_PERM);
    CHECK(a && a->state == CMT_PENDING && a->partner_down && a->press_order == 1);
    CHECK(DELIVER_LATE_UP(bspc, 1, 0, 60, 101));
    LOG_EQUAL("KEY 0x382A down", "MOD+0x04", "KEY 0x382A up");
    CHECK(fake_mods == MOD_BIT(KC_LALT));
    CHECK(!RELEASE(EDGE_PERM, 0, 0, 120));
    LOG_EQUAL("KEY 0x382A down", "MOD+0x04", "KEY 0x382A up", "MOD-0x04");
    CHECK(cmt_tap_count == 0 && fake_mods == 0);

    // 6. Newer key untouched: the hold commits for the old key only; a custom
    //    key pressed after the partner keeps its own fresh, pending slot.
    cmt_reset();
    CHECK(!PRESS(EDGE_PERM, 0, 0, 0));
    OBSERVE(KC_A, 1, 1, 10);
    LOG_EMPTY();
    CHECK(!PRESS(EDGE_ALT, 0, 2, 20)); // newer than the partner
    cmt_log_clear();
    OBSERVE_UP(KC_A, 1, 1, 60);
    LOG_EQUAL("MOD+0x04");
    cmt_slot_t *newer = live_slot(EDGE_ALT);
    CHECK(newer && newer->state == CMT_PENDING && !newer->interrupted && !newer->accompanied && !newer->partner_down);
    CHECK(!RELEASE(EDGE_PERM, 0, 0, 70));
    LOG_EQUAL("MOD+0x04", "MOD-0x04");

    //    ("KEY 0x0004 up" is the routed release itself: the permissive key
    //     was not yet pressed when that partner went down, so nothing of ours.)
    // 7. Hold-on-press wins: with the default on, the hold commits at the
    //    partner's PRESS with or without .permissive; its release adds nothing.
    for (unsigned perm = 0; perm < 2; perm++) {
        cmt_reset();
        uint16_t key = perm ? EDGE_PERM_HOP : EDGE_CAPS_WORD; // both hold-on-press ON, lazy Alt
        CHECK(!PRESS(key, 0, 0, 0));
        OBSERVE(KC_A, 1, 1, 10);
        LOG_EQUAL("MOD+0x04");
        CHECK(PRESS(KC_A, 1, 1, 10));
        cmt_log_clear();
        OBSERVE_UP(KC_A, 1, 1, 60);
        LOG_EMPTY();
        CHECK(RELEASE(KC_A, 1, 1, 60));
        CHECK(!RELEASE(key, 0, 0, 80));
        LOG_EQUAL("KEY 0x0004 up", "MOD-0x04");
    }

    // 8. Caps rule: the hold is accompanied (a real key was used while the
    //    Shift was down), so its release leaves Caps Lock on.
    cmt_reset();
    fake_caps_lock = true;
    CHECK(!PRESS(EDGE_PERM_SFT, 4, 4, 0));
    LOG_EQUAL("MOD+0x02"); // eager Shift
    OBSERVE(KC_A, 1, 1, 10);
    CHECK(PRESS(KC_A, 1, 1, 10)); // goes out with Shift
    cmt_log_clear();
    OBSERVE_UP(KC_A, 1, 1, 60);
    LOG_EMPTY(); // the bit is already live: the commit registers nothing new
    a = live_slot(EDGE_PERM_SFT);
    CHECK(a && a->state == CMT_HELD && a->hold == CMT_HOLD_OTHER_PRESS && a->accompanied);
    CHECK(!RELEASE(EDGE_PERM_SFT, 4, 4, 80));
    LOG_EQUAL("MOD-0x02");
    CHECK(fake_caps_lock && cmt_tap_count == 0 && fake_mods == 0);

    // 9. Retro does not fire: the hold was committed by the partner, so a
    //    release after the term is a hold only.
    cmt_reset();
    CHECK(!PRESS(EDGE_PERM_RETRO, 0, 0, 0));
    OBSERVE(KC_A, 1, 1, 10);
    cmt_log_clear();
    OBSERVE_UP(KC_A, 1, 1, 60);
    LOG_EQUAL("MOD+0x04");
    cmt_scan(TAPPING_TERM);
    LOG_EQUAL("MOD+0x04");
    CHECK(!RELEASE(EDGE_PERM_RETRO, 0, 0, 10));
    LOG_EQUAL("MOD+0x04", "MOD-0x04");
    CHECK(cmt_tap_count == 0);

    // 10. Unobserved release changes nothing: without an observation the
    //     partner's release is not seen, and a short press still taps.
    cmt_reset();
    CHECK(!PRESS(EDGE_PERM, 0, 0, 0));
    CHECK(PRESS(KC_A, 1, 1, 10)); // unobserved delivery: the slot stays pending
    CHECK(RELEASE(KC_A, 1, 1, 60)); // unobserved release: nothing
    LOG_EQUAL("KEY 0x0004 down", "KEY 0x0004 up");
    a = live_slot(EDGE_PERM);
    CHECK(a && a->state == CMT_PENDING && a->partner_down);
    CHECK(!RELEASE(EDGE_PERM, 0, 0, 80));
    LOG_EQUAL("KEY 0x0004 down", "KEY 0x0004 up", "TAP:ctrl_k");
    CHECK(cmt_tap_count == 1 && fake_mods == 0);

    // 11. A modifier never counts: pressed and released while a real partner
    //     is down, its release commits nothing — only the real partner's does.
    cmt_reset();
    CHECK(!PRESS(EDGE_PERM, 0, 0, 0));
    OBSERVE(KC_A, 1, 1, 10);
    OBSERVE(KC_LCTL, 2, 2, 20);
    LOG_EMPTY();
    OBSERVE_UP(KC_LCTL, 2, 2, 30);
    LOG_EMPTY();
    a = live_slot(EDGE_PERM);
    CHECK(a && a->state == CMT_PENDING && a->partner_down);
    OBSERVE_UP(KC_A, 1, 1, 40);
    LOG_EQUAL("MOD+0x04");
    CHECK(!RELEASE(EDGE_PERM, 0, 0, 50));
    LOG_EQUAL("MOD+0x04", "MOD-0x04");
    CHECK(cmt_tap_count == 0);

    // 12. An older release routed late (observed before any slot existed)
    //     must not commit a NEWER permissive key that has a partner of its own:
    //     the delivery pass honours the same observation rule as the press.
    cmt_reset();
    OBSERVE(KC_A, 1, 1, 0); // a partner of nothing, physically first
    OBSERVE_UP(KC_A, 1, 1, 20); // nothing to settle
    CHECK(!PRESS(EDGE_PERM_RETRO, 0, 2, 30)); // a NEWER permissive key
    OBSERVE(KC_S, 2, 1, 35); // …with a partner of its own
    cmt_log_clear();
    CHECK(DELIVER_LATE_UP(KC_A, 1, 1, 20, 40)); // the old release, routed now
    LOG_EQUAL("KEY 0x0004 up");
    newer = live_slot(EDGE_PERM_RETRO);
    CHECK(newer && newer->state == CMT_PENDING && newer->partner_down); // not this release's business
    OBSERVE_UP(KC_S, 2, 1, 60); // the newer key's partner: its hold, now
    LOG_EQUAL("KEY 0x0004 up", "MOD+0x04");
    CHECK(!RELEASE(EDGE_PERM_RETRO, 0, 2, 70));
    LOG_EQUAL("KEY 0x0004 up", "MOD+0x04", "MOD-0x04");
    CHECK(cmt_tap_count == 0 && fake_mods == 0);
}

int main(void) {
    test_duplicate_press();
    test_exhausted_tap_owns_position();
    test_chord_at_capacity();
    test_chord_releases_and_reuse();
    test_chord_while_another_is_down();
    test_chord_vs_timeout();
    test_no_chord_after_tap_or_mouse();
    test_reset_pending_and_chord();
    test_term_release_and_partner_wrap();
    test_term_scan_wrap();
    test_two_plain_modifier_positions();
    test_plain_modifier_remap();
    test_record_event_namespaces();
    test_caps_off_preserves_already_held_shift();
    test_caps_off_masks_weak_shift();
    test_caps_word_callback_keeps_other_holds();
    test_oneshot_caps_off_and_reset();
    test_caps_lock_on_thumb_rules();
    test_caps_lock_state_is_pinned_at_the_press();
    test_plain_shift_alone_turns_caps_off();
    test_shift_with_real_key_keeps_caps_on();
    test_caps_intent_survives_led_latency();
    test_chord_toggles_caps_without_shift();
    test_owned_release_beats_earlier_veto();
    test_early_hook_matches_dispatcher();
    test_combo_keeps_independently_held_mod();
    test_mod_dispatch();
    test_buffered_partner_is_settled_at_its_press();
    test_older_custom_press_delivered_after_observation();
    test_late_partner_leaves_newer_keys_alone();
    test_observation_matches_delivery();
    test_vetoed_press_still_settles_at_observation();
    test_chord_intact_under_observation();
    test_permissive_hold();
    return cmt_report("custom_mod_tap (review)");
}
