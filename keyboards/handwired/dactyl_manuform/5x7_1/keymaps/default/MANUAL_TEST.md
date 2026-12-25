# Five-minute keyboard check

Run after flashing. **L** = main leader (right thumb, `TD_LEAD_FN`). **T** = left thumb tap.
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

## 3. Left thumb
| # | Press | You should see |
|---|---|---|
| 10 | T `r`, then turn a thumb knob | the window resizes; it ends about a second after you stop |
| 11 | T `s` + knob, T `f` + knob, T `c` + knob | swap, focus, carry to another workspace |
| 12 | T `t` | a new terminal |
| 13 | T, wait 4 seconds, `r` | a plain `r` |
| 14 | T T, then `r` | a plain `r` |
| 15 | hold the thumb, `a` | `A` |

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
