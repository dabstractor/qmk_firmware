// Leader tree — the real engine (modules/getreuer/super_leader, compiled as its
// own object so its weak hooks meet the keymap's real ones exactly as in
// firmware), linked with the real machinery (../leader_layers.c) and driven by
// scripted key events. The keymap's real leader tables, cut verbatim from
// ../keymap.c by run_tests.sh, then go through the table audit.
#include QMK_KEYBOARD_H  // host stand-in: tests/fake/leader (run_tests.sh)
#include "super_leader.h"
#include "../leader_layers.c"

bool process_record_super_leader(uint16_t keycode, keyrecord_t* record);
void housekeeping_task_super_leader(void);

// The engine's introspected table (super_leader.def) is a stub in firmware too.
uint16_t                 super_leader_sequence_count(void) { return 0; }
super_leader_sequence_t* super_leader_sequence_get(uint16_t index) { (void)index; return NULL; }

// ---- fake runtime: a virtual clock, modifier bits, and two logs ----------------
// `out` is every string the engine typed, with SS_TAP shown as {Txx}. `ev` is
// every key event that re-entered process_record (a leaf L_KEY hold, a parent
// L_KEY tap).
static uint16_t      now;
static uint8_t       rmods, omods;
layer_state_t layer_state = 1u << _QWERTY;
layer_state_t default_layer_state = 1u << _QWERTY;
#include <ctype.h>
// Host stand-ins for the two qmk_notifier functions leader_layers.c calls. The
// real matcher has its own module tests; this is just enough glob (^, $, *, and
// the GS class/title split) to prove the right tier is consulted.
static const char* host_ctx = "";
const char*       notifier_current_context(void) { return host_ctx; }
static bool glob_tail(const char* p, const char* s, bool anchor_end) {
    if (*p == '\0') return !anchor_end || *s == '\0';
    if (*p == '*') { for (;; ++s) { if (glob_tail(p + 1, s, anchor_end)) return true; if (!*s) return false; } }
    if (!*s || tolower((unsigned char)*p) != tolower((unsigned char)*s)) return false;
    return glob_tail(p + 1, s + 1, anchor_end);
}
static bool glob1(const char* p, const char* s) {
    const bool anchor_start = (*p == '^');
    p += anchor_start;
    const bool anchor_end = (*p && p[strlen(p) - 1] == '$');
    const size_t n = strlen(p) - anchor_end;
    char pat[64];
    if (n >= sizeof pat) return false;
    memcpy(pat, p, n);
    pat[n] = '\0';
    for (;; ++s) {
        if (glob_tail(pat, s, anchor_end)) return true;
        if (anchor_start || !*s) return false;
    }
}
bool match_pattern(const char* pattern, const char* message, bool case_sensitive) {
    (void)case_sensitive;
    const char* const pd = strstr(pattern, GS_DELIMITER);
    const char* const md = strstr(message, GS_DELIMITER);
    char cls[64] = "";
    if (md != NULL) { const size_t n = (size_t)(md - message); if (n >= sizeof cls) return false; memcpy(cls, message, n); cls[n] = '\0'; }
    if (pd == NULL) return (md != NULL) ? glob1(pattern, cls) : glob1(pattern, message);
    if (md == NULL) return false;   // a window pattern needs a title
    const size_t n = (size_t)(pd - pattern);
    char pc[64], pt[64];
    if (n >= sizeof pc || strlen(pd + 1) >= sizeof pt) return false;
    memcpy(pc, pattern, n);
    pc[n] = '\0';
    strcpy(pt, pd + 1);
    return glob1(pc, cls) && glob1(pt, md + 1);
}
static char          out[4096];
static char          ev[128][8];
static int           ev_n;

uint8_t get_mods(void) { return rmods; }
void    set_mods(uint8_t mods) { rmods = mods; }
void    clear_mods(void) { rmods = 0; }
uint8_t get_oneshot_mods(void) { return omods; }
void    set_oneshot_mods(uint8_t mods) { omods = mods; }
void    clear_oneshot_mods(void) { omods = 0; }
void    add_oneshot_mods(uint8_t mods) { omods |= mods; }
void    send_keyboard_report(void) {}
void    clear_keyboard(void) {}
void    set_oneshot_layer(uint8_t layer, uint8_t state) { (void)layer; (void)state; }
uint16_t timer_read(void) { return now; }
bool     timer_expired(uint16_t current, uint16_t deadline) { return (int16_t)(deadline - current) <= 0; }
uint8_t  get_highest_layer(layer_state_t state) {
    uint8_t layer = 0;
    while (state >>= 1) ++layer;
    return layer;
}

void process_record(keyrecord_t* record) {
    if (ev_n < 128) {
        snprintf(ev[ev_n++], sizeof ev[0], "%c%02X", record->event.pressed ? 'P' : 'R', record->keycode);
    }
}

const char* get_keycode_string(uint16_t keycode) {
    static char name[8];
    snprintf(name, sizeof name, "%04X", keycode);
    return name;
}

static void out_cat(char c) {
    const size_t n = strlen(out);
    if (n + 1 < sizeof out) {
        out[n]     = c;
        out[n + 1] = 0;
    }
}

void send_string_P(const char* s) {
    for (; *s; ++s) {
        if (*s != '\1') {
            out_cat(*s);
            continue;
        }
        if (s[1] == '\1') {  // SS_TAP: \1 \1 keycode
            char b[8];
            snprintf(b, sizeof b, "{T%02X}", (unsigned)(uint8_t)s[2]);
            for (const char* p = b; *p; ++p) out_cat(*p);
        }
        s += 2;
    }
}

// Same trampolines as custom_keycodes.c.
void leader_call_keycode_handler(void* user_data) { ((keycode_handler_t)user_data)(0, NULL); }
void leader_call_plain_handler(void* user_data) { ((plain_handler_t)user_data)(); }

// ---- harness -------------------------------------------------------------------
static int fails;
#define CHECK(cond)                                                                                                 \
    do {                                                                                                            \
        if (!(cond)) {                                                                                              \
            ++fails;                                                                                                \
            printf("  FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);                                                \
        }                                                                                                           \
    } while (0)

// What QMK's key pipeline calls. true = the key passes through to normal handling.
static bool feed(uint16_t keycode, bool pressed) {
    keyrecord_t rec;
    memset(&rec, 0, sizeof rec);
    rec.keycode       = keycode;
    rec.event.pressed = pressed;
    rec.event.time    = now;
    rec.event.key     = (keypos_t){ .col = 1, .row = (uint8_t)keycode };
    pre_process_record_user(keycode, &rec);
    return process_record_super_leader(keycode, &rec);
}
static bool press(uint16_t keycode) { return feed(keycode, true); }
static void tick(uint16_t ms) {
    now += ms;
    housekeeping_task_super_leader();
    housekeeping_task_user();
}
static void reset_all(void) {
    if (super_leader_sequence_active()) super_leader_cancel();
    now = 0;
    rmods = omods = 0;
    layer_state = 1u << _QWERTY;
    default_layer_state = 1u << _QWERTY;
    host_ctx = "";
    out[0] = 0;
    ev_n = 0;
    leader_tree_set_window_ms(2000);
}

// ---- synthetic tables ------------------------------------------------------------
static void fn_starts_leader(uint16_t keycode, keyrecord_t* record) {
    (void)keycode;
    (void)record;
    leader_toggle();
}

enum { T_LEADER_A = QK_KB_0 + 0x40, T_LEADER_B };

LEADER_GLOBAL(
    L_STR((KC_J), "TRUNK-SECRET"),
    L_STR((KC_C), "~/.config/", (
        L_STR((KC_T), "tmux"),
        L_STR((KC_H), "hypr"),
        L_STR((KC_N), "nvim", (L_STR((KC_I), "/init.lua"))),
        L_STR((KC_R), SS_TAP(X_BSPC) SS_TAP(X_BSPC) SS_TAP(X_BSPC) SS_TAP(X_BSPC) SS_TAP(X_BSPC) SS_TAP(X_BSPC) SS_TAP(X_BSPC) "projects/"),
        L_KEY((KC_K), KC_LEFT, (L_STR((KC_U), "up"))),
        L_FN((KC_F), fn_starts_leader, (L_STR((KC_T), "child-of-f"))),
    )),
    L_STR((KC_P), "~/projects/", (
        L_STR((LEADER), "rooted"),
        L_STR((KC_T), "t"),
        L_STR((KC_T, KC_M), "tm"),
    )),
    L_STR((KC_G), "g-global"),
    L_KEY((KC_B), KC_LEFT),
)
// L_LAYER blocks bring their own trailing comma, exactly as in keymap.c.
LEADER_LAYERS(
    L_LAYER(_TERMINAL, L_STR((KC_G), "g-term", (L_STR((KC_U), "u"))), L_STR((KC_Z), "z-term"))
    L_LAYER(_BROWSER, L_STR((KC_Y), "browser-y"))
    L_LAYER(_NUMPAD, L_STR((KC_P1), "np-1"), L_STR((KC_G), "g-numpad"))
    L_APP("tty$", L_STR((KC_T), "app-t"))
    L_APP(WT("tty$", "^attach*"), L_STR((KC_T), "win-t"), L_STR((KC_G), "win-g"))
)
LEADER_NAMESPACE(T_LEADER_A,
    L_STR((KC_C), "A-c"),
    L_STR((KC_T), "A-t"),
)
LEADER_NAMESPACE(T_LEADER_B, L_STR((KC_Z), "B-z"),
    L_LAYER(_TERMINAL, L_STR((KC_Y), "B-y-terminal"))
)

// A parent whose path is a strict prefix of another row: eager emission would
// make the longer row unreachable. The audit must reject this.
static const leader_node_t bad_rows[] = {
    L_STR((KC_C), "parent", (L_STR((KC_T), "t"))),
    L_STR((KC_C, KC_X), "longer sibling"),
};

// ---- table audit ----------------------------------------------------------------
static uint8_t path_len(const leader_node_t* node) {
    uint8_t n = 0;
    while (pgm_read_word(&node->keys[n]) != SUPER_LEADER_END) ++n;
    return n;
}
static bool is_strict_prefix(const leader_node_t* a, const leader_node_t* b) {
    const uint8_t la = path_len(a);
    if (la == 0 || la >= path_len(b)) return false;
    for (uint8_t i = 0; i < la; ++i) {
        if (pgm_read_word(&a->keys[i]) != pgm_read_word(&b->keys[i])) return false;
    }
    return true;
}
static void print_path(const leader_node_t* node) {
    for (uint8_t i = 0; i < path_len(node); ++i) printf("%04X ", pgm_read_word(&node->keys[i]));
}
// The entries of a table for one app layer, appended to e[] from index n.
static uint8_t gather(const leader_node_t* rows, uint8_t count, uint8_t layer,
                      const leader_node_t** e, uint16_t max, uint8_t n) {
    for (uint8_t i = 0; i < count; ++i) {
        const leader_node_t* row = &rows[i];
        if (row->app != NULL) continue;   // L_APP: a table of its own, audited below
        if (row->layer == LEADER_LAYER_ANY) {
            if (n < max) e[n++] = row;
        } else if (row->layer == (uint8_t)(layer + 1)) {
            for (uint8_t j = 0; j < row->kid_count && n < max; ++j) e[n++] = &row->kids[j];
        }
    }
    return n;
}
static int audit_set(const leader_node_t** e, uint8_t n, const char* what, int* warnings) {
    int errors = 0;
    for (uint8_t b = 1; b < n; ++b) {
        for (uint8_t a = 0; a < b; ++a) {
            if (!is_strict_prefix(e[a], e[b])) continue;
            if (e[a]->kid_count != 0) {
                ++errors;
                printf("    ERROR %s: parent ", what);
                print_path(e[a]);
                printf("is a strict prefix of ");
                print_path(e[b]);
                printf("(the longer row can never be reached)\n");
            } else {
                ++*warnings;
            }
        }
    }
    return errors;
}
// Every parent's children are a table of their own and obey the same rule.
static int audit_table(const leader_node_t* rows, uint8_t count, uint8_t layer, const char* what, int* warnings) {
    const leader_node_t* e[256];
    const uint8_t        n = gather(rows, count, layer, e, 256, 0);
    int                   errors = audit_set(e, n, what, warnings);
    for (uint8_t i = 0; i < n; ++i) {
        if (e[i]->kid_count != 0) errors += audit_table(e[i]->kids, e[i]->kid_count, layer, what, warnings);
    }
    return errors;
}

// ---- the real keymap tables, cut VERBATIM by run_tests.sh ------------------------
// Secrets never reach this binary: usernames and passwords are replaced below.
#define USERNAME1 "u1"
#define USERNAME2 "u2"
#define USERNAME3 "u3"
#define BROWSER_URL_BAR_STR ""   // macros.c send-string: the real tables are audited for shape, not output
#undef L_PW
#define L_PW(...) "pw"
// The real tables name these handlers; they live in custom_keycodes.c, which this
// TU does not include. No-op bodies with the real signatures satisfy the link.
void tmux_copy_mode_head_start(uint16_t keycode, keyrecord_t* record) { (void)keycode; (void)record; }
void browser_move_tab_mod(uint16_t keycode, keyrecord_t* record) { (void)keycode; (void)record; }
void tmux_yank_current_line(uint16_t keycode, keyrecord_t* record) { (void)keycode; (void)record; }
void tmux_search_reverse(uint16_t keycode, keyrecord_t* record) { (void)keycode; (void)record; }
void clear_all_options(uint16_t keycode, keyrecord_t* record) { (void)keycode; (void)record; }
// The synthetic tables above already own the LEADER_GLOBAL names, so the real
// tables are compiled under their own.
#undef LEADER_GLOBAL
#undef LEADER_LAYERS
#define LEADER_GLOBAL(...) \
    static const leader_node_t real_seqs_global[] = { __VA_ARGS__ }; \
    static const uint8_t real_seqs_global_count = sizeof(real_seqs_global) / sizeof(real_seqs_global[0]);
#define LEADER_LAYERS(...) \
    static const leader_node_t real_layer_rows[] = { __VA_ARGS__ }; \
    static const uint8_t real_layer_rows_count = sizeof(real_layer_rows) / sizeof(real_layer_rows[0]);
#include "leader_tables.inc"

int main(void) {
// How keymap.c's LEADER_INSERT_KEY records under the fake send_string macros:
// "" (off) -> nothing; SS_TAP(X_F21) -> "{T70}"; SS_LCTL("o") -> "o". One place,
// so changing the key is one line here too.
#define LEADER_INSERT_OUT ""

    // Parent, then a child inside the window: appended, no wait at the parent.
    reset_all();
    leader_toggle();
    CHECK(super_leader_sequence_active());
    CHECK(!press(KC_C));  // consumed; typed at once and the window is armed before the key event returns
    CHECK(super_leader_sequence_active());
    CHECK(strcmp(out, LEADER_INSERT_OUT "~/.config/") == 0);
    CHECK(!press(KC_T));
    CHECK(!super_leader_sequence_active());
    CHECK(strcmp(out, LEADER_INSERT_OUT "~/.config/tmux") == 0);

    // Grandchildren.
    reset_all();
    leader_toggle();
    press(KC_C);
    press(KC_N);
    CHECK(strcmp(out, LEADER_INSERT_OUT "~/.config/nvim") == 0);
    CHECK(super_leader_sequence_active());
    press(KC_I);
    CHECK(strcmp(out, LEADER_INSERT_OUT "~/.config/nvim/init.lua") == 0);
    CHECK(!super_leader_sequence_active());

    // Window timeout: 2 s to the millisecond, then the parent's output stands.
    reset_all();
    leader_toggle();
    press(KC_C);
    tick(1999);
    CHECK(super_leader_sequence_active());
    tick(2);
    CHECK(!super_leader_sequence_active());
    CHECK(strcmp(out, LEADER_INSERT_OUT "~/.config/") == 0);
    // A child key after the window died is an ordinary key.
    CHECK(press(KC_T));
    CHECK(strcmp(out, LEADER_INSERT_OUT "~/.config/") == 0);

    // An unknown key closes the window and is typed normally.
    reset_all();
    leader_toggle();
    press(KC_C);
    CHECK(press(KC_Z));
    CHECK(!super_leader_sequence_active());
    CHECK(strcmp(out, LEADER_INSERT_OUT "~/.config/") == 0);

    // The LEADER key is an ordinary sequence key: unbound here, it just closes.
    reset_all();
    leader_toggle();
    press(KC_C);
    CHECK(press(LEADER));
    CHECK(!super_leader_sequence_active());
    CHECK(strcmp(out, LEADER_INSERT_OUT "~/.config/") == 0);

    // … and bound as a child, it fires.
    reset_all();
    leader_toggle();
    press(KC_P);
    CHECK(super_leader_sequence_active());
    CHECK(!press(LEADER));
    CHECK(strcmp(out, LEADER_INSERT_OUT "~/projects/rooted") == 0);

    // A child that does not merely append.
    reset_all();
    leader_toggle();
    press(KC_C);
    press(KC_R);
    CHECK(strcmp(out, LEADER_INSERT_OUT "~/.config/{T2A}{T2A}{T2A}{T2A}{T2A}{T2A}{T2A}projects/") == 0);

    // A leaf L_KEY is held until the physical key is released (unchanged).
    reset_all();
    leader_toggle();
    CHECK(!press(KC_B));
    CHECK(strcmp(out, "") == 0);
    CHECK(ev_n == 1 && strcmp(ev[0], "P50") == 0);
    feed(KC_B, false);
    CHECK(ev_n == 2 && strcmp(ev[1], "R50") == 0);
    CHECK(!super_leader_sequence_active());

    // A parent L_KEY is tapped at once and re-enters; then the window opens.
    reset_all();
    leader_toggle();
    press(KC_C);
    CHECK(!press(KC_K));
    CHECK(ev_n == 2 && strcmp(ev[0], "P50") == 0 && strcmp(ev[1], "R50") == 0);
    CHECK(super_leader_sequence_active());
    press(KC_U);
    CHECK(strcmp(out, LEADER_INSERT_OUT "~/.config/up") == 0);
    CHECK(!super_leader_sequence_active());

    // A parent handler that starts a leader wins: no child window.
    reset_all();
    leader_toggle();
    press(KC_C);
    CHECK(!press(KC_F));
    CHECK(super_leader_sequence_active());
    CHECK(press(KC_T));  // the trunk is what is bound; T is not a trunk key
    CHECK(strcmp(out, LEADER_INSERT_OUT "~/.config/") == 0);  // and the handler's child never fired

    // A latched one-shot Shift before <leader> c h.
    reset_all();
    set_oneshot_mods(0x02);
    leader_toggle();
    CHECK(super_leader_sequence_active());
    press(KC_C);
    CHECK(super_leader_sequence_active());
    press(KC_H);
    CHECK(strcmp(out, LEADER_INSERT_OUT "~/.config/hypr") == 0);
    CHECK(get_oneshot_mods() == 0x02);

    // A multi-key child with a longer sibling keeps stock longest-match.
    reset_all();
    leader_toggle();
    press(KC_P);
    press(KC_T);
    CHECK(super_leader_sequence_active());
    tick(360);
    CHECK(strcmp(out, LEADER_INSERT_OUT "~/projects/t") == 0);
    reset_all();
    leader_toggle();
    press(KC_P);
    press(KC_T);
    tick(100);
    press(KC_M);
    CHECK(strcmp(out, LEADER_INSERT_OUT "~/projects/tm") == 0);

    // A layer entry shadows the global one on the same path, children included.
    reset_all();
    layer_state = (1u << _QWERTY) | (1u << _TERMINAL);
    leader_toggle();
    press(KC_G);
    CHECK(strcmp(out, LEADER_INSERT_OUT "g-term") == 0);
    CHECK(super_leader_sequence_active());
    press(KC_U);
    CHECK(strcmp(out, LEADER_INSERT_OUT "g-termu") == 0);
    reset_all();
    leader_toggle();
    press(KC_G);
    CHECK(strcmp(out, LEADER_INSERT_OUT "g-global") == 0);
    CHECK(!super_leader_sequence_active());
    reset_all();
    layer_state = 1u << _BROWSER;
    leader_toggle();
    press(KC_Y);
    CHECK(strcmp(out, LEADER_INSERT_OUT "browser-y") == 0);

    // Live layers: every layer on at the moment of the key is consulted, the
    // highest wins on a shared key, and nothing is snapshotted at leader press.
    reset_all();
    layer_state = (1u << _QWERTY) | (1u << _TERMINAL) | (1u << _NUMPAD);
    leader_toggle();
    press(KC_Z);
    CHECK(strcmp(out, LEADER_INSERT_OUT "z-term") == 0);          // _TERMINAL still live under _NUMPAD
    reset_all();
    layer_state = (1u << _QWERTY) | (1u << _TERMINAL) | (1u << _NUMPAD);
    leader_toggle();
    press(KC_G);
    CHECK(strcmp(out, LEADER_INSERT_OUT "g-numpad") == 0);        // 27 beats 3 on the same key
    reset_all();
    leader_toggle();                            // leader first, numpad held after
    layer_state |= 1u << _NUMPAD;
    press(KC_P1);
    CHECK(strcmp(out, LEADER_INSERT_OUT "np-1") == 0);
    reset_all();
    layer_state = 1u << _NUMPAD;                // held at the leader, released before the key
    leader_toggle();
    layer_state = 1u << _QWERTY;
    CHECK(press(KC_P1));                        // typed through: no numpad entry applies now
    reset_all();
    layer_state = 0;                            // the default layer counts too
    default_layer_state = 1u << _TERMINAL;
    leader_toggle();
    press(KC_Z);
    CHECK(strcmp(out, LEADER_INSERT_OUT "z-term") == 0);

    // L_APP: blocks keyed on the host's focused window, no layer involved.
    reset_all();
    host_ctx = "kitty" GS_DELIMITER "terminal"; // class pattern: the title is not consulted
    leader_toggle();
    press(KC_T);
    CHECK(strcmp(out, LEADER_INSERT_OUT "app-t") == 0);
    reset_all();
    host_ctx = "kitty" GS_DELIMITER "attach session";
    leader_toggle();
    press(KC_T);
    CHECK(strcmp(out, LEADER_INSERT_OUT "win-t") == 0);           // a window block shadows the class block
    reset_all();
    host_ctx = "kitty" GS_DELIMITER "attach session";
    layer_state = 1u << _TERMINAL;              // ...and beats the layer block
    leader_toggle();
    press(KC_G);
    CHECK(strcmp(out, LEADER_INSERT_OUT "win-g") == 0);
    reset_all();
    host_ctx = "firefox" GS_DELIMITER "attach session";
    leader_toggle();
    CHECK(press(KC_T));                         // the class must match too: nothing applies
    reset_all();
    host_ctx = "";                              // no host context yet
    layer_state = 1u << _TERMINAL;
    leader_toggle();
    press(KC_G);
    CHECK(strcmp(out, LEADER_INSERT_OUT "g-term") == 0);

    // Namespaces: their own table, never the trunk's rows, L_LAYER allowed inside.
    reset_all();
    leader_start_T_LEADER_A(T_LEADER_A, NULL);
    CHECK(super_leader_sequence_active());
    CHECK(press(KC_J));
    CHECK(strcmp(out, "") == 0);  // the trunk's J never fires from another leader key
    leader_start_T_LEADER_A(T_LEADER_A, NULL);
    press(KC_C);
    CHECK(strcmp(out, LEADER_INSERT_OUT "A-c") == 0);
    reset_all();
    leader_start_T_LEADER_B(T_LEADER_B, NULL);
    press(KC_Z);
    CHECK(strcmp(out, LEADER_INSERT_OUT "B-z") == 0);
    reset_all();
    layer_state = 1u << _TERMINAL;
    leader_start_T_LEADER_B(T_LEADER_B, NULL);
    press(KC_Y);
    CHECK(strcmp(out, LEADER_INSERT_OUT "B-y-terminal") == 0);

    // Toggle rule: the same leader key cancels; a different one takes over.
    reset_all();
    leader_toggle();
    leader_toggle();
    CHECK(!super_leader_sequence_active());
    reset_all();
    leader_toggle();
    press(KC_C);
    leader_toggle();
    CHECK(!super_leader_sequence_active());
    CHECK(strcmp(out, LEADER_INSERT_OUT "~/.config/") == 0);
    reset_all();
    leader_start_T_LEADER_A(T_LEADER_A, NULL);
    leader_toggle();
    press(KC_J);
    CHECK(strcmp(out, LEADER_INSERT_OUT "TRUNK-SECRET") == 0);
    reset_all();
    leader_toggle();
    press(KC_C);
    leader_start_T_LEADER_A(T_LEADER_A, NULL);
    press(KC_C);
    CHECK(strcmp(out, LEADER_INSERT_OUT "~/.config/" LEADER_INSERT_OUT "A-c") == 0);  // the second leader key starts a new sequence: the insert key goes again

    // Indefinite window: like the trunk before its first key.
    reset_all();
    leader_tree_set_window_ms(0);
    leader_toggle();
    press(KC_C);
    tick(60000);
    CHECK(super_leader_sequence_active());
    press(KC_T);
    CHECK(strcmp(out, LEADER_INSERT_OUT "~/.config/tmux") == 0);

    // Which-key feed: what the next key can match.
    reset_all();
    leader_toggle();
    const leader_node_t* shown[32];
    uint8_t              n = leader_tree_next(shown, 32);
    CHECK(n == leader_seqs_global_count);
    press(KC_C);
    n = leader_tree_next(shown, 32);
    CHECK(n == 6);
    CHECK(shown[0]->keys[0] == KC_T);

    // L_BSPC(n): exactly n backspaces, concatenating with the text after it.
    CHECK(strcmp(L_BSPC(3) "x", "\b\b\bx") == 0);
    CHECK(strlen(L_BSPC(16)) == 16);

    // The audit rejects a parent with a longer sibling…
    int warnings = 0;
    CHECK(audit_table(bad_rows, 2, _QWERTY, "deliberately-bad table", &warnings) == 1);
    // …and passes the real keymap tables.
    int    errors  = 0;
    int    warns   = 0;
    uint8_t widest = 0;
    for (uint8_t layer = 0; layer <= _VLC; ++layer) {
        const leader_node_t* e[256];
        uint8_t              k = gather(real_seqs_global, real_seqs_global_count, layer, e, 256, 0);
        k = gather(real_layer_rows, real_layer_rows_count, layer, e, 256, k);
        if (k > widest) widest = k;
        errors += audit_set(e, k, "keymap", &warns);
        for (uint8_t i = 0; i < k; ++i) {
            if (e[i]->kid_count != 0) errors += audit_table(e[i]->kids, e[i]->kid_count, layer, "keymap child", &warns);
        }
    }
    for (uint8_t i = 0; i < real_layer_rows_count; ++i) {   // every L_APP block is a table of its own
        if (real_layer_rows[i].app != NULL)
            errors += audit_table(real_layer_rows[i].kids, real_layer_rows[i].kid_count, LEADER_LAYER_ANY, "keymap L_APP", &warns);
    }
    CHECK(errors == 0);
    printf("  keymap leader tables: up to %u effective entries per layer, %d errors, %d leaf-prefix warnings\n",
           (unsigned)widest, errors, warns);

    if (fails == 0) {
        printf("ok: leader tree\n");
    } else {
        printf("FAIL: leader tree, %d check(s)\n", fails);
    }
    return fails != 0;
}
