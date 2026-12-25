// The state lines of ../key_hints.c, on top of everything test_window_mode.c does: its whole run
// is repeated here with the console on (nothing may behave differently), then the lines are read.
#include <stdarg.h>
#define main window_mode_tests
#include "test_window_mode.c"
#undef main

static bool caps_on;
bool custom_mod_tap_caps_any(void) { return caps_on; }

#include "../key_hints.c"

// Every line is checked as it is printed: whole, ASCII, the documented shape, never twice in a row.
static char line[256], last[256], seen[4096];
static int  printed;
static bool word(const char** p, const char* key, const char* chars) {
    if (strncmp(*p, key, strlen(key)) != 0) return false;
    *p += strlen(key);
    const size_t n = strspn(*p, chars);
    *p += n;
    return n > 0;
}
static bool well_formed(const char* p) {
    return word(&p, "wk: leader=", "abcdefghijklmnopqrstuvwxyz-") && word(&p, " keys=", "0123456789ABCDEF.-") &&
           word(&p, " window=", "ABCDEFGHIJKLMNOPQRSTUVWXYZ_-") && word(&p, " turned=", "01") &&
           word(&p, " on=", "abcdefghijklmnopqrstuvwxyz,-") && *p == '\0';
}
int uprintf(const char* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    const size_t n = strlen(line);
    const int    r = vsnprintf(line + n, sizeof line - n, fmt, ap);
    va_end(ap);
    char* end = strchr(line, '\n');
    if (end == NULL) return r;
    *end = '\0';
    if (strncmp(line, "wk:", 3) == 0) {
        for (const char* p = line; *p; ++p) CHECK(*p >= ' ' && *p <= '~');
        CHECK(end[1] == '\0');
        if (!well_formed(line)) { ++fails; printf("  FAIL shape: %s\n", line); }
        if (strcmp(line, last) == 0) { ++fails; printf("  FAIL told twice: %s\n", line); }
        strcpy(last, line);
        ++printed;
        if (strlen(seen) + strlen(line) + 2 < sizeof seen) strcat(strcat(seen, line + 4), "\n");
    }
    line[0] = '\0';
    return r;
}

#define OFF "leader=- keys=- window=- turned=0 on=-\n"
#define OPEN "leader=desktop keys=- window=- turned=0 on=-\n"
static void begin(void) { fresh(); caps_on = false; wait(5); seen[0] = '\0'; }
static void expect(int at, const char* want) {
    if (strcmp(seen, want) != 0) { ++fails; printf("  FAIL %s:%d\n--- wanted\n%s--- told\n%s", __FILE__, at, want, seen); }
    seen[0] = '\0';
}
#define TOLD(want) expect(__LINE__, want)

int main(void) {
    CHECK(window_mode_tests() == 0);
    CHECK(printed > 200);

    // The leader: open, closed by itself, by its own key, by a stray key. Nothing while nothing changes.
    begin(); wait(500); TOLD("");
    tap(THUMB_DESKTOP); TOLD(OPEN); wait(1000); TOLD(""); wait(3000); TOLD(OFF);
    tap(THUMB_DESKTOP); tap(THUMB_DESKTOP); TOLD(OPEN OFF);
    tap(THUMB_DESKTOP); tap(KC_H); TOLD(OPEN OFF);
    tap(KC_H); tap(KC_T); TOLD("");
    // A key that opens a further level, one that does not, and the end of the wait.
    begin(); tap(THUMB_DESKTOP); tap(KC_F); TOLD(OPEN "leader=desktop keys=0009 window=- turned=0 on=-\n"); wait(200); TOLD(OFF);
    begin(); tap(THUMB_DESKTOP); tap(KC_F); tap(KC_D); TOLD(OPEN "leader=desktop keys=0009 window=- turned=0 on=-\n" OFF);
    begin(); tap(THUMB_DESKTOP); tap(KC_Q); TOLD(OPEN "leader=desktop keys=0014 window=- turned=0 on=-\n"); wait(3000); TOLD(OFF);
    begin(); tap(THUMB_DESKTOP); tap(KC_T); TOLD(OPEN OFF);
    // Window mode: from the first turn; a click is not a change; ended by the pause.
    begin(); tap(THUMB_DESKTOP); turn(0, true); TOLD(OPEN "leader=- keys=- window=RESIZE turned=1 on=-\n");
    for (int i = 0; i < 20; ++i) { turn(i & 1, true); wait(50); } TOLD("");
    wait(900); TOLD(OFF);
    // Picked first: the leader is still open for the second C until a knob moves.
    begin(); tap(THUMB_DESKTOP); tap(KC_C); TOLD(OPEN "leader=desktop keys=0006 window=CARRY turned=0 on=-\n");
    turn(0, true); TOLD("leader=- keys=- window=CARRY turned=1 on=-\n");
    tap(KC_X); TOLD("leader=- keys=- window=SWAP turned=0 on=-\n"); tap(KC_X); TOLD("leader=- keys=- window=RESIZE turned=0 on=-\n");
    down(KC_H); wait(2); TOLD(OFF); up(KC_H);
    begin(); tap(THUMB_DESKTOP); tap(KC_C); tap(KC_C); TOLD(OPEN "leader=desktop keys=0006 window=CARRY turned=0 on=-\n" OFF);
    // Every mode a row can pick has a name.
    for (uint8_t i = 0; i < sizeof leader_rows_desktop / sizeof leader_rows_desktop[0]; ++i) {
        const leader_node_t* row = &leader_rows_desktop[i];
        if (row->output.fn != window_mode_start) continue;
        const uintptr_t mode = (uintptr_t)row->output.param.user_data;
        if (mode != WIN_SPLIT && mode != WIN_EVEN) CHECK(mode < sizeof key_hints_modes / sizeof key_hints_modes[0] && key_hints_modes[mode] != NULL);
    }
    // One press that is not a mode says nothing about knobs.
    begin(); tap(THUMB_DESKTOP); tap(KC_LBRC); TOLD(OPEN OFF);
    // Caps and the layers, together and with the leader. The app layers are not badges.
    begin(); caps_on = true; wait(3); TOLD("leader=- keys=- window=- turned=0 on=caps\n");
    layer_on(_NUMPAD); layer_on(_FN); layer_on(_MOUSE); wait(3); TOLD("leader=- keys=- window=- turned=0 on=caps,numpad,fn,mouse\n");
    caps_on = false; layer_off(_FN); layer_off(_MOUSE); wait(3); tap(THUMB_DESKTOP);
    TOLD("leader=- keys=- window=- turned=0 on=numpad\nleader=desktop keys=- window=- turned=0 on=numpad\n");
    begin(); down(LEADER_MOUSE); wait(3); up(LEADER_MOUSE); wait(3); TOLD("leader=- keys=- window=- turned=0 on=mouse\n" OFF);
    begin(); layer_on(_BROWSER); wait(3); TOLD("");
    // The main leader (it types secrets) is never told, whatever is pressed in it.
    begin(); leader_toggle(); wait(5); tap(KC_P); tap(KC_Q); wait(3000); TOLD("");
    printf(fails == 0 ? "ok: key hints (state lines)\n" : "key hints: %d FAILURES\n", fails);
    return fails != 0;
}
