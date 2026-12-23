// Some basic macros. *_STR twins are the SEND_STRING / L_STR spelling of the
// matching keycode or handler (e.g. BROWSER_URL_BAR_STR ~ browser_url_bar).
#define TASK                LCTL(LSFT(KC_ESC))
#define TAB_R               LCTL(KC_TAB)
#define TAB_L               LCTL(LSFT(KC_TAB))
#define TAB_RO              LCTL(LSFT(KC_T))
#define SELECT_ALL          LCTL(KC_A)
#define COPY                LCTL(KC_C)
#define PASTE               LCTL(KC_V)
#define CUT                 LCTL(KC_X)
#define UNDO                LCTL(KC_Z)
#define REDO                LCTL(KC_R)
#define BROWSER_URL_BAR_STR SS_LCTL("la")
