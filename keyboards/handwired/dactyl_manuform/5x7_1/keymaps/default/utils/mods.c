/**
 * @brief  From a general modifier mask (e.g., MOD_MASK_ALT), determines which
 *         specific L/R modifiers are actually being held down.
 * @param  general_mask The general mask to investigate (MOD_MASK_ALT, etc.).
 * @return A bitmask of the specific L/R modifiers that are currently active.
 */
uint8_t get_specific_mods_from_mask(uint8_t general_mask) {
    uint8_t current_mods = get_mods();
    uint8_t specific_mods = 0;

    if (general_mask & MOD_MASK_ALT) {
        if (current_mods & MOD_BIT(KC_LALT)) { specific_mods |= MOD_BIT(KC_LALT); }
        if (current_mods & MOD_BIT(KC_RALT)) { specific_mods |= MOD_BIT(KC_RALT); }
    }
    if (general_mask & MOD_MASK_CTRL) {
        if (current_mods & MOD_BIT(KC_LCTL)) { specific_mods |= MOD_BIT(KC_LCTL); }
        if (current_mods & MOD_BIT(KC_RCTL)) { specific_mods |= MOD_BIT(KC_RCTL); }
    }
    if (general_mask & MOD_MASK_SHIFT) {
        if (current_mods & MOD_BIT(KC_LSFT)) { specific_mods |= MOD_BIT(KC_LSFT); }
        if (current_mods & MOD_BIT(KC_RSFT)) { specific_mods |= MOD_BIT(KC_RSFT); }
    }
    if (general_mask & MOD_MASK_GUI) {
        if (current_mods & MOD_BIT(KC_LGUI)) { specific_mods |= MOD_BIT(KC_LGUI); }
        if (current_mods & MOD_BIT(KC_RGUI)) { specific_mods |= MOD_BIT(KC_RGUI); }
    }
    return specific_mods;
}

// ---- Shared: run code with a mask's held modifiers suspended -----------------
// Internal to IF_MODS_ELSE and MOD_DISPATCH. MODS_SUSPEND(mask) is the first
// statement of ONE braced block and MODS_RESTORE() its last: whatever runs in
// between sees the user's Shift/Alt/... of that mask lifted, exactly the bits
// that were held, and they are put back afterwards. Unused bits are never
// touched, so a modifier nobody held stays unreported.
#define MODS_SUSPEND(mask_) \
    uint8_t suspended_mods = get_specific_mods_from_mask(mask_); \
    if (suspended_mods) { unregister_mods(suspended_mods); }
#define MODS_RESTORE() \
    if (suspended_mods) { register_mods(suspended_mods); }

/**
 * @brief Checks a modifier mask; if active, it suspends the specific L/R mods,
 *        runs the true_block, and restores them. Otherwise, it runs the false_block.
 * @param mod_mask The general modifier mask to check against (e.g., MOD_MASK_ALT).
 * @param true_block The code to execute if the modifier is active.
 * @param false_block The code to execute if the modifier is not active.
 */
#define IF_MODS_ELSE(mod_mask, true_block, false_block) \
    do { \
        if (get_mods() & (mod_mask)) { \
            MODS_SUSPEND(mod_mask) \
            { true_block; } \
            MODS_RESTORE() \
        } else { \
            { false_block; } \
        } \
    } while (0)

// ---- Held-modifier dispatch --------------------------------------------------
// MOD_DISPATCH(keycode, record, mask, handler[, mask, handler …], default)
//
// Runs the FIRST handler whose mask intersects the modifiers held right now
// (get_mods()), in the order written; `default` runs when none does. Each
// matched handler runs inside an IF_MODS_ELSE true-block: its mask's held
// modifiers are suspended while it runs and restored after it, so it can send
// its own Shift/Alt cleanly. Unmatched masks cost nothing but the test.
//
//   void tmux_win_prev(uint16_t keycode, keyrecord_t *record) {
//       MOD_DISPATCH(keycode, record,
//           MOD_MASK_SHIFT, tmux_last_pane,
//           MOD_MASK_ALT,   tmux_last_window,
//           tmux_last_session);
//   }
//
// Bound: at most 8 (mask, handler) pairs, then the default handler. Every
// handler must have the keycode_handler_t shape (void(uint16_t, keyrecord_t *))
// — a wrong-shaped or non-handler argument fails the build, as do a missing
// default, an even argument count, and too few arguments. Same code as the
// equivalent if / else-if chain: no table, no heap, C11 only.
#define MOD_DISPATCH_HANDLER(fn_) _Generic((fn_), keycode_handler_t: (fn_)) // a wrong shape fails the build

// One branch: the IF_MODS_ELSE true-block with the handler as its true_block.
// Ends in `else`, so the next branch — or the default's block — chains on.
#define MOD_DISPATCH_BRANCH(mask_, fn_, kc_, rec_) \
    if (get_mods() & (mask_)) { \
        MODS_SUSPEND(mask_) \
        MOD_DISPATCH_HANDLER(fn_)(kc_, rec_); \
        MODS_RESTORE() \
    } else

#define MOD_DISPATCH_MAX_PAIRS 8 // documentation only: the arities below are the bound

#define MOD_DISPATCH_0(kc_, rec_, d_) \
    do { MOD_DISPATCH_HANDLER(d_)(kc_, rec_); } while (0)
#define MOD_DISPATCH_1(kc_, rec_, m1_, h1_, d_) \
    do { MOD_DISPATCH_BRANCH(m1_, h1_, kc_, rec_) { MOD_DISPATCH_HANDLER(d_)(kc_, rec_); } } while (0)
#define MOD_DISPATCH_2(kc_, rec_, m1_, h1_, m2_, h2_, d_) \
    do { MOD_DISPATCH_BRANCH(m1_, h1_, kc_, rec_) { MOD_DISPATCH_1(kc_, rec_, m2_, h2_, d_); } } while (0)
#define MOD_DISPATCH_3(kc_, rec_, m1_, h1_, m2_, h2_, m3_, h3_, d_) \
    do { MOD_DISPATCH_BRANCH(m1_, h1_, kc_, rec_) { MOD_DISPATCH_2(kc_, rec_, m2_, h2_, m3_, h3_, d_); } } while (0)
#define MOD_DISPATCH_4(kc_, rec_, m1_, h1_, m2_, h2_, m3_, h3_, m4_, h4_, d_) \
    do { MOD_DISPATCH_BRANCH(m1_, h1_, kc_, rec_) { MOD_DISPATCH_3(kc_, rec_, m2_, h2_, m3_, h3_, m4_, h4_, d_); } } while (0)
#define MOD_DISPATCH_5(kc_, rec_, m1_, h1_, m2_, h2_, m3_, h3_, m4_, h4_, m5_, h5_, d_) \
    do { MOD_DISPATCH_BRANCH(m1_, h1_, kc_, rec_) { MOD_DISPATCH_4(kc_, rec_, m2_, h2_, m3_, h3_, m4_, h4_, m5_, h5_, d_); } } while (0)
#define MOD_DISPATCH_6(kc_, rec_, m1_, h1_, m2_, h2_, m3_, h3_, m4_, h4_, m5_, h5_, m6_, h6_, d_) \
    do { MOD_DISPATCH_BRANCH(m1_, h1_, kc_, rec_) { MOD_DISPATCH_5(kc_, rec_, m2_, h2_, m3_, h3_, m4_, h4_, m5_, h5_, m6_, h6_, d_); } } while (0)
#define MOD_DISPATCH_7(kc_, rec_, m1_, h1_, m2_, h2_, m3_, h3_, m4_, h4_, m5_, h5_, m6_, h6_, m7_, h7_, d_) \
    do { MOD_DISPATCH_BRANCH(m1_, h1_, kc_, rec_) { MOD_DISPATCH_6(kc_, rec_, m2_, h2_, m3_, h3_, m4_, h4_, m5_, h5_, m6_, h6_, m7_, h7_, d_); } } while (0)
#define MOD_DISPATCH_8(kc_, rec_, m1_, h1_, m2_, h2_, m3_, h3_, m4_, h4_, m5_, h5_, m6_, h6_, m7_, h7_, m8_, h8_, d_) \
    do { MOD_DISPATCH_BRANCH(m1_, h1_, kc_, rec_) { MOD_DISPATCH_7(kc_, rec_, m2_, h2_, m3_, h3_, m4_, h4_, m5_, h5_, m6_, h6_, m7_, h7_, m8_, h8_, d_); } } while (0)

// Arity: the total argument count picks the expansion. 3 + 2p arguments are
// p pairs + the default (p = 0…8); an even count is a pair missing its
// default; fewer than 3 is not a dispatch. Those pick an undeclared name that
// says so. (Overflow past 8 pairs picks one of the caller's own arguments and
// fails as a call to something that is not a function.)
#define MOD_DISPATCH_EVEN MOD_DISPATCH_ERROR_even_argument_count__mask_handler_pairs_then_one_default_handler
#define MOD_DISPATCH_FEW MOD_DISPATCH_ERROR_needs_keycode_record_and_a_default_handler
#define MOD_DISPATCH_PICK(_1, _2, _3, _4, _5, _6, _7, _8, _9, _10, _11, _12, _13, _14, _15, _16, _17, _18, _19, _20, n_, ...) n_

#define MOD_DISPATCH(...) \
    MOD_DISPATCH_PICK(__VA_ARGS__, \
        MOD_DISPATCH_EVEN, MOD_DISPATCH_8, MOD_DISPATCH_EVEN, MOD_DISPATCH_7, MOD_DISPATCH_EVEN, \
        MOD_DISPATCH_6, MOD_DISPATCH_EVEN, MOD_DISPATCH_5, MOD_DISPATCH_EVEN, MOD_DISPATCH_4, \
        MOD_DISPATCH_EVEN, MOD_DISPATCH_3, MOD_DISPATCH_EVEN, MOD_DISPATCH_2, MOD_DISPATCH_EVEN, \
        MOD_DISPATCH_1, MOD_DISPATCH_EVEN, MOD_DISPATCH_0, MOD_DISPATCH_FEW, MOD_DISPATCH_FEW, MOD_DISPATCH_FEW)(__VA_ARGS__)
