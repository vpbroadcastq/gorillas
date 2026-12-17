#pragma once
#include <vector>
#include <span>
#include <string>
#include <string_view>
#include <print>
#include <algorithm>
#include <iterator>
#include <format>



// Different from render_target in the text-terminal client.  There, render_target renders a full screen of
// characters, including spaces for locations where there is "nothing."  text_target simply contains a single
// string that combines cursor movement codes with text payloads.  std::cout << target.Get() does not stomp
// the full screen like the equivalent operation with render_target would.
class text_target {
    std::string txt_;
    int w_ {};
    int h_ {};

public:
    struct Point {
        int r {};
        int c {};
    };

    text_target(int w, int h) : w_(w), h_(h) {
        //...
    }

    int Add(Point start, std::string_view txt) {
        int sz_start = static_cast<int>(std::ssize(txt_));
        [[maybe_unused]] std::back_insert_iterator<std::string> it_end =
            std::format_to(std::back_insert_iterator(txt_), "\x1b[{};{}H\x1b[?25h{}", start.r, start.c, txt);
        return static_cast<int>(std::ssize(txt_))-sz_start;
    }

    std::string_view Get() const {
        return txt_;
    }

    int GetWidth() const {
        return w_;
    }
    
    int GetHeight() const {
        return h_;
    }

    void Clear() {
        txt_.clear();
    }
};


















