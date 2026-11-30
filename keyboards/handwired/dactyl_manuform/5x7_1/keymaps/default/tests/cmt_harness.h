#pragma once
// ============================================================================
// Host harness, part 2 — included AFTER the production machinery, which the
// test pulls into its own translation unit, so this can reset and inspect the
// real slot table. Nothing here re-implements policy: tests drive the same
// custom_mod_tap_process() / custom_mod_tap_task() the firmware runs.
// ============================================================================

static void cmt_reset(void) {
    memset(cmt_slots, 0, sizeof cmt_slots);
    memset(cmt_mod_refs, 0, sizeof cmt_mod_refs);
    cmt_physical_mods = 0;
    fake_mods         = 0;
    fake_now          = 10000;
    cmt_log_clear();
    memset(&cmt_last_tap_record, 0, sizeof cmt_last_tap_record);
    cmt_last_tap_keycode = 0;
    cmt_tap_count        = 0;
    cmt_mods_at_tap      = 0;
    cmt_chord_count      = 0;
    cmt_mods_at_chord    = 0;
    fake_caps_lock       = false;
    cmt_mods_at_tapcode  = 0;
}

// One physical key event through the dispatcher. When the dispatcher lets the
// event through (returns true) the harness does what QMK core would do next
// for a plain modifier key and logs the downstream dispatch.
static bool cmt_key(uint16_t keycode, bool pressed, uint8_t row, uint8_t col, uint16_t time) {
    keyrecord_t r = { 0 };
    r.event.key     = (keypos_t){ col, row };
    r.event.time    = time;
    r.event.type    = KEY_EVENT;
    r.event.pressed = pressed;
    r.keycode       = keycode;
    bool pass = custom_mod_tap_process(keycode, &r);
    if (pass) {
        if (IS_MODIFIER_KEYCODE(keycode)) {
            if (pressed) {
                fake_mods |= MOD_BIT(keycode);
            } else {
                fake_mods &= ~MOD_BIT(keycode);
            }
        }
        cmt_logf("KEY 0x%04X %s", keycode, pressed ? "down" : "up");
    }
    return pass;
}

#define PRESS(kc_, row_, col_, dt_) cmt_key((kc_), true, (row_), (col_), fake_now + (dt_))
#define RELEASE(kc_, row_, col_, dt_) cmt_key((kc_), false, (row_), (col_), fake_now + (dt_))
// The scan loop, advanced by ms (timer_read() moves with it).
static void cmt_scan(uint16_t ms) {
    fake_now += ms;
    custom_mod_tap_task();
}

static int cmt_report(const char *suite) {
    if (cmt_failures) {
        printf("%s: %d FAILURE(S)\n", suite, cmt_failures);
        return 1;
    }
    printf("%s: ok\n", suite);
    return 0;
}
