// Window blocks end to end: real titles, framed like QMKonnect's packets, through the real
// qmk_notifier (its stripping and its matcher) into the real leader_tree.c tables.
#include "leader_harness.h"
#include <stdarg.h>
#include "leader_stubs.h"
#include "leader_tables.inc"

void hid_notify(uint8_t* data, uint8_t length);
void raw_hid_send(uint8_t* data, uint8_t length) { (void)data; (void)length; }
void layer_on(uint8_t layer) { layer_state |= (layer_state_t)1 << layer; }
void layer_off(uint8_t layer) { layer_state &= ~((layer_state_t)1 << layer); }
static char con[4096];
int uprintf(const char* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    const size_t n = strlen(con);
    const int r = vsnprintf(con + n, sizeof con - n, fmt, ap);
    va_end(ap);
    return r;
}

static void focus(const char* cls, const char* title) {
    char msg[256];
    const size_t n = (size_t)snprintf(msg, sizeof msg, "%s" GS_DELIMITER "%s\x03", cls, title);
    for (size_t i = 0; i < n; i += 30) {
        uint8_t packet[32] = {0x81, 0x9F};
        memcpy(packet + 2, msg + i, n - i < 30 ? n - i : 30);
        hid_notify(packet, sizeof packet);
    }
}
#define KEYBOARD "~p/qmk_firmware/keyboards/handwired/dactyl_manuform/5x7_1"
static void begin(const char* title) {
    reset_all();
    focus("Alacritty", title);
    layer_state = (1u << _QWERTY) | (1u << _TERMINAL);  // serial_command.c does this for ^terminal*
    con[0] = 0;
    tick(1);
    leader_toggle();
}

int main(void) {
    begin("terminal · " KEYBOARD);
    CHECK(strstr(con, "leader: Matched message Alacritty|terminal  " KEYBOARD) != NULL);
    CHECK(strstr(con, "leader: Did not match message Alacritty|terminal  " KEYBOARD " on L_APP: tty$|terminal - ssh") != NULL);
    for (const char* c = con; *c; ++c) CHECK((uint8_t)*c < 0x80);  // qmk console decodes ASCII and dies on anything else
    con[0] = 0; tick(1); CHECK(con[0] == 0);  // once per change, not per scan
    CHECK(!press(KC_DOT)); CHECK(!press(KC_F)); CHECK(strstr(out, "flash\n") != NULL);

    begin("terminal - ssh · merika");
    CHECK(strstr(con, "leader: Matched message Alacritty|terminal - ssh  merika") != NULL);
    CHECK(!press(KC_C)); CHECK(strstr(out, "termclip") != NULL);
    begin("terminal - ssh · merika");
    CHECK(!press(KC_P)); CHECK(strcmp(out, "/home/dustin/projects/") == 0);

    // Neither block: another folder, and a program running in this one (nothing may submit "flash" to it).
    static const char* const others[] = {"terminal · ~c/zsh", "terminal - claude · " KEYBOARD, "terminal - ssh · thinkpad"};
    for (size_t i = 0; i < 3; ++i) {
        begin(others[i]);
        CHECK(strstr(con, "leader: no L_APP block is active") != NULL);
        CHECK(!press(KC_DOT)); press(KC_F); CHECK(strstr(out, "flash") == NULL);
        begin(others[i]);
        CHECK(!press(KC_C)); CHECK(strstr(out, "termclip") == NULL);
    }
    // ./flash: the two folders that have the script, and nowhere above, below or beside them.
    begin("terminal · ~p/qmk_firmware"); press(KC_DOT); CHECK(strcmp(screen, "./") == 0); press(KC_F); CHECK(strstr(out, "flash\n") != NULL);
    static const char* const no_flash[] = {"terminal · ~p", "terminal · ~p/qmk_firmware/keyboards", "terminal · " KEYBOARD "/keymaps/default",
                                           "terminal · ~p/qmk_firmware2", "terminal - nvim · ~p/qmk_firmware"};
    for (size_t i = 0; i < 5; ++i) {
        begin(no_flash[i]); press(KC_DOT); CHECK(strcmp(screen, ".") == 0); press(KC_F); CHECK(strstr(out, "flash") == NULL);
    }
    // LAN address, then its port: the scheme goes in front.
    begin("terminal · ~p"); press(KC_P1); CHECK(strcmp(screen, "192.168.1.221") == 0);
    press(KC_P3); CHECK(strcmp(screen, "http://192.168.1.221:39410") == 0);
    begin("terminal · ~p"); press(KC_P2); press(KC_P3); CHECK(strcmp(screen, "http://192.168.1.232:39410") == 0);
    // MANUAL_TEST.md, same keys, same results.
    begin("terminal · " KEYBOARD); press(KC_DOT); CHECK(strcmp(screen, "./") == 0);
    press(KC_EQL); CHECK(strcmp(screen, ".") == 0);
    begin("terminal · " KEYBOARD); press(KC_DOT); press(KC_C); CHECK(strcmp(screen, "~/.config/") == 0);
    begin("terminal · ~c/zsh"); press(KC_DOT); CHECK(strcmp(screen, ".") == 0);
    begin("terminal · ~c/zsh"); press(KC_C); press(KC_H); CHECK(strcmp(screen, "~/.config/hypr/") == 0);
    // N: nvim. N N: neovide. Exactly one command each, run at once.
    out[0] = 0; CHECK(!press(KC_N)); CHECK(strstr(out, "nv ") != NULL && strstr(out, "nvd ") == NULL && out[strlen(out) - 1] == '\n');
    out[0] = 0; CHECK(!press(KC_N)); CHECK(strstr(out, "nvd ") != NULL && out[strlen(out) - 1] == '\n');
    CHECK(!super_leader_sequence_active());
    // In neovide the same path opens in place: Enter on the :e line, nothing else (":\\b" is leader_send_string's mark).
    begin("terminal"); super_leader_cancel(); layer_state = (1u << _QWERTY) | (1u << _NEOVIM); leader_toggle(); out[0] = 0;
    press(KC_C); press(KC_H); press(KC_N); CHECK(strcmp(out, ":\b:e ~/.config/hypr/\n") == 0);
    printf(fails == 0 ? "ok: leader windows (real notifier, real titles)\n" : "leader windows: %d FAILURES\n", fails);
    return fails != 0;
}
