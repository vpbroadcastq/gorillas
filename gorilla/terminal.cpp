#include "terminal.h"
#include "utils.h"
#include <algorithm>
#include <chrono>
#include <iterator>
#include <thread>
#include <iostream>
#include <optional>
#include <cmath>

#if defined(__unix__) || defined(__APPLE__)
  #include <sys/ioctl.h>
  #include <termios.h>
  #include <unistd.h>
#endif

namespace term {

RawMode::RawMode() {
#if defined(__unix__) || defined(__APPLE__)
    if (isatty(STDIN_FILENO) == 0) {
        // Do nothing if stdin is a pipe or file
        return;
    }
    
    termios t{};
    if (tcgetattr(STDIN_FILENO, &t) != 0) {
        return;
    }
    
    old = t;
    // Disable "canonical" line-buffered input so that characters are read immediately
    // Disable echo so that keys don't show up on the screen automatically
    t.c_lflag &= static_cast<unsigned int>(~(ICANON | ECHO));
    // Make reading non-blocking; read() returns immediately.  If no input is available returns "no data"
    t.c_cc[VMIN]  = 0;
    t.c_cc[VTIME] = 0;
    if (tcsetattr(STDIN_FILENO, TCSANOW, &t) == 0) {
        active = true;
    }
#endif
}

RawMode::~RawMode() {
#if defined(__unix__) || defined(__APPLE__)
    if (active) {
        tcsetattr(STDIN_FILENO, TCSANOW, &old);
    }
#endif
}


void write(std::string_view s) {    
    Out out{std::ostreambuf_iterator<char>(std::cout)};
    out << s;
    //std::cout << s;
    std::cout.flush(); // TODO
}

void clear_screen() {
    write("\x1b[2J\x1b[H");
}

void hide_cursor() {
    write("\x1b[?25l"); 
}

void show_cursor() {
    write("\x1b[?25h");
}

std::optional<char> try_read_char() {
#if defined(__unix__) || defined(__APPLE__)
    unsigned char c{};
    const ssize_t n = ::read(STDIN_FILENO, &c, 1);
    if (n == 1) {
        // TODO:  Build w/ unsigned char?
        return static_cast<char>(c);
    }
    return std::nullopt;
#else
    // So... this doesn't work on Windows??
    return std::nullopt;
#endif
}


void wait_any_key() {
    RawMode rm;
    while (true) {
        if (try_read_char()) {
            return;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
}


std::pair<int,int> term_size() {
    int w = 80;
    int h = 24;
#if defined(__unix__) || defined(__APPLE__)
    winsize ws{};
    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == 0) {
        if (ws.ws_col) {
            w = ws.ws_col;
        }
        if (ws.ws_row) {
            h = ws.ws_row;
        }
    }   
#endif
    w = std::max(60, w);
    h = std::max(20, h);
    return {w, h};
}



// Writes text centered on given row (witdh w)
// TODO:  Some kind of a TerminalDims struct instead of just w.
// TODO:  What if text.size() > w?
void write_cenetered_text(int row, int w, std::string_view text, IOut& out) {
    int col = std::max(0, (w - static_cast<int>(text.size())) / 2);
    // Move the cursor to (row, col) and write the text
    out << "\x1b[" + std::to_string(row) + ";" + std::to_string(col + 1) + "H";
    out << text;
    //term::write("\x1b[" + std::to_string(row) + ";" + std::to_string(col + 1) + "H");
    //term::write(std::string(text));
}

void write_intro_screen_and_wait_for_input(int w, IOut& out) {
    term::clear_screen();
    write_cenetered_text(3, w, "QBasic GORILLAS (terminal adaptation)", out);
    write_cenetered_text(
        5, w,
        "Hit your opponent with the banana by choosing angle and velocity.", out);
    write_cenetered_text(6, w,
                "Wind and gravity affect the shot; buildings block the path.", out);
    write_cenetered_text(8, w, "Each turn: enter Angle (degrees) and Velocity.", out);
    write_cenetered_text(10, w, "Press any key to continue.", out);
    term::wait_any_key();
}

std::string prompt_line(std::string_view prompt, std::string_view def, IOut& out) {
    out << prompt;
    if (!def.empty()) {
        out << " [" << def << "]";
    }
    out << ": ";
    std::cout << std::flush; // TODO:  Extract

    // TODO:  Extract
    std::string s;
    std::getline(std::cin, s);
    if (s.empty()) {
        return std::string(def);
    }
    return s;
}

// TODO:  to/from_chars
double prompt_double_or(std::string_view prompt, double def) {
    while (true) {
        std::cout << prompt << " [" << def << "]: " << std::flush;
        std::string s;
        std::getline(std::cin, s);
        if (s.empty()) {
            return def;
        }

        char *end = nullptr;
        const double v = std::strtod(s.c_str(), &end);
        if (end && *end == '\0' && std::isfinite(v)) {
            return v;
        }

        std::cout << "Invalid number.\n";
    }
}

// TODO:  to/from_chars
int prompt_int_or(std::string_view prompt, int def, int lo, int hi) {
    while (true) {
        std::cout << prompt << " [" << def << "]: " << std::flush;
        std::string s;
        std::getline(std::cin, s);
        if (s.empty()) {
            return def;
        }

        char *end = nullptr;
        long v = std::strtol(s.c_str(), &end, 10);
        if (end && *end == '\0' && v >= lo && v <= hi) {
            return static_cast<int>(v);
        }

        std::cout << "Invalid integer.\n";
    }
}


} // namespace term

