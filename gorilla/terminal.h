#pragma once
#include <optional>
#include <string_view>
#include <utility>
#include "utils.h"

#if defined(__unix__) || defined(__APPLE__)
#include <termios.h>
#endif


namespace term {

// RAII type to set terminal state to "raw" mode and restore the initial state on destruction
class RawMode {
#if defined(__unix__) || defined(__APPLE__)
    termios old{};
    bool active {false};
#endif
public:
    RawMode();
    ~RawMode();
};


void write(std::string_view s);
void clear_screen();
void hide_cursor();
void show_cursor();
std::optional<char> try_read_char();
void wait_any_key();
std::pair<int,int> term_size();


// Writes text centered on given row (witdh w)
// TODO:  Some kind of a TerminalDims struct instead of just w.
// TODO:  What if text.size() > w?
void write_cenetered_text(int row, int w, std::string_view text);

void write_intro_screen_and_wait_for_input(int w, IOut& out);

std::string prompt_line(std::string_view prompt, std::string_view def, IOut& out);

// TODO:  to/from_chars
double prompt_double_or(std::string_view prompt, double def);

// TODO:  to/from_chars
int prompt_int_or(std::string_view prompt, int def, int lo = 1, int hi = 99);


} // namespace term

