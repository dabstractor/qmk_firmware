#pragma once
#include QMK_KEYBOARD_H // the host stand-in (run_tests.sh: -DQMK_KEYBOARD_H=<QMK_KEYBOARD_H>)
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

// ============================================================================
// Host harness, part 1 — fake QMK modifier/report layer with an event log.
// Every modifier transition and every event the dispatcher lets through is
// appended as one line, so tests assert user-visible HID/action ORDER, not
// just end-state flags.
// ============================================================================

#define LOG_MAX 128
static char cmt_log[LOG_MAX][64];
static int  cmt_log_n;

static uint32_t fake_now;  // timer_read32(); timer_read() uses its low word
static uint8_t  fake_mods; // real mod bits
static uint8_t  fake_weak_mods;
static uint8_t  fake_oneshot_mods;
static uint8_t  fake_locked_mods;
static bool     fake_swap_lalt_lgui;

static void cmt_logf(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    if (cmt_log_n < LOG_MAX) vsnprintf(cmt_log[cmt_log_n++], sizeof cmt_log[0], fmt, ap);
    va_end(ap);
}

static void cmt_log_clear(void) {
    cmt_log_n = 0;
}

static void cmt_log_dump(void) {
    for (int i = 0; i < cmt_log_n; i++) printf("      | %s\n", cmt_log[i]);
}

// ---- fake QMK API (real-mod semantics: a bitmask, no reference counting) -----

// Mirror action_util.c's report getter. Firmware reaches the wrapper through
// the linker's single-TU call; the harness calls it explicitly. The keymap
// defines no DUMMY_MOD_NEUTRALIZER_KEYCODE: a neutralizer key would reach the
// host next to the tap action (it printed Alt+F20 in the terminal).
uint8_t __wrap_get_speculative_mods(void);
static uint8_t fake_native_speculative_mods;
static uint8_t fake_reported_mods;
static unsigned fake_report_mod_drops;
uint8_t __real_get_speculative_mods(void) { return fake_native_speculative_mods; }

static uint8_t fake_report_mods(void) {
    return get_mods() | get_weak_mods() | get_oneshot_mods() | __wrap_get_speculative_mods();
}
void send_keyboard_report(void) {
    uint8_t mods = fake_report_mods();
    if (fake_reported_mods & ~mods) fake_report_mod_drops++;
    fake_reported_mods = mods;
}
void neutralize_flashing_modifiers(uint8_t mods) {
    (void)mods; // never expected: the keymap defines no neutralizer key
    cmt_logf("NEUTRALIZER 0x%02X", mods); // any trace seeing this has a stray key to explain
}

uint16_t timer_read(void) {
    return fake_now;
}
uint32_t timer_read32(void) {
    return fake_now;
}
void register_mods(uint8_t mods) {
    fake_mods |= mods;
    cmt_logf("MOD+0x%02X", mods);
    send_keyboard_report();
}
void unregister_mods(uint8_t mods) {
    fake_mods &= ~mods;
    cmt_logf("MOD-0x%02X", mods);
    send_keyboard_report();
}
uint8_t get_mods(void) {
    return fake_mods;
}
uint16_t keycode_config(uint16_t code) {
    if (fake_swap_lalt_lgui) {
        if (code == KC_LALT) return KC_LGUI;
        if (code == KC_LGUI) return KC_LALT;
    }
    return code;
}
static bool    fake_caps_lock; // the last Caps Lock LED state sent by the host
static bool    fake_defer_led; // permit a later LED report, as on real USB
static uint8_t cmt_mods_at_tapcode; // report mods as each tap_code() went out
led_t host_keyboard_led_state(void) {
    return (led_t){ .caps_lock = fake_caps_lock };
}
void tap_code(uint8_t code) {
    cmt_mods_at_tapcode = fake_report_mods();
    send_keyboard_report();
    clear_oneshot_mods(); // a down report containing a basic key consumes them
    cmt_logf("TAPCODE 0x%02X", code);
    if (code == KC_CAPS && !fake_defer_led) fake_caps_lock = !fake_caps_lock;
}

// QMK Caps Word (caps_word.c), as far as the machinery and the extracted
// callbacks touch it: a real on/off flag plus introspection.
static bool     fake_caps_word; // Caps Word is active
static unsigned caps_word_off_count;
void caps_word_off(void) {
    caps_word_off_count++;
    if (fake_caps_word) {
        fake_weak_mods &= ~MOD_MASK_SHIFT; // as caps_word_off() does: Caps Word's weak Shift goes
        fake_caps_word = false;
    }
}
bool     is_caps_word_on(void) { return fake_caps_word; }
void     caps_word_on(void) { fake_mods = 0; fake_oneshot_mods = 0; fake_caps_word = true; }
void     del_mods(uint8_t mods) { fake_mods &= ~mods; }
void     add_mods(uint8_t mods) { fake_mods |= mods; }
uint8_t  get_weak_mods(void) { return fake_weak_mods; }
void     del_weak_mods(uint8_t mods) { fake_weak_mods &= ~mods; }
void     add_weak_mods(uint8_t mods) { fake_weak_mods |= mods; }
uint8_t  get_oneshot_mods(void) { return fake_oneshot_mods; }
void     add_oneshot_mods(uint8_t mods) { fake_oneshot_mods |= mods; }
void     clear_oneshot_mods(void) { fake_oneshot_mods = 0; }
void     clear_oneshot_locked_mods(void) { fake_locked_mods = 0; }
void register_code(uint8_t code) {
    if (IS_MODIFIER_KEYCODE(code)) fake_mods |= MOD_BIT(code);
    cmt_logf("CODE+0x%02X", code);
}
void unregister_code(uint8_t code) {
    if (IS_MODIFIER_KEYCODE(code)) fake_mods &= ~MOD_BIT(code);
    cmt_logf("CODE-0x%02X", code);
}

// ---- checks -------------------------------------------------------------------

static int cmt_failures;

static void cmt_fail(const char *file, int line, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    printf("  FAIL %s:%d: ", file, line);
    vprintf(fmt, ap);
    printf("\n");
    va_end(ap);
    cmt_failures++;
}

#define CHECK(cond)                                     \
    do {                                                \
        if (!(cond)) cmt_fail(__FILE__, __LINE__, "%s", #cond); \
    } while (0)

// LOG_EQUAL("line", ..., NULL): the log must contain exactly these lines, in order.
static void cmt_expect_log(const char *file, int line, ...) {
    va_list ap;
    int     i = 0;
    va_start(ap, line);
    for (const char *want = va_arg(ap, const char *); want != NULL; want = va_arg(ap, const char *)) {
        const char *got = (i < cmt_log_n) ? cmt_log[i] : "<end of log>";
        if (strcmp(got, want) != 0) {
            cmt_fail(file, line, "log[%d]: expected '%s', got '%s'", i, want, got);
            cmt_log_dump();
        }
        i++;
    }
    va_end(ap);
    if (i != cmt_log_n) {
        cmt_fail(file, line, "log has %d lines, expected %d", cmt_log_n, i);
        cmt_log_dump();
    }
}
#define LOG_EQUAL(...) cmt_expect_log(__FILE__, __LINE__, __VA_ARGS__, (const char *)NULL)
#define LOG_EMPTY() cmt_expect_log(__FILE__, __LINE__, (const char *)NULL)

// What the tap handlers saw — the "record" contract under test.
static keyrecord_t cmt_last_tap_record;
static uint16_t    cmt_last_tap_keycode;
static int         cmt_tap_count;
static uint8_t     cmt_mods_at_tap; // get_mods() inside the handler: leaked modifier detector
static int         cmt_chord_count;
static uint8_t     cmt_mods_at_chord; // get_mods() when the chord handler ran

#define TAP_STUB(fn_)                                                       \
    void fn_(uint16_t keycode, keyrecord_t *record) {                       \
        (void)keycode;                                                      \
        cmt_last_tap_record = *record;                                      \
        cmt_last_tap_keycode = keycode;                                     \
        cmt_tap_count++;                                                    \
        cmt_mods_at_tap = get_mods();                                       \
        cmt_logf("TAP:%s", #fn_);                                           \
    }
