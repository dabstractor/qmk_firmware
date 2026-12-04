// Per-key override traces with TEST-ONLY bindings (the default keymap opts no
// key into a non-legacy policy). Same production machinery as the firmware:
// this file defines CUSTOM_MOD_TAPS and pulls in ../custom_mod_map.c.
#include "cmt_fakes.h"

enum { T_SHORT = QK_KB_0 + 0x40, T_LONG, T_NOHOP, T_NOHOP_LAZY, T_NOHOP_EAGER, T_RETRO, T_RETRO_EAGER, T_EAGER_ALT, T_LAZY_CTRL };

// name, hold modifier, tap handler[, CMT_SET(…)]
#define CUSTOM_MOD_TAPS(X)                                 \
    X(T_SHORT,       KC_LALT, h_short,       CMT_SET(.term = TAPPING_TERM - 100)) \
    X(T_LONG,        KC_LALT, h_long,        CMT_SET(.term = TAPPING_TERM + 100)) \
    X(T_NOHOP,       KC_RCTL, h_nohop,       CMT_SET(.hold_on_press = CMT_OFF)) \
    X(T_NOHOP_LAZY,  KC_LALT, h_nohop_lazy,  CMT_SET(.hold_on_press = CMT_OFF, .eager = CMT_OFF)) \
    X(T_NOHOP_EAGER, KC_LALT, h_nohop_eager, CMT_SET(.hold_on_press = CMT_OFF, .eager = CMT_ON)) \
    X(T_RETRO,       KC_RALT, h_retro,       CMT_SET(.retro = CMT_ON)) \
    X(T_RETRO_EAGER, KC_LSFT, h_retro_eager, CMT_SET(.retro = CMT_ON)) \
    X(T_EAGER_ALT,   KC_LALT, h_eager_alt,   CMT_SET(.eager = CMT_ON)) \
    X(T_LAZY_CTRL,   KC_LCTL, h_lazy_ctrl,   CMT_SET(.eager = CMT_OFF))
#define CUSTOM_MOD_TAP_CHORDS(X) // no chords in these fixtures

// Tap handlers are defined below (TAP_STUB); declared first because the
// binding table takes their addresses — a wrong-shaped handler fails the build.
void h_short(uint16_t keycode, keyrecord_t *record);
void h_long(uint16_t keycode, keyrecord_t *record);
void h_nohop(uint16_t keycode, keyrecord_t *record);
void h_nohop_lazy(uint16_t keycode, keyrecord_t *record);
void h_nohop_eager(uint16_t keycode, keyrecord_t *record);
void h_retro(uint16_t keycode, keyrecord_t *record);
void h_retro_eager(uint16_t keycode, keyrecord_t *record);
void h_eager_alt(uint16_t keycode, keyrecord_t *record);
void h_lazy_ctrl(uint16_t keycode, keyrecord_t *record);

#include "../custom_mod_map.c"
#include "cmt_harness.h"

TAP_STUB(h_short)
TAP_STUB(h_long)
TAP_STUB(h_nohop)
TAP_STUB(h_nohop_lazy)
TAP_STUB(h_nohop_eager)
TAP_STUB(h_retro)
TAP_STUB(h_retro_eager)
TAP_STUB(h_eager_alt)
TAP_STUB(h_lazy_ctrl)

// matrix_scan_user glue (not under test here)
void powerscroll_matrix_scan(void) {}
void check_vim_lazy_insert(void) {}

#define LALT 0x04
#define LCTL 0x01
#define LSFT 0x02
#define RCTL 0x10
#define RALT 0x40

static void test_effective_values(void) {
    CHECK(CMT_COUNT == 9);
    CHECK(cmt_term(custom_mod_tap_lookup(T_SHORT), NULL) == 100);
    CHECK(custom_mod_tap_term(T_LONG) == 300 && custom_mod_tap_term(T_NOHOP) == TAPPING_TERM);
    CHECK(!cmt_hold_on_press(custom_mod_tap_lookup(T_NOHOP), NULL));
    CHECK(!cmt_hold_on_press(custom_mod_tap_lookup(T_NOHOP_LAZY), NULL));
    CHECK(cmt_hold_on_press(custom_mod_tap_lookup(T_RETRO), NULL)); // untouched by .retro
    CHECK(cmt_retro(custom_mod_tap_lookup(T_RETRO), NULL) && cmt_retro(custom_mod_tap_lookup(T_RETRO_EAGER), NULL));
    CHECK(!cmt_retro(custom_mod_tap_lookup(T_SHORT), NULL));
    CHECK(cmt_eager(custom_mod_tap_lookup(T_NOHOP), NULL)); // RCTL keeps the eager default
    CHECK(!cmt_eager(custom_mod_tap_lookup(T_NOHOP_LAZY), NULL));
    CHECK(cmt_eager(custom_mod_tap_lookup(T_NOHOP_EAGER), NULL));
    CHECK(cmt_eager(custom_mod_tap_lookup(T_EAGER_ALT), NULL));
    CHECK(!cmt_eager(custom_mod_tap_lookup(T_LAZY_CTRL), NULL));
}

static void test_term_overrides(void) {
    cmt_reset();
    PRESS(T_SHORT, 0, 0, 0);
    RELEASE(T_SHORT, 0, 0, 99);
    LOG_EQUAL("TAP:h_short");
    cmt_reset();
    PRESS(T_SHORT, 0, 0, 0);
    RELEASE(T_SHORT, 0, 0, 100);
    LOG_EQUAL("MOD+0x04", "MOD-0x04");
    cmt_reset();
    PRESS(T_LONG, 0, 0, 0);
    cmt_scan(250); // past the base term, inside the override
    LOG_EMPTY();
    RELEASE(T_LONG, 0, 0, 49);
    LOG_EQUAL("TAP:h_long");
    cmt_reset();
    PRESS(T_LONG, 0, 0, 0);
    cmt_scan(300);
    LOG_EQUAL("MOD+0x04");
    CHECK(!RELEASE(T_LONG, 0, 0, 10));
    LOG_EQUAL("MOD+0x04", "MOD-0x04");
}

// Hold-on-press OFF: a partner inside the term gets a tap BEFORE it, with the
// custom key's modifier already gone — never the partner first.
static void test_hold_on_press_disabled_taps_before_partner(void) {
    cmt_reset();
    PRESS(T_NOHOP, 1, 0, 0); // eager right Ctrl
    LOG_EQUAL("MOD+0x10");
    CHECK(fake_mods == RCTL);
    CHECK(PRESS(KC_A, 1, 1, 50));
    LOG_EQUAL("MOD+0x10", "MOD-0x10", "TAP:h_nohop", "KEY 0x0004 down");
    CHECK(cmt_mods_at_tap == 0 && fake_mods == 0);
    // Early-settled tap: the handler got a release-shaped record at partner time.
    CHECK(cmt_last_tap_record.event.pressed == false && cmt_last_tap_record.event.time == fake_now + 50);
    CHECK(cmt_last_tap_record.event.key.row == 1 && cmt_last_tap_record.event.key.col == 0);
    CHECK(cmt_last_tap_keycode == T_NOHOP);
    // The later physical release is consumed; nothing fires twice.
    CHECK(!RELEASE(T_NOHOP, 1, 0, 100));
    LOG_EQUAL("MOD+0x10", "MOD-0x10", "TAP:h_nohop", "KEY 0x0004 down");
    cmt_tap_count = 0;
    // Lazy variant: no modifier ever registered.
    cmt_reset();
    PRESS(T_NOHOP_LAZY, 1, 0, 0);
    CHECK(PRESS(KC_A, 1, 1, 50));
    CHECK(!RELEASE(T_NOHOP_LAZY, 1, 0, 100));
    LOG_EQUAL("TAP:h_nohop_lazy", "KEY 0x0004 down");
    CHECK(fake_mods == 0 && cmt_mods_at_tap == 0);
    // Eager Alt variant: bit registered at press, dropped before the tap.
    cmt_reset();
    PRESS(T_NOHOP_EAGER, 1, 0, 0);
    CHECK(PRESS(KC_A, 1, 1, 50));
    LOG_EQUAL("MOD+0x04", "MOD-0x04", "TAP:h_nohop_eager", "KEY 0x0004 down");
    CHECK(cmt_mods_at_tap == 0 && fake_mods == 0);
    // A partner past the deadline is a hold: the partner is modified, no tap.
    cmt_reset();
    PRESS(T_NOHOP, 1, 0, 0);
    CHECK(PRESS(KC_A, 1, 1, 200));
    LOG_EQUAL("MOD+0x10", "KEY 0x0004 down");
    CHECK(fake_mods == RCTL);
    CHECK(!RELEASE(T_NOHOP, 1, 0, 260));
    LOG_EQUAL("MOD+0x10", "KEY 0x0004 down", "MOD-0x10");
    CHECK(cmt_tap_count == 0); // the hold scenario taps nothing (each scenario resets the counter)
    // The same early tap when the partner is only OBSERVED (QMK buffering it):
    // it fires at the physical press, and the later delivery adds nothing.
    cmt_reset();
    PRESS(T_NOHOP, 1, 0, 0);
    OBSERVE(KC_A, 1, 1, 50);
    LOG_EQUAL("MOD+0x10", "MOD-0x10", "TAP:h_nohop");
    CHECK(cmt_mods_at_tap == 0 && cmt_last_tap_record.event.time == fake_now + 50);
    CHECK(PRESS(KC_A, 1, 1, 50));
    LOG_EQUAL("MOD+0x10", "MOD-0x10", "TAP:h_nohop", "KEY 0x0004 down");
    CHECK(!RELEASE(T_NOHOP, 1, 0, 60));
    CHECK(fake_mods == 0);
}

static void test_isolated_retro_taps_after_timeout(void) {
    cmt_reset();
    PRESS(T_RETRO, 2, 0, 0);
    cmt_scan(TAPPING_TERM);
    LOG_EQUAL("MOD+0x40");
    CHECK(!RELEASE(T_RETRO, 2, 0, 300));
    LOG_EQUAL("MOD+0x40", "MOD-0x40", "TAP:h_retro"); // modifier removed first, then the tap once
    CHECK(cmt_mods_at_tap == 0 && cmt_tap_count == 1 && fake_mods == 0);
    CHECK(cmt_last_tap_record.event.pressed == false && cmt_last_tap_record.event.time == fake_now + 300);
    CHECK(!RELEASE(T_RETRO, 2, 0, 310)); // duplicate release: inert
    LOG_EQUAL("MOD+0x40", "MOD-0x40", "TAP:h_retro");
    // Deadline crossed by the release itself (no scan): still a retro tap.
    cmt_reset();
    PRESS(T_RETRO, 2, 0, 0);
    CHECK(!RELEASE(T_RETRO, 2, 0, TAPPING_TERM));
    LOG_EQUAL("MOD+0x40", "MOD-0x40", "TAP:h_retro");
    // Eager Shift + retro: registered at press, removed before the tap.
    cmt_reset();
    PRESS(T_RETRO_EAGER, 2, 0, 0);
    cmt_scan(TAPPING_TERM);
    CHECK(!RELEASE(T_RETRO_EAGER, 2, 0, 10));
    LOG_EQUAL("MOD+0x02", "MOD-0x02", "TAP:h_retro_eager");
    CHECK(cmt_mods_at_tap == 0 && fake_mods == 0);
    // A short press is an ordinary tap (no modifier ever registered for lazy keys).
    cmt_reset();
    PRESS(T_RETRO, 2, 0, 0);
    CHECK(!RELEASE(T_RETRO, 2, 0, 50));
    LOG_EQUAL("TAP:h_retro");
    CHECK(fake_mods == 0);
}

static void test_interrupted_retro_is_suppressed(void) {
    cmt_reset();
    PRESS(T_RETRO, 2, 0, 0);
    CHECK(PRESS(KC_A, 1, 1, 50)); // intervening keyboard press
    CHECK(!RELEASE(T_RETRO, 2, 0, 300));
    LOG_EQUAL("MOD+0x40", "KEY 0x0004 down", "MOD-0x40");
    CHECK(cmt_tap_count == 0 && fake_mods == 0);
    // Intervening press after the timeout (scan already committed the hold).
    cmt_reset();
    PRESS(T_RETRO, 2, 0, 0);
    cmt_scan(TAPPING_TERM);
    CHECK(PRESS(KC_A, 1, 1, 20));
    CHECK(!RELEASE(T_RETRO, 2, 0, 300));
    LOG_EQUAL("MOD+0x40", "KEY 0x0004 down", "MOD-0x40");
    CHECK(cmt_tap_count == 0);
    // Host mouse activity cancels retro even when the key timed out.
    cmt_reset();
    PRESS(T_RETRO, 2, 0, 0);
    cmt_scan(TAPPING_TERM);
    notifier_on_mouse_activity(1);
    CHECK(!RELEASE(T_RETRO, 2, 0, 300));
    LOG_EQUAL("MOD+0x40", "MOD-0x40");
    CHECK(cmt_tap_count == 0 && fake_mods == 0);
    // Another key's RELEASE in between is not an interruption.
    cmt_reset();
    PRESS(KC_S, 3, 3, 0);
    PRESS(T_RETRO, 2, 0, 5);
    CHECK(RELEASE(KC_S, 3, 3, 50));
    cmt_scan(TAPPING_TERM);
    CHECK(!RELEASE(T_RETRO, 2, 0, 10));
    LOG_EQUAL("KEY 0x0016 down", "KEY 0x0016 up", "MOD+0x40", "MOD-0x40", "TAP:h_retro"); // release precedes the timeout
}

static void test_eager_toggles(void) {
    cmt_reset();
    PRESS(T_EAGER_ALT, 4, 0, 0); // Alt made eager
    LOG_EQUAL("MOD+0x04");
    CHECK(!RELEASE(T_EAGER_ALT, 4, 0, 50));
    LOG_EQUAL("MOD+0x04", "MOD-0x04", "TAP:h_eager_alt");
    CHECK(cmt_mods_at_tap == 0 && fake_mods == 0);
    cmt_reset();
    PRESS(T_LAZY_CTRL, 4, 0, 0); // Ctrl made lazy: nothing until the hold is decided
    CHECK(PRESS(KC_A, 1, 1, 50));
    LOG_EQUAL("MOD+0x01", "KEY 0x0004 down");
    CHECK(fake_mods == LCTL);
    CHECK(!RELEASE(T_LAZY_CTRL, 4, 0, 60));
    LOG_EQUAL("MOD+0x01", "KEY 0x0004 down", "MOD-0x01");
    CHECK(cmt_tap_count == 0 && fake_mods == 0);
}

int main(void) {
    test_effective_values();
    test_term_overrides();
    test_hold_on_press_disabled_taps_before_partner();
    test_isolated_retro_taps_after_timeout();
    test_interrupted_retro_is_suppressed();
    test_eager_toggles();
    return cmt_report("custom_mod_tap (per-key overrides)");
}
