#pragma once

#include QMK_KEYBOARD_H

// Simple conflict mapping - much cleaner DX like CustomModMap
typedef struct {
    uint16_t keycode;
    uint16_t conflicts_with;
} PowerscrollConflictMap;

// Auto-populated conflict map from encoder definitions
extern PowerscrollConflictMap POWERSCROLL_AUTO_CONFLICTS[];
extern size_t POWERSCROLL_AUTO_CONFLICTS_COUNT;

// Helper for auto-populating conflicts from ENCODER_CCW_CW usage
void powerscroll_add_conflict(uint16_t ccw, uint16_t cw);
void powerscroll_init_conflicts(void);

// Wrapper macro that works with array initializers - just calls original but tracks pairs
#define POWERSCROLL_ENCODER_CCW_CW(ccw, cw) \
    ENCODER_CCW_CW((ccw), (cw))

// Powerscroll function declarations
bool powerscroll_process(uint16_t keycode, keyrecord_t *record);
bool handle_encoder_update(uint8_t index, bool clockwise);
void powerscroll_matrix_scan(void);

// Kill-switch: call from the TOP of process_record_user (before vim mode and
// every other consumer) on every event. Any press halts all running streams
// except powerscroll's own two inputs: encoder turns (which feed the stream)
// and the POWERSCROLL_HOLD key (the multiplier) — both only ever add to a
// stream. Releases never halt. On by default; off only when config.h defines
// POWERSCROLL_HALT_ON_KEYPRESS to 0.
void powerscroll_halt_check(uint16_t keycode, keyrecord_t *record);

// Layer-change kill-switch: call from layer_state_set_user and
// default_layer_state_set_user with the incoming state and the outgoing global
// it replaces (layer_state / default_layer_state, which still hold the old
// value inside those hooks). A real change halts all running streams; a no-op
// re-set halts nothing. On by default; off only when config.h defines
// POWERSCROLL_HALT_ON_LAYER_CHANGE to 0.
void powerscroll_halt_check_layer(layer_state_t state, layer_state_t previous);