#pragma once
#include <vector>
#include <span>
#include <gorilla/game.h>


// This handles the job of adding the \n at the end of each row, rather than leaving that to the user.
// w and h must be set at construction, since changing either of them would reuqire resizing the
// vector and (potentially) destroying any data in there.  And anyway, why would anyone want to resize it?
// Like svg, (0,0) is the upper left and the y-axis is inverted so rows towards the bottom of the screen
// have higher indices.
// Maintains the invariant that each row ends in a \n, so never exposes those memory locations as writable
class render_target {
public:
    render_target()=delete;
    render_target(int w, int h);
    void clear();

    std::optional<char> get_pixel(grla::Point p) const;
    bool set_pixel(grla::Point p, char val);

    // Note that the "real" width of the internal grid is m_w+1, so the span that get_row() returns does
    // not expose the \n at the end of the line
    std::span<const char> get_row(int r) const;
    std::span<char> get_row(int r);

    // Note that there is no non-const full getter
    std::span<const char> get_all() const;

    int get_width() const;
    int get_height() const;

    // Debugging helper
    void set_bounding_markers();

private:
    char get_pixel(int r, int c) const;
    void set_pixel(int r, int c, char val);
    void set_row_endings();

    // m_w does not include the space for the \n.  The "real" width is m_w+1.  m_w is the width
    // that we expose to the user (and that the user specified at construction)
    int m_w {0};
    int m_h {0};
    std::vector<char> m_data;
};


