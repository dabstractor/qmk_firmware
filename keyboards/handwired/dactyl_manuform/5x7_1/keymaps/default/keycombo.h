#ifndef COMBO_H
#define COMBO_H

/* --- Implementation Functions (private) --- */
// These are the real, optimized functions. Making them static inline
// allows the compiler to eliminate the function call overhead entirely.

// Register a combo's modifiers and return the bits that were NOT already
// held. Only those are released again after the key tap: a modifier the
// user (or the custom tap/hold machinery) is holding independently stays
// live, so the host never sees a transient release in the middle of a
// shortcut (e.g. Ctrl down + a `ctrl_c` key).
static inline uint8_t combo_mods_in(uint8_t mods) {
    uint8_t fresh = mods & (uint8_t)~get_mods();
    if (fresh) register_mods(fresh);
    return fresh;
}

static inline void combo_mods_out(uint8_t fresh) {
    if (fresh) unregister_mods(fresh);
}

// Handles 1 modifier + key
static inline void combo_impl_2(uint16_t mod1, uint16_t key) {
    uint8_t fresh = combo_mods_in(MOD_BIT(mod1));
    register_code(key);
    unregister_code(key);
    combo_mods_out(fresh);
}

// Handles 2 modifiers + key
static inline void combo_impl_3(uint16_t mod1, uint16_t mod2, uint16_t key) {
    uint8_t fresh = combo_mods_in(MOD_BIT(mod1) | MOD_BIT(mod2));
    register_code(key);
    unregister_code(key);
    combo_mods_out(fresh);
}

// Handles 3 modifiers + key
static inline void combo_impl_4(uint16_t mod1, uint16_t mod2, uint16_t mod3, uint16_t key) {
    uint8_t fresh = combo_mods_in(MOD_BIT(mod1) | MOD_BIT(mod2) | MOD_BIT(mod3));
    register_code(key);
    unregister_code(key);
    combo_mods_out(fresh);
}

// Handles 4 modifiers + key
static inline void combo_impl_5(uint16_t mod1, uint16_t mod2, uint16_t mod3, uint16_t mod4, uint16_t key) {
    uint8_t fresh = combo_mods_in(MOD_BIT(mod1) | MOD_BIT(mod2) | MOD_BIT(mod3) | MOD_BIT(mod4));
    register_code(key);
    unregister_code(key);
    combo_mods_out(fresh);
}

/* --- Macro Magic for Developer Experience --- */
// This macro counts the arguments and calls the correct implementation.
// The last argument passed to the macro becomes the 'NAME' of the function to call.
#define GET_COMBO_IMPL(_1, _2, _3, _4, _5, NAME, ...) NAME

/**
 * @brief Sends a key combination with 1 to 4 modifiers.
 *
 * Usage: combo(MOD_1, MOD_2, ..., KEY)
 * Example: combo(KC_LSHIFT, KC_A)
 * Example: combo(KC_LCTL, KC_LALT, KC_DEL)
 */
#define combo(...) GET_COMBO_IMPL(__VA_ARGS__, combo_impl_5, combo_impl_4, combo_impl_3, combo_impl_2)(__VA_ARGS__)

#endif // COMBO_H
