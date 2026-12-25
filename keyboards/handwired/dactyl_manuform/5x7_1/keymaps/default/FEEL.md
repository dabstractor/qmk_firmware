# How this keyboard should feel

Read this before adding, moving or suggesting any key. It is what Dustin has said about living
with this board, so it does not have to be said twice. Feel and muscle memory come before
features: "more than I need the functionality, I need it to feel right."

## Fingers
- **Strong fingers do the work.** Index and middle first, then ring.
- **Pinky: fine on its own column (Q A Z), bad off it.** The outer key beside Z is a stretch, and going
  from there to Z, A or Q uses the weakest finger twice. Never build a habit on that.
- **Never the same finger twice in a row** for something frequent. The known offender: the left
  thumb taps the leader and then has to travel to the left knob.
- **The left thumb is overloaded** (Shift, leader, tmux leader, Super, knob). Its leader key also
  sits close to the palm, which makes some left-hand letters awkward. No holding several keys with it.
- **The four columns the fingers rest on are the prime spots; fill those first.** On the left:
  Q A Z, W S X, E D C, R F V, with the bottom keys under them ([ ] and the powerscroll key). The inner
  column (T G B) is a sideways stretch: second choice.
- **The number row is not in play.** Hard to reach, and it already picks workspaces.
- **Rolls are cheap.** Two neighbours along a row (F D, F S) feel like one key. Prefer them.

## Hands
- **One hand must be enough.** Often one arm is resting. A left-hand leader gets left-hand keys only;
  right-hand keys belong to a right-hand leader or the right thumb's Super.
- Most binds live on the left and should stay there, but leave room: it will be packed for years.
- Things already on the right (Brave on P, Mattermost on M, neovide on N, mail on I) are fine there.
- Right thumb Enter stays Enter. It gets slammed.

## Keys and sequences
- **A thing that already has a letter keeps it.** Check the Hyprland binds before choosing one.
- **A key means the same thing before and after a knob turns.** Never make someone do one thing to get at another.
- **A letter is the thing itself, not a category.** No "w for window, then m, t, s, g": nobody
  remembers what is filed where. The rarer versions are variations on the same letter: again, or
  its neighbour. Most used first.
- **At most two keys after the desktop leader** (the tests enforce it). Daily things take one.
- Typed text and paths are different: there the letters follow the words being typed, any depth.
- tmux is the model for window work, then neovim's Ctrl-W. But C is not "close" here: it closes
  tmux panes by accident all day. Closing takes Q Q.

## Knobs
- Everything done to a window should be a knob if it can be.
- Left knob: sideways, the one used most (4K screen). Right knob: up and down, because it is the scroll wheel.
- Window mode starts with the first turn after the leader, and starts as resize.
- Powerscroll is loved. It must never fling windows or workspaces by accident.

## Modes and mistakes
- **Never get stuck.** Every mode ends by itself, ends on any ordinary key, and one press gets out
  of caps. Unnoticed layers are the worst thing this board can do.
- Fast and sloppy typing is normal. Nothing destructive on one stray key; undo beats asking.
- Nothing dangerous next to something frequent (QK_BOOT sits on the outer top corners of _FN).

## Working on it
- Ask before moving a key that is already in the fingers, and never change one silently.
- Say it once: no copied strings, no second place to keep in step. Preferences go in the FEEL
  block of `config.h`; which key does what goes in `leader_tree.c`.
- Flash only when told to in that conversation. `MANUAL_TEST.md` is the check afterwards.

## Where things stand (2026-12-25; update this)
| Key | Now | Verdict |
|---|---|---|
| Left thumb tap | the only desktop leader | decided for now. Known cost: close to the left knob, slow to jump into a resize; accepted |
| Left pinky (beside Z) | caps with the thumb | could be a leader (config.h). If it ever is, move everything off Z, A and Q first: same finger |
| Right pinky | mouse layer | could be a leader (config.h) |
| Z X C V ] after the leader, turning or not | knobs: nudge, swap, carry, flip, flip this app | new, not yet felt |
| [ and a tap of the powerscroll key | even out the screen, flip the split | new, not yet felt |

Open: what the pinky keys become (each could open its own tree); a
right-hand version of the Z X C V [ ] cluster; what else the powerscroll key can do outside window mode; window groups as tabs; pin and center; closing with undo;
a home for "pause all video", left side, somewhere obscure; whether new windows even out by themselves.
Calls Dustin is making alone: how N / N N opens files, the double browser Y.
