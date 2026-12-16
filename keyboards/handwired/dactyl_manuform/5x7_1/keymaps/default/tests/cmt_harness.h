#pragma once
// ============================================================================
// Host harness, part 2 — included AFTER the production machinery, which the
// test pulls into its own translation unit, so this can reset and inspect the
// real slot table. Nothing here re-implements policy: tests drive the same
// custom_mod_tap_process() / custom_mod_tap_task() the firmware runs.
// ============================================================================

static void cmt_reset(void) {
    memset(cmt_slots, 0, sizeof cmt_slots);
    memset(cmt_down, 0, sizeof cmt_down);
    memset(cmt_mod_refs, 0, sizeof cmt_mod_refs);
    cmt_physical_mods = 0;
    fake_mods         = 0;
    fake_native_speculative_mods = 0;
    fake_reported_mods = 0;
    fake_report_mod_drops = 0;
    fake_weak_mods    = 0;
    fake_oneshot_mods = 0;
    fake_locked_mods  = 0;
    fake_swap_lalt_lgui = false;
    fake_now          = 10000;
    cmt_log_clear();
    memset(&cmt_last_tap_record, 0, sizeof cmt_last_tap_record);
    cmt_last_tap_keycode = 0;
    cmt_tap_count        = 0;
    cmt_mods_at_tap      = 0;
    cmt_chord_count      = 0;
    cmt_mods_at_chord    = 0;
    fake_caps_lock       = false;
    fake_defer_led       = false;
    cmt_mods_at_tapcode  = 0;
    cmt_caps_known       = false;
    cmt_shift_alone      = 0;
    fake_caps_word       = false;
    caps_word_off_count  = 0;
    memset(cmt_tickets, 0, sizeof cmt_tickets);
    cmt_press_order      = 0;
    cmt_slot_gen         = 0;
    cmt_ctx.valid        = false;
}

// A record delivered to the keymap routing: the dispatcher plus, when the
// dispatcher lets the event through (returns true), what QMK core would do
// next for a plain modifier key. `event_time` is the record's own 16-bit time
// (QMK keeps the physical time when it buffers a press); `wall` is the scan
// clock at delivery. Unobserved: the delivery-time path.
static bool cmt_deliver(uint16_t keycode, bool pressed, uint8_t row, uint8_t col, uint32_t event_time, uint32_t wall) {
    keyrecord_t r = { 0 };
    r.event.key     = (keypos_t){ col, row };
    r.event.time    = event_time;
    r.event.type    = KEY_EVENT;
    r.event.pressed = pressed;
    r.keycode       = keycode;
    uint32_t scan_clock = fake_now;
    fake_now = wall; // the clock the dispatcher and the scan read
    bool pass = custom_mod_tap_process(keycode, &r);
    fake_now = scan_clock;
    if (pass) {
        uint16_t mapped = keycode_config(keycode);
        if (IS_MODIFIER_KEYCODE(mapped)) {
            if (pressed) {
                fake_mods |= MOD_BIT(mapped);
            } else {
                fake_mods &= ~MOD_BIT(mapped);
            }
        }
        cmt_logf("KEY 0x%04X %s", keycode, pressed ? "down" : "up");
        send_keyboard_report();
    }
    return pass;
}

// The physical event as keymap.c's pre_process_record_kb() sees it: at wall
// clock `time`, before QMK's tapping machinery can buffer it. Logs nothing
// itself — what it settles is logged by that settlement.
static void cmt_observe(uint16_t keycode, bool pressed, uint8_t row, uint8_t col, uint32_t time) {
    keyrecord_t r = { 0 };
    r.event.key     = (keypos_t){ col, row };
    r.event.time    = time;
    r.event.type    = KEY_EVENT;
    r.event.pressed = pressed;
    r.keycode       = keycode;
    uint32_t scan_clock = fake_now;
    fake_now = time;
    custom_mod_tap_observe(keycode, &r);
    fake_now = scan_clock;
}

static bool cmt_key(uint16_t keycode, bool pressed, uint8_t row, uint8_t col, uint32_t time) {
    return cmt_deliver(keycode, pressed, row, col, time, time);
}

#define PRESS(kc_, row_, col_, dt_) cmt_key((kc_), true, (row_), (col_), fake_now + (dt_))
#define RELEASE(kc_, row_, col_, dt_) cmt_key((kc_), false, (row_), (col_), fake_now + (dt_))
// The physical press/release, observed before any delivery.
#define OBSERVE(kc_, row_, col_, dt_) cmt_observe((kc_), true, (row_), (col_), fake_now + (dt_))
#define OBSERVE_UP(kc_, row_, col_, dt_) cmt_observe((kc_), false, (row_), (col_), fake_now + (dt_))
// A press QMK buffered: observed at its physical time, delivered later.
#define DELIVER_LATE(kc_, row_, col_, event_dt_, wall_dt_) cmt_deliver((kc_), true, (row_), (col_), fake_now + (event_dt_), fake_now + (wall_dt_))
#define DELIVER_LATE_UP(kc_, row_, col_, event_dt_, wall_dt_) cmt_deliver((kc_), false, (row_), (col_), fake_now + (event_dt_), fake_now + (wall_dt_))
// The scan loop, advanced by ms (timer_read() moves with it).
static void cmt_scan(uint32_t ms) {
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
