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

extern std::mutex term_mtx; // Access to cin/cout

extern std::mutex input_data_mtx; // Protects the string and optionals below
extern std::string input_data; // Mechanism for render thread to pass terminal input back to main thread
extern std::optional<int> input_data_oint;
extern std::optional<double> input_data_odb1;
extern std::optional<double> input_data_odb2;
extern std::condition_variable input_data_cv; // Notifies main thread of new input available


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


void clear_screen(IOut& out);
void hide_cursor(IOut& out);
void show_cursor(IOut& out);
std::optional<char> try_read_char();
void wait_any_key();
std::pair<int,int> term_size();


// Writes text centered on given row (witdh w)
// TODO:  Some kind of a TerminalDims struct instead of just w.
// TODO:  What if text.size() > w?
void write_cenetered_text(int row, int w, std::string_view text, IOut& out);

void write_intro_screen(int w, IOut& out);

std::string get_or(std::basic_istream<char>& in, std::string_view def);

//
// try_get_or returns empty if the user entered invalid input, for example, someone entered a string
// when a number was expected.  If the user entered nothing, the default value is returned inside the
// optional.
//
std::optional<double> try_get_or(std::basic_istream<char>& in, double def);
std::optional<int> try_get_or(std::basic_istream<char>& in, int val);

void prompt_line(std::string_view prompt, std::string_view def, IOut& out);


} // namespace term

