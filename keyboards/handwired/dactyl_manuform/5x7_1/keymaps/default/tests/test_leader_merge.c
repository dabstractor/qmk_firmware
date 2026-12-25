// Deep merge: several rows on one key, driven through the real engine and machinery.
#include "leader_harness.h"

LEADER_BRANCH(projects,
    L_STR((KC_S), "staffily/", (L_STR((KC_F), "\b-feature/"))),
    L_LAYER(_NEOVIM, L_STR((KC_X), "vim-only")),
    L_LAYER(_TERMINAL, L_STR((KC_BSLS), SS_TAP(X_LEFT) "open\n")),
    L_LAYER(_NEOVIM, L_STR((KC_BSLS), "\n")),
)
LEADER_GLOBAL(
    L_STR((KC_DOT), "~/.", (
        L_STR((KC_C), "config/", (L_STR((KC_Z), "zsh/"))),
        L_STR((KC_S), "ssh/"),
        L_KEY((KC_K), KC_LEFT),
    )),
    L_GRAFT((KC_P), "~/projects/", projects),
    L_STR((KC_T), "same"),
    L_STR((KC_R), "low", (L_STR((KC_A), "a"))),
)
LEADER_LAYERS(
    L_LAYER(_TERMINAL,
        L_STR((KC_DOT), ".", (L_STR((KC_G), "gitignore"), L_STR((KC_E), "envrc"))),
        L_STR((KC_T), "same"),
        L_STR((KC_R), "run\n", (L_STR((KC_B), "b"))),
    ),
    L_LAYER(_NEOVIM, L_GRAFT((KC_P), ":e ~/projects/", projects)),
    L_APP(WT("tty$", "*claude*"), L_STR((KC_DOT), "./.claude/", (L_STR((KC_S), "settings.json"), L_STR((KC_A), "agents/")))),
    L_APP(WT("tty$", "*pi*"), L_STR((KC_DOT), "./.pi/", (L_STR((KC_C), "context/")))),
    L_APP(WT("tty$", "*5x7_1*"), L_STR((KC_DOT), "./", (L_STR((KC_F), "flash\n")))),
    L_APP(WT("tty$", "*merika*"), L_GRAFT((KC_P), "/home/dustin/projects/", projects), L_STR((KC_DOT), "leaf")),
)
LEADER_NAMESPACE(DESK, L_CHORD((KC_C), LGUI(KC_W)), L_STR((KC_D), "", (L_CHORD((KC_C), LALT(LGUI(KC_W))))), L_KEY((KC_N), KC_UP), L_STR((KC_B), "", (L_KEY((KC_P), KC_DOWN))))

// What a text field holds after the logged output.
static const char* line(void) {
    static char s[512];
    size_t n = 0;
    for (const char* p = out; *p; ++p) {
        if (*p == '\b') { if (n) --n; }
        else s[n++] = *p;
    }
    s[n] = 0;
    return s;
}
static void go(uint8_t layer, const char* ctx, const uint16_t* k, size_t n) {
    reset_all();
    layer_state |= (layer_state_t)1 << layer;
    host_ctx = ctx;
    leader_toggle();
    for (size_t i = 0; i < n; ++i) { press(k[i]); feed(k[i], false); }
}
#define GO(layer_, ctx_, ...) do { const uint16_t k_[] = { __VA_ARGS__ }; go(layer_, ctx_, k_, sizeof k_ / sizeof k_[0]); } while (0)
#define SHOWS(want_) CHECK(strcmp(line(), want_) == 0)
#define TTY(title_) "tty" GS_DELIMITER title_

int main(void) {
    const char* const claude = TTY("claude staffily");
    const char* const pi     = TTY("pi staffily");
    const char* const kb     = TTY("vim 5x7_1");
    const char* const server = TTY("ssh merika");

    // The most specific row is typed; children of every matching row are reachable.
    GO(_TERMINAL, claude, KC_DOT);               SHOWS("./.claude/");
    GO(_TERMINAL, claude, KC_DOT, KC_A);         SHOWS("./.claude/agents/");
    GO(_TERMINAL, claude, KC_DOT, KC_G);         SHOWS(".gitignore");
    GO(_TERMINAL, claude, KC_DOT, KC_C, KC_Z);   SHOWS("~/.config/zsh/");
    GO(_TERMINAL, claude, KC_DOT, KC_S);         SHOWS("./.claude/settings.json");
    GO(_TERMINAL, pi, KC_DOT, KC_C);             SHOWS("./.pi/context/");
    GO(_TERMINAL, pi, KC_DOT, KC_S);             SHOWS("~/.ssh/");
    GO(_TERMINAL, kb, KC_DOT, KC_F);             SHOWS("./flash\n");
    GO(_TERMINAL, kb, KC_DOT, KC_C, KC_Z);       SHOWS("~/.config/zsh/");
    GO(_TERMINAL, server, KC_DOT);               SHOWS("leaf");   // a leaf hides no one's children
    GO(_TERMINAL, server, KC_DOT, KC_G);         SHOWS(".gitignore");

    // One branch, several roots; blocks inside a branch follow the layer.
    GO(_QWERTY, "", KC_P, KC_S, KC_F);           SHOWS("~/projects/staffily-feature/");
    GO(_TERMINAL, server, KC_P, KC_S, KC_F);     SHOWS("/home/dustin/projects/staffily-feature/");
    GO(_NEOVIM, "", KC_P, KC_X);                 SHOWS(":e ~/projects/vim-only");
    GO(_NEOVIM, "", KC_P, KC_BSLS);              SHOWS(":e ~/projects/\n");
    GO(_TERMINAL, "", KC_P, KC_X);               SHOWS("~/projects/");   // not here: x passes through
    CHECK(!super_leader_sequence_active());

    // NEXT_KEY walks down the rows that matched, wraps, and re-ranks their children.
    GO(_TERMINAL, claude, KC_DOT, KC_EQL);                         SHOWS(".");
    GO(_TERMINAL, claude, KC_DOT, KC_EQL, KC_EQL);                 SHOWS("~/.");
    GO(_TERMINAL, claude, KC_DOT, KC_EQL, KC_EQL, KC_S);           SHOWS("~/.ssh/");
    GO(_TERMINAL, claude, KC_DOT, KC_EQL, KC_EQL, KC_EQL);         SHOWS("./.claude/");
    GO(_TERMINAL, pi, KC_DOT, KC_C, KC_EQL, KC_Z);                 SHOWS("~/.config/zsh/");
    GO(_TERMINAL, pi, KC_DOT, KC_C, KC_EQL, KC_EQL);               SHOWS("./.pi/context/");
    // With nothing to swap to, or nothing that would change, it is an ordinary key.
    GO(_QWERTY, "", KC_P); CHECK(press(KC_EQL)); SHOWS("~/projects/");
    GO(_TERMINAL, "", KC_T); CHECK(press(KC_EQL)); SHOWS("same");

    // Text already right is not retyped.
    GO(_TERMINAL, claude, KC_DOT, KC_A);         CHECK(strchr(out + 3, '\b') == NULL);

    // A row that does more than type: only its own children continue.
    GO(_TERMINAL, "", KC_R, KC_B);               SHOWS("run\nb");
    GO(_TERMINAL, "", KC_R); CHECK(press(KC_A)); SHOWS("run\n");
    // A keycode under a hidden row: its line is put back before the key goes out.
    GO(_TERMINAL, claude, KC_DOT, KC_K);         SHOWS("~/."); CHECK(ev_n == 2);

    // The window still times out, and a key that is no one's child still types itself.
    GO(_TERMINAL, claude, KC_DOT); tick(2001);   CHECK(!super_leader_sequence_active());
    GO(_TERMINAL, claude, KC_DOT); CHECK(press(KC_Q)); CHECK(!super_leader_sequence_active());

    // A namespace sees only its own rows; "" is a parent that types nothing.
    for (int parent = 0; parent < 2; ++parent) {
        reset_all();
        leader_start_DESK(0, NULL);
        if (parent) { press(KC_B); feed(KC_B, false); press(KC_P); feed(KC_P, false); }
        else { press(KC_N); feed(KC_N, false); }
        CHECK(out[0] == 0);
        CHECK(ev_n == 2);
    }

    // L_WORD_B / L_WORD_E: edits of the last space-separated word, worked out on known text.
    {
        static const struct { const char *from, *str, *to; } words[] = {
            {"10.0.0.1", L_WORD_B "http://" L_WORD_E, "http://10.0.0.1"},
            {"curl -s 10.0.0.1", L_WORD_B "http://" L_WORD_E ":80", "curl -s http://10.0.0.1:80"},
            {"a bb  ", L_WORD_B "x" L_WORD_E, NULL},                 // would leave the cursor before the spaces
            {"a bb cc", L_WORD_B L_WORD_B "x" L_WORD_E L_WORD_E, "a xbb cc"},
            {"a bb", L_WORD_B "\b-" L_WORD_E, "a-bb"},
            {"", L_WORD_B "x" L_WORD_E, "x"},
            {"a", L_WORD_B "\b" L_WORD_E, NULL},                     // erases past the start
            {"a", L_WORD_B "x", NULL},                               // cursor not back at the end
        };
        for (size_t i = 0; i < sizeof words / sizeof words[0]; ++i) {
            const leader_node_t node = { .output = LEADER_STR(words[i].str) };
            char                to[LEADER_TEXT_MAX];
            const bool          ok = leader_resolve_text(words[i].from, &node, to);
            CHECK(ok == (words[i].to != NULL));
            if (ok) CHECK(strcmp(to, words[i].to) == 0);
        }
    }
    // L_CHORD: exactly that chord, once, at the first level and below; then it is over.
    chords = 0;
    reset_all(); leader_start_DESK(1, NULL); CHECK(!press(KC_C)); feed(KC_C, false);
    CHECK(chords == 1 && last_chord == LGUI(KC_W) && !super_leader_sequence_active());
    reset_all(); leader_start_DESK(1, NULL); press(KC_D); feed(KC_D, false); CHECK(!press(KC_C));
    CHECK(chords == 2 && last_chord == LALT(LGUI(KC_W)) && out[0] == 0 && !super_leader_sequence_active());
    // A namespace left alone closes itself; the main leader keeps waiting.
    reset_all(); leader_start_DESK(1, NULL); tick(1999); CHECK(super_leader_sequence_active());
    tick(2); CHECK(!super_leader_sequence_active()); CHECK(press(KC_C)); CHECK(chords == 2);
    reset_all(); leader_toggle(); tick(30000); CHECK(super_leader_sequence_active());
    // Its own key again closes it (press reaches the engine, then the tap runs), the next opens it.
    enum { THUMB = QK_KB_0 + 0x50 };
    reset_all(); leader_start_DESK(THUMB, NULL);
    CHECK(press(THUMB)); feed(THUMB, false); leader_start_DESK(THUMB, NULL); CHECK(!super_leader_sequence_active());
    CHECK(press(THUMB)); feed(THUMB, false); leader_start_DESK(THUMB, NULL); CHECK(super_leader_sequence_active());
    // An unknown key closes it and types itself; the thumb then opens it as usual.
    CHECK(press(KC_Z)); CHECK(!super_leader_sequence_active());
    CHECK(press(THUMB)); leader_start_DESK(THUMB, NULL); CHECK(super_leader_sequence_active());

    printf(fails == 0 ? "ok: leader merge\n" : "FAIL: leader merge, %d check(s)\n", fails);
    return fails != 0;
}
