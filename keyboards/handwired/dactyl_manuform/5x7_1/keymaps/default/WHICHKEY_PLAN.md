# On-screen key hints for the desktop leader: plan and handoff

**Goal.** Dustin taps the desktop leader and hesitates: a small panel shows the hand as it really sits and
what each key does next. In window mode it shows what the knobs do now. It teaches, then gets out of the way.

## Decided
- First version: the desktop leader, window mode, and a small badge while caps / numpad / fn / mouse layer is
  on. The big text tree (main leader) comes later. Design so it can be added, do not build it.
- Appears only after a pause (about 500 ms, a setting). Someone who knows the move never sees it.
- Never takes keyboard focus or pointer input. Never sends anything to the keyboard or to other apps.
- Never shows passwords or typed text. A row that types a secret would be labelled only "password".
- Labels come from the comments beside the rows in `leader_tree.c`. No second list of keys or labels
  anywhere: a missing label is a build/test failure, not an empty box.
- It dies quietly: no keyboard, no console, unknown line = no panel, never an error on screen.

## Shape
1. **Keyboard -> host:** lines on the QMK console (`uprintf`, only `#ifdef CONSOLE_ENABLE`), printed only when
   the state changes. Suggested prefix `wk: `. ASCII only: any other byte kills `qmk console`. No new host
   key codes, no raw HID (QMKonnect owns that pipe).
2. **Host reader:** a small program reading the console's hidraw node beside `qmk console` and QMKonnect.
   Check that several readers really coexist. It must survive unplugging and reflashing. The console also
   carries every key press (`KL:` lines): never store, log or forward anything but `wk: ` lines.
3. **Labels and positions:** generated from `leader_tree.c` (comments) and `keymap.c` (`_QWERTY` positions).
4. **Panel:** Quickshell (already running for the desktop's own shell). Its own config directory and process,
   so it cannot break that shell and can be switched off alone.

## Read first
`FEEL.md` (how this board must feel), `../../AGENTS.md`, then `leader_tree.c` (LEADER_NAMESPACE(desktop...)),
`window_mode.c`, `leader_layers.c`, the FEEL block of `config.h`, `tests/run_tests.sh`.
Preferences go in the FEEL block or at the top of the panel's file. `~/.config/hypr` and
`~/.config/quickshell` hold uncommitted work that is not ours.

## Known state (2026-12-25)
Compiles; every test passes except one, on purpose: two browser `Y` rows in `leader_tree.c`, Dustin's call. To run
the rest, test a scratch copy without the `L_STR((KC_Y), SS_LCTL("t"))` row. Nothing since 04:00 is flashed.

## Rules
Never flash, reset or enter the bootloader. No commits, staging, stash or reset. No `hyprctl dispatch`, no synthetic
input. Do not open windows on the live desktop: test headless, and give Dustin the command to start it.
Do not edit the existing Quickshell or Hyprland config; if autostart needs a line there, propose it.
