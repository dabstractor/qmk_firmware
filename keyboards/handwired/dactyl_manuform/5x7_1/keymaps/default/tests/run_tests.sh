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
extract NATIVE_TAP_HOLD >> "$TMP/keymap_policy.inc"
grep -q 'X(VIM_COMMAND' "$TMP/keymap_policy.inc" || { echo "could not extract CUSTOM_MOD_TAPS from keymap.c"; exit 1; }
grep -q 'X(RCTL_T(KC_SPC)' "$TMP/keymap_policy.inc" || { echo "could not extract NATIVE_TAP_HOLD from keymap.c"; exit 1; }

cc "${CFLAGS[@]}" -o "$TMP/test_custom_mod_tap" test_custom_mod_tap.c
"$TMP/test_custom_mod_tap"
cc "${CFLAGS[@]}" -o "$TMP/test_custom_mod_tap_overrides" test_custom_mod_tap_overrides.c
"$TMP/test_custom_mod_tap_overrides"

# Compile the real standalone callbacks and keymap routing function with
# narrow host fakes, without importing the rest of either translation unit.
awk '/^void (thumb_enter|caps_lock_chord|to_default_layer|activate_caps_word_toggle|ctrl_c)\(/ { p = 1 } p { print } /^}/ { p = 0 }' ../custom_keycodes.c > "$TMP/review_handlers.inc"
awk '/^bool process_record_user\(/ { p = 1 } p { print } /^}/ { p = 0 }' ../keymap.c > "$TMP/review_dispatch.inc"
cc "${CFLAGS[@]}" -Wno-unused-parameter -o "$TMP/test_custom_mod_tap_review" test_custom_mod_tap_review.c
if [[ ${CMT_REVIEW_OPEN:-} != chord-declaration ]]; then
    "$TMP/test_custom_mod_tap_review" "${CMT_REVIEW_OPEN:-}"
fi

# ---- build-time rejection: malformed declarations must not compile -------------
PRELUDE='#include "cmt_fakes.h"
#include "../custom_keycodes.h"'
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
if [[ ${CMT_REVIEW_OPEN:-} == chord-declaration ]]; then
    expect_reject "chord partner with no binding" "chord partner" "$PRELUDE
#define CUSTOM_MOD_TAPS(X) X(CAPS_WORD_TOGGLE, KC_LSFT, activate_caps_word_toggle, CMT_SET(.chord_with = THUMB_ENTER, .chord = caps_lock_chord))
#include \"../custom_mod_map.c\""
    exit 0
fi

echo "build-time rejection:"
expect_reject "custom permissive hold" "no member named .permissive" "$PRELUDE
#define CUSTOM_MOD_TAPS(X) X(VIM_COMMAND, KC_LALT, vim_command, CMT_SET(.permissive = CMT_ON))
#include \"../custom_mod_map.c\""
expect_reject "duplicate custom binding" "duplicate case" "$PRELUDE
#define CUSTOM_MOD_TAPS(X) X(VIM_COMMAND, KC_LALT, vim_command) X(TMUX_ZOOM, KC_LALT, tmux_zoom) X(VIM_COMMAND, KC_LALT, vim_command)
#include \"../custom_mod_map.c\""
expect_reject "non-modifier hold" "static assertion" "$PRELUDE
#define CUSTOM_MOD_TAPS(X) X(VIM_COMMAND, KC_A, vim_command)
#include \"../custom_mod_map.c\""
expect_reject "custom: bare false without global Werror" "missing braces|initializer" "$PRELUDE
#define CUSTOM_MOD_TAPS(X) X(VIM_COMMAND, KC_LALT, vim_command, CMT_SET(.hold_on_press = false))
#include \"../custom_mod_map.c\"" -Wno-error=missing-braces
expect_reject "native: bare true without global Werror" "missing braces|initializer" "$PRELUDE
#define CUSTOM_MOD_TAPS(X) X(VIM_COMMAND, KC_LALT, vim_command)
#define NATIVE_TAP_HOLD(X) X(RSFT_T(KC_ENT), NTH_SET(.retro = true))
#include \"../custom_mod_map.c\"
#include \"../per_key_settings.c\"" -Wno-error=missing-braces
expect_reject "unknown setting" "no member named" "$PRELUDE
#define CUSTOM_MOD_TAPS(X) X(VIM_COMMAND, KC_LALT, vim_command, CMT_SET(.typo = CMT_ON))
#include \"../custom_mod_map.c\""
expect_reject "wrong handler shape" "compatible" "$PRELUDE
#define CUSTOM_MOD_TAPS(X) X(VIM_COMMAND, KC_LALT, send_tmux_leader)
#include \"../custom_mod_map.c\"" -Wno-error=incompatible-pointer-types
expect_reject "missing tap handler" "_Generic|compatible" "$PRELUDE
#define CUSTOM_MOD_TAPS(X) X(VIM_COMMAND, KC_LALT, NULL)
#include \"../custom_mod_map.c\""
expect_reject "wrong-shaped chord handler" "incompatible" "$PRELUDE
#define CUSTOM_MOD_TAPS(X) X(CAPS_WORD_TOGGLE, KC_LSFT, activate_caps_word_toggle, CMT_SET(.chord_with = VIM_COMMAND, .chord = vim_command)) X(VIM_COMMAND, KC_LALT, vim_command)
#include \"../custom_mod_map.c\"" -Wno-error=incompatible-pointer-types
expect_reject "native: duplicate key" "duplicate case" "$PRELUDE
#define CUSTOM_MOD_TAPS(X) X(VIM_COMMAND, KC_LALT, vim_command)
#define NATIVE_TAP_HOLD(X) X(RSFT_T(KC_ENT), NTH_SET(.speculative = CMT_ON)) X(RSFT_T(KC_ENT), NTH_SET(.retro = CMT_ON))
#include \"../custom_mod_map.c\"
#include \"../per_key_settings.c\""
expect_reject "native: unknown setting" "no member named" "$PRELUDE
#define CUSTOM_MOD_TAPS(X) X(VIM_COMMAND, KC_LALT, vim_command)
#define NATIVE_TAP_HOLD(X) X(RSFT_T(KC_ENT), NTH_SET(.eager = CMT_ON))
#include \"../custom_mod_map.c\"
#include \"../per_key_settings.c\""
