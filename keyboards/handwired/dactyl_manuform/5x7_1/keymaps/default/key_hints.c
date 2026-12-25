// key_hints.c - tells the on-screen key hints what the board is doing, on the QMK console.
// Included by keymap.c after window_mode.c; without CONSOLE_ENABLE nothing is compiled.
//
// It only looks: housekeeping_task_user (leader_layers.c) calls key_hints_task() after everything
// else in a scan, it compares the state with the last one it told, and prints one line if that
// changed. No key passes through here. Every line is the whole state, so a lost one costs nothing
// once the next arrives. ASCII only: any other byte kills `qmk console`.
//
//   wk: leader=desktop keys=0009 window=- turned=0 on=numpad
//     leader  the open leader table, or -
//     keys    the keys pressed since that led to a further level, as hex keycodes joined by dots, or -
//     window  what the knobs do (an enum window_modes name without WIN_), or -
//     turned  1 once a knob has moved in that mode
//     on      any of caps, numpad, fn, mouse, joined by commas, or -
//
// The reader (~/.config/quickshell-keyhints/reader.py) takes exactly this shape and drops anything
// else; change both together. Another leader table later: one more case where leader= is decided.
#ifdef CONSOLE_ENABLE
#include "print.h"

#define KEY_HINTS_DEPTH 4 // the desktop leader is held to two keys by its tests

typedef struct {
    bool     leader;
    uint8_t  depth;
    uint16_t keys[KEY_HINTS_DEPTH];
    uint8_t  window;
    bool     turned;
    bool     on[4];
} key_hints_t;

static const char *const key_hints_on[] = {"caps", "numpad", "fn", "mouse"}; // the order of key_hints_t.on

#define KEY_HINTS_MODE(mode_) [WIN_##mode_] = #mode_
static const char *const key_hints_modes[] = {KEY_HINTS_MODE(RESIZE), KEY_HINTS_MODE(SWAP),     KEY_HINTS_MODE(CARRY),
                                              KEY_HINTS_MODE(FLIP),   KEY_HINTS_MODE(FLIP_APP), KEY_HINTS_MODE(NUDGE)};

// Which keys lead to the child list that is open now? Fills keys[] from `depth` on; 0 = not found.
static uint8_t key_hints_path(const leader_node_t *rows, uint8_t count, const leader_node_t *open, uint16_t *keys, uint8_t depth) {
    if (depth >= KEY_HINTS_DEPTH) return 0;
    for (uint8_t i = 0; i < count; ++i) {
        if (rows[i].keys == NULL || rows[i].kid_count == 0) continue;
        keys[depth] = rows[i].keys[0];
        if (rows[i].kids == open) return depth + 1;
        const uint8_t found = key_hints_path(rows[i].kids, rows[i].kid_count, open, keys, depth + 1);
        if (found != 0) return found;
    }
    return 0;
}

static key_hints_t key_hints_now(void) {
    key_hints_t s;
    memset(&s, 0, sizeof s); // compared with memcmp
    if (super_leader_sequence_active() && active_rows == leader_rows_desktop) {
        s.leader = true;
        if (in_window && table_count != 0) {
            uint16_t keys[KEY_HINTS_DEPTH];
            s.depth = key_hints_path(leader_rows_desktop, sizeof(leader_rows_desktop) / sizeof(leader_rows_desktop[0]), tables[table_count - 1].rows, keys, 0);
            memcpy(s.keys, keys, s.depth * sizeof keys[0]);
        }
    }
    s.window = window_mode;
    s.turned = window_mode != WIN_NONE && window_turned;
    s.on[0]  = custom_mod_tap_caps_any();
    s.on[1]  = (layer_state & ((layer_state_t)1 << _NUMPAD)) != 0;
    s.on[2]  = (layer_state & ((layer_state_t)1 << _FN)) != 0;
    s.on[3]  = (layer_state & ((layer_state_t)1 << _MOUSE)) != 0;
    return s;
}

void key_hints_task(void) {
    static key_hints_t told; // all off, which is how the board starts
    const key_hints_t  s = key_hints_now();
    if (memcmp(&s, &told, sizeof s) == 0) return;
    told = s;
    uprintf("wk: leader=%s keys=", s.leader ? "desktop" : "-");
    for (uint8_t i = 0; i < s.depth; ++i) uprintf("%s%04X", i ? "." : "", s.keys[i]);
    uprintf("%s window=%s turned=%u on=", s.depth ? "" : "-", s.window == WIN_NONE ? "-" : key_hints_modes[s.window], s.turned);
    const char *join = "";
    for (uint8_t i = 0; i < sizeof s.on; ++i) {
        if (!s.on[i]) continue;
        uprintf("%s%s", join, key_hints_on[i]);
        join = ",";
    }
    uprintf("%s\n", *join ? "" : "-");
}
#endif
