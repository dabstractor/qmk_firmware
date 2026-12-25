// Leader tree — the real engine (modules/getreuer/super_leader, compiled as its
// own object so its weak hooks meet the keymap's real ones exactly as in
// firmware), linked with the real machinery (../leader_layers.c) and driven by
// scripted key events. The keymap's real leader tables, cut verbatim from
// ../keymap.c by run_tests.sh, then go through the table audit.
#include "leader_harness.h"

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
    L_STR((KC_1), ".", (L_STR((KC_2), "e"))),
    L_STR((KC_3), "ha"),
    L_STR((KC_4), SS_TAP(X_LEFT) "x"),
)
// L_LAYER blocks are comma-separated rows, exactly as in leader_tree.c.
LEADER_LAYERS(
    L_LAYER(_TERMINAL, L_STR((KC_G), "g-term", (L_STR((KC_U), "u"))), L_STR((KC_Z), "z-term")),
    L_LAYER(_BROWSER, L_STR((KC_Y), "browser-y")),
    L_LAYER(_NUMPAD, L_STR((KC_P1), "np-1"), L_STR((KC_G), "g-numpad")),
    L_APP("tty$", L_STR((KC_T), "app-t")),
    L_APP(WT("tty$", "^attach*"), L_STR((KC_T), "win-t"), L_STR((KC_G), "win-g")),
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

// Two rows with the same keys in one list: the last wins and the other is dead.
// Across blocks that is deliberate shadowing; inside one list it is a mistake.
static int audit_dups(const leader_node_t* rows, uint8_t count, const char* what) {
    int errors = 0;
    for (uint8_t b = 0; b < count; ++b) {
        for (uint8_t a = 0; a < b; ++a) {
            if (!leader_is_entry(&rows[a]) || !leader_is_entry(&rows[b])) continue;
            if (path_len(&rows[a]) != path_len(&rows[b])) continue;
            if (memcmp(rows[a].keys, rows[b].keys, path_len(&rows[a]) * sizeof(uint16_t)) != 0) continue;
            ++errors;
            printf("    ERROR %s: duplicate key ", what);
            print_path(&rows[b]);
            printf("in one list: \"%s\" is hidden by \"%s\"\n",
                   rows[a].output.fn == leader_send_string ? (const char*)rows[a].output.param.user_data : "(not text)",
                   rows[b].output.fn == leader_send_string ? (const char*)rows[b].output.param.user_data : "(not text)");
        }
        if (rows[b].kid_count != 0) errors += audit_dups(rows[b].kids, rows[b].kid_count, what);
    }
    return errors;
}

// ---- dump: where <tab> keys <tab> text left on screen ------------------------------
static void dump_key(char* to, size_t cap, uint16_t kc) {
    const size_t n = strlen(to);
    if (kc >= KC_A && kc < KC_A + 26) snprintf(to + n, cap - n, "%c ", 'a' + (kc - KC_A));
    else if (kc >= KC_1 && kc < KC_1 + 10) snprintf(to + n, cap - n, "%c ", "1234567890"[kc - KC_1]);
    else if (kc == KC_DOT) snprintf(to + n, cap - n, ". ");
    else if (kc == KC_GRV) snprintf(to + n, cap - n, "` ");
    else snprintf(to + n, cap - n, "<%02X> ", kc);
}
static void dump_rows(const leader_node_t* rows, uint8_t count, const char* where, const char* keys, const char* text) {
    for (uint8_t i = 0; i < count; ++i) {
        const leader_node_t* row = &rows[i];
        char w[96], k[128], t[512];
        snprintf(w, sizeof w, "%s", where);
        snprintf(k, sizeof k, "%s", keys);
        snprintf(t, sizeof t, "%s", text);
        if (!leader_is_entry(row)) {
            if (row->app != NULL) snprintf(w, sizeof w, "app");
            else snprintf(w, sizeof w, "layer %u", (unsigned)(row->layer - 1));
        } else {
            for (uint8_t j = 0; j < path_len(row); ++j) dump_key(k, sizeof k, row->keys[j]);
            size_t n = strlen(t);
            if (row->output.fn != leader_send_string) {
                snprintf(t + n, sizeof t - n, "<action>");
            } else {
                for (const char* s = row->output.param.user_data; *s; ++s) {
                    if (*s == '\b') { if (n > 0) t[--n] = 0; continue; }
                    if (*s == '\1') { s += 2; n += (size_t)snprintf(t + n, sizeof t - n, "<key>"); while (*s >= '0' && *s <= '9') ++s; if (*s != '|') --s; continue; }
                    if (*s < ' ') { n += (size_t)snprintf(t + n, sizeof t - n, *s == '\n' ? "<cr>" : *s == '\t' ? "<tab>" : "<ctl>"); continue; }
                    if (n + 1 < sizeof t) { t[n++] = *s; t[n] = 0; }
                }
            }
            printf("%s\t%s\t%s\n", w, k, t);
        }
        if (row->kid_count != 0) dump_rows(row->kids, row->kid_count, w, k, t);
    }
}

// file scope: a const table inside a function cannot hold these literals
static const leader_node_t dup_rows[] = { L_STR((KC_P), "path"), L_STR((KC_P), "plugins") };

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

int main(int argc, char** argv) {
    if (argc > 1 && strcmp(argv[1], "dump") == 0) {
        dump_rows(real_seqs_global, real_seqs_global_count, "global", "", "");
        dump_rows(real_layer_rows, real_layer_rows_count, "layers", "", "");
        return 0;
    }
    // Very short first text is marked X, Backspace, X; a child after it is not.
    for (int again = 0; again < 2; ++again) {   // the mark comes back with every new sequence
        reset_all(); leader_toggle(); press(KC_1);
        CHECK(strcmp(out, ".\b.") == 0);
        press(KC_2);
        CHECK(strcmp(out, ".\b.e") == 0);
    }
    reset_all(); leader_toggle(); press(KC_3);
    CHECK(strcmp(out, "h\bha") == 0);
    reset_all(); leader_toggle(); press(KC_4);  // opens with a tap, not a character: never marked
    CHECK(strchr(out, '\b') == NULL);
    reset_all();

    // Parent, then a child inside the window: appended, no wait at the parent.
    reset_all();
    leader_toggle();
    CHECK(super_leader_sequence_active());
    CHECK(!press(KC_C));  // consumed; typed at once and the window is armed before the key event returns
    CHECK(super_leader_sequence_active());
    CHECK(strcmp(out, "~/.config/") == 0);
    CHECK(!press(KC_T));
    CHECK(!super_leader_sequence_active());
    CHECK(strcmp(out, "~/.config/tmux") == 0);

    // Grandchildren.
    reset_all();
    leader_toggle();
    press(KC_C);
    press(KC_N);
    CHECK(strcmp(out, "~/.config/nvim") == 0);
    CHECK(super_leader_sequence_active());
    press(KC_I);
    CHECK(strcmp(out, "~/.config/nvim/init.lua") == 0);
    CHECK(!super_leader_sequence_active());

    // Window timeout: 2 s to the millisecond, then the parent's output stands.
    reset_all();
    leader_toggle();
    press(KC_C);
    tick(1999);
    CHECK(super_leader_sequence_active());
    tick(2);
    CHECK(!super_leader_sequence_active());
    CHECK(strcmp(out, "~/.config/") == 0);
    // A child key after the window died is an ordinary key.
    CHECK(press(KC_T));
    CHECK(strcmp(out, "~/.config/") == 0);

    // An unknown key closes the window and is typed normally.
    reset_all();
    leader_toggle();
    press(KC_C);
    CHECK(press(KC_Z));
    CHECK(!super_leader_sequence_active());
    CHECK(strcmp(out, "~/.config/") == 0);

    // The LEADER key is an ordinary sequence key: unbound here, it just closes.
    reset_all();
    leader_toggle();
    press(KC_C);
    CHECK(press(LEADER));
    CHECK(!super_leader_sequence_active());
    CHECK(strcmp(out, "~/.config/") == 0);

    // … and bound as a child, it fires.
    reset_all();
    leader_toggle();
    press(KC_P);
    CHECK(super_leader_sequence_active());
    CHECK(!press(LEADER));
    CHECK(strcmp(out, "~/projects/rooted") == 0);

    // A child that does not merely append.
    reset_all();
    leader_toggle();
    press(KC_C);
    press(KC_R);
    CHECK(strcmp(out, "~/.config/{T2A}{T2A}{T2A}{T2A}{T2A}{T2A}{T2A}projects/") == 0);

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
    CHECK(strcmp(out, "~/.config/up") == 0);
    CHECK(!super_leader_sequence_active());

    // A parent handler that starts a leader wins: no child window.
    reset_all();
    leader_toggle();
    press(KC_C);
    CHECK(!press(KC_F));
    CHECK(super_leader_sequence_active());
    CHECK(press(KC_T));  // the trunk is what is bound; T is not a trunk key
    CHECK(strcmp(out, "~/.config/") == 0);  // and the handler's child never fired

    // A latched one-shot Shift before <leader> c h.
    reset_all();
    set_oneshot_mods(0x02);
    leader_toggle();
    CHECK(super_leader_sequence_active());
    press(KC_C);
    CHECK(super_leader_sequence_active());
    press(KC_H);
    CHECK(strcmp(out, "~/.config/hypr") == 0);
    CHECK(get_oneshot_mods() == 0x02);

    // A multi-key child with a longer sibling keeps stock longest-match.
    reset_all();
    leader_toggle();
    press(KC_P);
    press(KC_T);
    CHECK(super_leader_sequence_active());
    tick(360);
    CHECK(strcmp(out, "~/projects/t") == 0);
    reset_all();
    leader_toggle();
    press(KC_P);
    press(KC_T);
    tick(100);
    press(KC_M);
    CHECK(strcmp(out, "~/projects/tm") == 0);

    // A layer entry shadows the global one on the same path, children included.
    reset_all();
    layer_state = (1u << _QWERTY) | (1u << _TERMINAL);
    leader_toggle();
    press(KC_G);
    CHECK(strcmp(out, "g-term") == 0);
    CHECK(super_leader_sequence_active());
    press(KC_U);
    CHECK(strcmp(out, "g-termu") == 0);
    reset_all();
    leader_toggle();
    press(KC_G);
    CHECK(strcmp(out, "g-global") == 0);
    CHECK(!super_leader_sequence_active());
    reset_all();
    layer_state = 1u << _BROWSER;
    leader_toggle();
    press(KC_Y);
    CHECK(strcmp(out, "browser-y") == 0);

    // Live layers: every layer on at the moment of the key is consulted, the
    // highest wins on a shared key, and nothing is snapshotted at leader press.
    reset_all();
    layer_state = (1u << _QWERTY) | (1u << _TERMINAL) | (1u << _NUMPAD);
    leader_toggle();
    press(KC_Z);
    CHECK(strcmp(out, "z-term") == 0);          // _TERMINAL still live under _NUMPAD
    reset_all();
    layer_state = (1u << _QWERTY) | (1u << _TERMINAL) | (1u << _NUMPAD);
    leader_toggle();
    press(KC_G);
    CHECK(strcmp(out, "g-numpad") == 0);        // 27 beats 3 on the same key
    reset_all();
    leader_toggle();                            // leader first, numpad held after
    layer_state |= 1u << _NUMPAD;
    press(KC_P1);
    CHECK(strcmp(out, "np-1") == 0);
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
    CHECK(strcmp(out, "z-term") == 0);

    // L_APP: blocks keyed on the host's focused window, no layer involved.
    reset_all();
    host_ctx = "kitty" GS_DELIMITER "terminal"; // class pattern: the title is not consulted
    leader_toggle();
    press(KC_T);
    CHECK(strcmp(out, "app-t") == 0);
    reset_all();
    host_ctx = "kitty" GS_DELIMITER "attach session";
    leader_toggle();
    press(KC_T);
    CHECK(strcmp(out, "win-t") == 0);           // a window block shadows the class block
    reset_all();
    host_ctx = "kitty" GS_DELIMITER "attach session";
    layer_state = 1u << _TERMINAL;              // ...and beats the layer block
    leader_toggle();
    press(KC_G);
    CHECK(strcmp(out, "win-g") == 0);
    reset_all();
    host_ctx = "firefox" GS_DELIMITER "attach session";
    leader_toggle();
    CHECK(press(KC_T));                         // the class must match too: nothing applies
    reset_all();
    host_ctx = "";                              // no host context yet
    layer_state = 1u << _TERMINAL;
    leader_toggle();
    press(KC_G);
    CHECK(strcmp(out, "g-term") == 0);

    // Namespaces: their own table, never the trunk's rows, L_LAYER allowed inside.
    reset_all();
    leader_start_T_LEADER_A(T_LEADER_A, NULL);
    CHECK(super_leader_sequence_active());
    CHECK(press(KC_J));
    CHECK(strcmp(out, "") == 0);  // the trunk's J never fires from another leader key
    leader_start_T_LEADER_A(T_LEADER_A, NULL);
    press(KC_C);
    CHECK(strcmp(out, "A-c") == 0);
    reset_all();
    leader_start_T_LEADER_B(T_LEADER_B, NULL);
    press(KC_Z);
    CHECK(strcmp(out, "B-z") == 0);
    reset_all();
    layer_state = 1u << _TERMINAL;
    leader_start_T_LEADER_B(T_LEADER_B, NULL);
    press(KC_Y);
    CHECK(strcmp(out, "B-y-terminal") == 0);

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
    CHECK(strcmp(out, "~/.config/") == 0);
    reset_all();
    leader_start_T_LEADER_A(T_LEADER_A, NULL);
    leader_toggle();
    press(KC_J);
    CHECK(strcmp(out, "TRUNK-SECRET") == 0);
    reset_all();
    leader_toggle();
    press(KC_C);
    leader_start_T_LEADER_A(T_LEADER_A, NULL);
    press(KC_C);
    CHECK(strcmp(out, "~/.config/" "A-c") == 0);

    // Indefinite window: like the trunk before its first key.
    reset_all();
    leader_tree_set_window_ms(0);
    leader_toggle();
    press(KC_C);
    tick(60000);
    CHECK(super_leader_sequence_active());
    press(KC_T);
    CHECK(strcmp(out, "~/.config/tmux") == 0);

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
    // …and two rows on one key in the same list…
    CHECK(audit_dups(dup_rows, 2, "deliberately-bad table") == 1);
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
    errors += audit_dups(real_seqs_global, real_seqs_global_count, "LEADER_GLOBAL");
    errors += audit_dups(real_layer_rows, real_layer_rows_count, "LEADER_LAYERS");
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
