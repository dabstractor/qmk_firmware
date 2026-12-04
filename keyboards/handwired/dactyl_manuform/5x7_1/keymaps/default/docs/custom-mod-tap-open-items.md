# Custom tap/hold — the two items still open

Audience: the next agent that works on the custom mod-tap machinery
(`keymaps/default/custom_mod_map.c`) in **`~/projects/qmk_firmware` on `main`**.
Everything else from the 2026-11-29 review is fixed on main (`3b8d21d99b`,
`b7c88af100`). Do not re-review those. This file is the whole brief.

Open items, in the order to do them:

0. The host gate is red on main right now (blocks everything below) — §0
1. **#17** chord declaration is not validated at compile time — §1
2. **#15** a native tap-hold press can be hidden from the machinery until after
   its timeout scan — §2

## Ground rules (hard)

- Work on `main`. One writer per checkout. No QMK core edits (`quantum/`, `platforms/`).
- **Never** run `./flash`, enter a bootloader, reset a half, or mass-erase anything
  unless the operator says so *in the current conversation*. Handedness lives in
  EEPROM (`EE_HANDS`); one erase kills half the keyboard. Default to `qmk compile`.
- `keymap.c` is the single edit surface (AGENTS.md). Machinery files are never
  edited to configure a key. #17 needs one addition to the declaration block in
  `keymap.c` — that is the approved shape of the fix, but confirm with the
  operator before changing the surface.
- Never weaken or delete an existing test to get green. Changing a test because
  the *surface it asserts on* moved (#17) is allowed; say so in the commit.
- The instrument is the host suite (seconds, no toolchain):

      cd ~/projects/qmk_firmware/keyboards/handwired/dactyl_manuform/5x7_1/keymaps/default
      bash tests/run_tests.sh            # must exit 0 before you commit

  It compiles the real `custom_mod_map.c` / `per_key_settings.c` against
  `tests/fake/QMK_KEYBOARD_H` with `-Wall -Wextra -Werror`, using the
  `CUSTOM_MOD_TAPS` / `NATIVE_TAP_HOLD` text cut verbatim from `keymap.c`.
  Add a trace first, watch it fail for the stated reason, then fix.

## File map

| File | Role |
|---|---|
| `keymap.c` → TAP/HOLD POLICY block | **The only place behaviour is declared.** `CUSTOM_MOD_TAPS(X)` rows: `X(name, hold-mod, tap-handler[, CMT_SET(...)])`. |
| `custom_mod_map.c` | Machinery: table, per-key slots, modifier ownership, chord, Caps-off, dispatcher `custom_mod_tap_process()`, scan `custom_mod_tap_task()`, reset. Never edited to configure. |
| `per_key_settings.c` | QMK callbacks for *native* tap-hold keys; included after `custom_mod_map.c`. |
| `custom_keycodes.c/.h` | Handlers (`thumb_enter`, `caps_lock_chord`, `to_default_layer`…), the keycode enum, `keycode_handler_t` / `plain_handler_t`. |
| `tests/run_tests.sh` | Builds + runs three test binaries, then the `expect_reject` compile checks. |
| `tests/cmt_fakes.h`, `tests/cmt_harness.h`, `tests/fake/QMK_KEYBOARD_H` | Fake QMK modifier/report layer with an event log; `cmt_reset/PRESS/RELEASE/cmt_scan/LOG_EQUAL/CHECK`. |
| `tests/test_custom_mod_tap.c` | Traces against the real `keymap.c` policy. |
| `tests/test_custom_mod_tap_overrides.c` | Traces with test-only bindings (`.term`, `.hold_on_press`, `.retro`, `.eager`). |
| `tests/test_custom_mod_tap_review.c` | Review traces (edge terms, wrap, chord, Caps-off, reset) + the opt-in open reproducers. |
| Read-only QMK refs (keymap baseline 0.33.9-162-gc7cbf71356) | `quantum/action.c` `action_exec()`; `quantum/action_tapping.c` `process_tapping()`; `quantum/quantum.c` `pre_process_record_quantum()` + weak `pre_process_record_kb()`; `quantum/keyboard.c` `matrix_task()`. |

How events flow today: `matrix_task()` → `action_exec(event)` →
`pre_process_record_quantum()` → `action_tapping_process()` (may **buffer** the
event) → … → `process_record_quantum()` → `process_record_kb()` →
`process_record_user()` (keymap.c) → `custom_mod_tap_process()`.
Separately, every loop: `matrix_scan_user()` → `custom_mod_tap_task()`.

---

## §0 — Gate status on main (do this first, then tell the operator)

As of `b7c88af100`, `bash tests/run_tests.sh` exits 1:

1. **Build break** in `tests/test_custom_mod_tap_review.c`:
   `'disable_vim_mode' defined but not used` (line 36) and
   `'clear_keyboard' defined but not used` (line 37), both `-Werror=unused-function`.
   They are stubs for the extracted `to_default_layer`; the rewritten callback no
   longer calls them. **Fix:** delete the two dead stubs (or, if `to_default_layer`
   is meant to be exercised again, wire it back). Nothing else in the build breaks.
2. After that, two *review* tests fail (5 asserts) — **operator decision, do not
   silently rewrite them**:
   - `test_reset_pending_and_chord` (l.≈227/230): the verbatim `to_default_layer`
     no longer emits the Caps-off tap the test expects.
   - `test_oneshot_caps_off_and_reset` (l.≈396/397): `to_default_layer()` no
     longer clears one-shot / locked one-shot mods. This is the regression test
     for review finding #11 ("escape hatch leaves one-shot state armed"), so it
     may be a real regression rather than a stale expectation.
   Ask: *is the Caps-off tap and the one-shot clear supposed to come from the new
   Caps controller now?* Point the tests there if yes; restore the behaviour if no.

The three earlier binaries (`vim_lazy_insert`, `keymap bindings`, `overrides`) pass.

---

## §1 — #17: a malformed chord declaration builds and silently never fires

### Symptom (today)

```
X(CAPS_WORD_TOGGLE, KC_LSFT, activate_caps_word_toggle,
  CMT_SET(.chord_with = THUMB_ENTER, .chord = caps_lock_chord, .chord_term = 90))
```
Delete the `THUMB_ENTER` row (or typo the partner name, or point two rows at the
same partner, or set `.chord_with` to the row's own name). Every one of these
**compiles**. At runtime `cmt_chord_owner()` / `cmt_pending_slot_for()` simply
never find a partner, so the declared chord is dead and the user gets two
ordinary Shift keys. Reproduce: `CMT_REVIEW_OPEN=chord-declaration bash tests/run_tests.sh`
→ `FAIL (accepted): chord partner with no binding`.

### Root cause

Chord data lives inside `CMT_SET(...)` as *values* in a compound literal
(`((custom_mod_tap_settings_t){ .chord_with = … })`). C11 `_Static_assert` needs
an integer constant expression; a field read through a compound literal is not
one (verified: "expression in static assertion is not constant"). So there is no
way to validate the per-row form at compile time in C — hence the fix is a
small surface change, which the review was not allowed to make.

### Fix (compile-time, zero runtime cost, one keymap.c edit)

**Surface — `keymap.c`, TAP/HOLD POLICY block.** Chords become their own list,
one row per pair, positional so commas cannot split it:

```c
// CUSTOM_MOD_TAP_CHORDS(X): X(first, second, handler[, chord_term_ms])
//   Both keys down together (the second pressed while the first is still
//   pending, within chord_term of the first press; default 90) run `handler`
//   once — no tap, no hold, either release order. Each key may appear in at
//   most one pair.
#define CUSTOM_MOD_TAP_CHORDS(X) \
    X(CAPS_WORD_TOGGLE, THUMB_ENTER, caps_lock_chord, 90)
```
and the `CAPS_WORD_TOGGLE` row loses `CMT_SET(.chord_with = …, .chord = …,
.chord_term = 90)` — it becomes the plain 3-argument row. Update the comment
block above it (drop the `CMT_SET(.chord_with…)` line, describe the new list).

**Machinery — `custom_mod_map.c`:**

1. Remove `chord_with`, `chord_term`, `chord` from `custom_mod_tap_settings_t`.
   The old per-row form must now fail with `no member named 'chord_with'`.
2. Tag every binding so a chord row can prove its endpoints exist:
   `#define CMT_TYPEDEF_BINDING(name_, ...) typedef char cmt_binding_##name_[1];`
   expanded once at file scope: `CUSTOM_MOD_TAPS(CMT_TYPEDEF_BINDING);`
   (names are already unique — see the existing `POLICY_DECLARE_UNIQUE`).
3. Build the pair table with the same row-counting trick as `CMT_ROW`:
   ```c
   typedef struct { uint16_t a, b; plain_handler_t run; uint16_t term; } cmt_chord_t;
   #define CMT_CHORD(fn_) _Generic((fn_), plain_handler_t: (fn_))   // wrong shape fails the build
   #define CMT_CHORD_ROW_4(a_, b_, fn_, term_) { a_, b_, CMT_CHORD(fn_), term_ },
   #define CMT_CHORD_ROW_3(a_, b_, fn_)        { a_, b_, CMT_CHORD(fn_), 0 },
   #define CMT_CHORD_ROW_N(_1, _2, _3, _4, N_, ...) N_
   #define CMT_CHORD_ROW(...) CMT_CHORD_ROW_N(__VA_ARGS__, CMT_CHORD_ROW_4, CMT_CHORD_ROW_3, )(__VA_ARGS__)
   static const cmt_chord_t CMT_CHORD_TABLE[] = { CUSTOM_MOD_TAP_CHORDS(CMT_CHORD_ROW) };
   ```
4. Membership — both endpoints must be declared bindings:
   ```c
   #define CMT_CHORD_MEMBER_CHECK(a_, b_, ...) \
       _Static_assert(sizeof(cmt_binding_##a_) == 1 && sizeof(cmt_binding_##b_) == 1, \
                      "CUSTOM_MOD_TAP_CHORDS: both endpoints must be CUSTOM_MOD_TAPS names");
   CUSTOM_MOD_TAPS(CMT_TYPEDEF_BINDING);
   CUSTOM_MOD_TAP_CHORDS(CMT_CHORD_MEMBER_CHECK);
   ```
   An unknown endpoint is an undeclared type name → compile error.
5. Uniqueness — a key in two pairs, or paired with itself, is a build error:
   ```c
   #define CMT_CHORD_ENDPOINT_CASE(a_, b_, ...) case a_: case b_:
   POLICY_DECLARE_UNIQUE(cmt_chord_endpoints_unique, CMT_CHORD_ENDPOINT_CASE, CUSTOM_MOD_TAP_CHORDS)
   ```
   (`switch (0) { … }` → "duplicate case value"; keycodes are ≥ 0x7E00 so `0` is safe.)
6. Runtime: delete `cmt_chord_owner()` and the `settings.chord*` reads. In
   `cmt_try_chord(binding, record, now)` find the pair whose `a` or `b` is
   `binding->keycode`, take the other endpoint as `partner_key`, look up the
   pending slot for it, and keep **exactly** today's semantics: partner must be
   `CMT_PENDING`, inside *its* tapping term (`cmt_timed_out(first, now)` false),
   and `now - first->pressed_at <= term` (inclusive), with
   `term = p->term ? p->term : CMT_CHORD_TERM_DEFAULT`. Then run `p->run()`.
   Either press order must still fire.

**Tests (`tests/run_tests.sh` + the three test files):**

- `extract` in `run_tests.sh` must also cut `CUSTOM_MOD_TAP_CHORDS` from
  `keymap.c` into `keymap_policy.inc` (same awk, plus a `grep -q` guard).
- Every test translation unit that includes `custom_mod_map.c` with its own
  `CUSTOM_MOD_TAPS` must also define `CUSTOM_MOD_TAP_CHORDS(X)` (empty, or its
  own pairs). Same for the `PRELUDE` in `run_tests.sh`.
- `test_table_matches_legacy_registration` currently asserts
  `cw->settings.chord_with == THUMB_ENTER && … chord_term == 90` and that every
  other row has `chord == NULL`. Rewrite those asserts against
  `CMT_CHORD_TABLE` (exactly one pair: `{CAPS_WORD_TOGGLE, THUMB_ENTER,
  caps_lock_chord, 90}`) — the surface moved; this is not a weakening.
- `test_custom_mod_tap_review.c` (review bindings with `.chord_with = …`) and
  the `wrong-shaped chord handler` reject case must move to the new list.
- Turn the opt-in check into an always-run `expect_reject` and add its siblings:
  unknown endpoint; self-pair `X(A, A, fn)`; one key in two pairs; wrong-shaped
  handler; the old per-row form (`no member named 'chord_with'`).
- All existing chord traces stay green unchanged: `test_thumb_shift_chord`
  (both orders, 90/91 ms boundary, roll, timeout, mouse, third key),
  `test_chord_at_capacity`, `test_chord_vs_timeout`, `test_chord_releases_and_reuse`.
- Remove `chord-declaration` from the opt-in branch in `run_tests.sh`.

**Done when:** `bash tests/run_tests.sh` exits 0 with the new reject cases
listed under "build-time rejection", and the thumb chord still fires in both
orders in the host traces. **Hardware (operator flashes):** both thumb orders,
both release orders, roll, and just inside/outside 90 ms.

---

## §2 — #15: a native tap-hold press can be hidden from the machinery until after its timeout scan

### Symptom (today)

A custom key opted out of hold-on-press (`.hold_on_press = CMT_OFF`), Alt:

```
t=0    custom Alt key down                      → CMT_PENDING (delivered immediately)
t=10   native RGUI_T(KC_BSPC) down              → NOT delivered: QMK makes it `tapping_key`
                                                    and holds it (up to its 350 ms term)
t=200  matrix scan → custom_mod_tap_task()      → CMT sees "term passed, nothing else
                                                    happened" → commits Alt as a HOLD
t=210  Backspace released → QMK settles it as a TAP and NOW delivers its press
       (event.time = 10, wall clock 210)        → Backspace goes out under Alt
```
The user wanted *Alt-tap first, then plain Backspace* (that is what
`.hold_on_press = CMT_OFF` means: tap fires immediately before the partner).
Reproduce: `CMT_REVIEW_OPEN=buffered-partner bash tests/run_tests.sh` →
`FAIL … expected 'TAP:vim_command', got 'MOD+0x04'`.

Second face of the same hole: a `.retro = CMT_ON` key never learns a partner was
pressed, `interrupted` stays false, and it fires an (unwanted) retro tap on release.

**Who is affected:** only keys declared with `.hold_on_press = CMT_OFF` or
`.retro = CMT_ON`. The default keymap declares none, so nothing is broken for the
operator today — but the layout does contain native tap-holds (`RCTL_T(KC_SPC)`,
`RGUI_T(KC_BSPC)`), so the first key anyone opts in will hit this.

### Root cause (with the QMK lines to read)

- `quantum/action.c` `action_exec()`: `pre_process_record_quantum(&record)` runs
  **before** `action_tapping_process(record)`. The pre-process hooks therefore see
  every physical event, at its physical time, before any buffering.
- `quantum/action_tapping.c` `process_tapping()`: when a tap-hold key goes down
  it becomes `tapping_key` and is **not** passed to `process_record()` yet
  ("Start(Press tap key)"); it is delivered later, when it settles — on its
  release ("First tap") or on a tick past its term ("Timeout"). Nothing reaches
  `process_record_user()` → `custom_mod_tap_process()` in the meantime.
- `custom_mod_tap_task()` runs on wall clock and treats "no event delivered" as
  "no other key pressed". That inference is what is false.

### Fix: observe presses in pre-process, act there, keep the dispatcher idempotent

Design constraint: the correction must happen at the *physical* press time
(t=10), not at the scan, otherwise the early tap would still land after
Backspace. It must also not disturb the thumb chord (whose second press is a
custom key that must stay eligible).

**Machinery — `custom_mod_map.c`:**

1. Factor the "passthrough press" half of `custom_mod_tap_process()` into one
   static function used by both callers, so the logic exists once:
   ```c
   // A non-custom press reached us: settle pending keys (hold-on-press, early
   // tap, or mark interrupted) and apply the plain-Shift Caps-off rule.
   static void cmt_note_other_press(uint16_t keycode, keyrecord_t *record, uint32_t now);
   ```
   It does what the dispatcher does today for a non-custom press —
   `cmt_other_press(now, CMT_HOLD_OTHER_PRESS)` with the `caps_off_sent`
   once-per-event logic, plus the Caps-off for a plain Shift (`keycode_config`)
   — but it does **not** touch `cmt_down[]`, `cmt_physical_mods`, or slot
   ownership (those belong to the dispatcher at delivery). The dispatcher calls
   it and then does its ownership bookkeeping exactly as now.
2. New public hook:
   ```c
   // Called from pre_process_record_kb(): sees every physical record at its
   // physical time, before QMK's tapping machinery may buffer it. Never consumes.
   void custom_mod_tap_observe(uint16_t keycode, keyrecord_t *record) {
       keyevent_t event = record->event;
       if (!event.pressed || event.type == TICK_EVENT) return;
       if (custom_mod_tap_lookup(keycode)) return;   // custom presses reach cmt_press promptly; keeps the chord intact
       cmt_note_other_press(keycode, record, cmt_event_time(event));
   }
   ```
   Why custom keycodes are skipped: `QK_KB` keys are not tap records, so QMK
   never makes them `tapping_key`; they reach `cmt_press()` without delay, where
   the chord check runs *before* `cmt_other_press`. Acting on them here would
   commit the first thumb to a hold and kill the chord.
3. Idempotence is what makes "observe now, deliver later" safe: when the buffered
   event is finally delivered, `custom_mod_tap_process()` runs the same step
   again; a slot that is already `CMT_HELD` only gets `interrupted = true`, a
   `CMT_TAPPED` slot is skipped, and the Caps-off is guarded by the existing
   once-per-event / state checks. No second modifier registration, no second
   Caps toggle, no second tap.
4. Known, accepted limitation (document it in a comment, do not fix here): a
   *custom* key pressed while a native tap-hold is undecided is itself buffered
   by QMK and gets a late `cmt_press()`; its term is still measured from the
   physical press time via `cmt_event_time()`, so only the start is late.

**Surface — `keymap.c`:** add QMK's pre-process hook (strong override of the
weak default; check first that no module or keymap file already defines it):

```c
// See every physical record before QMK's tapping machinery can buffer it, so
// custom tap/hold decisions use physical press times. Never consumes an event.
bool pre_process_record_kb(uint16_t keycode, keyrecord_t *record) {
    custom_mod_tap_observe(keycode, record);
    return true;
}
```
Declare `void custom_mod_tap_observe(uint16_t keycode, keyrecord_t *record);`
next to `custom_mod_tap_reset()` in `custom_keycodes.h`.

Interactions already checked for you: Repeat Key and dynamic-macro replay go
through `process_record()`, not `action_exec()`, so synthetic records are never
double-observed. `pre_process_record_kb()` runs before `process_combo()` in
`pre_process_record_quantum()`; combos are not enabled in this keymap.

**Tests (`tests/test_custom_mod_tap_review.c`, harness helper in `cmt_harness.h`):**

- Add `cmt_observe(keycode, pressed, row, col, dt)` next to `cmt_key()`: builds
  the record, calls `custom_mod_tap_observe()`, logs nothing itself.
- Convert `open_buffered_partner` into a green default test: observe the native
  press at t=10 → the log shows `TAP:vim_command` **at observation time**; the
  scan at 200 adds nothing; delivering the buffered press at 210 then logs the
  key **after** the tap. Also assert the tap saw no Alt (`cmt_mods_at_tap == 0`).
- Hold-on-press ON variant: observation at t=10 logs `MOD+0x04` before the scan
  (the hold is committed at the physical partner press, as intended).
- Retro variant: `.retro = CMT_ON` key, observed partner press inside the term
  → release after the term is a hold only (`MOD-…`), no `TAP:`.
- Idempotence: observe + deliver the same press → exactly one `MOD+`/`TAP:` and,
  for a Shift hold with Caps on, exactly one `TAPCODE 0x39`.
- Chord intact: the existing `test_thumb_shift_chord` traces must pass unchanged;
  add one assert that observing a custom keycode logs nothing.
- Ticks ignored; an observed encoder press holds pending keys (same as delivery).
- Remove `buffered-partner` from the opt-in dispatch; unknown opt-in names
  already exit 2.
- All existing suites stay green, including `test_scan_glue_and_encoder_passthrough`
  and `test_keyboard_interruption_commits_hold_before_partner`.

**Done when:** `bash tests/run_tests.sh` exits 0 with the converted test in the
default run and no opt-in reprocer left for this item. **Hardware (operator
flashes):** temporarily declare one key `.hold_on_press = CMT_OFF`; press it,
then tap the right-GUI/Backspace key quickly → the tap comes out first and
Backspace is unmodified.

---

## Not in scope

Re-reviewing the 16 fixed findings; changing default keymap policy; the Caps
controller behaviour (operator-owned, see §0 item 2); flashing anything.
