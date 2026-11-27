#pragma once
#include <condition_variable>
#include <mutex>
#include <optional>
#include <string_view>
#include <utility>
#include "utils.h"

#if defined(__unix__) || defined(__APPLE__)
#include <termios.h>
#endif


namespace term {

// TODO:  Do i need to provide some sort of tty_atexit to make sure that the terminal state is
   // restored if we exit unexpectedly while manipulating termios in some weird way?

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


// TODO:  Anything that accepts an IOut parameter isn't really terminal-specific...
// ... well except for stuff like clear_screen, which send terminal escape codes
// This stuff should probably move into whatever frontend happens to need it
void clear_screen(IOut& out);
void hide_cursor(IOut& out);
void show_cursor(IOut& out);
void show_cursor(IOut& out, int x, int y);
std::optional<char> try_read_char();
void wait_any_key();
std::pair<int,int> term_size();


// Writes text centered on given row (witdh w)
// TODO:  Some kind of a TerminalDims struct instead of just w.
// TODO:  What if text.size() > w?
void write_cenetered_text(int row, int w, std::string_view text, IOut& out);

std::string get_or(std::basic_istream<char>& in, std::string_view def);

//
// try_get_or returns empty if the user entered invalid input, for example, someone entered a string
// when a number was expected.  If the user entered nothing, the default value is returned inside the
// optional.
//
std::optional<double> try_get_or(std::basic_istream<char>& in, double def);
std::optional<int> try_get_or(std::basic_istream<char>& in, int val);


//
// Prints into the IOut: "prompt [def]:"
// Useful when you need to ask the user for input but there is a default value, ex,
// prompt_line("Enter a name for the user", "DefaultUser", oit);
// Results in "Enter a name for the user [DefaultUser]:"
//
void prompt_line(std::string_view prompt, std::string_view def, IOut& out);


} // namespace term

