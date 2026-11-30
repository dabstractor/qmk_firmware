// Adversarial traces: same machinery, with synthetic declarations for edge
// terms and verbatim Caps Lock/escape callbacks from custom_keycodes.c.
#include "cmt_fakes.h"
#include "../custom_keycodes.h"

enum { EDGE_ONE = QK_KB_0 + 0x40, EDGE_MAX, EDGE_MAX_PARTNER, EDGE_ALT, EDGE_CAPS_WORD, EDGE_COMBO };

TAP_STUB(tab_extract_combine)
TAP_STUB(ctrl_k)
TAP_STUB(ctrl_w)
TAP_STUB(vim_command)

static void record_chord(void);
#define CUSTOM_MOD_TAPS(X) \
    X(CAPS_WORD_TOGGLE, KC_LSFT, tab_extract_combine, CMT_SET(.term = 0, .chord_with = THUMB_ENTER, .chord_term = 0, .chord = record_chord)) \
    X(THUMB_ENTER, KC_RSFT, thumb_enter, CMT_SET(.hold_on_press = CMT_OFF, .retro = CMT_ON)) \
    X(EDGE_ONE, KC_LALT, ctrl_k, CMT_SET(.term = 1, .hold_on_press = CMT_OFF)) \
    X(EDGE_MAX, KC_LCTL, ctrl_w, CMT_SET(.term = 65535, .retro = CMT_ON, .chord_with = EDGE_MAX_PARTNER, .chord_term = 65535, .chord = record_chord)) \
    X(EDGE_MAX_PARTNER, KC_LALT, vim_command, CMT_SET(.term = 65535, .hold_on_press = CMT_OFF)) \
    X(EDGE_ALT, KC_LALT, vim_command, CMT_SET(.term = 0, .hold_on_press = CMT_OFF)) \
    X(EDGE_CAPS_WORD, KC_LALT, activate_caps_word_toggle) \
    X(EDGE_COMBO, KC_RALT, ctrl_c)

#include "../custom_mod_map.c"
#include "cmt_harness.h"

void powerscroll_matrix_scan(void) {}
void check_vim_lazy_insert(void) {}

// Minimal dependencies of the verbatim callbacks. QMK clear_keyboard clears
// real/weak mods and sends a report; it does not clear one-shot mods directly.
static uint32_t default_layer_state = 1;
static unsigned caps_word_off_count;
static void layer_move(uint8_t layer) { CHECK(layer == 0); }
static uint8_t biton32(uint32_t state) { CHECK(state == 1); return 0; }
static void disable_vim_mode(void) {}
static void clear_keyboard(void) { fake_mods = fake_weak_mods = 0; }
static void caps_word_off(void) { caps_word_off_count++; }
// Only the activation branch is needed here: QMK's caps_word_on() calls
// clear_mods() and clear_oneshot_mods() without immediately sending a report.
static void caps_word_toggle(void) { fake_mods = 0; clear_oneshot_mods(); }
#include "../keycombo.h"
#include "review_handlers.inc"

// Exercise the verbatim routing with a controllable early consumer. This
// models the boundary, not the unavailable Vim/encoder implementations.
static bool veto_release, veto_press;
static bool process_vim_mode(uint16_t keycode, keyrecord_t *record) { return record->event.pressed ? !veto_press : !veto_release; }
void powerscroll_halt_check(uint16_t keycode, keyrecord_t *record) {}
bool powerscroll_process(uint16_t keycode, keyrecord_t *record) { return true; }
static bool encoder_pairs_process(uint16_t keycode, keyrecord_t *record) { return true; }
static bool process_custom_key_user(uint16_t keycode, keyrecord_t *record) { return false; }
#include "review_dispatch.inc"

static void record_chord(void) {
    cmt_chord_count++;
    cmt_mods_at_chord = get_mods();
    caps_lock_chord();
}

static void no_custom_mods(void) {
    for (unsigned i = 0; i < 8; i++) CHECK(cmt_mod_refs[i] == 0);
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
    caps_word_off_count = 0;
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
    caps_word_off_count = 0;
    CHECK(!PRESS(THUMB_ENTER, 10, 2, 0));
    CHECK(!PRESS(CAPS_WORD_TOGGLE, 4, 4, 30));
    CHECK(fake_caps_lock);
    to_default_layer(0, NULL);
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

static void test_caps_off_preserves_already_held_shift(void) {
    cmt_reset();
    CHECK(PRESS(KC_LSFT, 0, 0, 0));
    fake_caps_lock = true;
    CHECK(!PRESS(CAPS_WORD_TOGGLE, 4, 4, 1));
    cmt_scan(TAPPING_TERM + 1);
    LOG_EQUAL("KEY 0x00E1 down", "MOD+0x02"); // hold commit: Caps Lock is left alone
    CHECK(!RELEASE(CAPS_WORD_TOGGLE, 4, 4, 1)); // custom Shift used alone: Caps Lock off; its bit stays with the plain Shift
    CHECK(cmt_mods_at_tapcode == 0 && !fake_caps_lock && fake_mods == MOD_BIT(KC_LSFT));
    LOG_EQUAL("KEY 0x00E1 down", "MOD+0x02", "TAPCODE 0x39");
    CHECK(RELEASE(KC_LSFT, 0, 0, 2)); // left Shift alone as well: the same request, not a second toggle
    LOG_EQUAL("KEY 0x00E1 down", "MOD+0x02", "TAPCODE 0x39", "KEY 0x00E1 up");
    CHECK(fake_mods == 0);
}

static void test_caps_off_masks_weak_shift(void) {
    cmt_reset();
    CHECK(!PRESS(CAPS_WORD_TOGGLE, 4, 4, 0));
    // Caps Word can leave weak Shift in the report on a scan or mouse callback;
    // unlike a regular key press, those paths don't run action_exec().
    fake_weak_mods = MOD_BIT(KC_LSFT);
    fake_caps_lock = true;
    cmt_scan(TAPPING_TERM);
    CHECK(!RELEASE(CAPS_WORD_TOGGLE, 4, 4, 1));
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

    fake_oneshot_mods = MOD_BIT(KC_LCTL);
    fake_locked_mods = MOD_BIT(KC_RALT);
    to_default_layer(0, NULL); // LED already off, so no Caps tap to consume one-shot mods
    CHECK(fake_oneshot_mods == 0);
    CHECK(fake_locked_mods == 0 && fake_mods == 0);
}

static void test_no_caps_off_at_press(void) {
    cmt_reset();
    fake_caps_lock = fake_defer_led = true;
    CHECK(!PRESS(CAPS_WORD_TOGGLE, 4, 4, 0));
    CHECK(PRESS(KC_RSFT, 0, 0, 1)); // commits the thumb hold AND is a plain Shift
    LOG_EQUAL("MOD+0x02", "KEY 0x00E5 down"); // nothing until a Shift is released alone
    CHECK(!RELEASE(CAPS_WORD_TOGGLE, 4, 4, 2));
    CHECK(RELEASE(KC_RSFT, 0, 0, 3));
    LOG_EQUAL("MOD+0x02", "KEY 0x00E5 down", "MOD-0x02", "TAPCODE 0x39", "KEY 0x00E5 up");
}

// ---------------------------------------------------------------------------
// Follow-up (handoff §9 + operator rule change 2026-11-30): a Shift used ALONE
// turns Caps Lock off, decided at its release; Shift + any other real key
// (Shift+5, Shift+click…) leaves Caps Lock on.
// ---------------------------------------------------------------------------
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
    CHECK(!PRESS(CAPS_WORD_TOGGLE, 4, 4, 0));
    CHECK(PRESS(KC_A, 1, 1, 50));
    CHECK(RELEASE(KC_A, 1, 1, 60));
    CHECK(!RELEASE(CAPS_WORD_TOGGLE, 4, 4, 70));
    LOG_EQUAL("MOD+0x02", "KEY 0x0004 down", "KEY 0x0004 up", "MOD-0x02");
    CHECK(fake_caps_lock && fake_mods == 0);
    no_custom_mods();
    // A custom key TAPPED under a plain Shift is a real key too (Shift+Enter).
    cmt_reset();
    fake_caps_lock = true;
    CHECK(PRESS(KC_LSFT, 0, 0, 0));
    CHECK(!PRESS(THUMB_ENTER, 10, 2, 10));
    CHECK(!RELEASE(THUMB_ENTER, 10, 2, 20));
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
    // a quick tap of the same key (Enter) is not a Shift use at all.
    cmt_reset();
    fake_caps_lock = true;
    CHECK(!PRESS(THUMB_ENTER, 10, 2, 0));
    CHECK(!RELEASE(THUMB_ENTER, 10, 2, 20));
    CHECK(fake_caps_lock);
    CHECK(!PRESS(CAPS_WORD_TOGGLE, 4, 4, 0));
    cmt_scan(300);
    CHECK(fake_caps_lock);
    CHECK(!RELEASE(CAPS_WORD_TOGGLE, 4, 4, 10)); // held alone: Caps Lock off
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
    caps_word_off_count = 0;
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
    CHECK(!process_record_user(THUMB_ENTER, &key));
    key.event.pressed = false;
    CHECK(!process_record_user(THUMB_ENTER, &key));
    key.event = (keyevent_t){.key = {0, 0}, .type = KEY_EVENT, .time = fake_now, .pressed = false};
    CHECK(process_record_user(KC_LSFT, &key));
    CHECK(fake_caps_lock);
    // …while a custom Shift held alone (its press is not a real key) turns
    // Caps Lock off at its release, exactly as through the dispatcher alone.
    cmt_log_clear();
    key.event = (keyevent_t){.key = {4, 4}, .type = KEY_EVENT, .time = fake_now, .pressed = true};
    CHECK(!process_record_user(CAPS_WORD_TOGGLE, &key));
    cmt_scan(300);
    key.event.pressed = false;
    CHECK(!process_record_user(CAPS_WORD_TOGGLE, &key));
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

// Still open (record pipeline / declaration surface): opt-in only.
static void open_buffered_partner(void) {
    cmt_reset();
    CHECK(!PRESS(EDGE_ALT, 0, 0, 0)); // no hold-on-press
    // Native GUI/Backspace began tapping at t=10 and can remain undecided for
    // 350 ms. At t=200 the scan has not seen that earlier press.
    cmt_scan(TAPPING_TERM);
    fake_now += 10;
    keyrecord_t down = {.event = {.key = {1, 0}, .type = KEY_EVENT, .time = fake_now - 200, .pressed = true}, .tap = {.count = 1}};
    CHECK(custom_mod_tap_process(RGUI_T(KC_BSPC), &down)); // delivered as tap at t=210
    LOG_EQUAL("TAP:vim_command"); // should early-tap BEFORE the native action
}

int main(int argc, char **argv) {
    if (argc == 2 && argv[1][0]) {
        if (!strcmp(argv[1], "buffered-partner")) open_buffered_partner();
        else {
            printf("unknown or no longer open reproducer: %s\n", argv[1]);
            return 2;
        }
        return cmt_report(argv[1]);
    }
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
    test_no_caps_off_at_press();
    test_plain_shift_alone_turns_caps_off();
    test_shift_with_real_key_keeps_caps_on();
    test_caps_intent_survives_led_latency();
    test_chord_toggles_caps_without_shift();
    test_owned_release_beats_earlier_veto();
    test_early_hook_matches_dispatcher();
    test_combo_keeps_independently_held_mod();
    return cmt_report("custom_mod_tap (review)");
}
