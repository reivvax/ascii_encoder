#include <sys/ioctl.h>

bool get_terminal_size(int &cols, int &rows) {
    struct winsize w;
    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &w) == -1) return false;
    cols = (int)w.ws_col;
    rows = (int)w.ws_row;
    return true;
}

inline std::string set_fg_color_rgb(int r, int g, int b) {
    char buf[32];
    std::snprintf(buf, sizeof(buf), "\033[38;2;%d;%d;%dm", r, g, b);
    return std::string(buf);
}

inline const char* reset() { return "\033[0m"; }
inline const char* hide_cursor() { return "\033[?25l"; }
inline const char* show_cursor() { return "\033[?25h"; }
inline const char* clear_screen() { return "\033[2J\033[H"; }
