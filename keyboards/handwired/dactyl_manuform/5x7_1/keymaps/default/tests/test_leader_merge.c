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
LEADER_NAMESPACE(DESK, L_KEY((KC_N), KC_UP), L_STR((KC_B), "", (L_KEY((KC_P), KC_DOWN))))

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

    printf(fails == 0 ? "ok: leader merge\n" : "FAIL: leader merge, %d check(s)\n", fails);
    return fails != 0;
}
