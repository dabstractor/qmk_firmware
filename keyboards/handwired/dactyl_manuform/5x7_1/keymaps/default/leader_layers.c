// leader_layers.c — machinery for the LEADER SEQUENCES section of keymap.c.
// Write once, never touch: every leader definition — global, per-layer, extra
// leader keys, and the leader tree — lives in keymap.c; this file only turns
// those definitions into the super_leader module's runtime behavior.
// Full spec: LEADER_TREE_SPEC.md in the keyboard directory.
//
// HOW TO USE IT — all of this is written in keymap.c's LEADER SEQUENCES section
// (the trigger key row is the one exception, noted at the bottom):
//
//   LEADER_GLOBAL(                           // fires on every layer
//       L_FN((KC_SPC), clear_all_options),   // any handler by name
//       L_KEY((KC_X), KC_LEFT),              // keycode; re-enters process_record_user
//       L_STR((KC_P), "~/projects/"),        // leaf: types when P is pressed
//       L_STR((KC_C), "~/.config/", (        // parent: types NOW, then arms its children
//           L_STR((KC_T), "tmux"),           //   <leader> c t  ->  ~/.config/tmux
//           L_STR((KC_H), "hypr"),           //   <leader> c h  ->  ~/.config/hypr
//           L_STR((KC_N), "nvim", (          //   children nest without limit
//               L_STR((KC_I), "/init.lua"),  //     <leader> c n i  ->  ~/.config/nvim/init.lua
//           )),
//       )),
//   )
//   LEADER_LAYERS(                           // blocks: scoped to a layer, or to a
//       L_LAYER(_TERMINAL,                   //   host window. Each block brings
//           L_STR((KC_DOT), "~/.pi/agent/"),  //   its own trailing comma: add none.
//       ),
//       L_APP("tty$",                         // every window of a class; no layer spent
//           L_STR((KC_T), "tmux "),
//       ),
//       L_APP(WT("tty$", "^tmux attach*"),    // one window of it; shadows the class block
//           L_STR((KC_T), "thinkpad\n")
//       )
//   )
//   LEADER_NAMESPACE(HYPR_LEADER,            // a second leader key gets its own table:
//       L_STR((KC_R), "resize"),             //   same entry shapes, L_LAYER allowed inside,
//   )                                        //   and it never sees LEADER_GLOBAL's rows
//   … and its key, in CUSTOM_KEYS:  { HYPR_LEADER, L_START(HYPR_LEADER) },
//
// The third argument to any L_* entry is always a parenthesized list of children.
// A child that should not merely append backs over part of the parent's output:
//   L_STR((KC_R), L_BSPC(7) "projects/")     // under ~/.config/: erases "config/"
//
// After a parent's output, its child window stays armed for LEADER_TREE_CHILD_TIMEOUT
// ms (config.h; 0 = until the next key). Any key that is not one of its children
// closes the window and is typed normally; the parent's output is never undone.
//
// How it works (for the curious, not for editing):
//   * The module's own introspected table (super_leader.def) stays EMPTY. Matching
//     is driven entirely through the module's documented hooks, in precedence
//     order; the last match wins on an exact path collision, the whole node,
//     children included. Global entries first, then the L_LAYER blocks of every
//     layer live at the moment of each key (held or default — a higher layer
//     wins), then L_APP blocks for the focused app, then for the focused window.
//     Nothing is snapshotted: a layer switched on mid-sequence counts for the
//     next key, which is also the layer that key was resolved on.
//   * A parent that matches is handed to the engine wrapped in one callback. The
//     engine resolves it like any match and calls that callback to emit; the
//     callback then restarts the engine with the parent's children bound. All of
//     this is synchronous inside the parent's key event, so the window is armed
//     before any later key can arrive, and no engine code changes.
//   * L_FN callbacks ride the LEADER_BRIDGE trampoline from custom_keycodes.h.
#include QMK_KEYBOARD_H
#include "super_leader.h"
#include "notifier.h"   // qmk_notifier: the focused window, for L_APP blocks
#include "custom_keycodes.h"
#include "./layers.c"

#ifndef LEADER_TREE_CHILD_TIMEOUT
#error "Define LEADER_TREE_CHILD_TIMEOUT in config.h: ms to press the first child key after a parent (0 = until the next key)."
#endif
_Static_assert(LEADER_TREE_CHILD_TIMEOUT == 0 || LEADER_TREE_CHILD_TIMEOUT <= 30000,
               "LEADER_TREE_CHILD_TIMEOUT: 0 (indefinite) or at most 30000 ms");

// ---- Public entry macros (persistent — used by keymap.c's tables) ----------
// Entries are ordinary comma-separated initializer rows — standard C style,
// trailing comma optional. Inside L_LAYER blocks and child lists the same shapes
// apply. Every entry takes an optional third argument: ( children… ).
#define L_KEYS1_(...) (const uint16_t[]){ __VA_ARGS__, SUPER_LEADER_END }
#define L_KEYS(keys_) L_KEYS1_ keys_
#define L_PW(...) __VA_ARGS__ SS_TAP(X_ENTER) // password, then Enter

// L_BSPC(n): n backspaces, as a string fragment — the way a child edits its
// parent's output instead of just appending (L_REP is the general repeat: any
// fragment, n times; n is 1..16, anything else fails the build).
//   L_STR((KC_T), L_BSPC(6) "gecoach/")     // under "staffily/": -> stagecoach/
#define L_REP_1(x)  x
#define L_REP_2(x)  L_REP_1(x) L_REP_1(x)
#define L_REP_3(x)  L_REP_2(x) L_REP_1(x)
#define L_REP_4(x)  L_REP_2(x) L_REP_2(x)
#define L_REP_5(x)  L_REP_4(x) L_REP_1(x)
#define L_REP_6(x)  L_REP_4(x) L_REP_2(x)
#define L_REP_7(x)  L_REP_4(x) L_REP_3(x)
#define L_REP_8(x)  L_REP_4(x) L_REP_4(x)
#define L_REP_9(x)  L_REP_8(x) L_REP_1(x)
#define L_REP_10(x) L_REP_8(x) L_REP_2(x)
#define L_REP_11(x) L_REP_8(x) L_REP_3(x)
#define L_REP_12(x) L_REP_8(x) L_REP_4(x)
#define L_REP_13(x) L_REP_8(x) L_REP_5(x)
#define L_REP_14(x) L_REP_8(x) L_REP_6(x)
#define L_REP_15(x) L_REP_8(x) L_REP_7(x)
#define L_REP_16(x) L_REP_8(x) L_REP_8(x)
#define L_REP(n, x) L_REP_##n(x)
#define L_BSPC(n) L_REP(n, "\b")

// L_BOL / L_EOL: the line's start / end, as string fragments — Ctrl-A and
// Ctrl-E, which zsh's vi insert mode binds to beginning-of-line and
// end-of-line. The way a child prefixes or suffixes the parent's output
// without leaving insert mode:
//   L_STR((KC_N), L_BOL "nvim " L_EOL "\n")   // under a path: open it in nvim
// Not "\e" + vi commands: zsh-vi-mode holds ESC open for its escape-sequence
// window (ZVM_ESCAPE_KEYTIMEOUT) and swallows whatever is typed behind it,
// replaying a space as its stand-in "\s".
#define L_BOL SS_LCTL("a")
#define L_EOL SS_LCTL("e")

// LEADER_INSERT_KEY(str): the one key that puts the host's line editor back
// in insert mode. Sent once, right before the first text a sequence types
// (children inherit it: their parent's text already did), so a sequence
// fired from normal or visual mode lands as text instead of vi commands.
// One line in keymap.c; leave it out and the build fails to link.
#define LEADER_INSERT_KEY(str_) const char* const leader_insert_key = (str_)
extern const char* const leader_insert_key;

// zk-kb number codegen: single digit 0 = !-10, 1-9 = !-N (:N variant for 1);
// two digits 0X = !-10:X, NX = !-N:X. L_ZK_ALL expands to all 110 entries,
// comma-separated, no trailing comma — treat it like any other entry.
#define L_ZK(...) __VA_ARGS__ SS_TAP(X_TAB) // zk-kb command, then Tab
#define L_ZK_ENTRY_0(elem)     L_STR((KC_0, KC_##elem), L_ZK("!-10:" #elem))
#define L_ZK_ENTRY_N(cmd, elem) L_STR((KC_##cmd, KC_##elem), L_ZK("!-" #cmd ":" #elem))
#define L_ZK_CMD_ELEMS(cmd) \
    L_ZK_ENTRY_N(cmd, 0), L_ZK_ENTRY_N(cmd, 1), L_ZK_ENTRY_N(cmd, 2), L_ZK_ENTRY_N(cmd, 3), L_ZK_ENTRY_N(cmd, 4), \
    L_ZK_ENTRY_N(cmd, 5), L_ZK_ENTRY_N(cmd, 6), L_ZK_ENTRY_N(cmd, 7), L_ZK_ENTRY_N(cmd, 8), L_ZK_ENTRY_N(cmd, 9)
#define L_ZK_ALL \
    L_STR((KC_0), L_ZK("!-10")), L_STR((KC_1), L_ZK("!-1:1")), L_STR((KC_2), L_ZK("!-2")), \
    L_STR((KC_3), L_ZK("!-3")), L_STR((KC_4), L_ZK("!-4")), L_STR((KC_5), L_ZK("!-5")), \
    L_STR((KC_6), L_ZK("!-6")), L_STR((KC_7), L_ZK("!-7")), L_STR((KC_8), L_ZK("!-8")), \
    L_STR((KC_9), L_ZK("!-9")), \
    L_ZK_ENTRY_0(0), L_ZK_ENTRY_0(1), L_ZK_ENTRY_0(2), L_ZK_ENTRY_0(3), L_ZK_ENTRY_0(4), \
    L_ZK_ENTRY_0(5), L_ZK_ENTRY_0(6), L_ZK_ENTRY_0(7), L_ZK_ENTRY_0(8), L_ZK_ENTRY_0(9), \
    L_ZK_CMD_ELEMS(1), L_ZK_CMD_ELEMS(2), L_ZK_CMD_ELEMS(3), L_ZK_CMD_ELEMS(4), \
    L_ZK_CMD_ELEMS(5), L_ZK_CMD_ELEMS(6), L_ZK_CMD_ELEMS(7), L_ZK_CMD_ELEMS(8), \
    L_ZK_CMD_ELEMS(9)

// Argument-count overloading: the two-argument forms are exactly the old rows.
#define LEADER_ARG3_(_1, _2, _3, N, ...) N
#define LEADER_EXPAND_(...) __VA_ARGS__
#define L_ENTRY_(name_, ...) LEADER_EXPAND_(LEADER_ARG3_(__VA_ARGS__, name_##_3_, name_##_2_)(__VA_ARGS__))
#define L_KIDS_(...)  (const leader_node_t[]){ __VA_ARGS__ }
#define L_KIDS_N_(...) (sizeof(L_KIDS_(__VA_ARGS__)) / sizeof(leader_node_t))
#define L_ROW_(keys_, out_)          { .keys = L_KEYS(keys_), .output = (out_) }
#define L_ROW_K_(keys_, out_, kids_) { .keys = L_KEYS(keys_), .output = (out_), .kids = L_KIDS_ kids_, .kid_count = L_KIDS_N_ kids_ }
#define L_STR(...) L_ENTRY_(L_STR, __VA_ARGS__)
// Every L_STR sends through leader_send_string — leaf or parent — so the
// host's insert key goes ahead of the first text a sequence types.
#define LEADER_STR(str_) (super_leader_output_t){ .fn = leader_send_string, .param = { .user_data = (void*)PSTR(str_) } }
#define L_STR_2_(keys_, str_) L_ROW_(keys_, LEADER_STR(str_))
#define L_STR_3_(keys_, str_, kids_) L_ROW_K_(keys_, LEADER_STR(str_), kids_)
#define L_KEY(...) L_ENTRY_(L_KEY, __VA_ARGS__)
#define L_KEY_2_(keys_, kc_) L_ROW_(keys_, SUPER_LEADER_KEY(kc_))
#define L_KEY_3_(keys_, kc_, kids_) L_ROW_K_(keys_, SUPER_LEADER_KEY(kc_), kids_)
#define L_UNI(...) L_ENTRY_(L_UNI, __VA_ARGS__)
#define L_UNI_2_(keys_, str_) L_ROW_(keys_, SUPER_LEADER_UNI(str_))
#define L_UNI_3_(keys_, str_, kids_) L_ROW_K_(keys_, SUPER_LEADER_UNI(str_), kids_)
#define L_FN(...) L_ENTRY_(L_FN, __VA_ARGS__)
#define L_FN_2_(keys_, fn_)   L_ROW_(keys_, SUPER_LEADER_FUN(LEADER_BRIDGE(fn_), fn_))
#define L_FN_3_(keys_, fn_, kids_) L_ROW_K_(keys_, SUPER_LEADER_FUN(LEADER_BRIDGE(fn_), fn_), kids_)

// A per-layer block is one tagged row whose entries ride in .kids. The tag is the
// app layer + 1, so 0 stays free for "every layer". The row ends in a comma, so
// blocks sit back to back without one between them, as keymap.c already does.
#define L_LAYER(layer_, ...)                                                                      \
    { .keys = NULL, .layer = (layer_) + 1, .kids = L_KIDS_(__VA_ARGS__), .kid_count = L_KIDS_N_(__VA_ARGS__) },

// An app block: its entries apply while the host reports a window matching
// pattern_ — a class glob, or WT(class, title) for one window of it; the same
// strings DEFINE_SERIAL_LAYERS uses (serial_command.c). No layer is spent. Sits
// in LEADER_LAYERS beside the L_LAYER blocks. At least one entry: an empty block
// would be silently dead.
#define L_APP(pattern_, first_, ...)                                                             \
    { .keys = NULL, .app = (pattern_), .kids = L_KIDS_(first_, __VA_ARGS__),                    \
      .kid_count = L_KIDS_N_(first_, __VA_ARGS__) },

// Table wrappers — entry counts are derived from sizeof, so entries are
// plain comma-separated rows and a trailing comma is genuinely optional.
#define LEADER_GLOBAL(...)                                                 \
    const leader_node_t leader_seqs_global[] = { __VA_ARGS__ };            \
    const uint8_t leader_seqs_global_count =                               \
        sizeof(leader_seqs_global) / sizeof(leader_seqs_global[0]);
#define LEADER_LAYERS(...) \
    const leader_node_t leader_layer_rows[] = { __VA_ARGS__ }; \
    const uint8_t leader_layer_rows_count = sizeof(leader_layer_rows) / sizeof(leader_layer_rows[0]);

// LEADER_NAMESPACE(NAME, first row, more rows…) — the table of a second leader
// key. Keying that key with L_START(NAME) in CUSTOM_KEYS opens this table and
// only this table. Zero rows cannot compile: an empty table would make the key
// silently dead.
#define LEADER_CAT_(a_, b_) a_##b_
#define LEADER_CAT(a_, b_) LEADER_CAT_(a_, b_)
#define LEADER_NAMESPACE(id_, first_, ...)                                             \
    static const leader_node_t LEADER_CAT(leader_rows_, id_)[] = { first_, __VA_ARGS__ }; \
    _Static_assert(sizeof(LEADER_CAT(leader_rows_, id_)) > 0,                         \
                   "LEADER_NAMESPACE(" #id_ "): an empty table would make the key dead"); \
    void LEADER_CAT(leader_start_, id_)(uint16_t keycode, keyrecord_t* record) {      \
        (void)keycode; (void)record;                                                  \
        leader_trigger(LEADER_CAT(leader_rows_, id_),                                 \
                       sizeof(LEADER_CAT(leader_rows_, id_)) / sizeof(leader_node_t)); \
    }
#define L_START(id_) LEADER_CAT(leader_start_, id_)

typedef struct leader_node {
    const uint16_t*           keys;       // key path, relative to this node's table
    super_leader_output_t     output;
    const struct leader_node* kids;       // a parent's children, or a layer block's entries
    uint8_t                   kid_count;
    uint8_t                   layer;      // LEADER_LAYER_ANY, or (app layer + 1) for an L_LAYER block
    const char*              app;        // L_APP: host pattern (class, or WT(class, title)); NULL otherwise
} leader_node_t;

// Defined in keymap.c (LEADER SEQUENCES section) via the wrappers above.
extern const leader_node_t leader_seqs_global[];
extern const uint8_t       leader_seqs_global_count;
extern const leader_node_t leader_layer_rows[];
extern const uint8_t       leader_layer_rows_count;


enum { LEADER_LAYER_ANY = 0 };

// ---- Runtime state -----------------------------------------------------------
static const leader_node_t* active_rows;    // trunk or namespace table the current sequence belongs to
static uint8_t               active_count;
static const leader_node_t* bound_rows;     // table the current sequence matches against
static uint8_t               bound_count;
static const leader_node_t* bound_extra;     // the trunk's LEADER_LAYERS rows; NULL for a namespace or a window
static uint8_t               bound_extra_count;
static const leader_node_t* pending_kids;   // children to bind when the engine next starts
static uint8_t               pending_count;
static bool     in_window;                  // the current sequence is a child window
static bool     first_key_seen;             // a key has been typed in this window
static bool     insert_armed;               // the next string typed in this sequence is its first
static uint16_t window_ms = LEADER_TREE_CHILD_TIMEOUT;  // 0 = no timeout
static uint16_t deadline;
static keypos_t noted_pos;                  // where the last physical key went down

// Set aside held and latched modifiers around an engine (re)start. The engine
// resolves an empty sequence at once when any modifier is active, which would
// kill both a leader started with a latched Shift and every child window that
// follows one. Nothing is reported in between, so the host sees no change.
static void leader_start_engine(void) {
    const uint8_t mods = get_mods();
#ifndef NO_ACTION_ONESHOT
    const uint8_t oneshot = get_oneshot_mods();
    clear_oneshot_mods();
#endif  // NO_ACTION_ONESHOT
    clear_mods();
    super_leader_start();
    set_mods(mods);
#ifndef NO_ACTION_ONESHOT
    set_oneshot_mods(oneshot);
#endif  // NO_ACTION_ONESHOT
}

// A parent's L_KEY output: tapped rather than held, since a window opens next.
// Both halves re-enter process_record_user, exactly like a leaf L_KEY does.
static void leader_tap(uint16_t keycode) {
    keyrecord_t rec;
    memset(&rec, 0, sizeof rec);
    rec.keycode       = keycode;
    rec.event.key     = noted_pos;
    rec.event.pressed = true;
    rec.event.time    = timer_read();
    process_record(&rec);
    rec.event.pressed = false;
    rec.event.time    = timer_read();
    process_record(&rec);
}

// The first text a sequence types: the host's insert key goes first. Sent
// with no modifier held (a held Shift would make it another key); nothing is
// reported in between, so the host sees no change.
static void leader_insert_mode(void) {
    if (!insert_armed) return;
    insert_armed = false;
    const uint8_t mods = get_mods();
#ifndef NO_ACTION_ONESHOT
    const uint8_t oneshot = get_oneshot_mods();
    clear_oneshot_mods();
#endif  // NO_ACTION_ONESHOT
    clear_mods();
    send_string_P(leader_insert_key);
    set_mods(mods);
#ifndef NO_ACTION_ONESHOT
    set_oneshot_mods(oneshot);
#endif  // NO_ACTION_ONESHOT
}

static void leader_send_string(void* user_data) {
    leader_insert_mode();
    super_leader_send_string(user_data);
}

// Runs as the engine's match callback for a parent: emit, then arm its children.
static void leader_emit_node(void* user_data) {
    const leader_node_t* node = user_data;
    if (node->output.fn != NULL) {
        node->output.fn(node->output.param.user_data);
    } else {
        leader_tap(node->output.param.keycode);
    }
    if (node->kid_count == 0 || super_leader_sequence_active()) return;  // a handler that started a sequence wins
    pending_kids  = node->kids;
    pending_count = node->kid_count;
    leader_start_engine();
}

// ---- Engine hooks ------------------------------------------------------------

// A leader key was tapped. The same key tapped again cancels, as it always has;
// a different leader key cancels the running sequence and opens its own table.
void leader_trigger(const leader_node_t* rows, uint8_t count) {
    if (super_leader_sequence_active()) {
        super_leader_cancel();
        if (active_rows == rows) return;
    }
    active_rows  = rows;
    active_count = count;
    leader_start_engine();
}

// The main leader key's tap (TD_LEAD_FN, via tap_dance.c).
void leader_toggle(void) { leader_trigger(leader_seqs_global, leader_seqs_global_count); }

void leader_tree_set_window_ms(uint16_t ms) { window_ms = ms; }

void super_leader_start_user(void) {
    if (pending_kids != NULL) {               // a child window
        bound_rows      = pending_kids;
        bound_count     = pending_count;
        pending_kids    = NULL;
        bound_extra     = NULL;
        bound_extra_count = 0;
        in_window       = true;
        first_key_seen  = false;
        deadline        = (window_ms != 0) ? (uint16_t)(timer_read() + window_ms) : 0;
    } else {                                 // the trunk, or a namespace
        const bool trunk = (active_rows == leader_seqs_global);
        bound_rows      = active_rows;
        bound_count     = active_count;
        bound_extra     = trunk ? leader_layer_rows : NULL;
        bound_extra_count = trunk ? leader_layer_rows_count : 0;
        in_window      = false;
        first_key_seen = false;
        insert_armed   = true;
    }
}

// Classify one node against the typed prefix: diverged, a full match (the last
// one wins, so later tables shadow earlier ones), or an entry that continues.
static void leader_classify(const leader_node_t* node, const uint16_t* seq, uint8_t num_seq,
                            const leader_node_t** hit, bool* longer) {
    uint8_t i = 0;
    while (i < num_seq && pgm_read_word(&node->keys[i]) == seq[i]) ++i;
    if (i < num_seq) return;
    if (pgm_read_word(&node->keys[num_seq]) == SUPER_LEADER_END) *hit = node;
    else *longer = true;
}

// Which rows are which: an entry carries a key path; a block carries entries in
// .kids and is tagged with a host pattern (L_APP) or a layer (L_LAYER).
static bool leader_is_entry(const leader_node_t* row) {
    return row->app == NULL && row->layer == LEADER_LAYER_ANY;
}
static bool leader_block_is_titled(const leader_node_t* row) {
    return row->app != NULL && strchr(row->app, GS_DELIMITER[0]) != NULL;
}

// Every layer contributing to the keymap right now — held (layer_state) or
// default (default_layer_state). Read per key, never snapshotted: a layer
// switched on mid-sequence counts for the next key, which is the very layer
// that key was resolved on.
static layer_state_t leader_live_layers(void) { return layer_state | default_layer_state; }

static void leader_scan_entries(const leader_node_t* rows, uint8_t count, const uint16_t* seq, uint8_t num_seq,
                                const leader_node_t** hit, bool* longer) {
    for (uint8_t i = 0; i < count; ++i)
        if (leader_is_entry(&rows[i])) leader_classify(&rows[i], seq, num_seq, hit, longer);
}

// L_APP blocks matching the focused window: the app-wide ones, or the window
// ones when .titled. Both tiers go through the notifier's own matcher; with no
// host context yet (ctx == ""), no app block applies.
static void leader_scan_app(const leader_node_t* rows, uint8_t count, const uint16_t* seq, uint8_t num_seq,
                            const char* ctx, bool titled, const leader_node_t** hit, bool* longer) {
    for (uint8_t i = 0; i < count; ++i) {
        const leader_node_t* row = &rows[i];
        if (row->app == NULL || leader_block_is_titled(row) != titled) continue;
        if (ctx[0] != '\0' && match_pattern(row->app, ctx, false))
            for (uint8_t j = 0; j < row->kid_count; ++j) leader_classify(&row->kids[j], seq, num_seq, hit, longer);
    }
}

// L_LAYER blocks of every live layer, lowest first, so a higher layer's match
// lands last and wins.
static void leader_scan_layers(const leader_node_t* rows, uint8_t count, const uint16_t* seq, uint8_t num_seq,
                               layer_state_t live, const leader_node_t** hit, bool* longer) {
    for (uint8_t l = 0; l < 32; ++l) {
        if (!(live & ((layer_state_t)1 << l))) continue;
        for (uint8_t i = 0; i < count; ++i) {
            const leader_node_t* row = &rows[i];
            if (row->app == NULL && row->layer == (uint8_t)(l + 1))
                for (uint8_t j = 0; j < row->kid_count; ++j) leader_classify(&row->kids[j], seq, num_seq, hit, longer);
        }
    }
}

void super_leader_add_user(const uint16_t* seq, uint8_t num_seq, bool* partial) {
    if (in_window && num_seq > 0) first_key_seen = true;
    const leader_node_t* hit    = NULL;
    bool                 longer = false;
    const layer_state_t  live   = leader_live_layers();
    const char* const    ctx    = notifier_current_context();
    // Both tables at every tier; the last match wins. Entries, then the live
    // layers' blocks, then app blocks, then window blocks. LEADER_LAYERS is the
    // second table, so it lands after the trunk's own rows at every tier.
    const leader_node_t* tables[2] = {bound_rows, bound_extra};
    const uint8_t        counts[2] = {bound_count, bound_extra_count};
    for (uint8_t t = 0; t < 2; ++t) leader_scan_entries(tables[t], counts[t], seq, num_seq, &hit, &longer);
    for (uint8_t t = 0; t < 2; ++t) leader_scan_layers(tables[t], counts[t], seq, num_seq, live, &hit, &longer);
    for (uint8_t t = 0; t < 2; ++t) leader_scan_app(tables[t], counts[t], seq, num_seq, ctx, false, &hit, &longer);
    for (uint8_t t = 0; t < 2; ++t) leader_scan_app(tables[t], counts[t], seq, num_seq, ctx, true, &hit, &longer);
    if (hit == NULL) {
        if (longer) *partial = true;
        return;
    }
    // A parent goes to the engine as a callback so the children can be armed
    // after its output. It reports no continuation, so it resolves on the press.
    super_leader_set_match(hit->kid_count != 0 ? SUPER_LEADER_FUN(leader_emit_node, (void*)hit) : hit->output);
    if (longer) *partial = true;
}

void super_leader_end_user(bool successful_match) {
    (void)successful_match;  // a parent's window is armed by its own emit callback, after this
    in_window      = false;
    first_key_seen = false;
    pending_kids   = NULL;
    pending_count  = 0;
}

// ---- QMK hooks this machinery owns -------------------------------------------
// keymap.c defines neither. If it ever needs to, rename these and call both.

// Child-window timeout. The engine's own timer never fires here: the trunk has
// no initial timeout, and a window has no keys yet.
void housekeeping_task_user(void) {
    if (in_window && !first_key_seen && deadline != 0 && super_leader_sequence_active() &&
        timer_expired(timer_read(), deadline)) {
        super_leader_cancel();
    }
}

// Remember where the last physical key went down, so a parent's tapped L_KEY
// re-enters with the position the engine gives a held leaf L_KEY.
bool pre_process_record_user(uint16_t keycode, keyrecord_t* record) {
    (void)keycode;
    if (record->event.pressed) noted_pos = record->event.key;
    return true;  // keep the rest of the pre-process chain
}

// ---- Which-key feed ------------------------------------------------------------
// The entries the NEXT key can match right now, before any key of the current
// sequence is typed. Returns how many were written to out (at most max).
// Append to out[] (at most max) the entries the next key can match in one
// table. Display order only; precedence lives in super_leader_add_user.
static uint8_t leader_collect(const leader_node_t* rows, uint8_t count, const leader_node_t** out, uint8_t max, uint8_t n) {
    const layer_state_t live = leader_live_layers();
    const char* const   ctx  = notifier_current_context();
    for (uint8_t i = 0; i < count && n < max; ++i) {
        const leader_node_t* row = &rows[i];
        bool on = leader_is_entry(row);
        if (!on && row->app != NULL) on = (ctx[0] != '\0') && match_pattern(row->app, ctx, false);
        if (!on && row->layer != LEADER_LAYER_ANY) on = (live & ((layer_state_t)1 << (row->layer - 1))) != 0;
        if (!on) continue;
        if (leader_is_entry(row)) { out[n++] = row; continue; }
        for (uint8_t j = 0; j < row->kid_count && n < max; ++j) out[n++] = &row->kids[j];
    }
    return n;
}

uint8_t leader_tree_next(const leader_node_t** out, uint8_t max) {
    if (!super_leader_sequence_active() || first_key_seen) return 0;
    return leader_collect(bound_extra, bound_extra_count, out, max,
                          leader_collect(bound_rows, bound_count, out, max, 0));
}
