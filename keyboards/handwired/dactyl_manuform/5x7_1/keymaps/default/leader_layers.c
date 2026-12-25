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
//       L_LAYER(_TERMINAL,                   //   host window, comma-separated
//           L_STR((KC_DOT), "~/.pi/agent/"),  //   like every other row.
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
// A child list used in more than one place gets a name, and is stored once:
//   LEADER_BRANCH(config_dir, L_STR((KC_T), "tmux/"), L_STR((KC_H), "hypr/"))
//   L_GRAFT((KC_C), "~/.config/", config_dir)      // the same children under any text
//   L_GRAFT((KC_C), ":e ~/.config/", config_dir)
// L_LAYER and L_APP blocks work inside child lists too: "the same, except here".
//
// Several rows on one key MERGE. The highest-ranked one is typed; the children of
// all of them are armed. Each row's children keep the text their own parent typed:
// choosing a child of a hidden row retypes just the part of the line that differs.
// LEADER_TREE_NEXT_KEY (config.h) swaps the typed row for the next one that matched.
// A row that does more than type (Enter, a chord, a handler) cannot be untyped, so
// after one of those only its own children continue.
//
// After a parent's output, its child window stays armed for LEADER_TREE_CHILD_TIMEOUT
// ms (config.h; 0 = until the next key). Any key that is not one of its children
// closes the window and is typed normally; the parent's output is never undone.
//
// How it works (for the curious, not for editing):
//   * The module's own introspected table (super_leader.def) stays EMPTY. Matching
//     is driven entirely through the module's documented hooks, in precedence
//     order; the last match is typed, and the other matches
//     still contribute their children. Global entries first, then the L_LAYER blocks of every
//     layer live at the moment of each key (held or default — a higher layer
//     wins), then L_APP blocks for the focused app, then for the focused window.
//     Nothing is snapshotted: a layer switched on mid-sequence counts for the
//     next key, which is also the layer that key was resolved on.
//   * A parent that matches is handed to the engine wrapped in one callback. The
//     engine resolves it like any match and calls that callback to emit; the
//     callback then restarts the engine with every match's children bound. All of
//     this is synchronous inside the parent's key event, so the window is armed
//     before any later key can arrive, and no engine code changes.
//   * L_FN callbacks ride the LEADER_BRIDGE trampoline from custom_keycodes.h.
#include QMK_KEYBOARD_H
#include "super_leader.h"
#include "notifier.h"   // qmk_notifier: the focused window, for L_APP blocks
#include "custom_keycodes.h"
#include "./layers.c"
#ifdef CONSOLE_ENABLE
#include "print.h"
void key_hints_task(void);
#endif

#ifndef LEADER_TREE_CHILD_TIMEOUT
#error "Define LEADER_TREE_CHILD_TIMEOUT in config.h: ms to press the first child key after a parent (0 = until the next key)."
#endif
#ifndef LEADER_ROLL_MS
#error "Define LEADER_ROLL_MS in config.h: ms a leader letter waits for a second key."
#endif
_Static_assert(LEADER_ROLL_MS >= 50 && LEADER_ROLL_MS <= 2000, "config.h: LEADER_ROLL_MS must be 50 to 2000");
_Static_assert(LEADER_ROLL_SLOW_MS >= LEADER_ROLL_MS && LEADER_ROLL_SLOW_MS <= 10000, "config.h: LEADER_ROLL_SLOW_MS must be LEADER_ROLL_MS to 10000");
#ifndef LEADER_TREE_NEXT_KEY
#define LEADER_TREE_NEXT_KEY KC_EQL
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
#define L_BSPC(n)   L_REP(n, "\b")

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

// L_WORD_B / L_WORD_E: vim's B and E: to the start / just past the end of the
// space-separated word, whatever it is.
//   L_STR((KC_P3), L_WORD_B "http://" L_WORD_E ":80")   // 10.0.0.1 -> http://10.0.0.1:80
// On text this sequence typed, the edit is worked out here (leader_resolve_text) and only
// the result is typed, so it works in every app. End such a string with L_WORD_E.
// On any other text the keys themselves go out: Ctrl+Shift+Left/Right, which zsh binds
// (~/.config/zsh/keybindings.zsh) and a browser would take as "select a word".
#define L_WORD_B SS_LCTL(SS_LSFT(SS_TAP(X_LEFT)))
#define L_WORD_E SS_LCTL(SS_LSFT(SS_TAP(X_RIGHT)))

// L_UNPICK: close the completion picker a parent's "\t" opened, then edit the line.
//   L_STR((KC_U), L_UNPICK L_BSPC(4) "ubular")   // under "tmux-\t": -> tubular
// Ctrl-G, not Escape: fzf reads Escape + Backspace as Alt-Backspace and loses keys.
#define L_UNPICK SS_LCTL("g")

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
// Every L_STR sends through leader_send_string, which marks very short text (see there).
#define LEADER_STR(str_) (super_leader_output_t){ .fn = leader_send_string, .param = { .user_data = (void*)PSTR(str_) } }
#define L_STR_2_(keys_, str_) L_ROW_(keys_, LEADER_STR(str_))
#define L_STR_3_(keys_, str_, kids_) L_ROW_K_(keys_, LEADER_STR(str_), kids_)
// A named child list, and a row that hangs one under any text. Stored once.
#define LEADER_BRANCH(name_, ...) static const leader_node_t name_[] = { __VA_ARGS__ };
#define L_GRAFT(keys_, str_, branch_) \
    { .keys = L_KEYS(keys_), .output = LEADER_STR(str_), .kids = (branch_), .kid_count = sizeof(branch_) / sizeof((branch_)[0]) }
#define L_KEY(...) L_ENTRY_(L_KEY, __VA_ARGS__)
#define L_KEY_2_(keys_, kc_) L_ROW_(keys_, SUPER_LEADER_KEY(kc_))
#define L_KEY_3_(keys_, kc_, kids_) L_ROW_K_(keys_, SUPER_LEADER_KEY(kc_), kids_)
// A chord sent straight to the host: no layer, Vim mode or handler here can touch it.
#define L_CHORD(...) L_ENTRY_(L_CHORD, __VA_ARGS__)
#define LEADER_CHORD(kc_) (super_leader_output_t){ .fn = leader_send_chord, .param = { .user_data = (void*)(uintptr_t)(kc_) } }
#define L_CHORD_2_(keys_, kc_) L_ROW_(keys_, LEADER_CHORD(kc_))
#define L_CHORD_3_(keys_, kc_, kids_) L_ROW_K_(keys_, LEADER_CHORD(kc_), kids_)
// L_ROLL((keys), chord, (children)): a chord with rarer variations behind it. It waits
// LEADER_ROLL_MS (LEADER_ROLL_SLOW_MS after a hesitation) for one of its children: that child runs instead, anything else (or
// nothing) sends the chord. Use L_CHORD when there are no children: that is instant.
#define L_ROLL(keys_, kc_, kids_) \
    { .keys = L_KEYS(keys_), .output = LEADER_CHORD(kc_), .late = true, .kids = L_KIDS_ kids_, .kid_count = L_KIDS_N_ kids_ }
// L_WINDOW((keys), WIN_...[, (children)]): what the knobs do next (window_mode.c).
#define L_WINDOW(...) L_ENTRY_(L_WINDOW, __VA_ARGS__)
#define LEADER_WINDOW(mode_) SUPER_LEADER_FUN(window_mode_start, (void*)(uintptr_t)(mode_))
#define L_WINDOW_2_(keys_, mode_) L_ROW_(keys_, LEADER_WINDOW(mode_))
#define L_WINDOW_3_(keys_, mode_, kids_) L_ROW_K_(keys_, LEADER_WINDOW(mode_), kids_)
#define L_UNI(...) L_ENTRY_(L_UNI, __VA_ARGS__)
#define L_UNI_2_(keys_, str_) L_ROW_(keys_, SUPER_LEADER_UNI(str_))
#define L_UNI_3_(keys_, str_, kids_) L_ROW_K_(keys_, SUPER_LEADER_UNI(str_), kids_)
#define L_FN(...) L_ENTRY_(L_FN, __VA_ARGS__)
#define L_FN_2_(keys_, fn_)   L_ROW_(keys_, SUPER_LEADER_FUN(LEADER_BRIDGE(fn_), fn_))
#define L_FN_3_(keys_, fn_, kids_) L_ROW_K_(keys_, SUPER_LEADER_FUN(LEADER_BRIDGE(fn_), fn_), kids_)

// A per-layer block is one tagged row whose entries ride in .kids. The tag is the
// app layer + 1, so 0 stays free for "every layer". Blocks are separated
// by commas like every other row, and the last one may keep its comma.
#define L_LAYER(layer_, ...)                                                                      \
    { .keys = NULL, .layer = (layer_) + 1, .kids = L_KIDS_(__VA_ARGS__), .kid_count = L_KIDS_N_(__VA_ARGS__) }

// An app block: its entries apply while the host reports a window matching
// pattern_ — a class glob, or WT(class, title) for one window of it; the same
// strings DEFINE_SERIAL_LAYERS uses (serial_command.c). No layer is spent. Sits
// in LEADER_LAYERS beside the L_LAYER blocks. At least one entry: an empty block
// would be silently dead. Write the title as you see it: the notifier drops every
// non-ASCII character from titles, and leader_app_matches drops them here too. Each
// block's match or miss is printed to the console whenever the focused window changes.
#define L_APP(pattern_, first_, ...)                                                             \
    { .keys = NULL, .app = (pattern_), .kids = L_KIDS_(first_, __VA_ARGS__),                    \
      .kid_count = L_KIDS_N_(first_, __VA_ARGS__) }

// Table wrappers — entry counts are derived from sizeof, so entries are
// plain comma-separated rows and a trailing comma is genuinely optional.
#define LEADER_GLOBAL(...)                                                 \
    const leader_node_t leader_seqs_global[] = { __VA_ARGS__ };            \
    const uint8_t leader_seqs_global_count =                               \
        sizeof(leader_seqs_global) / sizeof(leader_seqs_global[0]);
#define LEADER_LAYERS(...) \
    const leader_node_t leader_layer_rows[] = { __VA_ARGS__ }; \
    const uint8_t leader_layer_rows_count = sizeof(leader_layer_rows) / sizeof(leader_layer_rows[0]);

// A namespace closes by itself after LEADER_TREE_CHILD_TIMEOUT, so a stray tap of
// its key cannot turn a letter typed later into a command. Its key again closes it.
//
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
        (void)record;                                                                 \
        if (leader_just_closed(LEADER_CAT(leader_rows_, id_), keycode)) return;       \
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
    bool                      late;       // L_ROLL: hold the output back until no child can follow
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

// Every list the next key is matched against, lowest rank first, each with the text
// its author assumed was on screen when its rows were written.
#define LEADER_MERGE_MAX 8    // lists live at once, and rows matching one key; past this the lowest drop out
#define LEADER_TEXT_MAX  160  // longest text a sequence can retype; anything longer is sent as is
typedef struct {
    const leader_node_t* rows;
    uint8_t              count;
    char                 text[LEADER_TEXT_MAX];
} leader_table_t;
static leader_table_t tables[LEADER_MERGE_MAX];
static uint8_t        table_count;
static bool           window_pending;           // tables[] was filled for a child window about to open
static char           screen[LEADER_TEXT_MAX];  // what this sequence has typed so far

// The rows that matched the current key, lowest rank first.
typedef struct {
    const leader_node_t* node;
    uint8_t              table;
} leader_hit_t;
static leader_hit_t hits[LEADER_MERGE_MAX];
static uint8_t      hit_count;

// The same rows once resolved. The last one is on screen; NEXT_KEY rotates them.
typedef struct {
    const leader_node_t* node;
    bool                 plain;                  // text only, so it can be retyped
    char                 base[LEADER_TEXT_MAX];  // the text it builds on
    char                 text[LEADER_TEXT_MAX];  // the text it leaves behind, when plain
} leader_choice_t;
static leader_choice_t choices[LEADER_MERGE_MAX];
static uint8_t         choice_count;

static bool     in_window;                  // the current sequence is a child window
static bool     first_key_seen;             // a key has been typed in this window
static bool     text_sent;                  // this sequence has already typed something
static uint16_t window_ms = LEADER_TREE_CHILD_TIMEOUT;  // 0 = no timeout
static uint16_t deadline;
static const leader_node_t* closed_rows;    // the table an unknown key just closed…
static uint16_t               closed_key;    // …and that key, until the next press
static uint16_t opened_at;                  // when the namespace opened
static uint16_t roll_ms;                    // how long late_node waits
static const leader_node_t* late_node;     // an L_ROLL row whose chord is still held back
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

// The first text of a sequence, when it opens with only one or two characters,
// goes out as X, Backspace, X...: "." is sent as ".", Backspace, ".". A text
// field ends up with exactly the row's text; zsh in vi normal mode, which knows
// longer strings by their speed, knows these by that shape and types them
// instead of running them (~/.config/zsh/macro-burst.zsh). Only plain
// characters are marked, never a control key, a space or an SS_* code.
static void leader_send_string(void* user_data) {
    const char* str   = user_data;
    uint8_t     plain = 0;  // plain characters the string opens with; 3 is enough to know
    while (plain < 3) {
        const uint8_t c = pgm_read_byte(&str[plain]);
        if (c <= ' ' || c > '~') break;
        ++plain;
    }
    if (!text_sent && (plain == 1 || plain == 2)) {
        const char mark[] = {(char)pgm_read_byte(str), '\b', '\0'};
        send_string(mark);
    }
    text_sent = true;
    super_leader_send_string(user_data);
}

// Work out the text `node` leaves behind when typed after `from`. False when that
// is unknowable: a handler, a keycode, a control key, or an erase past the start.
static bool leader_resolve_text(const char* from, const leader_node_t* node, char* to) {
    if (node->output.fn != leader_send_string) return false;
    size_t n  = strlen(from);
    size_t at = n;  // the cursor; only L_WORD_B / L_WORD_E move it off the end
    memcpy(to, from, n + 1);
    const char* str = node->output.param.user_data;
    for (char c; (c = (char)pgm_read_byte(str)) != '\0'; ++str) {
        if (strncmp(str, L_WORD_B, sizeof(L_WORD_B) - 1) == 0) {
            while (at > 0 && to[at - 1] == ' ') --at;
            while (at > 0 && to[at - 1] != ' ') --at;
            str += sizeof(L_WORD_B) - 2;
        } else if (strncmp(str, L_WORD_E, sizeof(L_WORD_E) - 1) == 0) {
            while (at < n && to[at] == ' ') ++at;
            while (at < n && to[at] != ' ') ++at;
            str += sizeof(L_WORD_E) - 2;
        } else if (c == '\b') {
            if (at == 0) return false;
            memmove(&to[at - 1], &to[at], n - at + 1);
            --at;
            --n;
        } else if (c < ' ' || c > '~' || n + 1 >= LEADER_TEXT_MAX) {
            return false;
        } else {
            memmove(&to[at + 1], &to[at], n - at + 1);
            to[at++] = c;
            ++n;
        }
    }
    return at == n;  // a line is retyped from its end, so the cursor has to finish there
}

// Make the line read `want`, retyping only what differs from what is there.
static void leader_show(const char* want) {
    static char buf[2 * LEADER_TEXT_MAX];
    size_t      same = 0;
    size_t      n    = 0;
    while (screen[same] != '\0' && screen[same] == want[same]) ++same;
    for (size_t i = strlen(screen); i > same; --i) buf[n++] = '\b';
    strcpy(buf + n, want + same);
    if (buf[0] != '\0') leader_send_string(buf);
    strcpy(screen, want);
}

static void leader_add_table(const leader_node_t* node, const char* text) {
    tables[table_count].rows  = node->kids;
    tables[table_count].count = node->kid_count;
    strcpy(tables[table_count++].text, text);
}

static void leader_send_late(void) {
    const leader_node_t* node = late_node;
    late_node                 = NULL;
    if (node != NULL) node->output.fn(node->output.param.user_data);
}

// Type the top choice and arm the children of every choice.
static void leader_apply_choices(void) {
    const leader_choice_t* top = &choices[choice_count - 1];
    table_count = 0;
    if (top->plain) {
        leader_show(top->text);
        for (uint8_t i = 0; i < choice_count; ++i) {
            if (choices[i].plain && choices[i].node->kid_count != 0) leader_add_table(choices[i].node, choices[i].text);
        }
    } else {
        // More than text: put the line it expects back first, then let it run. From
        // here on the line is unknown, so nothing before it can be retyped.
        const leader_node_t* node = top->node;
        leader_show(top->base);
        choice_count = 0;
        screen[0]    = '\0';
        if (node->late) {
            late_node = node;
            roll_ms   = (timer_elapsed(opened_at) >= LEADER_SLOW_AFTER) ? LEADER_ROLL_SLOW_MS : LEADER_ROLL_MS;
        } else if (node->output.fn != NULL) {
            node->output.fn(node->output.param.user_data);
        } else {
            leader_tap(node->output.param.keycode);
        }
        if (super_leader_sequence_active()) return;  // a handler that started a sequence wins
        table_count = 0;
        if (node->kid_count != 0) leader_add_table(node, "");
    }
    if (table_count == 0 && choice_count < 2) return;
    window_pending = true;
    leader_start_engine();
}

// The engine's match callback: every row on this key is in hits[].
static void leader_emit(void* user_data) {
    (void)user_data;
    choice_count = 0;
    for (uint8_t i = 0; i < hit_count; ++i) {
        leader_choice_t* c = &choices[choice_count++];
        c->node            = hits[i].node;
        strcpy(c->base, tables[hits[i].table].text);
        c->plain = leader_resolve_text(c->base, c->node, c->text);
    }
    leader_apply_choices();
}

// Is there another row to swap to that would change anything?
static bool leader_has_next(void) {
    for (uint8_t i = 0; i + 1 < choice_count; ++i) {
        if (!choices[i].plain || strcmp(choices[i].text, screen) != 0) return true;
    }
    return false;
}

// NEXT_KEY: the row on screen goes to the back, the one below it is typed instead.
// Only called when leader_has_next(), so the loop always finds one.
static void leader_next(void* user_data) {
    (void)user_data;
    static leader_choice_t moved;
    do {
        moved = choices[choice_count - 1];
        memmove(&choices[1], &choices[0], sizeof(choices[0]) * (choice_count - 1));
        choices[0] = moved;
    } while (choices[choice_count - 1].plain && strcmp(choices[choice_count - 1].text, screen) == 0);
    leader_apply_choices();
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

// A tap/hold leader key reaches the engine at its press, which closes the table, and
// then taps on release: that tap means "close", not "open again".
static bool leader_just_closed(const leader_node_t* rows, uint16_t keycode) {
    const bool same = closed_rows == rows && closed_key == keycode;
    closed_rows     = NULL;
    return same;
}

static void leader_send_chord(void* user_data) { tap_code16((uint16_t)(uintptr_t)user_data); }

void leader_tree_set_window_ms(uint16_t ms) { window_ms = ms; }

void super_leader_start_user(void) {
    in_window      = window_pending;
    window_pending = false;
    first_key_seen = false;
    if (in_window) {
        const uint16_t ms = (late_node != NULL) ? roll_ms : window_ms;
        deadline          = (ms != 0) ? (uint16_t)(timer_read() + ms) : 0;
        return;
    }
    opened_at = timer_read();
    // The trunk, or a namespace. The trunk is two lists: LEADER_GLOBAL, then LEADER_LAYERS.
    text_sent         = false;
    screen[0]         = '\0';
    choice_count      = 0;
    table_count       = 1;
    tables[0].rows    = active_rows;
    tables[0].count   = active_count;
    tables[0].text[0] = '\0';
    if (active_rows == leader_seqs_global) {
        tables[1].rows    = leader_layer_rows;
        tables[1].count   = leader_layer_rows_count;
        tables[1].text[0] = '\0';
        table_count       = 2;
    } else {
        deadline = (window_ms != 0) ? (uint16_t)(timer_read() + window_ms) : 0;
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

// Does an L_APP pattern fit the focused window? The notifier strips non-ASCII from the
// title it stores ("terminal · x" arrives as "terminal  x"), so the pattern loses the
// same characters first. Without this a pattern copied from a title never matches.
static bool leader_app_matches(const char* pattern, const char* ctx) {
    static char ascii[256];
    size_t      n = 0;
    for (; *pattern != '\0'; ++pattern) {
        if ((uint8_t)*pattern >= 0x80) continue;
        if (n + 1 >= sizeof ascii) return false;
        ascii[n++] = *pattern;
    }
    ascii[n] = '\0';
    return match_pattern(ascii, ctx, false);
}

#ifdef CONSOLE_ENABLE
// The notifier's group separator, shown as '|' like its own log lines do. ASCII only:
// one other byte (the "·" in a pattern) kills `qmk console` with a UnicodeDecodeError.
static void leader_log_window(const char* s) {
    for (; *s != '\0'; ++s) {
        if ((uint8_t)*s < 0x80) uprintf("%c", *s == GS_DELIMITER[0] ? '|' : *s);
    }
}
// One line per top-level L_APP block, each time the host reports a different window.
static void leader_log_apps(void) {
    static char       last[256];
    const char* const ctx = notifier_current_context();
    if (strncmp(last, ctx, sizeof last - 1) == 0) return;
    strncpy(last, ctx, sizeof last - 1);
    bool any = false;
    for (uint8_t i = 0; i < leader_layer_rows_count; ++i) {
        const char* const app = leader_layer_rows[i].app;
        if (app == NULL) continue;
        const bool hit = ctx[0] != '\0' && leader_app_matches(app, ctx);
        any |= hit;
        uprintf("leader: %s ", hit ? "Matched message" : "Did not match message");
        leader_log_window(ctx);
        uprintf(" on L_APP: ");
        leader_log_window(app);
        uprintf("\n");
    }
    if (!any) uprintf("leader: no L_APP block is active\n");
}
#endif

// One key against one row; a match joins found[], and past the limit the lowest goes.
typedef struct {
    const uint16_t* seq;
    uint8_t         num_seq;
    leader_hit_t    found[LEADER_MERGE_MAX];
    uint8_t         count;
    bool            longer;
} leader_scan_t;

static void leader_scan_row(leader_scan_t* scan, const leader_node_t* row, uint8_t table) {
    const leader_node_t* hit = NULL;
    leader_classify(row, scan->seq, scan->num_seq, &hit, &scan->longer);
    if (hit == NULL) return;
    if (scan->count == LEADER_MERGE_MAX) {
        memmove(&scan->found[0], &scan->found[1], sizeof(scan->found[0]) * (LEADER_MERGE_MAX - 1));
        --scan->count;
    }
    scan->found[scan->count].node    = hit;
    scan->found[scan->count++].table = table;
}
static void leader_scan_block(leader_scan_t* scan, const leader_node_t* block, uint8_t table) {
    for (uint8_t i = 0; i < block->kid_count; ++i) leader_scan_row(scan, &block->kids[i], table);
}

// One list, lowest rank first: its own rows, then the blocks of every live layer
// (a higher layer later, so it wins), then L_APP blocks matching the focused window:
// whole classes, then single windows. With no host context yet, no app block applies.
static void leader_scan_table(leader_scan_t* scan, uint8_t table, layer_state_t live, const char* ctx) {
    const leader_node_t* rows  = tables[table].rows;
    const uint8_t        count = tables[table].count;
    for (uint8_t i = 0; i < count; ++i) {
        if (leader_is_entry(&rows[i])) leader_scan_row(scan, &rows[i], table);
    }
    for (uint8_t l = 0; l < 32; ++l) {
        if (!(live & ((layer_state_t)1 << l))) continue;
        for (uint8_t i = 0; i < count; ++i) {
            if (rows[i].app == NULL && rows[i].layer == (uint8_t)(l + 1)) leader_scan_block(scan, &rows[i], table);
        }
    }
    if (ctx[0] == '\0') return;
    for (uint8_t titled = 0; titled < 2; ++titled) {
        for (uint8_t i = 0; i < count; ++i) {
            if (rows[i].app != NULL && leader_block_is_titled(&rows[i]) == (titled != 0) &&
                leader_app_matches(rows[i].app, ctx)) {
                leader_scan_block(scan, &rows[i], table);
            }
        }
    }
}

// The key's letter on the base layer: the numpad and mouse layers must not hide a command.
// Tap/hold keys can be delivered late, after noted_pos has moved on; they stay as they are.
static uint16_t leader_plain_key(uint16_t keycode, keypos_t pos) {
    if (keycode == KC_SPC || keycode == KC_BSPC || pos.row >= MATRIX_ROWS) return keycode;
    const uint16_t base = keymap_key_to_keycode(_QWERTY, pos);
    return (base == KC_NO || (base >= QK_MOD_TAP && base < QK_KB)) ? keycode : base;
}

// Is this namespace open with no key pressed yet?
__attribute__((unused)) static bool leader_waiting(const leader_node_t* rows) {
    return super_leader_sequence_active() && active_rows == rows && !in_window && !first_key_seen;
}

void super_leader_add_user(const uint16_t* seq, uint8_t num_seq, bool* partial) {
    if (num_seq > 0) first_key_seen = true;
    static uint16_t plain[8];
    if (active_rows != leader_seqs_global && num_seq > 0 && num_seq <= 8) {
        memcpy(plain, seq, (num_seq - 1) * sizeof plain[0]);
        plain[num_seq - 1] = leader_plain_key(seq[num_seq - 1], noted_pos);
    }
    leader_scan_t scan;
    memset(&scan, 0, sizeof scan);
    scan.seq     = (active_rows != leader_seqs_global && num_seq <= 8) ? plain : seq;
    scan.num_seq = num_seq;
    const layer_state_t live = leader_live_layers();
    const char* const   ctx  = notifier_current_context();
    for (uint8_t t = 0; t < table_count; ++t) leader_scan_table(&scan, t, live, ctx);
    if (scan.longer) *partial = true;
    if (scan.count > 0) late_node = NULL;                           // a variation: it replaces the chord
    else if (num_seq > 0 && !scan.longer) leader_send_late();       // some other key: the chord goes first
    if (scan.count == 0) {
        // A child on NEXT_KEY comes first; with nothing to swap to, the key types itself.
        if (in_window && num_seq == 1 && !scan.longer && seq[0] == LEADER_TREE_NEXT_KEY && leader_has_next()) {
            super_leader_set_match(SUPER_LEADER_FUN(leader_next, NULL));
        } else if (num_seq > 0 && !scan.longer) {
            closed_rows = active_rows;
            closed_key  = seq[num_seq - 1];
        }
        return;
    }
    memcpy(hits, scan.found, sizeof hits);
    hit_count = scan.count;
    // A plain keycode with nothing to retype first goes straight to the engine, which
    // holds it for as long as the key is held. Everything else is emitted here.
    const leader_hit_t top = hits[hit_count - 1];
    if (top.node->output.fn == NULL && top.node->kid_count == 0 && strcmp(screen, tables[top.table].text) == 0) {
        super_leader_set_match(top.node->output);
    } else {
        super_leader_set_match(SUPER_LEADER_FUN(leader_emit, NULL));
    }
}

void super_leader_end_user(bool successful_match) {
    (void)successful_match;  // a parent's window is armed by its own emit callback, after this
    in_window      = false;
    first_key_seen = false;
}

// ---- QMK hooks this machinery owns -------------------------------------------
// keymap.c defines neither. If it ever needs to, rename these and call both.

// Timeout of a child window, and of a namespace. The engine's own timer never fires
// here: no key has been typed yet. The main trunk waits as long as you like.
void housekeeping_task_user(void) {
#ifdef CONSOLE_ENABLE
    leader_log_apps();
#endif
    if ((in_window || active_rows != leader_seqs_global) && !first_key_seen && deadline != 0 && super_leader_sequence_active() &&
        timer_expired(timer_read(), deadline)) {
        super_leader_cancel();
        leader_send_late();
    }
    window_mode_task();
#ifdef CONSOLE_ENABLE
    key_hints_task(); // last: it reports what the scan ended with (key_hints.c)
#endif
}

// Remember where the last physical key went down, so a parent's tapped L_KEY
// re-enters with the position the engine gives a held leaf L_KEY.
bool pre_process_record_user(uint16_t keycode, keyrecord_t* record) {
    (void)keycode;
    if (record->event.pressed) {
        noted_pos   = record->event.key;
        closed_rows = NULL;
    }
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
    uint8_t n = 0;
    for (uint8_t t = 0; t < table_count; ++t) n = leader_collect(tables[t].rows, tables[t].count, out, max, n);
    return n;
}
