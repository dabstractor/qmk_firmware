#include QMK_KEYBOARD_H
#include "./custom_keycodes.h"
#include "./custom_keycodes.c"
#include "notifier.h"
#include "./leader_layers.c"
#include <string.h>
#include "./secrets.h"



// ============================================================================
// LEADER SEQUENCES — the ONLY leader surface. Everything leader-related is
// defined in this one section (machinery: leader_layers.c; engine:
// getreuer/super_leader — neither is ever edited).
//
// LEADER_GLOBAL entries run everywhere. L_LAYER blocks scope entries to a
// layer and L_APP blocks to a host window (class, or WT(class, title)); both
// are checked live at each key, so a layer held or toggled on mid-sequence
// counts. Exact key collisions, lowest to highest: global < L_LAYER (a higher
// layer wins) < L_APP(class) < L_APP(window). Don't make one table's sequence a
// strict prefix of the other's with a different output.
//   L_STR((keys), "string")   string; SS_* macros ok     L_PW(...) appends Enter
//   L_KEY((keys), keycode)     keycode re-enters process_record
//   L_CHORD((keys), chord)    a chord sent straight to the host, e.g. LGUI(KC_F)
//   L_FN((keys), handler)     any handler by name (declare in custom_keycodes.h)
//   L_BSPC(n)                 n backspaces before the text: L_STR((KC_T), L_BSPC(6) "x/")
//   L_BOL / L_EOL             line start / line end (Ctrl-A / Ctrl-E) inside a string
//   NV()                      child row: N opens the path the parent typed in nvim, N N in neovide
//   LEADER_BRANCH(name, ...)  a child list with a name; L_GRAFT((keys), "text", name) hangs it anywhere
//   L_LAYER / L_APP           also work inside a child list, for "the same, except here"
//
// Rows on the same key merge: the most specific is typed, and the children of all of
// them stay reachable. = swaps to the next row that matched (LEADER_TREE_NEXT_KEY, config.h).
// ============================================================================

// NV() on a path: N opens it in nvim, N N in neovide. Inside neovide, N opens it right there.
// \ does the same as one N, and also works in lists where N is the name of a place.
#define L_OPEN() L_LAYER(_TERMINAL, L_STR((KC_BSLS), L_BOL "nv " L_EOL "\n")), \
                 L_LAYER(_NEOVIM, L_STR((KC_BSLS), "\n"))
#define NVD()    L_STR((KC_N), L_BOL "nvd " L_EOL "\n")
#define NV()     L_STR((KC_N), L_BOL "nv " L_EOL "\n", (NVD())), \
                 L_LAYER(_NEOVIM, L_STR((KC_N), "\n")), \
                 L_OPEN()

// ---- Places: child lists used in more than one spot, each written once. ----------------

// ~/.config/zsh/
LEADER_BRANCH(zsh_dir,
    L_STR((KC_DOT), ".zshrc"),
    L_STR((KC_A), "aliases.zsh", (NV())),
    L_STR((KC_C), "completions/\t", (
        L_STR((KC_L), "\e" L_BSPC(14) "lipboard.zsh", (NV())),
    )),
    L_STR((KC_E), "exec.zsh", (NV())),
    L_STR((KC_F), "functions.zsh", (NV())),
    L_STR((KC_H), "helpers.zsh"),
    L_STR((KC_I), "index.zsh", (NV())),
    L_STR((KC_K), "keybindings.zsh", (NV())),
    L_STR((KC_N), L_BSPC(3) "nap/"),
    L_STR((KC_O), "options.zsh", (NV())),
    L_STR((KC_T), "path.zsh", (NV())),
    L_STR((KC_P), "plugins.zsh", (NV())),
    L_STR((KC_S), "sudo.zsh", (NV())),
    L_STR((KC_V), "vars.zsh", (NV())),
)
LEADER_BRANCH(agent_sessions,
    L_STR((KC_S), "sessions/", (
        L_STR((KC_E), L_BSPC(7) "ttings.json"),
        NV(),
    )),
    L_STR((KC_H), "history.jsonl", (NV())),
    NVD(),
)

// ~/projects/qmk_firmware/
LEADER_BRANCH(dactyl_manuform,
    L_STR((KC_D, "5x7_1/",
    L_STR((KC_K), "keyboards/handwired/dactyl_manuform/5x7_1/", (
        L_STR((KC_K), "keymaps/default/", (
            L_STR((KC_K), "keymap.c", (
                L_STR((KC_J), L_BSPC(1) "json", (NV())),
                NV(),
            )),
        )),
    )),
    L_STR((KC_F), L_BSPC(10) "-field-kit/"),
    L_STR((KC_N), L_BSPC(10) "-notifier/", (
        L_STR((KC_MINS), L_BSPC(10) "_notifier/"),
        NV(),
    )),
    L_STR((KC_O), L_BSPC(10) "onnect/"),
    L_STR((KC_S), L_BSPC(10) "-skill/"),
    L_STR((KC_V), L_BSPC(10) "-vim/"),
)

// ~/.config/
LEADER_BRANCH(config_dir,
    L_STR((KC_A), "alacritty/"),
    L_GRAFT((KC_C), "claude-code-lite/", agent_sessions),
    L_STR((KC_G), "glaude/", (NV())),
    L_STR((KC_H), "hypr/", (NV())),
    L_STR((KC_I), "imv/imv_config", (NV())),
    L_STR((KC_L), "lazygit/", (
        L_STR((KC_D), L_BSPC(4) "docker/", (NV())),
        NV(),
    )),
    L_STR((KC_N), "nvim/", (
        L_STR((KC_L), "lua/", (
            L_STR((KC_I), "init.lua", (NV())),
            L_STR((KC_P), "plugins/", (
                L_STR((KC_I), "init.lua", (NV())),
                NV(),
            )),
        )),
        NV(),
    )),
    L_STR((KC_Q), "quickshell/", (
        L_STR((KC_I), "ii", (NV())),
    )),
    L_STR((KC_S), "stagecoach/", (
        L_STR((KC_C), "config.toml", (NV())),
    )),
    L_STR((KC_T), "tmux/", (
        L_STR((KC_P), "plugins/", (
            L_STR((KC_T), "tmux-\t", (          // opens the picker
                L_LAYER(_TERMINAL, L_STR((KC_U), L_UNPICK L_BSPC(4) "ubular")),
            )),
        )),
        NVD(),
    )),
    L_STR((KC_W), "swayimg/", (
        L_STR((KC_I), "init.lua\n", (NV())),
        NV(),
    )),
    L_STR((KC_Y), "yadm/"),
    L_GRAFT((KC_Z), "zsh/", zsh_dir),
)

// ~/projects/ (the server has the same tree under another root)
LEADER_BRANCH(projects_dir,
    L_STR((KC_A), "ai-scripts/", (
        L_STR((KC_P), "prd_pipeline/", (
            L_STR((KC_R), "run-prd.sh", (NV())),
        )),
        L_STR((KC_S), L_BSPC(10) "sset-sandbox/staffily/"),
    )),
    L_STR((KC_F), "formality/", (
        L_STR((KC_F), "\b-feature/"),
    )),
    L_STR((KC_H), "ha", (
        L_STR((KC_C), "ck"),
        L_STR((KC_P), "pax"),
    )),
    L_STR((KC_L), "logos-sandbox/"),
    L_STR((KC_M), "mcpeepants"),
    L_STR((KC_P), "pi-", (
        L_STR((KC_A), "autocomplete/"),
        L_STR((KC_E), "editor.nvim/"),
        L_STR((KC_F), "file-injector/"),
        L_STR((KC_M), "mulligan/"),
    )),
    L_GRAFT((KC_Q), "qmk_firmware/", dactyl_manuform),
    L_STR((KC_S), "staffily/", (
        L_STR((KC_B), "\b-boilerplate/"),
        L_STR((KC_F), "\b-feature/"),
        L_STR((KC_T), L_BSPC(6) "gecoach/" ),
        L_STR((KC_K), L_BSPC(8) "killdozer/"),
    )),
    L_STR((KC_V), "voice-typing/"),
    L_STR((KC_W), "weave/"),
)

// What ./ offers in the two folders that have a flash script.
LEADER_BRANCH(flash_dir,
    L_STR((KC_F), "flash\n"),
    L_STR((KC_SLSH), "flash\n"),
)

LEADER_GLOBAL(
    L_FN((KC_SPC), clear_all_options),
    L_KEY((KC_F14, KC_F14, KC_F14), TG(_GAMING)),
    // Usernames, passwords, paths
    L_STR((KC_U), USERNAME1),
    L_STR((KC_I), USERNAME2),
    L_STR((KC_O), USERNAME3),
    L_STR((KC_J), L_PW(PASSWORD1)),
    L_STR((KC_K), L_PW(PASSWORD2)),
    L_STR((KC_SCLN), L_PW(BITWARDENPW)),
    L_STR((KC_SLSH, KC_DOT, KC_COMM, KC_M), L_PW(CAMACHOPW)),
    L_STR((KC_D), "~/Downloads/"),
    L_STR((KC_P1), "192.168.1.221", (
        L_STR((KC_P3), L_WORD_B "http://" L_WORD_E ":39410"),
    )),
    L_STR((KC_P2), "192.168.1.232", (
        L_STR((KC_P3), L_WORD_B "http://" L_WORD_E ":39410"),
    )),
    L_GRAFT((KC_P), "~/projects/", projects_dir),
)

LEADER_LAYERS(
    L_LAYER(_NEOVIM,
        L_STR((KC_E), ":e!\n"),
        L_STR((KC_BSPC), ":%s/\\s\\+$//g\n"),
        L_STR((KC_W), ":w!"),
        L_GRAFT((KC_C), ":e ~/.config/", config_dir),
    ),

    L_LAYER(_BROWSER,
        L_STR((KC_B), BROWSER_URL_BAR_STR "\b" "brave://", (
            L_STR((KC_B), "bookmarks/ "),
            L_STR((KC_E), "extensions/\n"),
            L_STR((KC_F), "flags/\n"),
            L_STR((KC_G), "gpu/\n"),
            L_STR((KC_H), "history/\n"),
            L_STR((KC_I), "inspect/\n"),
            L_STR((KC_K), "kill/\n"),
            L_STR((KC_S), "settings\n", (
                L_STR((KC_S), BROWSER_URL_BAR_STR SS_TAP(X_RIGHT) "/system\n"),
                L_STR((KC_Y), BROWSER_URL_BAR_STR SS_TAP(X_RIGHT) L_BSPC(7) "ystem\n"),
            )),
            L_STR((KC_U), "usb-internals\n"),
        )),
        L_STR((KC_F), SS_LCTL("f")),
        L_STR((KC_G), BROWSER_URL_BAR_STR "https://github.com/", (
            L_STR((KC_D), "dabstractor/", (
                L_STR((KC_S), "stagecoach\n"),
                L_STR((KC_T), "tmux-", (
                    L_STR((KC_2), "2html"),
                    L_STR((KC_S), "spyglass", (
                        L_STR((KC_O), L_BSPC(7) "soft-close", (NV())),
                        L_STR((KC_E), L_BSPC(7) "session-history", (NV())),
                    )),
                    L_STR((KC_U), SS_TAP(X_ESC) L_BSPC(4) "ubular"),
                )),
                L_STR((KC_E), "edumacator/"),
                L_STR((KC_M), "mulletware/", (
                    L_STR((KC_S), "staffily\n"),
                    L_STR((KC_W), "web-app-boilerplate\n"),
                )),
            )),
        )),
        L_STR((KC_Y), SS_LCTL("t")),
        L_FN((KC_Y), browser_move_tab_mod),
    ),
    L_LAYER(_TERMINAL,
        L_STR((KC_BSLS), L_BOL " belC | ", (
            L_STR((KC_C), "\e belC | g \"\"" SS_TAP(X_LEFT)),
            L_STR((KC_G), "g \"\"" SS_TAP(X_LEFT) ),
        )),
        L_GRAFT((KC_C), "~/.config/", config_dir),
        L_STR((KC_DOT), ".", (
            L_STR((KC_E), "env", (
                L_STR((KC_R), "rc"),
            )),
            L_STR((KC_R), "envrc"),
            L_STR((KC_G), "gitignore", (
                L_STR((KC_C), L_BSPC(10) "~/.gitconfig", (NV())),
                L_STR((KC_GRV), L_BSPC(10) "~/.gitignore", (NV())),
            )),
            L_STR((KC_P), "pi/", (
                L_GRAFT((KC_A), L_BSPC(4) "~/.pi/agent/", agent_sessions),
                L_STR((KC_P), L_BSPC(4) "~/.pi/agent/prompts/"),
                L_STR((KC_S), "agent/sessions/", (
                    L_STR((KC_T), L_BSPC(7) "ttings.json", (
                        NV(),
                    )),
                    NV(),
                )),
            )),
            L_STR((KC_S), "\b~/.secrets.sh"),
            L_GRAFT((KC_C), "\b~/.config/", config_dir),
        )),
        L_STR((KC_G), "git ", (
            L_STR((KC_2), "\b@github.com:",(
                L_STR((KC_D), "dabstractor/"),
                L_STR((KC_M), "mulletware/", (
                    L_STR((KC_S), "staffily/"),
                )),
            )),
            L_STR((KC_D), "diff"),
            L_STR((KC_S), "status"),
            L_STR((KC_C), "commit -m \"", (
                L_STR((KC_N), "\" -n" SS_TAP(X_LEFT) SS_TAP(X_LEFT) SS_TAP(X_LEFT) SS_TAP(X_LEFT)),
            )),
            L_STR((KC_W), "show"),
            L_STR((KC_P), "push", (
                L_STR((KC_F), " --force"),
            )),
            L_STR((KC_L), "log ", (
                L_STR((KC_P), "-p "),
                L_STR((KC_O), "--oneline "),
            )),
            L_STR((KC_R), "rebase --onto main "),
            L_STR((KC_H), "config core.hooksPath ", (
                L_STR((KC_N), "null"),
                L_STR((KC_G), "'.githooks'"),
            )),
        )),
        L_STR((KC_GRV), "~/", (
            L_STR((KC_C), ".claude/", (
                L_STR((KC_A), L_BSPC(6) "argo"),
                L_STR((KC_S), "settings.json", (
                    L_STR((KC_E), L_BSPC(11) "ssions/"),
                    NV(),
                )),
                L_STR((KC_H), "history.jsonl", (NV())),
            )),
            L_STR((KC_DOT), ".", (
                L_STR((KC_C), "claude/", (
                    L_STR((KC_S), "settings.json", (
                        L_STR((KC_E), L_BSPC(11) "ssions/"),
                        NV(),
                    )),
                    L_STR((KC_H), "history.jsonl", (NV())),
                )),
                L_STR((KC_G), "git\t", (
                    L_STR((KC_C), "config"),
                    L_STR((KC_I), "ignore"),
                )),
                L_STR((KC_P), "pi/agent/", (
                    L_STR((KC_A), "auth.json"),
                    L_STR((KC_S), "settings.json"),
                )),
                L_STR((KC_S), "ssh/", (
                    L_STR((KC_C), "config"),
                )),
                L_STR((KC_Z), "zsh_history", (
                    L_STR((KC_MINS), L_BSPC(10) "_ai", (NV())),
                    NV(),
                )),
            )),
            L_STR((KC_D), "Documents/", (
                L_STR((KC_M), "Models/"),
                L_STR((KC_O), L_BSPC(8) "wnloads/"),
            )),
            L_STR((KC_G), "Games/"),
            L_STR((KC_S), "src/"),
        )),
        L_STR((KC_H), "hyprctl ", (
            L_STR((KC_C), "clients\n"),
            L_STR((KC_R), "reload\n"),
        )),
        L_STR((KC_L), "~/.local/", (
            L_STR((KC_H), "share/"),
            L_STR((KC_T), "state/", (
                L_STR((KC_S), "skilldozer/"),
            )),
            L_STR((KC_S), "s", (
                L_STR((KC_H), "hare/"),
                L_STR((KC_T), "tate/", (
                    L_STR((KC_P), L_BSPC(5) "hare/tmux/plugins/", (NV())),
                    L_STR((KC_R), "strata/launch/*k.json\t", (NV())),
                )),
                L_STR((KC_S), "hare/skilldozer/skills/\t"),
            )),
        )),
        L_STR((KC_M), "make ", (  // m also opens the password chord, so "make " types after the leader timeout (350 ms)
            L_STR((KC_C), "check"),
            L_STR((KC_U), "up"),
            L_STR((KC_D), "down"),
            L_STR((KC_T), "test"),
            L_STR((KC_S), "seed"),
            L_STR((KC_F), "format"),
            L_STR((KC_L), "lint"),
        )),
        L_STR((KC_N), "nvim ", (
            L_STR((KC_Z), "~/.zsh_history\n"),
        )),
        L_STR((KC_S), "staffily/", (
            L_STR((KC_F), "\b-feature"),
        )),
        L_STR((KC_U, KC_C), "/usr/bin/cat"),
        L_FN((KC_Y), tmux_yank_current_line),
        L_STR((KC_Z), "cat ~/.zsh_history | g \""),
        L_FN((KC_SLSH), tmux_search_reverse),
        L_FN((KC_LBRC), tmux_copy_mode_head_start),
        // zk-kb number entries — all 110 digit sequences (codegen: leader_layers.c)
        L_ZK_ALL
    ),


    L_APP(WT("tty$", "terminal · ~p/qmk_firmware/keyboards/handwired/dactyl_manuform/5x7_1$"),
        L_STR((KC_C), "c", (
            L_STR((KC_D), "d", (
                L_STR((KC_DOT), "....."),
            )),
        )),
        L_GRAFT((KC_DOT), "./", flash_dir),            // merges with _TERMINAL's . row
    ),
    L_APP(WT("tty$", "^terminal · ~p/qmk_firmware$"),  // $ = this folder only, nothing below it
        L_GRAFT((KC_DOT), "./", flash_dir),
    ),
    L_APP(WT("tty$", "terminal - ssh · merika"),                 // inside the merika session
        L_GRAFT((KC_P), "/home/dustin/projects/", projects_dir),
        L_STR((KC_C), "termclip")     // typed first; ~/.config/ and its children are still there
    ),

    // ---- L_APP: blocks keyed on the host's focused window instead of a layer.
    // The pattern is the same string DEFINE_SERIAL_LAYERS uses (serial_command.c):
    // a class glob, or WT(class, title) for one window of it. Nothing here spends
    // a layer. On a shared key, lowest to highest:
    //   LEADER_GLOBAL < L_LAYER < L_APP(class) < L_APP(class + title)
    // L_APP("tty$",                                   // any terminal window
    //     L_STR((KC_T), "tmux ", (                   // parent: types, then arms its children
    //         L_STR((KC_A), "attach -t "),
    //         L_STR((KC_K), L_BSPC(5) "kill-server"),  // edits "tmux " away
    //         L_STR((KC_L), "ls\n")
    //     ))
    // )
    // L_APP(WT("tty$", "^tmux attach*"),              // the tmux session chooser
    //     L_STR((KC_T), "thinkpad\n")                 // shadows the class block's "tmux "
    // )
    // L_APP(WT("tty$", "^thinkpad*"),                 // inside the thinkpad session
    //     L_STR((KC_R), "systemctl restart ", (
    //         L_STR((KC_S), "sshd"),
    //         L_STR((KC_N), "NetworkManager")
    //     )),
    //     L_STR((KC_C), "cat /etc/os-release\n")      // shadows _TERMINAL's ~/.config/
    // )
)

// ---- Desktop leader: tap the left thumb (the pinkies can do it too: config.h, FEEL). -------
// Every row sends a chord Hyprland already binds (~/.config/hypr/custom), so those keep
// working next to it. Turn a knob right after the leader: resize (window_mode.c).
//   One key, two at most (the tests hold you to it). A letter is the thing itself; its rarer
//   variations roll along the row behind it. Left hand and right hand each stand alone.
//   L_CHORD((keys), chord)               instant
//   L_ROLL((keys), chord, (children))    waits a moment for a second key
//   L_WINDOW((keys), WIN_...)            what the knobs do next
// The comment beside a row is its label on screen (key_hints.py): say what the key does, in a few
// words. (What stands in brackets is only for reading here.) A row without one fails the tests.

LEADER_NAMESPACE(desktop,
    // ---- left hand: windows ----
    // What the knobs do. The same keys work straight after the leader and in the middle of
    // turning, where pressing one twice goes back to resize. Only the four columns the
    // fingers rest on, and the two rows nearest the thumb.
    // What each knob does, for the screen; one line per mode:
    //   WIN_RESIZE    left knob: width                        right knob: height
    //   WIN_NUDGE     left knob: left / right                 right knob: up / down
    //   WIN_SWAP      left knob: left / right                 right knob: up / down
    //   WIN_CARRY     left knob: previous / next workspace    right knob: previous / next workspace
    //   WIN_FLIP      left knob: back / forward               right knob: back / forward
    //   WIN_FLIP_APP  left knob: back / forward               right knob: back / forward
    L_WINDOW((KC_Z), WIN_NUDGE),                    // nudge over (pinky; like dragging it there)
    L_WINDOW((KC_X), WIN_SWAP),                     // swap places (ring; a floating window moves)
    L_WINDOW((KC_C), WIN_CARRY, (                   // carry to a workspace (middle)
        L_CHORD((KC_C), LGUI(KC_C)),                //   calculator (again, before any turn)
    )),
    L_WINDOW((KC_V), WIN_FLIP, (                    // flip through windows (index)
        L_CHORD((KC_V), LGUI(KC_V)),                //   limoni (again, before any turn)
    )),
    L_WINDOW((KC_RBRC), WIN_FLIP_APP),              // flip, this app only (middle, below C)
    // ... and once, no knob:
    L_WINDOW((KC_LBRC), WIN_EVEN),                  // even out the screen (ring, below X)
    L_WINDOW((POWERSCROLL_HOLD), WIN_SPLIT),        // flip the split (tap it; held, it still speeds up the knobs)
    L_WINDOW((KC_EQL), WIN_EVEN),                   // even out the screen (these two: where vim and tmux have them)
    L_WINDOW((KC_BSLS), WIN_SPLIT),                 // flip the split (once, no knob)
    L_ROLL((KC_F), LGUI(KC_F), (                    // fullscreen
        L_CHORD((KC_F), LALT(LGUI(KC_F))),          //   maximize
        L_CHORD((KC_D), LALT(LGUI(KC_SPC))),        //   float / tile
    )),
    L_ROLL((KC_S), LCTL(LGUI(KC_S)), (              // scratchpad: show / hide
        L_CHORD((KC_S), LALT(LGUI(KC_S))),          //   send this window there
        L_CHORD((KC_D), LCTL(LALT(LGUI(KC_S)))),    //   send it there, go with it
    )),
    L_STR((KC_Q), "", (                             // close: press it twice (nothing by itself)
        L_CHORD((KC_Q), LGUI(KC_Q)),                //   close
    )),
    // The number row: workspaces of this group, as with Super.
    L_CHORD((KC_1), LGUI(KC_1)), L_CHORD((KC_2), LGUI(KC_2)), L_CHORD((KC_3), LGUI(KC_3)), // workspace
    L_CHORD((KC_4), LGUI(KC_4)), L_CHORD((KC_5), LGUI(KC_5)), L_CHORD((KC_6), LGUI(KC_6)), // workspace
    L_CHORD((KC_7), LGUI(KC_7)), L_CHORD((KC_8), LGUI(KC_8)), L_CHORD((KC_9), LGUI(KC_9)), // workspace
    L_CHORD((KC_0), LGUI(KC_0)), // workspace

    // ---- left hand: things ----
    L_CHORD((KC_T), LALT(LGUI(KC_T))),              // new terminal
    L_ROLL((KC_E), LGUI(KC_N), (                    // editor: neovide
        L_CHORD((KC_R), LGUI(KC_E)),                //   characters and emoji
    )),
    L_ROLL((KC_R), LGUI(KC_P), (                    // browser: brave
        L_CHORD((KC_E), LCTL(LGUI(KC_P))),          //   second profile
        L_CHORD((KC_W), LALT(LGUI(KC_P))),          //   pick a profile
    )),
    L_ROLL((KC_D), LCTL(LALT(LGUI(KC_D))), (        // dictation: big model
        L_CHORD((KC_S), LALT(LGUI(KC_D))),          //   lite model
        L_CHORD((KC_F), LCTL(LGUI(KC_D))),          //   whole sentence at the end
    )),
    L_CHORD((KC_B), LGUI(KC_B)),                    // btop
    L_ROLL((KC_A), LGUI(KC_A), (                    // claude
        L_CHORD((KC_A), LCTL(LGUI(KC_A))),          //   chatgpt
        L_CHORD((KC_S), LALT(LGUI(KC_A))),          //   chatgpt, other profile
        L_CHORD((KC_D), LCTL(LALT(LGUI(KC_A)))),    //   ai studio
    )),
    L_CHORD((THUMB_ENTER), LGUI(KC_ENT)),           // clipboard history (slam the right thumb)

    // ---- right hand: the letters Super already uses ----
    L_ROLL((KC_P), LGUI(KC_P), (                    // brave
        L_CHORD((KC_O), LCTL(LGUI(KC_P))),          //   second profile
        L_CHORD((KC_I), LALT(LGUI(KC_P))),          //   pick a profile
    )),
    L_ROLL((KC_N), LGUI(KC_N), (                    // neovide
        L_CHORD((KC_M), LALT(LGUI(KC_N))),          //   sidebar
    )),
    L_ROLL((KC_M), LGUI(KC_M), (                    // mattermost
        L_CHORD((KC_N), LALT(LGUI(KC_M))),          //   signal
    )),
    L_ROLL((KC_I), LGUI(KC_I), (                    // gmail
        L_CHORD((KC_O), LALT(LGUI(KC_I))),          //   second gmail
        L_CHORD((KC_P), LCTL(LGUI(KC_I))),          //   zoho
    )),
    L_CHORD((KC_Y), LGUI(KC_Y)),                    // youtube music
    L_CHORD((KC_SPC), LGUI(KC_X)),                  // play / pause
    L_CHORD((KC_U), LGUI(KC_U)),                    // clickup
    L_CHORD((KC_O), LALT(LGUI(KC_TAB))),            // overview
    L_CHORD((KC_SCLN), LGUI(KC_SCLN)),              // obsidian notes
)
