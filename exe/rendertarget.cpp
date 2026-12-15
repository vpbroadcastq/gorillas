#include "rendertarget.h"
#include <cstring>
#include <optional>
#include <span>
#include <gorilla/game.h>



render_target::render_target(int w, int h) : m_w(w), m_h(h) {
    m_data.resize((w + 1) * h);
    set_row_endings();
}

void render_target::clear() {
    std::memset(m_data.data(), ' ', m_data.size());
    set_row_endings();
}

std::optional<char> render_target::get_pixel(grla::Point p) const {
    if (p.x < 0 || p.x >= m_w || p.y < 0 || p.y >= m_h) {
        return std::nullopt;
    }
    return get_pixel(p.y, p.x);
}

bool render_target::set_pixel(grla::Point p, char val) {
    if (p.x < 0 || p.x >= m_w || p.y < 0 || p.y >= m_h) {
        return false;
    }
    set_pixel(p.y, p.x, val);
    return true;
}

// Note that the "real" width of the internal grid is m_w+1, so the span that
// get_row() returns does not expose the \n at the end of the line
std::span<const char> render_target::get_row(int r) const {
    if (r < 0 || r >= m_w) {
        return {};
    }
    return std::span(m_data.data() + r * (m_w + 1), m_w);
}

std::span<char> render_target::get_row(int r) {
    if (r < 0 || r >= m_w) {
        return {};
    }
    return std::span(m_data.data() + r * (m_w + 1), m_w);
}

// Note that there is no non-const full getter
std::span<const char> render_target::get_all() const {
    // The last \n is skipped to prevent the terminal from drawing a newline
    // below the ui and causing a scroll
    return std::span(m_data.data(), m_data.size() - 1);
}

int render_target::get_width() const {
    return m_w;
}

int render_target::get_height() const {
    return m_h;
}

// Debugging helper
void render_target::set_bounding_markers() {
    m_data[0] = '+';
    m_data[m_w - 1] = '+';
    m_data[(m_h - 1) * (m_w + 1)] = '+';
    m_data[m_h * (m_w + 1) - 2] = '+';
}

char render_target::get_pixel(int r, int c) const {
    return m_data[r * (m_w + 1) + c];
}

void render_target::set_pixel(int r, int c, char val) {
    m_data[r * (m_w + 1) + c] = val;
}

void render_target::set_row_endings() {
    for (int r = m_w; r < std::ssize(m_data); r += (m_w + 1)) {
        m_data[r] = '\n';
    }
}
