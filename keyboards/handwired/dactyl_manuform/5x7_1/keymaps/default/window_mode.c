// window_mode.c - the desktop leader, then turn a knob: resize. One more key first, and the
// knobs do something else (the L_WINDOW rows in leader_tree.c). Included by keymap.c.
//
// The modes are Hyprland's own (~/.config/hypr/custom/winmode.lua): this sends the chord that
// starts one, then plain wheel ticks. Repeating a mode's chord ends it, so it is always ended
// from here: HOST_MODE_MS after the last tick (sooner than winmode.lua's own 1000), or at the
// press of any other key, before that key goes out. The host is never left in a mode. Ours can
// last longer (WINDOW_MODE_TIMEOUT): the next tick then just starts the host's again.
//
// Keys and wheel are separate devices to the host, so a tick can overtake the chord sent just
// before it, and Super + wheel changes workspace. Ticks therefore wait WINDOW_CHORD_SETTLE.
//
// Everything adjustable is in config.h, under FEEL.
#define HOST_MODE_MS 850 // not a preference: must stay below MODE_TIMEOUT_MS in winmode.lua
#define TICK_GAP_MS  2
_Static_assert(WINDOW_MODE_TIMEOUT >= 100 && WINDOW_MODE_TIMEOUT <= 30000, "config.h: WINDOW_MODE_TIMEOUT must be 100 to 30000");
_Static_assert(WINDOW_MODE_FIRST_TURN >= 100 && WINDOW_MODE_FIRST_TURN <= 30000, "config.h: WINDOW_MODE_FIRST_TURN must be 100 to 30000");
_Static_assert(LEADER_MOUSE_TAP >= 50 && LEADER_MOUSE_TAP <= 1000, "config.h: LEADER_MOUSE_TAP must be 50 to 1000");
_Static_assert(WINDOW_CHORD_SETTLE >= 0 && WINDOW_CHORD_SETTLE <= 200, "config.h: WINDOW_CHORD_SETTLE must be 0 to 200");
#define WINDOW_FAST_OK(n) ((n) >= 1 && (n) <= 100)
_Static_assert(WINDOW_FAST_OK(WINDOW_FAST_RESIZE) && WINDOW_FAST_OK(WINDOW_FAST_NUDGE) && WINDOW_FAST_OK(WINDOW_FAST_SWAP) &&
                   WINDOW_FAST_OK(WINDOW_FAST_CARRY) && WINDOW_FAST_OK(WINDOW_FAST_FLIP), "config.h: WINDOW_FAST_... must be 1 to 100");

static uint8_t  window_mode;             // WIN_NONE: off
static bool     window_turned;           // a knob has moved since the mode was picked
static uint16_t window_at;               // last tick, or when the mode was picked
static uint8_t  host_mode;               // the winmode.lua mode we switched on
static uint16_t host_at;                 // the last thing the host heard for it
static uint16_t ticks[NUM_ENCODERS][2];  // [knob][clockwise]: waiting to be sent
static uint16_t ticks_from;              // when the next one may go
static bool     flipping;                // Super is held down for WIN_FLIP / WIN_FLIP_APP
static bool     knob_claimed[NUM_ENCODERS];
static bool     key_claimed;             // a mode key we consumed; its release is ours too
static keypos_t key_claimed_pos;
static uint16_t window_closed_key;       // the leader key whose press just ended the mode
static bool     mouse_key_alone;         // LEADER_MOUSE is down and nothing else was touched
static uint16_t mouse_key_at;
static bool     boost_alone;             // the same for POWERSCROLL_HOLD
static uint16_t boost_at;

static uint16_t window_chord(uint8_t mode) {
    switch (mode) {
        case WIN_RESIZE: return LGUI(KC_W);
        case WIN_SWAP:   return LALT(LGUI(KC_W));
        case WIN_CARRY:  return LSFT(LGUI(KC_W));
        default:         return KC_NO; // flips hold Super instead, nudges are a chord each
    }
}

// A held Shift would turn one mode's chord into another's.
static void window_send_chord(uint16_t chord) {
    const uint8_t mods = get_mods();
    clear_mods();
    tap_code16(chord);
    set_mods(mods);
}

static void window_host_off(void) {
    memset(ticks, 0, sizeof ticks);
    if (host_mode != WIN_NONE) window_send_chord(window_chord(host_mode));
    host_mode = WIN_NONE;
    if (flipping) unregister_code(KC_LGUI);
    flipping = false;
}

static void window_mode_end(void) {
    window_host_off();
    window_mode = WIN_NONE;
}

// Not a mode: flips the split direction once. winmode.lua does that on a plain backslash, but
// only while its resize mode is on, and leaves the mode with it. A mode that is on here stays
// on; the next tick starts it again on the host.
static void window_split(void) {
    if (host_mode == WIN_RESIZE) {
        memset(ticks, 0, sizeof ticks);
    } else {
        window_host_off();
        window_send_chord(window_chord(WIN_RESIZE));
    }
    window_send_chord(KC_BSLS);
    host_mode = WIN_NONE;
}

// L_WINDOW rows, from the leader or while a mode is on.
void window_mode_start(void *mode) {
    const uint8_t next = (uint8_t)(uintptr_t)mode;
    window_at          = timer_read();
    if (next == WIN_SPLIT) window_split();
    if (next == WIN_EVEN) { // custom/lib/even.lua
        window_host_off();
        window_send_chord(LGUI(KC_Z));
    }
    if (next == window_mode || next == WIN_SPLIT || next == WIN_EVEN) return;
    window_host_off();
    window_mode   = next;
    window_turned = false;
}

// Steps for one click.
static uint8_t window_steps(void) {
    if (s_powerscroll_hold_count == 0) return 1;
    switch (window_mode) {
        case WIN_RESIZE: return WINDOW_FAST_RESIZE;
        case WIN_NUDGE:  return WINDOW_FAST_NUDGE;
        case WIN_SWAP:   return WINDOW_FAST_SWAP;
        case WIN_CARRY:  return WINDOW_FAST_CARRY;
        default:         return WINDOW_FAST_FLIP;
    }
}

static void window_tick(uint8_t knob, bool clockwise) {
    if (knob == 0 ? WINDOW_REVERSE_LEFT_KNOB : WINDOW_REVERSE_RIGHT_KNOB) clockwise = !clockwise;
    const uint8_t steps = window_steps();
    window_at     = timer_read();
    window_turned = true;
    if (window_mode == WIN_FLIP || window_mode == WIN_FLIP_APP) {
        // Hyprland keeps one list for as long as Super stays down.
        if (!flipping) register_code(KC_LGUI);
        flipping           = true;
        const uint16_t key = (window_mode == WIN_FLIP) ? KC_TAB : KC_GRV;
        for (uint8_t i = 0; i < steps; ++i) tap_code16(clockwise ? key : LSFT(key));
        return;
    }
    if (window_mode == WIN_NUDGE) {
        // Taken out of the tiling and put back in that direction, like dragging it there.
        static const uint8_t arrows[2][2] = {{KC_LEFT, KC_RGHT}, {KC_UP, KC_DOWN}};
        for (uint8_t i = 0; i < steps; ++i) window_send_chord(LSFT(LGUI(arrows[knob][clockwise])));
        return;
    }
    if (host_mode != window_mode) {
        window_send_chord(window_chord(window_mode));
        host_mode  = window_mode;
        ticks_from = timer_read() + WINDOW_CHORD_SETTLE;
        host_at    = timer_read();
    }
    ticks[knob][!clockwise] = 0; // turning back stops what is still on its way
    if (ticks[knob][clockwise] < 200) ticks[knob][clockwise] += steps;
}

// From housekeeping_task_user (leader_layers.c).
void window_mode_task(void) {
    if (window_mode == WIN_NONE) return;
    if (timer_expired(timer_read(), ticks_from)) {
        for (uint8_t knob = 0; knob < NUM_ENCODERS; ++knob) {
            for (uint8_t cw = 0; cw < 2; ++cw) {
                if (ticks[knob][cw] == 0) continue;
                --ticks[knob][cw];
                tap_code16(pgm_read_word(&encoder_map[_QWERTY][knob][cw ? 0 : 1]));
                window_at = host_at = timer_read();
                ticks_from          = window_at + TICK_GAP_MS;
            }
        }
    }
    if (host_mode != WIN_NONE && timer_elapsed(host_at) >= HOST_MODE_MS) {
        window_send_chord(window_chord(host_mode)); // off, before the host does it by itself
        host_mode = WIN_NONE;
    }
    if (timer_elapsed(window_at) >= (window_turned ? WINDOW_MODE_TIMEOUT : WINDOW_MODE_FIRST_TURN)) window_mode_end();
}

static bool window_row_is(const leader_node_t *row, uint8_t mode) {
    return row->output.fn == window_mode_start && (uint8_t)(uintptr_t)row->output.param.user_data == mode;
}

// The leader's L_WINDOW row for this key. They all work while a mode is on, too.
static const leader_node_t *window_row(uint16_t key) {
    for (uint8_t i = 0; i < sizeof(leader_rows_desktop) / sizeof(leader_rows_desktop[0]); ++i) {
        const leader_node_t *row = &leader_rows_desktop[i];
        if (row->output.fn == window_mode_start && row->keys[0] == key) return row;
    }
    return NULL;
}

// Has the leader just opened this row's children, and is the key one of them?
static bool window_child(uint16_t key) {
    if (!super_leader_sequence_active()) return false;
    for (uint8_t i = 0; i < sizeof(leader_rows_desktop) / sizeof(leader_rows_desktop[0]); ++i) {
        const leader_node_t *row = &leader_rows_desktop[i];
        if (!window_row_is(row, window_mode)) continue;
        for (uint8_t k = 0; k < row->kid_count; ++k) {
            if (row->kids[k].keys[0] == key) return true;
        }
    }
    return false;
}

// Every physical event, from pre_process_record_kb: ahead of the leader engine, vim mode,
// powerscroll and the layer's own knob mapping. True = consumed.
bool window_mode_pre_process(uint16_t keycode, keyrecord_t *record) {
    const bool pressed = record->event.pressed;
    if (pressed) mouse_key_alone = boost_alone = false;
    if (IS_ENCODEREVENT(record->event)) {
        const uint8_t knob = record->event.key.col;
        if (knob >= NUM_ENCODERS) return false;
        if (!pressed) {
            const bool claimed = knob_claimed[knob];
            knob_claimed[knob] = false;
            return claimed;
        }
        if (window_mode == WIN_NONE) {
            if (!leader_waiting(leader_rows_desktop)) return false;
            window_mode_start((void *)WIN_RESIZE);
        }
        if (super_leader_sequence_active()) super_leader_cancel();
        window_tick(knob, record->event.key.row == KEYLOC_ENCODER_CW);
        knob_claimed[knob] = true;
        return true;
    }
    if (keycode == POWERSCROLL_HOLD && (window_mode != WIN_NONE || leader_waiting(leader_rows_desktop))) {
        powerscroll_process(keycode, record); // counts the hold; not a key press to us or the leader
        if (pressed) {
            boost_alone = true;
            boost_at    = timer_read();
        } else if (boost_alone && timer_elapsed(boost_at) < LEADER_MOUSE_TAP) {
            const leader_node_t *row = window_row(POWERSCROLL_HOLD);
            if (row != NULL) {
                if (super_leader_sequence_active()) super_leader_cancel();
                window_mode_start(row->output.param.user_data);
            }
        }
        return true;
    }
    if (!pressed) {
        if (!key_claimed || !KEYEQ(record->event.key, key_claimed_pos)) return false;
        key_claimed = false;
        return true;
    }
    window_closed_key = KC_NO;
    if (window_mode == WIN_NONE) return false;
    const uint16_t key = leader_plain_key(keycode, record->event.key);
    if (window_child(key)) { // the leader runs it
        window_mode_end();
        return false;
    }
    const leader_node_t *row = window_row(key);
    if (row != NULL) {
        if (super_leader_sequence_active()) super_leader_cancel(); // it was waiting for a second key
        void *next = row->output.param.user_data;
        if ((uint8_t)(uintptr_t)next == window_mode) next = (void *)WIN_RESIZE; // the same key again: back to resize
        window_mode_start(next);
        key_claimed     = true;
        key_claimed_pos = record->event.key;
        return true;
    }
    window_mode_end();
    window_closed_key = keycode;
    return false;
}

// The tap of every desktop leader key. The one that just ended a mode only does that.
void desktop_leader(uint16_t keycode, keyrecord_t *record) {
    if (window_closed_key == keycode) {
        window_closed_key = KC_NO;
        return;
    }
    leader_start_desktop(keycode, record);
}

// Right pinky: hold for the mouse layer, tap for the desktop leader if config.h says so.
static bool leader_mouse_process(uint16_t keycode, keyrecord_t *record) {
    if (keycode != LEADER_MOUSE) return false;
    if (record->event.pressed) {
        layer_on(_MOUSE);
        mouse_key_alone = true;
        mouse_key_at    = timer_read();
    } else {
        layer_off(_MOUSE);
        if (LEADER_ON_RIGHT_PINKY && mouse_key_alone && timer_elapsed(mouse_key_at) < LEADER_MOUSE_TAP) desktop_leader(keycode, record);
        mouse_key_alone = false;
    }
    return true;
}
