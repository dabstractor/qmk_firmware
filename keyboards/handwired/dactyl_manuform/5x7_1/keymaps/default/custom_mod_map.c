// custom_mod_map.c — custom tap/hold machinery. NEVER edited to configure a
// key: bindings and their settings are declared once in keymap.c
// (CUSTOM_MOD_TAPS), native QMK policy in NATIVE_TAP_HOLD (consumed by
// per_key_settings.c). This file turns those declarations into a lookup table,
// a bounded per-physical-key state machine, and the dispatcher that keymap.c
// routes records through.
//
// Lifecycle of one physical key (one slot, keyed by matrix position):
//
//   press ──► PENDING ──┬─ release inside term ──────────────► tap, once
//                       ├─ other press / host mouse, hold-on-press ─► HELD
//                       ├─ other press inside term, no hold-on-press ─► TAPPED
//                       │    (tap fires immediately, BEFORE the partner)
//                       └─ term expires (scan, or a later event proves it) ─► HELD
//   HELD ── release ──► modifier removed; tap once more only for an isolated
//                       retro hold (no other press, no mouse activity)
//   TAPPED ── release ─► consumed silently (the tap already ran)
//
// Chord (declared on ONE row, see custom_mod_tap_settings_t): when the partner
// key is pressed while this key is still PENDING and within the chord window,
// both keys become CHORDED — no tap, no hold, their modifiers are removed and
// the chord handler runs once; both releases are then consumed silently.
//
// Modifiers are REAL mod bits (register_mods/unregister_mods), never weak
// mods: action_exec() clears weak mods on every press. Ownership of a bit is
// explicit: custom slots hold references on it, and physical modifier keys
// seen by this dispatcher are tracked, so releasing one holder never strips a
// bit another holder still needs (see cmt_mod_release / cmt_release swallow).
#include QMK_KEYBOARD_H
#include <string.h>
#include "./custom_keycodes.h"
#include "powerscroll.h"
#include "notifier.h" // qmk_notifier module — bare include is this keymap's style

extern void check_vim_lazy_insert(void); // keymap.c: vim_lazy_insert.c

// ============================================================================
// Shared policy primitives (also used by per_key_settings.c)
// ============================================================================

// Three-state setting. Written only as CMT_ON / CMT_OFF; an omitted field is
// "inherit the default". Deliberately a struct so that a bare `true`/`false`
// does not compile — there is no way to write a setting that silently means
// something else.
typedef struct {
    int8_t value; // 0 = inherit, >0 = on, <0 = off
} cmt_tri_t;

#define CMT_ON ((cmt_tri_t){ 1 })
#define CMT_OFF ((cmt_tri_t){ -1 })

static inline bool cmt_tri(cmt_tri_t t, bool dflt) {
    return t.value == 0 ? dflt : t.value > 0;
}

// Build-time duplicate rejection: every declared name becomes a case label
// inside one switch, so two rows naming the same key fail the build
// ("duplicate case value") instead of the first row silently winning.
#define POLICY_DECLARE_UNIQUE(fn_, row_macro_, list_macro_) \
    __attribute__((unused)) static void fn_(void) { switch (0) { list_macro_(row_macro_) } }

// ============================================================================
// Plain custom keys (keymap.c CUSTOM_KEYS): no hold side, a handler per half.
// ============================================================================
typedef struct {
    const uint16_t      keycode;
    keycode_handler_t   on_release;
    keycode_handler_t   on_press;
} KeyCallback;

// ============================================================================
// Custom mod-tap bindings — generated from CUSTOM_MOD_TAPS(X) in keymap.c
// ============================================================================

typedef struct {
    uint16_t  term;          // 0 = inherit TAPPING_TERM
    cmt_tri_t hold_on_press; // inherit = on (legacy custom behaviour)
    cmt_tri_t retro;         // inherit = off
    cmt_tri_t eager;         // inherit = Ctrl/Shift live from key-down, GUI/Alt lazy

    // Chord with another custom mod-tap, declared on ONE of the two rows only.
    // All zero/NULL (the default) = no chord.
    uint16_t        chord_with;  // partner binding (its keycode name)
    uint16_t        chord_term; // ms window measured from the first press; 0 = CMT_CHORD_TERM_DEFAULT
    plain_handler_t chord;      // runs once when the chord fires, after both keys' modifiers are removed
} custom_mod_tap_settings_t; // No `permissive` member on purpose: opting a custom
                             // key into permissive hold is a build error until the
                             // ordered-dispatch tier lands.

#define CMT_CHORD_TERM_DEFAULT 90

typedef struct {
    uint16_t                    keycode;
    uint16_t                    mod; // hold modifier keycode, KC_LCTL … KC_RGUI
    keycode_handler_t           tap; // runs on the release path when the tap wins
    custom_mod_tap_settings_t   settings;
} custom_mod_tap_t;

// Row: X(name, hold modifier, tap handler[, CMT_SET(…)]). Settings live inside
// CMT_SET(...) — its parentheses keep their commas from splitting the row —
// and the 3-argument form inherits every default. Rows carry their own comma
// (a trailing comma is legal in an initializer), so the list needs none.
#define CMT_SET(...) ((custom_mod_tap_settings_t){ __VA_ARGS__ }) // parenthesized: survives the argument prescan
#define CMT_ROW_4(name_, mod_, tap_, settings_) { name_, mod_, tap_, settings_ },
#define CMT_ROW_3(name_, mod_, tap_) { name_, mod_, tap_, { 0 } },
#define CMT_ROW_N(_1, _2, _3, _4, N_, ...) N_
#define CMT_ROW(...) CMT_ROW_N(__VA_ARGS__, CMT_ROW_4, CMT_ROW_3, )(__VA_ARGS__)

#define CMT_CASE(name_, ...) case name_:
#define CMT_MOD_IS_MODIFIER(name_, mod_, ...) _Static_assert((mod_) >= KC_LCTL && (mod_) <= KC_RGUI, "CUSTOM_MOD_TAPS: hold modifier must be a modifier keycode (KC_LCTL … KC_RGUI)");

static const custom_mod_tap_t CUSTOM_MOD_TAP_TABLE[] = { CUSTOM_MOD_TAPS(CMT_ROW) };
CUSTOM_MOD_TAPS(CMT_MOD_IS_MODIFIER)
POLICY_DECLARE_UNIQUE(cmt_declarations_unique, CMT_CASE, CUSTOM_MOD_TAPS)

#define CMT_COUNT (sizeof(CUSTOM_MOD_TAP_TABLE) / sizeof(CUSTOM_MOD_TAP_TABLE[0]))

static const custom_mod_tap_t *custom_mod_tap_lookup(uint16_t keycode) {
    for (size_t i = 0; i < CMT_COUNT; i++) {
        if (CUSTOM_MOD_TAP_TABLE[i].keycode == keycode) return &CUSTOM_MOD_TAP_TABLE[i];
    }
    return NULL;
}

// ---- Effective settings (one value per setting; records flow in) ------------

static bool cmt_legacy_eager(uint16_t mod) {
    return MOD_BIT(mod) & (MOD_BIT(KC_LCTL) | MOD_BIT(KC_RCTL) | MOD_BIT(KC_LSFT) | MOD_BIT(KC_RSFT));
}

static uint16_t cmt_term(const custom_mod_tap_t *binding, const keyrecord_t *press) {
    (void)press;
    return binding->settings.term ? binding->settings.term : TAPPING_TERM;
}
static bool cmt_hold_on_press(const custom_mod_tap_t *binding, const keyrecord_t *press) {
    (void)press;
    return cmt_tri(binding->settings.hold_on_press, true);
}
static bool cmt_retro(const custom_mod_tap_t *binding, const keyrecord_t *release) {
    (void)release; // native retro consults the release record; kept in the signature for parity
    return cmt_tri(binding->settings.retro, false);
}
static bool cmt_eager(const custom_mod_tap_t *binding, const keyrecord_t *press) {
    (void)press;
    return cmt_tri(binding->settings.eager, cmt_legacy_eager(binding->mod));
}

// Tapping term of a custom key, or 0 if `keycode` is not one (per_key_settings.c
// folds this into QMK's get_tapping_term so there is a single effective value).
uint16_t custom_mod_tap_term(uint16_t keycode) {
    const custom_mod_tap_t *binding = custom_mod_tap_lookup(keycode);
    return binding ? cmt_term(binding, NULL) : 0;
}

// ============================================================================
// Pending state — bounded, static, one slot per physical key
// ============================================================================

#define CUSTOM_MOD_TAP_SLOTS 8

typedef enum {
    CMT_FREE = 0,
    CMT_PENDING, // pressed, undecided
    CMT_TAPPED,  // tap already fired early; the physical release is still owed
    CMT_HELD,    // modifier committed; released on the physical release
    CMT_CHORDED, // consumed by a chord (no tap, no hold, no modifier); its release is owed
} cmt_state_t;

typedef enum {
    CMT_HOLD_NONE = 0,
    CMT_HOLD_TIMEOUT,     // term expired while the key was down
    CMT_HOLD_OTHER_PRESS, // another key went down first (hold-on-press)
    CMT_HOLD_MOUSE,       // host mouse activity force-held it
} cmt_hold_t;

typedef struct {
    keyrecord_t             press;   // VALUE copy of the press record; QMK's pointer is never kept
    const custom_mod_tap_t *binding; // pinned at press time: survives layer changes
    uint8_t                 state;   // cmt_state_t
    uint8_t                 hold;    // cmt_hold_t: why a HELD slot is held
    bool                    interrupted; // another press or host mouse activity since press
    bool                    owns_mod;    // this slot holds a reference on its modifier bit
} cmt_slot_t;

static cmt_slot_t cmt_slots[CUSTOM_MOD_TAP_SLOTS];
static uint8_t    cmt_mod_refs[8];     // per real-mod bit: custom slots currently holding it
static uint8_t    cmt_physical_mods;   // real-mod bits of physical modifier keys this dispatcher saw go down

// ---- Modifier ownership ------------------------------------------------------

static uint8_t cmt_mod_bit(const custom_mod_tap_t *binding) {
    return MOD_BIT(binding->mod);
}

static uint8_t cmt_bit_index(uint8_t bit) {
    uint8_t i = 0;
    while (!(bit & 1)) {
        bit >>= 1;
        i++;
    }
    return i;
}

// Register the slot's modifier bit if it is not live yet. Idempotent per slot;
// called only at lifecycle transitions (eager press, hold commit) — never in a loop.
static void cmt_mod_acquire(cmt_slot_t *slot) {
    if (slot->owns_mod) return;
    slot->owns_mod = true;
    if (cmt_mod_refs[cmt_bit_index(cmt_mod_bit(slot->binding))]++ == 0) {
        register_mods(cmt_mod_bit(slot->binding));
    }
}

// Drop this slot's reference. The bit is unregistered only when no other
// custom slot and no still-down physical modifier key needs it — QMK's real
// mod mask is a bitmask, not a reference counter, so ownership is tracked here.
static void cmt_mod_release(cmt_slot_t *slot) {
    if (!slot->owns_mod) return;
    slot->owns_mod = false;
    uint8_t bit = cmt_mod_bit(slot->binding);
    if (--cmt_mod_refs[cmt_bit_index(bit)] == 0 && !(cmt_physical_mods & bit)) {
        unregister_mods(bit);
    }
}

static bool cmt_bit_held_by_custom(uint8_t bit) {
    return cmt_mod_refs[cmt_bit_index(bit)] != 0;
}

// Touching Shift turns Caps Lock off. Sent with every reported Shift bit
// temporarily removed, so the host sees a plain Caps Lock press (some hosts
// treat Shift+Caps differently).
static void cmt_caps_lock_off(void) {
    if (!host_keyboard_led_state().caps_lock) return;
    uint8_t shift = get_mods() & MOD_MASK_SHIFT;
    if (shift) {
        del_mods(shift);
        send_keyboard_report();
    }
    tap_code(KC_CAPS);
    if (shift) {
        add_mods(shift);
        send_keyboard_report();
    }
}

// ---- Time --------------------------------------------------------------------

// Native boundary (action_tapping.c WITHIN_TAPPING_TERM): the key is still
// tapping while elapsed < term, so elapsed == term is a hold. TIMER_DIFF_16 is
// wrap-safe. Callers pass the time of the event that decides (release, partner
// press) or timer_read() from the scan, so a decision that crosses the
// deadline never depends on a scan having run just before.
static bool cmt_timed_out(const cmt_slot_t *slot, uint16_t now) {
    return TIMER_DIFF_16(now, slot->press.event.time) >= cmt_term(slot->binding, &slot->press);
}

// ---- Settlement --------------------------------------------------------------

static void cmt_commit_hold(cmt_slot_t *slot, cmt_hold_t why) {
    slot->state = CMT_HELD;
    slot->hold  = why;
    // Operator rule (2026-11-29): touching any Shift key turns Caps Lock off.
    // Decided at the hold commit — never at raw press — so a chord between two
    // Shift keys toggles exactly once, through its own handler.
    if (cmt_mod_bit(slot->binding) & MOD_MASK_SHIFT) cmt_caps_lock_off();
    cmt_mod_acquire(slot);
}

// Run the tap once, with this slot's own modifier contribution already gone.
// `release` is the release-side record the handler sees.
static void cmt_run_tap(cmt_slot_t *slot, cmt_state_t after, keyrecord_t *release) {
    uint16_t             keycode = slot->binding->keycode;
    const keycode_handler_t tap = slot->binding->tap;
    cmt_mod_release(slot); // before the callback: nothing of ours leaks into the tap
    slot->state = after;   // settled before the callback runs; re-entrancy sees a consistent table
    tap(keycode, release);
}

// A release-shaped copy of the saved press record for a tap that settles
// before the physical release (handler semantics stay release-side).
static keyrecord_t cmt_early_release(const cmt_slot_t *slot, uint16_t now) {
    keyrecord_t release = slot->press;
    release.event.pressed = false;
    release.event.time    = now;
    return release;
}

// Any other press (or host mouse activity) reaching the dispatcher while keys
// are pending. Legacy rule for every pending key: with hold-on-press, commit
// the modifier NOW — before the partner is dispatched downstream. A key opted
// out instead settles as a tap immediately before the partner, unless the
// partner arrives past the deadline, which is a hold. Mouse activity holds
// regardless of the opt-out. Every pending key is marked interrupted, which
// is what cancels a later retro tap.
static void cmt_other_press(uint16_t now, cmt_hold_t why) {
    for (uint8_t i = 0; i < CUSTOM_MOD_TAP_SLOTS; i++) {
        cmt_slot_t *slot = &cmt_slots[i];
        if (slot->state == CMT_FREE || slot->state == CMT_TAPPED || slot->state == CMT_CHORDED) continue;
        slot->interrupted = true; // also for a hold the scan already committed: it is no longer isolated
        if (slot->state == CMT_HELD) continue;
        if (why == CMT_HOLD_MOUSE || cmt_hold_on_press(slot->binding, &slot->press) || cmt_timed_out(slot, now)) {
            cmt_commit_hold(slot, why);
        } else {
            keyrecord_t release = cmt_early_release(slot, now);
            cmt_run_tap(slot, CMT_TAPPED, &release);
        }
    }
}

static cmt_slot_t *cmt_slot_at(keypos_t key) {
    for (uint8_t i = 0; i < CUSTOM_MOD_TAP_SLOTS; i++) {
        cmt_slot_t *slot = &cmt_slots[i];
        if (slot->state != CMT_FREE && slot->press.event.key.row == key.row && slot->press.event.key.col == key.col) {
            return slot;
        }
    }
    return NULL;
}

static cmt_slot_t *cmt_free_slot(void) {
    for (uint8_t i = 0; i < CUSTOM_MOD_TAP_SLOTS; i++) {
        if (cmt_slots[i].state == CMT_FREE) return &cmt_slots[i];
    }
    return NULL;
}

// ---- Chord -------------------------------------------------------------------

// The row that declares a chord with `keycode` as its partner, or NULL.
static const custom_mod_tap_t *cmt_chord_owner(uint16_t keycode) {
    for (size_t i = 0; i < CMT_COUNT; i++) {
        if (CUSTOM_MOD_TAP_TABLE[i].settings.chord_with == keycode) return &CUSTOM_MOD_TAP_TABLE[i];
    }
    return NULL;
}

static cmt_slot_t *cmt_pending_slot_for(uint16_t keycode) {
    for (uint8_t i = 0; i < CUSTOM_MOD_TAP_SLOTS; i++) {
        cmt_slot_t *slot = &cmt_slots[i];
        if (slot->state == CMT_PENDING && slot->binding->keycode == keycode) return slot;
    }
    return NULL;
}

static uint16_t cmt_chord_term(const custom_mod_tap_t *owner) {
    return owner->settings.chord_term ? owner->settings.chord_term : CMT_CHORD_TERM_DEFAULT;
}

// `binding` was just pressed. If it halves a declared chord whose other half is
// still pending (pressed, undecided, inside the chord window measured from ITS
// press), the chord fires: the partner's modifier goes first, this key never
// registers one, the handler runs once, and both keys wait for their release
// as CHORDED. A first key that was already released (a roll), tapped early or
// timed out into a hold is not pending, so it never chords.
static bool cmt_try_chord(const custom_mod_tap_t *binding, keyrecord_t *record) {
    const custom_mod_tap_t *owner = binding->settings.chord_with ? binding : cmt_chord_owner(binding->keycode);
    if (!owner || !owner->settings.chord) return false;
    uint16_t    partner_key = (owner == binding) ? binding->settings.chord_with : owner->keycode;
    cmt_slot_t *first      = cmt_pending_slot_for(partner_key);
    if (!first) return false;
    if (TIMER_DIFF_16(record->event.time, first->press.event.time) > cmt_chord_term(owner)) return false;

    cmt_mod_release(first);      // the partner's (eager) modifier goes before the chord runs
    first->state = CMT_CHORDED;

    cmt_slot_t *slot = cmt_free_slot();
    if (slot) {
        *slot         = (cmt_slot_t){ 0 };
        slot->press   = *record;
        slot->binding = binding;
        slot->state   = CMT_CHORDED; // no modifier, no tap: only the release is owed
    }
    owner->settings.chord();
    return true;
}

static void cmt_press(const custom_mod_tap_t *binding, keyrecord_t *record) {
    // Chord first: the partner must still be pending, so this press must not be
    // allowed to commit it to a hold as an ordinary interrupting press would.
    if (cmt_try_chord(binding, record)) return;

    // This press interrupts every key already pending (legacy ordering).
    cmt_other_press(record->event.time, CMT_HOLD_OTHER_PRESS);

    cmt_slot_t *slot = cmt_free_slot();
    if (!slot) {
        // Slot exhaustion: nothing can be tracked for this key, so no modifier
        // may be registered (its release could never be matched). Fire the tap
        // once, now, with a release-shaped record; the physical release is then
        // ignored. No stale callback, no unowned bit.
        keyrecord_t release = *record;
        release.event.pressed = false;
        binding->tap(binding->keycode, &release);
        return;
    }

    *slot           = (cmt_slot_t){ 0 };
    slot->press     = *record; // pinned: the binding and the press record survive layer changes
    slot->binding   = binding;
    slot->state     = CMT_PENDING;
    if (cmt_eager(binding, &slot->press)) {
        cmt_mod_acquire(slot);
    }
}

static void cmt_settle_held(cmt_slot_t *slot, keyrecord_t *release) {
    // Isolated retro: the term passed with no other press or mouse activity,
    // and this is the physical release — tap once, after the modifier is gone.
    if (slot->hold == CMT_HOLD_TIMEOUT && !slot->interrupted && cmt_retro(slot->binding, release)) {
        cmt_run_tap(slot, CMT_FREE, release);
        return;
    }
    cmt_mod_release(slot);
    slot->state = CMT_FREE;
}

static void cmt_release(cmt_slot_t *slot, keyrecord_t *record) {
    switch (slot->state) {
        case CMT_PENDING:
            if (!cmt_timed_out(slot, record->event.time)) {
                cmt_run_tap(slot, CMT_FREE, record); // short, isolated press: tap once
                return;
            }
            // The deadline passed without a scan in between: still a hold.
            cmt_commit_hold(slot, CMT_HOLD_TIMEOUT);
            cmt_settle_held(slot, record);
            return;
        case CMT_HELD:
            cmt_settle_held(slot, record);
            return;
        case CMT_TAPPED:
            slot->state = CMT_FREE; // early-settled tap: consume the physical release
            return;
        case CMT_CHORDED:
            slot->state = CMT_FREE; // chorded key: already consumed, nothing of its own to do
            return;
        default:
            return;
    }
}

// ============================================================================
// Public surface (keymap.c and the notifier hook)
// ============================================================================

// Term expiry from the scan loop. One transition per key; the modifier is
// registered here only if it is not already live (lazy keys).
void custom_mod_tap_task(void) {
    uint16_t now = timer_read();
    for (uint8_t i = 0; i < CUSTOM_MOD_TAP_SLOTS; i++) {
        cmt_slot_t *slot = &cmt_slots[i];
        if (slot->state == CMT_PENDING && cmt_timed_out(slot, now)) {
            cmt_commit_hold(slot, CMT_HOLD_TIMEOUT);
        }
    }
}

// Host mouse activity: pending keys become holds (an explicit force-hold, not a
// synthetic keypress). Mouse reports cannot be revised retroactively.
void custom_mod_tap_force_holds(void) {
    cmt_other_press(timer_read(), CMT_HOLD_MOUSE);
}

// Escape hatch (leader SPACE, to_default_layer): forget every pending tap and
// release every modifier this machinery owns, in one report. Physical-modifier
// tracking is dropped too; the caller follows with clear_keyboard().
void custom_mod_tap_reset(void) {
    uint8_t owned = 0;
    for (uint8_t i = 0; i < CUSTOM_MOD_TAP_SLOTS; i++) {
        if (cmt_slots[i].owns_mod) owned |= cmt_mod_bit(cmt_slots[i].binding);
        cmt_slots[i] = (cmt_slot_t){ 0 };
    }
    memset(cmt_mod_refs, 0, sizeof cmt_mod_refs);
    cmt_physical_mods = 0;
    if (owned) unregister_mods(owned);
}

// The dispatcher. Returns false when the event is owned here and must not
// reach downstream processors (Caps Word, key overrides, tap dance, leader…).
bool custom_mod_tap_process(uint16_t keycode, keyrecord_t *record) {
    if (record->event.pressed) {
        const custom_mod_tap_t *binding = custom_mod_tap_lookup(keycode);
        if (binding) {
            cmt_press(binding, record);
            return false;
        }
        cmt_other_press(record->event.time, CMT_HOLD_OTHER_PRESS);
        if (IS_MODIFIER_KEYCODE(keycode)) {
            if (MOD_BIT(keycode) & MOD_MASK_SHIFT) cmt_caps_lock_off(); // before QMK registers the Shift
            cmt_physical_mods |= MOD_BIT(keycode); // QMK registers the bit after we return true
        }
        return true;
    }

    // Release: matched by physical position, so a release after a layer change
    // still settles whatever was pressed there.
    cmt_slot_t *slot = cmt_slot_at(record->event.key);
    if (slot) {
        cmt_release(slot, record);
        return false;
    }
    if (custom_mod_tap_lookup(keycode)) {
        return false; // one of ours with no pending state (e.g. after slot exhaustion): nothing to do
    }
    if (IS_MODIFIER_KEYCODE(keycode)) {
        uint8_t bit = MOD_BIT(keycode);
        cmt_physical_mods &= ~bit;
        if (cmt_bit_held_by_custom(bit)) {
            // A custom hold still needs this bit. Own the release so QMK does
            // not clear it (QMK would unregister the whole bit); the last
            // custom holder removes it later.
            return false;
        }
    }
    return true;
}

// runs every clock cycle
void matrix_scan_user(void) {
    custom_mod_tap_task();

    // Add powerscroll processing
    powerscroll_matrix_scan();

    // Lazy-insert fire check: matrix-derived (self-healing), so arming vim
    // insert engages even if the user never touches another key after focus
    check_vim_lazy_insert();
}

// F18 Mod-Tap Assist (QMKonnect): the qmk_notifier module's weak hook, called
// from raw_hid_receive (master main loop — context-safe) when the host reports
// mouse wheel/button activity. Strong definition here replaces the module's
// weak no-op at link time, so the board acks 1.
void notifier_on_mouse_activity(uint8_t kind) {
    (void)kind;                  // v1: any activity flushes identically
    custom_mod_tap_force_holds(); // ≡ an intervening keypress: cancel taps, commit holds
}
// Companion (optional, keymap-local, NOT implemented): keyboard-originated
// scroll (the powerscroll/encoder handlers) may call custom_mod_tap_force_holds()
// directly so encoder scroll also flushes pending mod-taps — see MOD_TAP_ASSIST.md
// §5.2 (qmkonnect spec). Host-reported activity needs nothing more than the hook above.
