#pragma once
// ---- the real keymap tables, cut VERBATIM by run_tests.sh ------------------------
// Secrets never reach this binary: usernames and passwords are replaced below.
#define USERNAME1 "u1"
#define USERNAME2 "u2"
#define USERNAME3 "u3"
#define BROWSER_URL_BAR_STR ""   // macros.c send-string: the real tables are audited for shape, not output
#undef L_PW
#define L_PW(...) "pw"
// The real tables name these handlers; they live in custom_keycodes.c, which this
// TU does not include. No-op bodies with the real signatures satisfy the link.
void tmux_copy_mode_head_start(uint16_t keycode, keyrecord_t* record) { (void)keycode; (void)record; }
void browser_move_tab_mod(uint16_t keycode, keyrecord_t* record) { (void)keycode; (void)record; }
void tmux_yank_current_line(uint16_t keycode, keyrecord_t* record) { (void)keycode; (void)record; }
void tmux_search_reverse(uint16_t keycode, keyrecord_t* record) { (void)keycode; (void)record; }
void clear_all_options(uint16_t keycode, keyrecord_t* record) { (void)keycode; (void)record; }
