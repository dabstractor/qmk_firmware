#!/usr/bin/env bash
# Keymap unit tests — zero QMK toolchain required, just a C compiler.
# Mirrors the qmk_notifier module's run_all_tests.sh pattern.
set -euo pipefail
cd "$(dirname "$0")"

TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
# QMK passes QMK_KEYBOARD_H on the command line; here it resolves to the host
# stand-in tests/fake/QMK_KEYBOARD_H.
CFLAGS=(-std=c11 -Wall -Wextra -Werror -I. -Ifake -I"$TMP" '-DQMK_KEYBOARD_H=<QMK_KEYBOARD_H>')

# ---- existing: vim lazy insert ------------------------------------------------
cc "${CFLAGS[@]}" -o "$TMP/test_vim_lazy_insert" test_vim_lazy_insert.c
"$TMP/test_vim_lazy_insert"

# ---- custom mod-taps ------------------------------------------------------------
# The policy declarations are cut VERBATIM from ../keymap.c so the host tests
# compile exactly the bindings the firmware does (no second copy to drift).
extract() { # macro-name
    awk -v n="$1" '$0 ~ "^#define " n "\\(" { p = 1 } p { print } p && !/\\$/ { exit }' ../keymap.c
}
extract CUSTOM_MOD_TAPS > "$TMP/keymap_policy.inc"
extract CUSTOM_MOD_TAP_CHORDS >> "$TMP/keymap_policy.inc"
extract NATIVE_TAP_HOLD >> "$TMP/keymap_policy.inc"
grep -q 'X(VIM_COMMAND' "$TMP/keymap_policy.inc" || { echo "could not extract CUSTOM_MOD_TAPS from keymap.c"; exit 1; }
grep -q '^#define CUSTOM_MOD_TAP_CHORDS' "$TMP/keymap_policy.inc" || { echo "could not extract CUSTOM_MOD_TAP_CHORDS from keymap.c"; exit 1; }
grep -q 'X(RCTL_T(KC_SPC)' "$TMP/keymap_policy.inc" || { echo "could not extract NATIVE_TAP_HOLD from keymap.c"; exit 1; }

cc "${CFLAGS[@]}" -o "$TMP/test_custom_mod_tap" test_custom_mod_tap.c
"$TMP/test_custom_mod_tap"
cc "${CFLAGS[@]}" -o "$TMP/test_custom_mod_tap_overrides" test_custom_mod_tap_overrides.c
"$TMP/test_custom_mod_tap_overrides"

# Compile the real standalone callbacks (including the tmux_win_prev that uses
# MOD_DISPATCH from utils/mods.c) and the keymap's two routing functions
# (the physical-press pre-process hook and process_record_user) with narrow host
# fakes, without importing the rest of either translation unit.
awk '/^void (thumb_enter|caps_lock_chord|clear_all_options|to_default_layer|activate_caps_word_toggle|ctrl_c|tmux_win_prev|tmux_last_window|tmux_last_session|tmux_last_pane|send_tmux_leader)\(/ { p = 1; d = 0 } p { print; t = $0; d += gsub(/{/, "", t) - gsub(/}/, "", t); if (d <= 0) p = 0 }' ../custom_keycodes.c > "$TMP/review_handlers.inc"
grep -q 'MOD_DISPATCH' "$TMP/review_handlers.inc" || { echo "could not extract tmux_win_prev (MOD_DISPATCH) from custom_keycodes.c"; exit 1; }
awk '/^bool (pre_process_record_kb|process_record_user)\(/ { p = 1 } p { print } /^}/ { p = 0 }' ../keymap.c > "$TMP/review_dispatch.inc"
grep -q 'pre_process_record_kb' "$TMP/review_dispatch.inc" || { echo "could not extract pre_process_record_kb from keymap.c"; exit 1; }
cc "${CFLAGS[@]}" -Wno-unused-parameter -o "$TMP/test_custom_mod_tap_review" test_custom_mod_tap_review.c
"$TMP/test_custom_mod_tap_review"
# The keymap's real thumb and pinky, through the real routing.
cc "${CFLAGS[@]}" -Wno-unused-parameter -Wno-unused-function -o "$TMP/test_caps_keys" test_caps_keys.c
"$TMP/test_caps_keys"
cc "${CFLAGS[@]}" -Wno-unused-parameter -Wno-unused-function -DLEADER_ON_LEFT_PINKY=1 -o "$TMP/test_caps_keys_pinky" test_caps_keys.c
"$TMP/test_caps_keys_pinky"

# ---- build-time rejection: malformed declarations must not compile -------------
PRELUDE='#include "cmt_fakes.h"
#include "../custom_keycodes.h"'
# source: CUSTOM_MOD_TAPS rows, CUSTOM_MOD_TAP_CHORDS rows (may be empty), tail
src() {
    printf '%s\n' "$PRELUDE" "#define CUSTOM_MOD_TAPS(X) $1" "#define CUSTOM_MOD_TAP_CHORDS(X) $2" "$3"
}
CMM='#include "../custom_mod_map.c"'
NTH='#define NATIVE_TAP_HOLD(X) X(RSFT_T(KC_ENT), NTH_SET(.retro = true))
#include "../custom_mod_map.c"
#include "../per_key_settings.c"'
THUMBS='X(CAPS_WORD_TOGGLE, KC_LSFT, activate_caps_word_toggle) X(THUMB_ENTER, KC_RSFT, thumb_enter) X(VIM_COMMAND, KC_LALT, vim_command)'
expect_reject() { # name, expected-diagnostic-regex, source
    local name="$1" want="$2" src="$3"
    shift 3
    if printf '%s\n' "$src" | cc "${CFLAGS[@]}" "$@" -fsyntax-only -x c - 2>"$TMP/err.txt"; then
        echo "  FAIL (accepted): $name"; exit 1
    fi
    if ! grep -qiE "$want" "$TMP/err.txt"; then
        echo "  FAIL (rejected for the wrong reason): $name"; sed 's/^/      /' "$TMP/err.txt" | head -6; exit 1
    fi
    echo "  ok (rejected): $name"
}

echo "build-time rejection:"
expect_reject "custom: bare true for permissive" "missing braces|initializer" "$(src 'X(VIM_COMMAND, KC_LALT, vim_command, CMT_SET(.permissive = true))' '' "$CMM")" -Wno-error=missing-braces
expect_reject "custom: bare true for speculative" "missing braces|initializer" "$(src 'X(VIM_COMMAND, KC_LALT, vim_command, CMT_SET(.speculative = true))' '' "$CMM")" -Wno-error=missing-braces
expect_reject "duplicate custom binding" "duplicate case" "$(src 'X(VIM_COMMAND, KC_LALT, vim_command) X(TMUX_ZOOM, KC_LALT, tmux_zoom) X(VIM_COMMAND, KC_LALT, vim_command)' '' "$CMM")"
expect_reject "non-modifier hold" "static assertion" "$(src 'X(VIM_COMMAND, KC_A, vim_command)' '' "$CMM")"
expect_reject "custom: bare false without global Werror" "missing braces|initializer" "$(src 'X(VIM_COMMAND, KC_LALT, vim_command, CMT_SET(.hold_on_press = false))' '' "$CMM")" -Wno-error=missing-braces
expect_reject "native: bare true without global Werror" "missing braces|initializer" "$(src 'X(VIM_COMMAND, KC_LALT, vim_command)' '' "$NTH")" -Wno-error=missing-braces
expect_reject "unknown setting" "no member named" "$(src 'X(VIM_COMMAND, KC_LALT, vim_command, CMT_SET(.typo = CMT_ON))' '' "$CMM")"
expect_reject "wrong handler shape" "compatible" "$(src 'X(VIM_COMMAND, KC_LALT, send_tmux_leader)' '' "$CMM")" -Wno-error=incompatible-pointer-types
expect_reject "missing tap handler" "_Generic|compatible" "$(src 'X(VIM_COMMAND, KC_LALT, NULL)' '' "$CMM")"
expect_reject "native: duplicate key" "duplicate case" "$(src 'X(VIM_COMMAND, KC_LALT, vim_command)' '' '#define NATIVE_TAP_HOLD(X) X(RSFT_T(KC_ENT), NTH_SET(.speculative = CMT_ON)) X(RSFT_T(KC_ENT), NTH_SET(.retro = CMT_ON))
#include "../custom_mod_map.c"
#include "../per_key_settings.c"')"
expect_reject "native: unknown setting" "no member named" "$(src 'X(VIM_COMMAND, KC_LALT, vim_command)' '' '#define NATIVE_TAP_HOLD(X) X(RSFT_T(KC_ENT), NTH_SET(.eager = CMT_ON))
#include "../custom_mod_map.c"
#include "../per_key_settings.c"')"
expect_reject "chord: endpoint with no binding (valid keycode, no CUSTOM_MOD_TAPS row)" "undeclared" "$(src "$THUMBS" 'X(CAPS_WORD_TOGGLE, TOGGLE_MOUSE, caps_lock_chord)' "$CMM")"
expect_reject "chord: unknown endpoint" "undeclared" "$(src "$THUMBS" 'X(CAPS_WORD_TOGGLE, NO_SUCH_KEY, caps_lock_chord)' "$CMM")"
expect_reject "chord: self-pair" "duplicate case" "$(src "$THUMBS" 'X(CAPS_WORD_TOGGLE, CAPS_WORD_TOGGLE, caps_lock_chord)' "$CMM")"
expect_reject "chord: key in two pairs" "duplicate case" "$(src "$THUMBS" 'X(CAPS_WORD_TOGGLE, THUMB_ENTER, caps_lock_chord) X(THUMB_ENTER, VIM_COMMAND, caps_lock_chord)' "$CMM")"
expect_reject "chord: wrong-shaped handler" "_Generic|compatible" "$(src "$THUMBS" 'X(CAPS_WORD_TOGGLE, THUMB_ENTER, vim_command)' "$CMM")" -Wno-error=incompatible-pointer-types
expect_reject "chord: per-row form (moved to CUSTOM_MOD_TAP_CHORDS)" "no member named .chord_with" "$(src 'X(CAPS_WORD_TOGGLE, KC_LSFT, activate_caps_word_toggle, CMT_SET(.chord_with = THUMB_ENTER)) X(THUMB_ENTER, KC_RSFT, thumb_enter)' '' "$CMM")"

# MOD_DISPATCH(keycode, record, mask, handler, …, default) — utils/mods.c, used
# as a statement inside a handler-shaped function.
md() { printf '%s\n' "$PRELUDE" '#include "../utils/mods.c"' 'void probe(uint16_t keycode, keyrecord_t *record) {' "    $1" '}'; }
expect_reject "dispatch: wrong-shaped handler" "compatible|_Generic" "$(md 'MOD_DISPATCH(keycode, record, MOD_MASK_SHIFT, send_tmux_leader, tmux_last_session);')"
expect_reject "dispatch: bare non-handler argument" "compatible|_Generic" "$(md 'MOD_DISPATCH(keycode, record, MOD_MASK_SHIFT, MOD_MASK_ALT, tmux_last_session);')"
expect_reject "dispatch: missing default handler" "MOD_DISPATCH_ERROR_even_argument_count" "$(md 'MOD_DISPATCH(keycode, record, MOD_MASK_SHIFT, tmux_last_pane, MOD_MASK_ALT, tmux_last_window);')"
expect_reject "dispatch: too many pairs (bound is 8)" "too many arguments" "$(md 'MOD_DISPATCH(keycode, record, MOD_MASK_CTRL, ctrl_c, MOD_MASK_CTRL, ctrl_c, MOD_MASK_CTRL, ctrl_c, MOD_MASK_CTRL, ctrl_c, MOD_MASK_CTRL, ctrl_c, MOD_MASK_CTRL, ctrl_c, MOD_MASK_CTRL, ctrl_c, MOD_MASK_CTRL, ctrl_c, MOD_MASK_CTRL, ctrl_c, tmux_last_session);')"

# ---- leader tree: real engine + real machinery, scripted key events -------------
# tests/fake/leader is a stand-in QMK header. The engine compiles as its own
# object, so its weak hooks and the keymap's real ones meet exactly as in firmware.
LEADER_ENGINE=../../../../../../../modules/getreuer/super_leader
LEADER_CFLAGS=(-std=c11 -Wall -Wextra -Werror -Ifake/leader -I"$LEADER_ENGINE" -I. -Ifake -DLEADER_TREE_CHILD_TIMEOUT=2000 -DLEADER_ROLL_MS=200 -DLEADER_SLOW_AFTER=500 -DLEADER_ROLL_SLOW_MS=2000 '-DQMK_KEYBOARD_H=<QMK_KEYBOARD_H>')
# The real leader tables: ../leader_tree.c whole, minus its #includes, so its local
# macros come along exactly as the firmware sees them.
grep -v '^#include' ../leader_tree.c > "$TMP/leader_tables.inc"
grep -q '^LEADER_LAYERS(' "$TMP/leader_tables.inc" || { echo "no LEADER_LAYERS( in leader_tree.c"; exit 1; }
cc "${LEADER_CFLAGS[@]}" -Wno-unused-parameter -c "$LEADER_ENGINE/super_leader.c" -o "$TMP/super_leader.o"
# The real tables against the real notifier: raw HID packets in, leader keys, text out.
NOTIFIER=../../../../../../../modules/dabstractor/qmk_notifier
cc -std=c11 -w '-DQMK_KEYBOARD_H="qmk_keyboard_stub.h"' -I"$NOTIFIER/qmk_stubs" -I"$NOTIFIER" -c "$NOTIFIER/notifier.c" -o "$TMP/notifier.o"
cc "${LEADER_CFLAGS[@]}" -Wno-missing-field-initializers -Wno-unused-function -DLEADER_REAL_NOTIFIER -DCONSOLE_ENABLE -I"$TMP" -o "$TMP/test_leader_windows" test_leader_windows.c "$TMP/super_leader.o" "$TMP/notifier.o"
"$TMP/test_leader_windows"
# The desktop leader, the knobs and a model of ~/.config/hypr/custom/winmode.lua.
cc "${LEADER_CFLAGS[@]}" -Wno-missing-field-initializers -Wno-unused-function -DLEADER_REAL_WINDOW_MODE -I"$TMP" -o "$TMP/test_window_mode" test_window_mode.c "$TMP/super_leader.o"
"$TMP/test_window_mode"
cc "${LEADER_CFLAGS[@]}" -Wno-missing-field-initializers -Wno-unused-function -DLEADER_REAL_WINDOW_MODE -DPINKIES=1 -I"$TMP" -o "$TMP/test_window_pinkies" test_window_mode.c "$TMP/super_leader.o"
"$TMP/test_window_pinkies"
# The same with every preference changed: they are preferences, not assumptions.
cc "${LEADER_CFLAGS[@]}" -Wno-missing-field-initializers -Wno-unused-function -DLEADER_REAL_WINDOW_MODE -DOTHER_FEEL -I"$TMP" -o "$TMP/test_window_feel" test_window_mode.c "$TMP/super_leader.o"
"$TMP/test_window_feel"
# The on-screen key hints: the lines the board prints, with all of the above once more on top.
cc "${LEADER_CFLAGS[@]}" -Wno-missing-field-initializers -Wno-unused-function -DLEADER_REAL_WINDOW_MODE -DCONSOLE_ENABLE -I"$TMP" -o "$TMP/test_key_hints" test_key_hints.c "$TMP/super_leader.o"
"$TMP/test_key_hints"
cc "${LEADER_CFLAGS[@]}" -c ../key_hints.c -o "$TMP/key_hints_off.o"
[ -z "$(nm "$TMP/key_hints_off.o")" ] || { echo "FAIL: key_hints.c is not empty without CONSOLE_ENABLE"; exit 1; }
# Every desktop row has a label for them, and a missing one is an error.
python3 -B ../key_hints.py
python3 -B test_key_hints.py -q
cc "${LEADER_CFLAGS[@]}" -Wno-missing-field-initializers -I"$TMP" -o "$TMP/test_leader_tree" test_leader_tree.c "$TMP/super_leader.o"
"$TMP/test_leader_tree"
# Every sequence with the text it leaves on screen: LEADER_DUMP=1 ./run_tests.sh
"$TMP/test_leader_tree" dump > "$TMP/leader_dump.tsv"
if [ -n "${LEADER_DUMP:-}" ]; then cat "$TMP/leader_dump.tsv"; fi
# Home paths that do not exist here. A warning, not a failure: some live on other hosts.
while IFS=$'\t' read -r where keys text; do
    case $text in "~/"*[\ \<\*]*) continue ;; "~/"*) ;; *) continue ;; esac
    [ -e "$HOME/${text#"~/"}" ] || printf '  warning: no such path: %s  [%s] %s\n' "$text" "$where" "$keys"
done < "$TMP/leader_dump.tsv"
# Rows that share a key: which one is typed, which children stay reachable, what is retyped.
cc "${LEADER_CFLAGS[@]}" -Wno-missing-field-initializers -Wno-unused-function -o "$TMP/test_leader_merge" test_leader_merge.c "$TMP/super_leader.o"
"$TMP/test_leader_merge"
# A namespace with no rows must not compile: an empty table makes the key dead.
printf '%s\n' '#include "../leader_layers.c"' 'LEADER_NAMESPACE(DEAD_LEADER)' | cc "${LEADER_CFLAGS[@]}" -fsyntax-only -x c - 2>"$TMP/err.txt" && { echo "FAIL: an empty LEADER_NAMESPACE compiled"; exit 1; }
grep -q -E 'requires [0-9]+ arguments|empty table' "$TMP/err.txt" || { cat "$TMP/err.txt"; exit 1; }
echo "ok: an empty LEADER_NAMESPACE fails the build"
# L_BSPC(n) / L_REP(n, x): n is 1..16. Anything else must not compile.
printf '%s\n' '#include "../leader_layers.c"' 'const char* too_many = L_BSPC(17);' | cc "${LEADER_CFLAGS[@]}" -fsyntax-only -x c - 2>"$TMP/err.txt" && { echo "FAIL: L_BSPC(17) compiled"; exit 1; }
echo "ok: L_BSPC(17) fails the build"
# An L_APP with no entries must not compile: an empty block would be silently dead.
printf '%s\n' '#include "../leader_layers.c"' 'LEADER_LAYERS(L_APP("tty$"))' | cc "${LEADER_CFLAGS[@]}" -Wno-missing-field-initializers -fsyntax-only -x c - 2>"$TMP/err.txt" && { echo "FAIL: an empty L_APP compiled"; exit 1; }
grep -q -E 'requires [0-9]+ arguments' "$TMP/err.txt" || { cat "$TMP/err.txt"; exit 1; }
echo "ok: an empty L_APP fails the build"
