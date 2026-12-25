# Five-minute keyboard check

Run after flashing. **L** = main leader (right thumb, `TD_LEAD_FN`). **D** = desktop leader.
Letters are tapped one at a time, within 3 seconds of each other. Clear the line with Ctrl+U between steps.
Keep `qmk console` open in a second window. Anything that fails: note the step number and its `leader:` lines.

## 1. Window rules (terminal, at a shell prompt)
| # | Where | Press | You should see |
|---|---|---|---|
| 1 | `cd` to the keyboard folder (`.../dactyl_manuform/5x7_1`) | nothing | console: `leader: Matched message Alacritty\|terminal  ~p/...` |
| 2 | same | L `.` | `./` |
| 3 | same, straight after 2 | `=` | `./` becomes `.` |
| 4 | same | L `.` `c` | `~/.config/` |
| 5 | `~/.config/zsh` | L `.` | `.` (not `./`); console: `no L_APP block is active` |
| 6 | an ssh session on merika | L `c` | `termclip` |

## 2. Opening things
| # | Where | Press | You should see |
|---|---|---|---|
| 7 | terminal | L `c` `h` `n` | `~/.config/hypr/` opens in nvim |
| 8 | terminal | L `c` `h` `n` `n` | the same in neovide |
| 9 | neovide, normal mode | L `c` `h` `n` | it opens in this neovide |

Step 8: the first `n` has already started nvim when the second arrives. If `nvd ...` lands inside
nvim instead of the shell, that is the step to report.

## 3. Desktop leader (**D** = left thumb tap)
Use a window you can resize, not the drop-down terminal (it is locked in place).

| # | Press | You should see |
|---|---|---|
| 10 | D, turn the left knob, then the right one | wider / narrower, then taller / shorter |
| 11 | stop for a second, turn again | ordinary scrolling |
| 12 | D `X`, turn | swaps with its neighbour (floating: moves) |
| 13 | D `C`, turn one click | the window goes to the next workspace, and you with it |
| 14 | D `V`, turn; then D `]`, turn | flips through all windows; then only this app's |
| 15 | D, turn, `X`, keep turning | resize becomes swap without starting over |
| 15z | D, tap the powerscroll key; then D, turn, tap it, turn | the split flips; the second time you can keep resizing |
| 15w | three windows on one side, a big one on the other: D `[` | an even 2x2; the same window still has the focus |
| 15x | D `Z`, turn one click | the window moves over and the others make room |
| 15y | D, turn, then `C`, `X`, `V`, `Z` between turns | carry, swap, flip, nudge; the same key twice goes back to resize |
| 15a | D, turn, then type `h` at once | an `h`; the knob scrolls again |
| 15b | D `F`; then D, roll `F` `D` | fullscreen after a blink; then float / tile |
| 15h | D, wait for the hints, `R`, read, `E` | the hints for R stay up two seconds; Brave opens with the second profile |
| 15c | D `Q`, wait 4 seconds | nothing closes (`Q` `Q` does) |
| 15d | D `C` `C`, twice | calculator in, calculator away |
| 15e | D D, then `t` | a plain `t` |
| 15f | tap the left pinky, then the right one, then `t` | a plain `t`; held, the right one is the mouse layer |
| 15g | hold the left thumb, `a` | `A` |

If 10 changes the workspace instead of the size, raise `WINDOW_CHORD_SETTLE` in `config.h`.

## 4. Caps (type into a scratch buffer)
| # | Press | You should see |
|---|---|---|
| 16 | hold thumb, strike left pinky, release both, `abc` | `ABC` (Caps Word; a space ends it) |
| 17 | hold pinky, strike thumb, release both, `abc def` | `ABC DEF` (Caps Lock) |
| 18 | still on: thumb + `1`, then `a` | `!A` (caps survived the symbol) |
| 19 | still on: tap the thumb, then `a` | `a` |
| 20 | step 17 again, tap the pinky, then `a` | `a` |
| 21 | step 16 again, then thumb + `/`, then `a` | `?A` |
| 22 | right thumb: tap, then hold + `a` | a new line, then `A`; no caps mode |

## 5. The one that runs something
| # | Where | Press | You should see |
|---|---|---|---|
| 23 | keyboard folder, then `~/projects/qmk_firmware` | L `.` `f` | `./flash` runs. Ctrl+C if you don't want to flash |
