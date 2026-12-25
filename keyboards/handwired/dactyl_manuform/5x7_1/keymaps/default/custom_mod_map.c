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
//                       │    .permissive instead: no press decides it inside
//                       │    the term; a real partner RELEASED inside the
//                       │    term ─► HELD; own release first ─► tap
//                       └─ term expires (scan, or a later event proves it) ─► HELD
//   HELD ── release ──► modifier removed; tap once more only for an isolated
//                       retro hold (no other press, no mouse activity)
//   TAPPED ── release ─► consumed silently (the tap already ran)
//
// Chord (one row per pair in CUSTOM_MOD_TAP_CHORDS): when the partner key is
// pressed while this key is still PENDING and within the chord window, both
// keys become CHORDED — no tap, no hold, their modifiers are removed and
// the chord handler runs once; both releases are then consumed silently.
//
// Physical observation (keymap.c pre_process_record_kb → custom_mod_tap_observe):
// every press is seen at its PHYSICAL time, before QMK's tapping machinery may
// buffer it. A non-custom press settles pending keys right then (a buffered
// native tap-hold must not wait for its delivery); a non-custom release is what
// commits a .permissive key's hold; and a key opted into .caps_escape remembers
// that Caps Lock was ON at its press, so that its release by itself can turn both
// Caps modes off.
// Slots carry the physical press order, so a late delivery never re-settles a
// key or touches one that was pressed after it.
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
    cmt_tri_t speculative;   // inherit = off: QMK report-only modifier until hold, takes precedence over eager
    cmt_tri_t permissive;    // inherit = off: QMK permissive hold, see cmt_permissive()
    cmt_tri_t caps_escape;      // inherit = off: Caps Lock on at the press, released BY ITSELF → Caps Lock and Caps Word off
    cmt_tri_t caps_escape_tap;   // inherit = off: …and a QUICK tap escapes the same way instead of running its tap action
    cmt_tri_t caps_drop;         // inherit = off: pressed while Caps Lock or Caps Word is on, it never taps; released alone, both go off (caps_keys.c decides for keys used with it)
} custom_mod_tap_settings_t; // Chords are not a setting: they are declared in
                             // CUSTOM_MOD_TAP_CHORDS.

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
#define CMT_TAP(tap_) _Generic((tap_), keycode_handler_t: (tap_))
#define CMT_ROW_4(name_, mod_, tap_, settings_) { name_, mod_, CMT_TAP(tap_), settings_ },
#define CMT_ROW_3(name_, mod_, tap_) { name_, mod_, CMT_TAP(tap_), { 0 } },
#define CMT_ROW_N(_1, _2, _3, _4, N_, ...) N_
#define CMT_ROW(...) CMT_ROW_N(__VA_ARGS__, CMT_ROW_4, CMT_ROW_3, )(__VA_ARGS__)

#define CMT_CASE(name_, ...) case name_:
#define CMT_MOD_IS_MODIFIER(name_, mod_, ...) _Static_assert((mod_) >= KC_LCTL && (mod_) <= KC_RGUI, "CUSTOM_MOD_TAPS: hold modifier must be a modifier keycode (KC_LCTL … KC_RGUI)");

// C permits scalar brace elision into cmt_tri_t, and some GCC versions only
// warn for a wrong chord callback type. Enforce both without global -Werror.
#pragma GCC diagnostic push
#pragma GCC diagnostic error "-Wmissing-braces"
#pragma GCC diagnostic error "-Wincompatible-pointer-types"
static const custom_mod_tap_t CUSTOM_MOD_TAP_TABLE[] = { CUSTOM_MOD_TAPS(CMT_ROW) };
#pragma GCC diagnostic pop
CUSTOM_MOD_TAPS(CMT_MOD_IS_MODIFIER)
POLICY_DECLARE_UNIQUE(cmt_declarations_unique, CMT_CASE, CUSTOM_MOD_TAPS)

#define CMT_COUNT (sizeof(CUSTOM_MOD_TAP_TABLE) / sizeof(CUSTOM_MOD_TAP_TABLE[0]))

// ---- Chords — generated from CUSTOM_MOD_TAP_CHORDS(X) in keymap.c ----------
// One row per pair: X(first, second, handler[, chord_term_ms]). Both endpoint
// names reach the preprocessor directly here, so a chord naming a key without
// a CUSTOM_MOD_TAPS row, a key used in two pairs, a self-pair or a
// wrong-shaped handler fails the build instead of silently never firing.
#define CMT_TYPEDEF_BINDING(name_, ...) typedef char name_##_is_declared_in_CUSTOM_MOD_TAPS[1];
CUSTOM_MOD_TAPS(CMT_TYPEDEF_BINDING) // one 1-byte type per binding: the membership proof

typedef struct {
    uint16_t        a, b; // the two CUSTOM_MOD_TAPS names; either press order fires
    plain_handler_t run;  // runs once when the chord fires
    uint16_t        term; // ms window measured from the first press; 0 = CMT_CHORD_TERM_DEFAULT
} cmt_chord_t;

#define CMT_CHORD(fn_) _Generic((fn_), plain_handler_t: (fn_)) // a wrong shape fails the build
#define CMT_CHORD_ROW_4(a_, b_, fn_, term_) { a_, b_, CMT_CHORD(fn_), term_ },
#define CMT_CHORD_ROW_3(a_, b_, fn_)        { a_, b_, CMT_CHORD(fn_), 0 },
#define CMT_CHORD_ROW_N(_1, _2, _3, _4, N_, ...) N_
#define CMT_CHORD_ROW(...) CMT_CHORD_ROW_N(__VA_ARGS__, CMT_CHORD_ROW_4, CMT_CHORD_ROW_3, )(__VA_ARGS__)

#pragma GCC diagnostic push
#pragma GCC diagnostic error "-Wmissing-braces"
// The trailing sentinel keeps an empty list a one-row table.
static const cmt_chord_t CMT_CHORD_TABLE[] = { CUSTOM_MOD_TAP_CHORDS(CMT_CHORD_ROW) { 0, 0, NULL, 0 } };
#pragma GCC diagnostic pop
#define CMT_CHORD_COUNT (sizeof(CMT_CHORD_TABLE) / sizeof(CMT_CHORD_TABLE[0]) - 1)

// A missing binding fails as "'NAME_is_declared_in_CUSTOM_MOD_TAPS' undeclared".
#define CMT_NEED_BINDING(name_) (sizeof(name_##_is_declared_in_CUSTOM_MOD_TAPS) == 1)
#define CMT_CHORD_MEMBER_CHECK(a_, b_, ...) \
    _Static_assert(CMT_NEED_BINDING(a_) && CMT_NEED_BINDING(b_), "CUSTOM_MOD_TAP_CHORDS: both endpoints must be CUSTOM_MOD_TAPS names");
CUSTOM_MOD_TAP_CHORDS(CMT_CHORD_MEMBER_CHECK)
#define CMT_CHORD_ENDPOINT_CASE(a_, b_, ...) case a_: case b_:
POLICY_DECLARE_UNIQUE(cmt_chord_endpoints_unique, CMT_CHORD_ENDPOINT_CASE, CUSTOM_MOD_TAP_CHORDS)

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
// Permissive hold, QMK's meaning: while the key is pending, a real key pressed
// AND released inside its tapping term commits the HOLD at that release — no
// press of a partner taps it. Limits, by design (no event queue): hold-on-press
// wins (the default commits the hold at the partner's press, so this only
// matters with .hold_on_press = CMT_OFF); which partner goes out modified is
// QMK's call — a native tap-hold QMK buffers goes out modified (our hold is
// live at its physical release), an ordinary key goes out the instant it is
// pressed, unmodified; a key already down at this key's press and modifiers
// never count. Needs the physical release observer (custom_mod_tap_observe).
static bool cmt_permissive(const custom_mod_tap_t *binding) {
    return cmt_tri(binding->settings.permissive, false);
}
static bool cmt_retro(const custom_mod_tap_t *binding, const keyrecord_t *release) {
    (void)release; // native retro consults the release record; kept in the signature for parity
    return cmt_tri(binding->settings.retro, false);
}
static bool cmt_eager(const custom_mod_tap_t *binding, const keyrecord_t *press) {
    (void)press;
    return cmt_tri(binding->settings.eager, cmt_legacy_eager(binding->mod));
}
static bool cmt_speculative(const custom_mod_tap_t *binding) {
    return cmt_tri(binding->settings.speculative, false);
}
static bool cmt_caps_escape(const custom_mod_tap_t *binding) {
    return cmt_tri(binding->settings.caps_escape, false);
}
static bool cmt_caps_escape_tap(const custom_mod_tap_t *binding) {
    return cmt_tri(binding->settings.caps_escape_tap, false);
}

static bool cmt_caps_drop(const custom_mod_tap_t *binding) {
    return cmt_tri(binding->settings.caps_drop, false);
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
    uint32_t                pressed_at; // event time extended to the scan clock's width
    const custom_mod_tap_t *binding; // pinned at press time: survives layer changes
    uint8_t                 state;   // cmt_state_t
    uint8_t                 hold;    // cmt_hold_t: why a HELD slot is held
    bool                    interrupted; // another press or host mouse activity since press
    bool                    owns_mod;    // this slot holds a reference on its real modifier bit
    bool                    speculating; // this slot contributes to the speculative report mask only
    bool                    accompanied; // a real key (not a modifier) was used while it was down
    bool                    escape;      // Caps Lock was on at the press of a .caps_escape key: released alone, both Caps modes go off
    bool                    partner_down; // .permissive: a real partner pressed AFTER this key is still down; its release commits the hold
    uint16_t                press_order; // physical press order of this key (cmt_press_order)
    uint16_t                gen;         // allocation serial (cmt_slot_gen): distinguishes reuse of this slot
} cmt_slot_t;

static cmt_slot_t cmt_slots[CUSTOM_MOD_TAP_SLOTS];
static uint8_t    cmt_mod_refs[8];     // per real-mod bit: custom slots currently holding it
static uint8_t    cmt_physical_mods;   // real-mod bits owned by plain matrix modifiers

// A matrix position can still owe a release without a lifecycle slot (tap
// fallback, a chord at capacity, or reset). Modifier entries pin the original
// plain modifier keycode and distinguish two positions that share its bit.
enum { CMT_RELEASE_OWED = 1 };
static uint8_t cmt_down[MATRIX_ROWS][MATRIX_COLS];

static uint8_t *cmt_matrix_position(keyevent_t event) {
    if (event.type != KEY_EVENT || event.key.row >= MATRIX_ROWS || event.key.col >= MATRIX_COLS) return NULL;
    return &cmt_down[event.key.row][event.key.col];
}

static bool cmt_physical_mod_down(uint8_t keycode) {
    for (uint8_t row = 0; row < MATRIX_ROWS; row++) {
        for (uint8_t col = 0; col < MATRIX_COLS; col++) {
            if (cmt_down[row][col] == keycode) return true;
        }
    }
    return false;
}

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

// QMK keeps its native speculative state private. Extend only the report
// getter (rules.mk), leaving the native tap engine and real/weak mods alone.
// Custom speculation starts at custom press delivery, not ahead of QMK's
// native waiting buffer; it does not change the custom settlement policy.
static uint8_t cmt_speculative_mods_except(const cmt_slot_t *except) {
    uint8_t mods = 0;
    for (uint8_t i = 0; i < CUSTOM_MOD_TAP_SLOTS; i++) {
        const cmt_slot_t *slot = &cmt_slots[i];
        if (slot != except && slot->speculating) mods |= cmt_mod_bit(slot->binding);
    }
    return mods;
}

static uint8_t cmt_suppressed_speculative_mods;
uint8_t __real_get_speculative_mods(void);
uint8_t __wrap_get_speculative_mods(void);
uint8_t __wrap_get_speculative_mods(void) {
    return (__real_get_speculative_mods() | cmt_speculative_mods_except(NULL)) & ~cmt_suppressed_speculative_mods;
}

// Use QMK's neutralizer before canceling a speculative GUI/Alt report. If
// another slot or a real/native owner keeps the same bit, it won't flash.
static void cmt_neutralize_speculative_drop(uint8_t before, uint8_t after) {
#ifdef DUMMY_MOD_NEUTRALIZER_KEYCODE
    uint8_t independent = get_mods() | __real_get_speculative_mods();
    if (before & ~(after | independent)) neutralize_flashing_modifiers(before | independent);
#else
    (void)before;
    (void)after;
#endif
}

static void cmt_cancel_speculation(cmt_slot_t *slot) {
    if (!slot->speculating) return;
    uint8_t remaining = cmt_speculative_mods_except(slot);
    cmt_neutralize_speculative_drop(remaining | cmt_mod_bit(slot->binding), remaining);
    slot->speculating = false;
    send_keyboard_report();
}

// Register the slot's real modifier at eager press or hold commit. Promote a
// speculative bit without an intermediate report that would release it.
static void cmt_mod_acquire(cmt_slot_t *slot) {
    slot->speculating = false;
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
    cmt_cancel_speculation(slot);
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

// A callback may clear QMK's real-mod mask (caps_word_on() does so without
// sending a report). Restore bits that still have a down owner, not any that
// the callback legitimately released by resetting or settling another slot.
static void cmt_restore_owned_mods(void) {
    uint8_t owed = cmt_physical_mods;
    for (uint8_t i = 0; i < 8; i++) {
        if (cmt_mod_refs[i]) owed |= 1U << i;
    }
    uint8_t missing = owed & ~get_mods();
    if (missing) register_mods(missing);
}

// ---- Caps Lock (operator rule, revised 2026-11-30) ----------------------------
// Shift used WITH another real key (Shift+5, Shift+click…) must not disturb
// Caps Lock. A Shift used ALONE — held and released with no other real key in
// between — turns Caps Lock off. The decision therefore belongs to the Shift's
// release: plain Shift keys (tracked per real-mod bit) and held custom Shift
// bindings (per slot) remember whether anything real happened while they were
// down. Taps of custom keys, chord handlers and host mouse activity are real;
// modifier presses are not.
#define CMT_CAPS_SETTLE_MS 150
static bool     cmt_caps_known; // our last tap still says what the host state is…
static bool     cmt_caps_on;   // …until the LED agrees, or this long after it (then the LED wins)
static uint32_t cmt_caps_tapped_at;
static uint8_t  cmt_shift_alone; // plain Shift bits (real-mod mask) down with nothing real since

// Any real key activity: no Shift currently down was used alone.
static void cmt_accompany(void) {
    cmt_shift_alone = 0;
    for (uint8_t i = 0; i < CUSTOM_MOD_TAP_SLOTS; i++) cmt_slots[i].accompanied = true;
}

// What we believe the host's Caps Lock state is: our own last toggle while the
// LED has not confirmed it, the LED otherwise. An unconfirmed belief expires
// after CMT_CAPS_SETTLE_MS so a lost tap is retried, never believed forever.
static bool cmt_caps_is_on(void) {
    bool led = host_keyboard_led_state().caps_lock;
    if (cmt_caps_known && (led == cmt_caps_on || timer_read32() - cmt_caps_tapped_at >= CMT_CAPS_SETTLE_MS)) cmt_caps_known = false;
    return cmt_caps_known ? cmt_caps_on : led;
}

static void cmt_caps_believe(bool on, uint32_t now) {
    cmt_caps_known     = true;
    cmt_caps_on        = on;
    cmt_caps_tapped_at = now;
}

// Tap Caps Lock without reported Shift (real, weak or speculative) and
// stage queued one-shot mods again afterwards.
static void cmt_caps_send(void) {
    uint8_t shift             = get_mods() & MOD_MASK_SHIFT;
    uint8_t weak_shift        = get_weak_mods() & MOD_MASK_SHIFT;
    uint8_t speculative_shift = __wrap_get_speculative_mods() & MOD_MASK_SHIFT;
    uint8_t saved_suppression  = cmt_suppressed_speculative_mods;
#ifndef NO_ACTION_ONESHOT
    uint8_t oneshot = get_oneshot_mods();
    if (oneshot) clear_oneshot_mods();
#endif
    if (shift || weak_shift || speculative_shift) {
        cmt_suppressed_speculative_mods |= MOD_MASK_SHIFT;
        del_mods(shift);
        del_weak_mods(weak_shift);
        send_keyboard_report();
    }
    tap_code(KC_CAPS);
    if (shift || weak_shift || speculative_shift) {
        cmt_suppressed_speculative_mods = saved_suppression;
        add_mods(shift);
        add_weak_mods(weak_shift);
        send_keyboard_report();
    }
#ifndef NO_ACTION_ONESHOT
    if (oneshot) add_oneshot_mods(oneshot);
#endif
}

// Caps Lock off. Nothing is sent when we believe it is already off — the
// tap of a moment ago, LED or not — so two Shifts released in succession
// never toggle it back on.
static bool cmt_caps_lock_off(void) {
    if (!cmt_caps_is_on()) return false;
    cmt_caps_send();
    cmt_caps_believe(false, timer_read32());
    return true;
}

// A Caps Lock toggle the keymap itself sends (chord handler): always sent.
void custom_mod_tap_caps_toggle(void) {
    bool was = cmt_caps_is_on();
    cmt_caps_send();
    cmt_caps_believe(!was, timer_read32());
}

// Caps Lock off for any other keymap path (leader SPACE reset).
bool custom_mod_tap_caps_lock_off(void) {
    return cmt_caps_lock_off();
}

bool custom_mod_tap_caps_any(void) {
    return is_caps_word_on() || cmt_caps_is_on();
}

// ---- Time --------------------------------------------------------------------

// QMK timestamps current and queued records with the low 16 bits of the timer.
// Reconstruct the preceding timestamp (delivery must be less than 65.536 s
// late). Compare at 32 bits so the scan cannot miss the only 16-bit tick at
// which a term of 65535 would expire.
static uint32_t cmt_event_time(keyevent_t event) {
    uint32_t now = timer_read32();
    return now - TIMER_DIFF_16(now, event.time);
}

// Match native tapping's strict elapsed < term boundary.
static bool cmt_timed_out(const cmt_slot_t *slot, uint32_t now) {
    return now - slot->pressed_at >= cmt_term(slot->binding, &slot->press);
}

// ---- Physical observation (pre-process hook) ---------------------------------
// QMK may hold a press back — a native tap-hold becomes `tapping_key` and is
// delivered only when it settles — so "no event reached the dispatcher" is not
// "no other key was pressed". keymap.c routes every physical record through
// custom_mod_tap_observe() before that can happen. Each observed press gets a
// ticket with its identity and physical press order; the dispatcher takes the
// ticket when that press is finally routed.
//
// The table only needs to cover what QMK can hold back at once: the waiting
// buffer (WAITING_BUFFER_SIZE), the tapping key and the record in flight. A
// ticket that is never routed (lost upstream) ages out on the expanded
// timeline, far beyond any tapping term a press can be held for, so a retired
// ticket is never matched by its 16-bit timestamp alone.

#define CMT_TICKETS 12
#define CMT_TICKET_MAX_AGE 2000 // ms

typedef struct {
    keyevent_t event;    // identity: type, position, 16-bit time (as QMK stamps it)
    uint32_t   seen_at;  // physical press time on the scan clock, for ageing
    uint16_t   order;    // physical press order (cmt_press_order)
    uint16_t   seen_gen; // last slot allocation (cmt_slot_gen) at observation
    bool       used;
    bool       partner;  // a non-custom press or release: slots existing at its observation were handled then
    bool       escape;   // pinned at press: Caps Lock was on and the key has .caps_escape
} cmt_ticket_t;

static cmt_ticket_t cmt_tickets[CMT_TICKETS];
static uint16_t     cmt_press_order; // last issued physical event order: every press, and every observed release (so a release sorts after the presses it follows)
static uint16_t     cmt_slot_gen;    // last issued slot allocation serial

// One routed record's observation, taken at the first routing entry (the early
// hook) and consumed by the late one.
typedef struct {
    keyevent_t   event;
    cmt_ticket_t ticket;
    bool         valid;
    bool         settled; // a partner: its late-delivery pass has run
} cmt_ctx_t;
static cmt_ctx_t cmt_ctx;

static bool cmt_same_event(keyevent_t a, keyevent_t b) {
    return a.type == b.type && a.key.row == b.key.row && a.key.col == b.key.col && a.time == b.time;
}

// Oldest matching live ticket (identical identities are physically impossible;
// FIFO keeps even that safe). Expired tickets are retired on the way.
static cmt_ticket_t *cmt_ticket_find(keyevent_t event) {
    uint32_t      now   = timer_read32();
    cmt_ticket_t *found = NULL;
    for (uint8_t i = 0; i < CMT_TICKETS; i++) {
        cmt_ticket_t *t = &cmt_tickets[i];
        if (!t->used) continue;
        if (now - t->seen_at > CMT_TICKET_MAX_AGE) {
            t->used = false;
            continue;
        }
        if (cmt_same_event(t->event, event) && (!found || (int16_t)(t->order - found->order) < 0)) found = t;
    }
    return found;
}

// A free entry, else the oldest expired one, else the oldest without a pinned
// escape, else the oldest. Never NULL: a full table degrades to an overwritten
// ticket, never to an unobserved press.
static cmt_ticket_t *cmt_ticket_entry(void) {
    uint32_t      now    = timer_read32();
    cmt_ticket_t *stale = NULL, *oldest = NULL;
    for (uint8_t i = 0; i < CMT_TICKETS; i++) {
        cmt_ticket_t *t = &cmt_tickets[i];
        if (!t->used) return t;
        if (!oldest || (int16_t)(t->order - oldest->order) < 0) oldest = t;
        if (!t->escape && now - t->seen_at > CMT_TICKET_MAX_AGE && (!stale || (int16_t)(t->order - stale->order) < 0)) stale = t;
    }
    if (stale) return stale;
    for (uint8_t i = 0; i < CMT_TICKETS; i++) { // oldest without a pinned escape
        cmt_ticket_t *t = &cmt_tickets[i];
        if (!t->escape && (!stale || (int16_t)(t->order - stale->order) < 0)) stale = t;
    }
    return stale ? stale : oldest;
}

static cmt_ticket_t *cmt_ticket_issue(keyevent_t event) {
    cmt_ticket_t *t = cmt_ticket_entry();
    *t = (cmt_ticket_t){.event = event, .seen_at = timer_read32(), .order = ++cmt_press_order, .seen_gen = cmt_slot_gen, .used = true};
    return t;
}

static bool cmt_ticket_take(keyevent_t event, cmt_ticket_t *out) {
    cmt_ticket_t *t = cmt_ticket_find(event);
    if (!t) return false;
    *out    = *t;
    t->used = false;
    return true;
}

// Repeat Key / Alternate Repeat Key replay through process_record() with the
// invoking event's own position and time: that synthetic delivery must not
// take the physical press's ticket.
static bool cmt_replay_delivery(void) {
#ifdef REPEAT_KEY_ENABLE
    return get_repeat_key_count() != 0;
#else
    return false;
#endif
}

// The observation for the record being routed, if it was observed. Takes the
// ticket at most once per record: the early hook calls it first and the late
// hook reuses the result. Unobserved records (synthetic, replayed, or routed
// without the hook) keep the delivery-time behaviour.
static void cmt_context_take(keyevent_t event) {
    if (cmt_replay_delivery()) {
        cmt_ctx.valid = false;
        return;
    }
    if (cmt_ctx.valid && cmt_same_event(cmt_ctx.event, event)) return;
    cmt_ctx.valid = false;
    cmt_ticket_t t;
    if (!cmt_ticket_take(event, &t)) return;
    cmt_ctx.ticket  = t;
    cmt_ctx.event   = event;
    cmt_ctx.valid   = true;
    cmt_ctx.settled = false;
}

// ---- Settlement --------------------------------------------------------------

static void cmt_commit_hold(cmt_slot_t *slot, cmt_hold_t why) {
    slot->state = CMT_HELD;
    slot->hold  = why;
    cmt_mod_acquire(slot);
}

static void cmt_call_tap(const custom_mod_tap_t *binding, keyrecord_t *release) {
    binding->tap(binding->keycode, release);
    cmt_restore_owned_mods();
}

// Run the tap once, with this slot's own modifier contribution already gone.
// `release` is the release-side record the handler sees.
static void cmt_run_tap(cmt_slot_t *slot, cmt_state_t after, keyrecord_t *release) {
    const custom_mod_tap_t *binding = slot->binding;
    cmt_mod_release(slot); // before the callback: nothing of ours leaks into the tap
    slot->state = after;   // settled before the callback runs; re-entrancy sees a consistent table
    cmt_accompany();        // a tap sends real keys: no Shift down was used alone
    cmt_call_tap(binding, release);
}

// A release-shaped copy of the saved press record for a tap that settles
// before the physical release (handler semantics stay release-side).
static keyrecord_t cmt_early_release(const cmt_slot_t *slot, uint16_t now) {
    keyrecord_t release = slot->press;
    release.event.pressed = false;
    release.event.time    = now;
    return release;
}

// `since`: the partner was already OBSERVED at its physical time (see
// Physical observation): the slots that existed then were settled at that
// moment, so its late delivery only considers a slot allocated since, for a key
// physically pressed before the partner — never a newer key, never twice.
// NULL admits every slot (unobserved deliveries, the observer itself).
static bool cmt_slot_after(const cmt_slot_t *slot, const cmt_ticket_t *since) {
    if (!since) return true;
    return (int16_t)(slot->gen - since->seen_gen) > 0 && (int16_t)(slot->press_order - since->order) < 0;
}

// Any other press (or host mouse activity) reaching the dispatcher while keys
// are pending. Legacy rule for every pending key: with hold-on-press, commit
// the modifier NOW — before the partner is dispatched downstream. A key opted
// out instead settles as a tap immediately before the partner, unless the
// partner arrives past the deadline, which is a hold. Mouse activity holds
// regardless of the opt-out. Every pending key is marked interrupted, which
// is what cancels a later retro tap. `real`: a real key (or mouse activity),
// which also counts for the Caps Lock rule and, for a .permissive key that
// stays pending, arms its release-triggered hold.
static void cmt_other_press_since(uint32_t now, cmt_hold_t why, bool real, const cmt_ticket_t *since) {
    if (real && !since) cmt_accompany();
    for (uint8_t i = 0; i < CUSTOM_MOD_TAP_SLOTS; i++) {
        cmt_slot_t *slot = &cmt_slots[i];
        if (!cmt_slot_after(slot, since)) continue;
        if (slot->state == CMT_FREE || slot->state == CMT_TAPPED || slot->state == CMT_CHORDED) continue;
        if (real) slot->accompanied = true;
        slot->interrupted = true; // also for a hold the scan already committed: it is no longer isolated
        if (slot->state == CMT_HELD) continue;
        if (why == CMT_HOLD_MOUSE || cmt_hold_on_press(slot->binding, &slot->press) || cmt_timed_out(slot, now)) {
            cmt_commit_hold(slot, why);
        } else if (cmt_permissive(slot->binding)) {
            // Inside its term, no press decides a permissive key: a real
            // partner's release commits the hold (cmt_note_other_release), this
            // key's own release first is still a tap.
        } else {
            keyrecord_t release = cmt_early_release(slot, now);
            cmt_run_tap(slot, CMT_TAPPED, &release);
        }
        if (slot->state == CMT_PENDING && real) slot->partner_down = true;
    }
}

static void cmt_other_press(uint32_t now, cmt_hold_t why, bool real) {
    cmt_other_press_since(now, why, real, NULL);
}

static cmt_slot_t *cmt_slot_at(keyevent_t event) {
    for (uint8_t i = 0; i < CUSTOM_MOD_TAP_SLOTS; i++) {
        cmt_slot_t *slot = &cmt_slots[i];
        keyevent_t press = slot->press.event;
        if (slot->state != CMT_FREE && press.type == event.type && press.key.row == event.key.row && press.key.col == event.key.col) {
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

// A non-custom press seen at its physical time: settle every pending key
// exactly as its delivery would have (hold-on-press, early tap, or
// interrupted) and apply the plain-Shift accompaniment rule. The key's own
// slot/modifier bookkeeping stays with the dispatcher at delivery.
static void cmt_note_other_press(uint16_t keycode, uint32_t now) {
    cmt_other_press(now, CMT_HOLD_OTHER_PRESS, !IS_MODIFIER_KEYCODE(keycode_config(keycode)));
}

// A non-custom RELEASE at its physical time (the observer), or routed with its
// observed ticket (the dispatcher). Every admitted pending slot whose real
// partner is down commits its hold NOW, `.permissive` permitting: the partner
// was pressed and released inside the term. A real key was used, so it is
// accompanied (the Shift-alone Caps rule must not fire). Modifiers never
// count. Not term-bound: a pending slot past its term is a hold the next scan
// would commit anyway. `partner_down` is cleared on every slot examined: that
// partner is up.
static void cmt_note_other_release(uint16_t keycode, uint32_t now, const cmt_ticket_t *since) {
    (void)now;
    if (IS_MODIFIER_KEYCODE(keycode_config(keycode))) return;
    for (uint8_t i = 0; i < CUSTOM_MOD_TAP_SLOTS; i++) {
        cmt_slot_t *slot = &cmt_slots[i];
        if (slot->state == CMT_FREE || !cmt_slot_after(slot, since)) continue;
        bool partner_down   = slot->partner_down;
        slot->partner_down = false;
        if (!partner_down || slot->state != CMT_PENDING || !cmt_permissive(slot->binding)) continue;
        slot->accompanied = true;
        slot->interrupted = true;
        cmt_commit_hold(slot, CMT_HOLD_OTHER_PRESS);
    }
}

// ---- Chord -------------------------------------------------------------------

// The pair `keycode` belongs to, or NULL. (Pointer bounds: an empty list makes
// the row count the constant 0, which an index loop cannot compare without
// a tautological unsigned `< 0`.)
static const cmt_chord_t *cmt_chord_for(uint16_t keycode) {
    for (const cmt_chord_t *pair = CMT_CHORD_TABLE, *end = CMT_CHORD_TABLE + CMT_CHORD_COUNT; pair != end; pair++) {
        if (pair->a == keycode || pair->b == keycode) return pair;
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

// `binding` was just pressed. If it halves a declared chord whose other half is
// still pending (pressed, undecided, inside the chord window measured from ITS
// press), the chord fires: the partner's modifier goes first, this key never
// registers one, the handler runs once, and both keys wait for their release
// as CHORDED. A first key that was already released (a roll), tapped early or
// timed out into a hold is not pending, so it never chords.
static bool cmt_try_chord(const custom_mod_tap_t *binding, keyrecord_t *record, uint32_t now) {
    const cmt_chord_t *pair = cmt_chord_for(binding->keycode);
    if (!pair) return false;
    uint16_t    partner_key = (pair->a == binding->keycode) ? pair->b : pair->a;
    cmt_slot_t *first       = cmt_pending_slot_for(partner_key);
    uint16_t    term        = pair->term ? pair->term : CMT_CHORD_TERM_DEFAULT;
    if (!first || cmt_timed_out(first, now) || now - first->pressed_at > term) return false;

    cmt_slot_t *slot = cmt_free_slot();
    if (!slot && !cmt_matrix_position(record->event)) return false;
    cmt_mod_release(first); // the partner's (eager) modifier goes before the chord runs
    first->state = CMT_CHORDED;

    // At capacity the matrix position already owes a release; a second
    // lifecycle slot is optional because the chord needs no more decisions.
    if (slot) {
        *slot         = (cmt_slot_t){ 0 };
        slot->press   = *record;
        slot->binding = binding;
        slot->state   = CMT_CHORDED; // no modifier, no tap: only the release is owed
    }
    cmt_other_press(now, CMT_HOLD_OTHER_PRESS, false); // any slots outside the chord
    cmt_accompany();                                  // the chord is real key activity
    pair->run();
    cmt_restore_owned_mods();
    return true;
}

// `escape`: Caps Lock was on at this key's physical press and the key has
// .caps_escape. `order`: its physical press order (what a late-delivered
// partner is compared against).
static void cmt_press(const custom_mod_tap_t *binding, keyrecord_t *record, uint32_t now, bool escape, uint16_t order) {
    // Chord first: the partner must still be pending, so this press must not be
    // allowed to commit it to a hold as an ordinary interrupting press would.
    if (cmt_try_chord(binding, record, now)) return;

    // This press interrupts every key already pending (legacy ordering).
    cmt_other_press(now, CMT_HOLD_OTHER_PRESS, false);

    cmt_slot_t *slot = cmt_free_slot();
    if (!slot) {
        // Slot exhaustion: nothing can be tracked for this key, so no modifier
        // may be registered (its release could never be matched). Fire the tap
        // once, now, with a release-shaped record; the physical release is then
        // ignored. No stale callback, no unowned bit. A .caps_escape_tap key
        // pressed under Caps Lock would only have tapped to escape: do that.
        if (escape && (cmt_caps_escape_tap(binding) || cmt_caps_drop(binding))) {
            caps_word_off();
            cmt_caps_lock_off();
            return;
        }
        keyrecord_t release = *record;
        release.event.pressed = false;
        cmt_accompany();
        cmt_call_tap(binding, &release);
        return;
    }

    *slot = (cmt_slot_t){
        .press = *record, // pinned: the binding and the press record survive layer changes
        .pressed_at = now,
        .binding = binding,
        .state = CMT_PENDING,
        .escape = escape,
        .press_order = order,
        .gen = ++cmt_slot_gen,
    };
    if (cmt_speculative(binding)) {
        slot->speculating = true;
        send_keyboard_report();
    } else if (cmt_eager(binding, &slot->press)) {
        cmt_mod_acquire(slot);
    }
}

static void cmt_settle_held(cmt_slot_t *slot, keyrecord_t *release) {
    // Isolated retro: the term passed with no other press or mouse activity,
    // and this is the physical release — tap once, after the modifier is gone.
    // A press that met Caps Lock never retro-taps: a long, isolated hold was
    // the user's way out, not a delayed tap.
    if (!slot->escape && slot->hold == CMT_HOLD_TIMEOUT && !slot->interrupted && cmt_retro(slot->binding, release)) {
        cmt_run_tap(slot, CMT_FREE, release); // a tap, not a Shift use
        return;
    }
    cmt_mod_release(slot);
    slot->state = CMT_FREE;
    // A held custom Shift released without any real key: Caps Lock off. For a
    // .caps_escape key that met Caps Lock at its press, Caps Word goes too:
    // "all caps features off", not just the letters.
    if (!slot->accompanied && (cmt_mod_bit(slot->binding) & MOD_MASK_SHIFT)) {
        if (slot->escape) caps_word_off();
        cmt_caps_lock_off();
    }
}

static void cmt_release(cmt_slot_t *slot, keyrecord_t *record) {
    switch (slot->state) {
        case CMT_PENDING:
            if (!cmt_timed_out(slot, cmt_event_time(record->event))) {
                if (slot->escape && (cmt_caps_escape_tap(slot->binding) || cmt_caps_drop(slot->binding))) { // a quick tap escapes: everything off, no tap action
                    cmt_mod_release(slot);
                    slot->state = CMT_FREE;
                    caps_word_off();
                    cmt_caps_lock_off();
                    return;
                }
                cmt_run_tap(slot, CMT_FREE, record); // short, isolated press: tap once (Enter stays Enter; Caps Lock stays on)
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

bool custom_mod_tap_down(uint16_t keycode) {
    for (uint8_t i = 0; i < CUSTOM_MOD_TAP_SLOTS; i++) {
        if (cmt_slots[i].state != CMT_FREE && cmt_slots[i].binding->keycode == keycode) return true;
    }
    return false;
}

// …and Caps Lock or Caps Word was on when it went down.
bool custom_mod_tap_met_caps(uint16_t keycode) {
    for (uint8_t i = 0; i < CUSTOM_MOD_TAP_SLOTS; i++) {
        if (cmt_slots[i].state != CMT_FREE && cmt_slots[i].binding->keycode == keycode) return cmt_slots[i].escape;
    }
    return false;
}

// Term expiry from the scan loop. One transition per key; the modifier is
// registered here only if it is not already live (lazy keys).
void custom_mod_tap_task(void) {
    uint32_t now = timer_read32();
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
    cmt_other_press(timer_read32(), CMT_HOLD_MOUSE, true);
}

// Escape hatch (leader SPACE, clear_all_options): forget every pending tap and
// release every modifier this machinery owns, in one report. Keep release-only
// ownership for consumed matrix downs across the layer reset. Drop plain
// modifier tracking: the caller follows with clear_keyboard(), which does
// not clear QMK's pending or locked one-shot state itself.
void custom_mod_tap_reset(void) {
    uint8_t speculated = cmt_speculative_mods_except(NULL);
    if (speculated) cmt_neutralize_speculative_drop(speculated, 0);
    uint8_t owned = 0;
    for (uint8_t i = 0; i < CUSTOM_MOD_TAP_SLOTS; i++) {
        if (cmt_slots[i].owns_mod) owned |= cmt_mod_bit(cmt_slots[i].binding);
        cmt_slots[i] = (cmt_slot_t){ 0 };
    }
    memset(cmt_mod_refs, 0, sizeof cmt_mod_refs);
    cmt_physical_mods = 0;
    cmt_shift_alone   = 0;
    // Observations of presses not yet routed are dropped — except a press that
    // met Caps Lock: one QMK is still holding back must not surface after this
    // reset as a Caps Word toggle.
    for (uint8_t i = 0; i < CMT_TICKETS; i++) cmt_tickets[i].used = cmt_tickets[i].used && cmt_tickets[i].escape;
    cmt_ctx.valid = false;
    for (uint8_t row = 0; row < MATRIX_ROWS; row++) {
        for (uint8_t col = 0; col < MATRIX_COLS; col++) {
            if (cmt_down[row][col] != CMT_RELEASE_OWED) cmt_down[row][col] = 0;
        }
    }
#ifndef NO_ACTION_ONESHOT
    clear_oneshot_mods();
    clear_oneshot_locked_mods();
#endif
    if (owned) unregister_mods(owned);
    else if (speculated) send_keyboard_report();
}

// Called from keymap.c pre_process_record_kb(): sees every physical record at
// its physical time, before QMK's tapping machinery may buffer it. Never
// consumes. A non-custom press settles pending keys NOW — a native tap-hold
// QMK is holding back must not wait for its delivery, and the scan must not
// mistake "nothing delivered" for "nothing pressed". A non-custom release
// commits a .permissive key's hold (its partner went down and up inside the
// term); it takes a ticket too, so its late delivery applies the same
// observation rule as a press. A custom press is not a partner (it is not made
// tapping_key; it reaches cmt_press(), where the chord check runs first) —
// except that a .caps_escape key notes here whether Caps Lock is on at its
// press, the state its own release will act on. Custom releases belong to
// their slot at delivery; ticks are ignored.
void custom_mod_tap_observe(uint16_t keycode, keyrecord_t *record) {
    keyevent_t event = record->event;
    if (event.type == TICK_EVENT) return;
    const custom_mod_tap_t *binding = custom_mod_tap_lookup(keycode);
    if (binding && !event.pressed) return;
    cmt_ticket_t *ticket = cmt_ticket_issue(event);
    if (binding) {
        if (cmt_caps_escape(binding) && cmt_caps_is_on()) ticket->escape = true;
        if (cmt_caps_drop(binding) && custom_mod_tap_caps_any()) ticket->escape = true;
        return;
    }
    ticket->partner = true;
    if (event.pressed) {
        cmt_note_other_press(keycode, cmt_event_time(event));
    } else {
        cmt_note_other_release(keycode, cmt_event_time(event), NULL);
    }
}

// The dispatcher. Returns false when the event is owned here and must not
// reach downstream processors (Caps Word, key overrides, tap dance, leader…).
bool custom_mod_tap_process(uint16_t keycode, keyrecord_t *record) {
    keyevent_t event = record->event;
    if (event.type == TICK_EVENT) return true; // QMK normally filters these before dispatch
    uint8_t *down = cmt_matrix_position(event);
    cmt_slot_t *slot = cmt_slot_at(event);
    if (event.pressed) {
        cmt_context_take(event);
        cmt_ctx_t ctx = cmt_ctx; // this record's observation, if any; consumed here
        cmt_ctx.valid = false;
        if ((down && *down) || slot) return false; // chatter, not another press/slot
        uint32_t now = cmt_event_time(event);
        const custom_mod_tap_t *binding = custom_mod_tap_lookup(keycode);
        if (binding) {
            if (down) *down = CMT_RELEASE_OWED;
            cmt_press(binding, record, now, ctx.valid && ctx.ticket.escape, ctx.valid ? ctx.ticket.order : ++cmt_press_order);
            return false;
        }
        uint16_t mapped = keycode_config(keycode); // action_for_keycode() applies the same remap
        bool real = !IS_MODIFIER_KEYCODE(mapped);
        if (ctx.valid && ctx.ticket.partner) {
            // Observed at its physical press, which settled the slots that existed
            // then: only the late-delivery pass is left (none, if the early hook ran it).
            if (!ctx.settled) cmt_other_press_since(now, CMT_HOLD_OTHER_PRESS, real, &ctx.ticket);
        } else {
            cmt_other_press(now, CMT_HOLD_OTHER_PRESS, real);
        }
        if (IS_MODIFIER_KEYCODE(mapped)) {
            uint8_t bit = MOD_BIT(mapped);
            if (bit & MOD_MASK_SHIFT) cmt_shift_alone |= bit; // alone, until something real happens
            if (down) {
                *down = mapped;
                cmt_physical_mods |= bit; // QMK normally registers this after we return true
            }
        } else if (mapped == KC_CAPS) {
            cmt_caps_believe(!cmt_caps_is_on(), now); // the host toggles Caps Lock once QMK dispatches this
        }
        return true;
    }

    // A release: an observed one carries its ticket (the early hook reached this
    // path first, so the ticket is taken here, once). Only slots newer than its
    // observation are examined — the same rule as a press. Unobserved releases
    // keep today's behaviour: nothing.
    cmt_context_take(event);
    cmt_ctx_t ctx = cmt_ctx;
    cmt_ctx.valid = false;
    if (ctx.valid && ctx.ticket.partner && !ctx.settled) cmt_note_other_release(keycode, cmt_event_time(event), &ctx.ticket);
    uint8_t pressed_as = down ? *down : 0;
    if (down) *down = 0;
    if (slot) {
        cmt_release(slot, record);
        return false;
    }
    if (pressed_as == CMT_RELEASE_OWED) return false;
    uint16_t mapped = keycode_config(keycode);
    if (IS_MODIFIER_KEYCODE(pressed_as)) {
        uint8_t bit = MOD_BIT(pressed_as);
        bool   alone = (cmt_shift_alone & bit) != 0; // a plain Shift used with nothing real
        cmt_shift_alone &= ~bit;
        if (!cmt_physical_mod_down(pressed_as)) cmt_physical_mods &= ~bit;
        bool pass = !(cmt_physical_mods & bit) && !cmt_bit_held_by_custom(bit);
        if (pass && pressed_as != mapped) {
            unregister_mods(bit); // downstream has a different release keycode
            pass = false;
        }
        if (alone) cmt_caps_lock_off();
        return pass;
    }
    if (IS_MODIFIER_KEYCODE(mapped)) {
        uint8_t bit = MOD_BIT(mapped);
        if ((cmt_physical_mods & bit) || cmt_bit_held_by_custom(bit)) return false;
    }
    return !custom_mod_tap_lookup(keycode); // stale custom releases are inert
}

// Early integration point (keymap.c calls it right after powerscroll_halt_check(),
// before the keymap's own vetoes). Releases owned here are settled before any
// other handler can veto them: an owned modifier must never depend on another
// handler's return value. Presses are never owned here. A real key press is
// noted for the Caps Lock rule, because the keymap may consume it before
// custom_mod_tap_process() sees it — unless it was already observed at its
// physical press, in which case only the late-delivery pass for slots
// allocated since that observation runs here, ahead of the vetoes. A custom
// tap/hold key counts only once it taps (the dispatcher does that), never at
// its undecided press. Returns true when the event is owned.
bool custom_mod_tap_process_early(uint16_t keycode, keyrecord_t *record) {
    keyevent_t event = record->event;
    if (event.pressed) {
        if (event.type != TICK_EVENT) {
            cmt_context_take(event);
            if (cmt_ctx.valid && cmt_ctx.ticket.partner) {
                if (!cmt_ctx.settled) {
                    cmt_other_press_since(cmt_event_time(event), CMT_HOLD_OTHER_PRESS, !IS_MODIFIER_KEYCODE(keycode_config(keycode)), &cmt_ctx.ticket);
                    cmt_ctx.settled = true; // the dispatcher must not run it again
                }
            } else if (!IS_MODIFIER_KEYCODE(keycode_config(keycode)) && !custom_mod_tap_lookup(keycode)) {
                cmt_accompany(); // unobserved (synthetic or replayed) press: the delivery-time rule
            }
        }
        return false;
    }
    return !custom_mod_tap_process(keycode, record);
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
