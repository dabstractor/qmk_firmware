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
static bool veto_release;
static bool process_vim_mode(uint16_t keycode, keyrecord_t *record) { return !veto_release || record->event.pressed; }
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
    CHECK(!PRESS(THUMB_ENTER, 10, 2, 1));
    cmt_scan(TAPPING_TERM + 1);
    CHECK(cmt_mods_at_tapcode == 0 && !fake_caps_lock && fake_mods == MOD_MASK_SHIFT);
    CHECK(!RELEASE(THUMB_ENTER, 10, 2, 1));
    CHECK(fake_mods == MOD_BIT(KC_LSFT));
    CHECK(RELEASE(KC_LSFT, 0, 0, 2));
    CHECK(fake_mods == 0);
}

static void test_caps_off_masks_weak_shift(void) {
    cmt_reset();
    CHECK(!PRESS(THUMB_ENTER, 10, 2, 0));
    // Caps Word can leave weak Shift in the report on a scan or mouse callback;
    // unlike a regular key press, those paths don't run action_exec().
    fake_weak_mods = MOD_BIT(KC_LSFT);
    fake_caps_lock = true;
    cmt_scan(TAPPING_TERM);
    CHECK(cmt_mods_at_tapcode == 0 && !fake_caps_lock);
    CHECK(fake_weak_mods == MOD_BIT(KC_LSFT) && fake_mods == MOD_BIT(KC_RSFT));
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
    CHECK(cmt_mods_at_tapcode == 0); // no shifted Caps or consumed next-key modifiers
    CHECK(fake_oneshot_mods == (MOD_BIT(KC_LSFT) | MOD_BIT(KC_LCTL)));
    CHECK(!fake_caps_lock);

    fake_oneshot_mods = MOD_BIT(KC_LCTL);
    fake_locked_mods = MOD_BIT(KC_RALT);
    to_default_layer(0, NULL); // LED already off, so no Caps tap to consume one-shot mods
    CHECK(fake_oneshot_mods == 0);
    CHECK(fake_locked_mods == 0 && fake_mods == 0);
}

static void test_caps_off_once_per_press(void) {
    cmt_reset();
    fake_caps_lock = fake_defer_led = true;
    CHECK(!PRESS(CAPS_WORD_TOGGLE, 4, 4, 0));
    CHECK(PRESS(KC_RSFT, 0, 0, 1)); // commits the thumb hold AND is a plain Shift
    LOG_EQUAL("MOD+0x02", "TAPCODE 0x39", "KEY 0x00E5 down");
}

// Opt-in red traces: the remaining integration and callback problems cannot
// be fixed within the dispatcher without changing behaviour or wider wiring.
static void open_chord_with_physical_shift(void) {
    cmt_reset();
    CHECK(PRESS(KC_LSFT, 0, 0, 0));
    CHECK(!PRESS(CAPS_WORD_TOGGLE, 4, 4, 1));
    CHECK(!PRESS(THUMB_ENTER, 10, 2, 2));
    CHECK(cmt_mods_at_tapcode == 0); // real chord callback sends Shift+Caps today
    CHECK(fake_mods == MOD_BIT(KC_LSFT));
}

static void open_delayed_caps_led(void) {
    cmt_reset();
    fake_caps_lock = fake_defer_led = true;
    CHECK(PRESS(KC_LSFT, 0, 0, 0));
    CHECK(PRESS(KC_RSFT, 0, 1, 1));
    LOG_EQUAL("TAPCODE 0x39", "KEY 0x00E1 down", "KEY 0x00E5 down");
}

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

static void open_callback_combo_strips_hold(void) {
    cmt_reset();
    CHECK(!PRESS(EDGE_MAX, 0, 0, 0)); // left Ctrl, then committed by Ctrl+C's press
    CHECK(!PRESS(EDGE_COMBO, 0, 1, 1));
    CHECK(!RELEASE(EDGE_COMBO, 0, 1, 2)); // real ctrl_c -> combo(KC_LCTL, KC_C)
    // The combo needs no new Ctrl transitions; Ctrl was already down.
    LOG_EQUAL("MOD+0x01", "CODE+0x06", "CODE-0x06");
    CHECK(fake_mods == MOD_BIT(KC_LCTL));
}

static void open_release_veto(void) {
    cmt_reset();
    keyrecord_t event = {.event = {.key = {0, 0}, .type = KEY_EVENT, .time = fake_now, .pressed = true}};
    CHECK(!process_record_user(EDGE_MAX, &event));
    CHECK(fake_mods == MOD_BIT(KC_LCTL));
    veto_release = true;
    event.event.pressed = false;
    CHECK(!process_record_user(KC_A, &event)); // upstream consumes changed lookup
    CHECK(fake_mods == 0);
    no_custom_mods();
}

int main(int argc, char **argv) {
    if (argc == 2 && argv[1][0]) {
        if (!strcmp(argv[1], "chord-shift")) open_chord_with_physical_shift();
        else if (!strcmp(argv[1], "caps-led")) open_delayed_caps_led();
        else if (!strcmp(argv[1], "buffered-partner")) open_buffered_partner();
        else if (!strcmp(argv[1], "callback-combo")) open_callback_combo_strips_hold();
        else if (!strcmp(argv[1], "release-veto")) open_release_veto();
        else return 2;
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
    test_caps_off_once_per_press();
    return cmt_report("custom_mod_tap (review)");
}
