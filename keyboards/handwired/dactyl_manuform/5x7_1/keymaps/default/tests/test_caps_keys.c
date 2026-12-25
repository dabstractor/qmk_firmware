// The live thumb and pinky rows (keymap_policy.inc, cut from ../keymap.c), driven
// through the real pre-process hook, process_record_user and caps_keys.c.
#include "cmt_fakes.h"
#include "../custom_keycodes.h"
#include "keymap_policy.inc"

TAP_STUB(term_toggle) TAP_STUB(tmux_leader) TAP_STUB(desktop_leader) TAP_STUB(toggle_mouse_layer)
TAP_STUB(browser_url_bar) TAP_STUB(tab_extract_combine) TAP_STUB(ctrl_c) TAP_STUB(ctrl_k) TAP_STUB(ctrl_w)
TAP_STUB(tmux_win_prev) TAP_STUB(tmux_sessionx) TAP_STUB(tmux_zoom) TAP_STUB(tmux_copy_mode)
TAP_STUB(vim_command) TAP_STUB(vim_buffers) TAP_STUB(vim_tab_leader) TAP_STUB(vlc_start_stop) TAP_STUB(thumb_enter)

#include "../custom_mod_map.c"
#include "cmt_harness.h"
#ifndef LEADER_ON_LEFT_PINKY
#define LEADER_ON_LEFT_PINKY 0
#endif
#include "../caps_keys.c"

void powerscroll_matrix_scan(void) {}
void check_vim_lazy_insert(void) {}
static bool process_vim_mode(uint16_t keycode, keyrecord_t *record) { return true; }
void powerscroll_halt_check(uint16_t keycode, keyrecord_t *record) {}
bool powerscroll_process(uint16_t keycode, keyrecord_t *record) { return true; }
static bool encoder_pairs_process(uint16_t keycode, keyrecord_t *record) { return true; }
static bool process_custom_key_user(uint16_t keycode, keyrecord_t *record) { return false; }
bool pre_process_record_user(uint16_t keycode, keyrecord_t *record) { return true; }
static bool window_mode_pre_process(uint16_t keycode, keyrecord_t *record) { return false; } // test_window_mode.c
static bool leader_mouse_process(uint16_t keycode, keyrecord_t *record) { return false; }
#include "review_dispatch.inc"

// One physical event, `dt` ms after the last.
static void key(uint16_t keycode, bool pressed, uint8_t row, uint8_t col, uint32_t dt) {
    keyrecord_t r = { 0 };
    cmt_scan(dt);
    r.event = (keyevent_t){ .key = { col, row }, .time = fake_now, .type = KEY_EVENT, .pressed = pressed };
    pre_process_record_kb(keycode, &r);
    if (process_record_user(keycode, &r)) cmt_logf("KEY 0x%04X %s", keycode, pressed ? "down" : "up");
}
#define THUMB(down_, dt_) key(THUMB_DESKTOP, down_, 4, 4, dt_)
#define PINKY(down_, dt_) key(CAPS_KEY, down_, 3, 0, dt_)
#define RIGHT(down_, dt_) key(THUMB_ENTER, down_, 10, 2, dt_)
#define LETTER(down_, dt_) key(KC_A, down_, 2, 1, dt_)
#define TAPS(n_) CHECK(cmt_tap_count == (n_))
#define CAPS(word_, lock_) CHECK(fake_caps_word == (word_) && fake_caps_lock == (lock_))
static void start(bool word, bool lock) { cmt_reset(); caps_key_down = false; fake_caps_word = word; fake_caps_lock = lock; }

int main(void) {
    // Left thumb: tap = desktop leader, hold = Shift.
    start(false, false); THUMB(true, 0); CHECK(fake_mods == MOD_BIT(KC_LSFT)); THUMB(false, 60);
    TAPS(1); CHECK(cmt_last_tap_keycode == THUMB_DESKTOP); CHECK(fake_mods == 0); CAPS(false, false);
    start(false, false); THUMB(true, 0); LETTER(true, 30); CHECK(fake_mods == MOD_BIT(KC_LSFT)); LETTER(false, 20); THUMB(false, 20); TAPS(0);

    // Thumb held, pinky struck: Caps Word. Fast or slow, and no leader on release.
    for (uint32_t wait = 10; wait <= 1000; wait += 990) {
        start(false, false); THUMB(true, 0); PINKY(true, wait); CAPS(true, false);
        PINKY(false, 30); THUMB(false, 30); CAPS(true, false); TAPS(0); CHECK(fake_mods == 0);
        // the other release order
        start(false, false); THUMB(true, 0); PINKY(true, wait); THUMB(false, 30); PINKY(false, 30);
        CAPS(true, false); TAPS(0); CHECK(fake_mods == 0);
    }
    // Typing before the thumb is up does not end the Caps Word it just started.
    start(false, false); THUMB(true, 0); PINKY(true, 40); LETTER(true, 20); LETTER(false, 9); THUMB(false, 9); PINKY(false, 9); CAPS(true, false);
    // Without Shift, a symbol still ends a Caps Word; digits, - and Backspace do not.
    start(true, false); CHECK(!caps_word_press_user(KC_SLSH)); CHECK(caps_word_press_user(KC_1)); CHECK(caps_word_press_user(KC_MINS)); CHECK(caps_word_press_user(KC_BSPC));
    // Pinky held, thumb struck: Caps Lock. No Shift, no leader, either release order.
    for (int order = 0; order < 2; ++order) {
        start(false, false); PINKY(true, 0); THUMB(true, 40); CAPS(false, true); CHECK(fake_mods == 0); cmt_tap_count = 0; /* the pinky opened the leader; the strike closed it */
        if (order) { PINKY(false, 30); THUMB(false, 30); } else { THUMB(false, 30); PINKY(false, 30); }
        CAPS(false, true); TAPS(0); CHECK(fake_mods == 0);
    }
    // Any caps mode on: either key by itself ends it (pinky at the press, thumb at the release) and does nothing else.
    for (int mode = 1; mode < 4; ++mode) {
        const bool word = mode & 1, lock = mode & 2;
        start(word, lock); PINKY(true, 0); CAPS(false, false); PINKY(false, 40); CAPS(false, false); TAPS(0);
        start(word, lock); THUMB(true, 0); THUMB(false, 40); CAPS(false, false); TAPS(0); CHECK(fake_mods == 0);
        start(word, lock); THUMB(true, 0); THUMB(false, 900); CAPS(false, false); TAPS(0);
        // with a symbol: shifted, and caps stays, for as many as you like
        for (uint16_t k = KC_1; k <= KC_NUBS; k = (k == KC_0) ? KC_MINS : (k == KC_SLSH) ? KC_NUBS : k + 1) {
            start(word, lock); THUMB(true, 0); key(k, true, 1, 1, 20); CHECK(fake_mods == MOD_BIT(KC_LSFT));
            CHECK(caps_word_press_user(k)); key(k, false, 1, 1, 9); key(k, true, 1, 1, 9); key(k, false, 1, 1, 9);
            THUMB(false, 9); CAPS(word, lock); TAPS(0); CHECK(fake_mods == 0);
            THUMB(true, 50); THUMB(false, 40); CAPS(false, false); TAPS(0); // and a tap still ends it
        }
        // a symbol, then a letter; and a key with no shifted character
        start(word, lock); THUMB(true, 0); key(KC_1, true, 1, 1, 9); key(KC_1, false, 1, 1, 9); CAPS(word, lock); LETTER(true, 9); CAPS(false, false); LETTER(false, 9); THUMB(false, 9); TAPS(0);
        start(word, lock); THUMB(true, 0); key(KC_BSPC, true, 1, 1, 9); CAPS(false, false); key(KC_BSPC, false, 1, 1, 9); THUMB(false, 9); TAPS(0);
        // with a letter: caps off first, then an ordinary capital
        start(word, lock); THUMB(true, 0); LETTER(true, 30); CHECK(fake_mods == MOD_BIT(KC_LSFT)); LETTER(false, 9); THUMB(false, 9); CAPS(false, false); TAPS(0);
    }
    // The host's LED may lag: the press after our own toggle still knows.
    start(false, false); fake_defer_led = true; PINKY(true, 0); THUMB(true, 10); THUMB(false, 10); PINKY(false, 10); cmt_tap_count = 0;
    CHECK(custom_mod_tap_caps_any()); THUMB(true, 20); THUMB(false, 20); CHECK(!custom_mod_tap_caps_any()); TAPS(0);
    // The pinky alone: nothing, or the leader at the press, as config.h says.
    start(false, false); PINKY(true, 0); TAPS(LEADER_ON_LEFT_PINKY); PINKY(false, 50); TAPS(LEADER_ON_LEFT_PINKY); CAPS(false, false); CHECK(fake_mods == 0);
    // The next tap after dropping caps opens the leader again.
    start(false, true); THUMB(true, 0); THUMB(false, 40); THUMB(true, 40); THUMB(false, 40); TAPS(1);

    // Right thumb: Enter and Shift only. Together with the left thumb it makes no caps.
    start(false, false); RIGHT(true, 0); RIGHT(false, 50); TAPS(1); CHECK(cmt_last_tap_keycode == THUMB_ENTER);
    start(false, false); RIGHT(true, 0); LETTER(true, 30); CHECK(fake_mods == MOD_BIT(KC_RSFT)); LETTER(false, 9); RIGHT(false, 9); TAPS(0);
    start(false, false); THUMB(true, 0); RIGHT(true, 30); CAPS(false, false); RIGHT(false, 30); THUMB(false, 30); CAPS(false, false);
    // Enter and Shift+symbol leave Caps Lock on.
    start(false, true); RIGHT(true, 0); RIGHT(false, 50); TAPS(1); CAPS(false, true);
    start(false, true); RIGHT(true, 0); LETTER(true, 30); LETTER(false, 9); RIGHT(false, 9); CAPS(false, true);
    return cmt_report("caps keys (live thumb and pinky)");
}
