/*
Copyright 2012 Jun Wako <wakojun@gmail.com>

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 2 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

#pragma once

#define EE_HANDS

#define SERIAL_USART_FULL_DUPLEX // Enable full duplex operation mode.
#define SERIAL_USART_TX_PIN GP0  // USART TX pin
#define SERIAL_USART_RX_PIN GP1  // USART RX pin

#define ENCODER_DEFAULT_POS 0x3
#define ENCODER_DEBOUNCE 5

#define LAYER_STATE_32BIT

#define TAPPING_TERM_PER_KEY

#define PERMISSIVE_HOLD
#define PERMISSIVE_HOLD_PER_KEY

#define SUPER_LEADER_TIMEOUT 350 // per-key, matches the old leader_key timeout
#define SUPER_LEADER_NO_INIT_TIMEOUT // think as long as needed before the first key (old LEADER_NO_TIMEOUT behavior)
#define LEADER_TREE_CHILD_TIMEOUT 3000 // after a parent's output: ms to press its first child key (0 = until the next key)
#define LEADER_TREE_NEXT_KEY KC_EQL // in a child window: swap to the next row that matched the same key (only when there is one)

// ============================================================================
// FEEL — the numbers to play with. Change one, run ./flash. All times in ms.
// Which key does what: leader_tree.c (the L_WINDOW rows are the knob modes).
// On the Hyprland side, also at the top of their files: how far one click resizes or moves
// (STEP, MOVE_STEP in ~/.config/hypr/custom/winmode.lua) and how many columns "even out"
// makes (COLUMNS in ~/.config/hypr/custom/lib/even.lua).
// ============================================================================
// Window mode ends this long after the last click of a knob. Longer = more forgiving,
// shorter = the knobs scroll again sooner. Any value works; nothing to match in Hyprland.
#define WINDOW_MODE_TIMEOUT 850
// ... and this long after you pick a mode but have not turned yet.
#define WINDOW_MODE_FIRST_TURN 3000
// Leader letters with a second key behind them (F, then F D) wait this long for it.
// Too slow to open things: lower it. Rolls come out as the single letter: raise it.
#define LEADER_ROLL_MS 200
// Unless you hesitated: a first key this long after the leader means you are reading the
// on-screen hints, and the second key gets the longer time.
#define LEADER_SLOW_AFTER 500
#define LEADER_ROLL_SLOW_MS 2000
// The desktop leader is a tap of the left thumb. 1 = this key opens it as well. At 0 the left
// pinky is only the caps key and the right pinky only the mouse layer.
#define LEADER_ON_LEFT_PINKY  0
#define LEADER_ON_RIGHT_PINKY 0
// Tap or hold, right pinky (leader / mouse layer) and, in window mode, the powerscroll key
// (flip the split / speed up the knobs): let go sooner than this = tap.
#define LEADER_MOUSE_TAP 200
// Steps per click while the powerscroll key is held (1 = no speed-up in that mode).
#define WINDOW_FAST_RESIZE 10
#define WINDOW_FAST_NUDGE  1
#define WINDOW_FAST_SWAP   1
#define WINDOW_FAST_CARRY  1
#define WINDOW_FAST_FLIP   1
// 1 = that knob turns the other way in window mode.
#define WINDOW_REVERSE_LEFT_KNOB  0
#define WINDOW_REVERSE_RIGHT_KNOB 0
// Only if the first click sometimes changes workspace instead: raise it (10 more at a time).
#define WINDOW_CHORD_SETTLE 20

// Room for 1 KB of console text (default: 128 bytes). While something reads the console (the key
// hints always do), a print that does not fit makes the board wait for USB, and one key press
// prints more than 128 bytes before it is even handled.
#define CONSOLE_IN_CAPACITY 32

#define RETRO_TAPPING
#define RETRO_TAPPING_PER_KEY
#define HOLD_ON_OTHER_KEY_PRESS
#define HOLD_ON_OTHER_KEY_PRESS_PER_KEY
#define SPECULATIVE_HOLD

#define MK_COMBINED
#define MOUSEKEY_DELAY 1
#define MOUSEKEY_MOVE_DELTA 4
#define MOUSEKEY_MAX_SPEED 20
#define MOUSEKEY_TIME_TO_MAX 50

#define BETTER_VIM_MODE
#define VIM_G_MOTIONS
#define VIM_PASTE_BEFORE
#define VIM_REPLACE
#define VIM_DOT_REPEAT
#define VIM_W_BEGINNING_OF_WORD
#define VIM_NUMBERED_JUMPS
#define VIM_FOR_ALL
#define VIM_ESC_PASSTHROUGH

#define POWERSCROLL_LEVEL 10 // over 9000
#define POWERSCROLL_DELAY_MS 0
// Powerscroll kill-switches are ON by default (defaults live in powerscroll.c):
// any key press other than an encoder turn or the POWERSCROLL_HOLD multiplier,
// and any layer change, retires running scroll streams. Opt out of either by
// defining it to 0 here — nothing needs defining to keep them on.
//   #define POWERSCROLL_HALT_ON_KEYPRESS     0
//   #define POWERSCROLL_HALT_ON_LAYER_CHANGE 0

// VIA runtime keymap editor
// ---------------------------------------------------------------------------
// 32 layers because the keymap uses sparse, high-priority indices
// (_NUMPAD=28, _FN=29, _CMD=30, _MOUSE=31) via designated initializers, so the
// compiled keymaps[] array is 32 slots and DYNAMIC_KEYMAP_LAYER_COUNT must match.
// 32 layers * 12 rows * 7 cols * 2 bytes = 5376 bytes of dynamic-keymap EEPROM,
// which exceeds the RP2040 default wear-leveling logical size of 4096 — hence
// the enlarged backing below. The count itself is set in keyboard.json
// (dynamic_keymap.layer_count) because that's the one location the data-driven
// config chain honors for this key.
#define WEAR_LEVELING_BACKING_SIZE 16384   // 16 KiB flash -> 8 KiB logical EEPROM
