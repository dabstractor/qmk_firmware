#pragma once
// Host stand-in for the qmk_notifier module header.
void notifier_on_mouse_activity(uint8_t kind);
#define GS_DELIMITER "\x1D"
#define WINDOW_TITLE(classname, title) classname GS_DELIMITER title
#define WT(...) WINDOW_TITLE(__VA_ARGS__)
const char* notifier_current_context(void);
bool match_pattern(const char *pattern, const char *message, bool case_sensitive);
