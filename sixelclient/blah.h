#pragma once

#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <numbers>
#include <optional>
#include <span>
#include <vector>

namespace gfx {

using Color = std::uint8_t;
constexpr Color Transparent = 255; // Reserved by our sprite blitter.

enum class PaletteIndex : Color {
    Black,
    White,
    Sky,
    BuildingGray,
    BuildingBrown,
    BuildingBlue,
    BuildingEdge,
    WindowLit,
    WindowDark,
    GorillaFur,
    BananaYellow,
    BananaShade,
    BananaHighlight,
    ExplosionRed,
    ExplosionOrange,
    ExplosionYellow,
    Count
};

// Non-owning view of a PAL8 bitmap.
// Coordinates: (0,0) is top-left; +x right, +y down.
class Canvas {
    public:
    std::span<Color> pixels;
    int width {};
    int height {};

    Canvas(std::span<Color> p, int w, int h) : pixels(p), width(w), height(h) {
        if (!(w >= 0 && h >= 0)) {
            std::abort();
        }
        if (!(p.size() >= static_cast<std::size_t>(w) * h)) {
            std::abort();
        }
    }
};

void SetPixel(Canvas c, int x, int y, Color color)
{
    if (x >= 0 && x < c.width && y >= 0 && y < c.height) {
        c.pixels[static_cast<std::size_t>(y) * c.width + x] = color;
    } else {
        std::abort();
    }
}

// Bresenham's line algorithm; both endpoints are included.
void DrawLine(Canvas c, int x0, int y0, int x1, int y1, Color color)
{
    const int dx = std::abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    const int dy = -std::abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    while (true) {
        SetPixel(c, x0, y0, color);
        if (x0 == x1 && y0 == y1) {
            break;
        }
        const int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}


void FillRect(Canvas c, int x, int y, int w, int h, Color color) {
    if (w <= 0 || h <= 0) {
        return;
    }
    const int left = std::clamp(x, 0, c.width);
    const int right = std::clamp(x + w, 0, c.width);
    const int top = std::clamp(y, 0, c.height);
    const int bottom = std::clamp(y + h, 0, c.height);
    if (left >= right || top >= bottom) {
        return;
    }
    for (int row = top; row < bottom; ++row) {
        auto offset = static_cast<std::size_t>(row) * c.width + left;
        std::fill_n(c.pixels.data() + offset, right - left, color);
    }
}

void DrawRect(Canvas c, int x, int y, int w, int h, Color color) {
    if (w <= 0 || h <= 0) {
        return;
    }
    FillRect(c, x, y, w, 1, color);
    FillRect(c, x, y + h - 1, w, 1, color);
    FillRect(c, x, y, 1, h, color);
    FillRect(c, x + w - 1, y, 1, h, color);
}

// Midpoint circle algorithm (one-pixel outline).
void DrawCircle(Canvas c, int cx, int cy, int radius, Color color) {
    if (radius < 0) {
        return;
    }
    int x = radius;
    int y = 0;
    int err = 1 - radius;
    while (x >= y) {
        SetPixel(c, cx+x, cy+y, color); SetPixel(c, cx-x, cy+y, color);
        SetPixel(c, cx+x, cy-y, color); SetPixel(c, cx-x, cy-y, color);
        SetPixel(c, cx+y, cy+x, color); SetPixel(c, cx-y, cy+x, color);
        SetPixel(c, cx+y, cy-x, color); SetPixel(c, cx-y, cy-x, color);
        ++y;
        if (err < 0) {
            err += 2*y + 1;
        } else {
            --x; err += 2*(y-x) + 1;
        }
    }
}

// Filled disk: integer scanlines satisfying x*x + y*y <= r*r.
void FillCircle(Canvas c, int cx, int cy, int radius, Color color) {
    if (radius < 0) {
        return;
    }
    const int64_t r2 = std::int64_t(radius) * radius;
    int x = radius;
    for (int y = 0; y <= radius; ++y) {
        while (std::int64_t(x)*x + std::int64_t(y)*y > r2) {
            --x;
        }
        FillRect(c, cx-x, cy+y, 2*x+1, 1, color);
        if (y != 0) {
            FillRect(c, cx-x, cy-y, 2*x+1, 1, color);
        }
    }
}

// Angles in degrees, counterclockwise from +x (QBasic convention).
// A decreasing endpoint wraps across zero, e.g. 315 to 45.
void DrawArc(Canvas c, int cx, int cy, int radius, double start, double end, Color color) {
    if (radius < 0) {
        return;
    }
    if (end < start) {
        end += 360.0 * std::ceil((start-end)/360.0);
    }
    const double sweep = std::min(end-start, 360.0);
    constexpr double rad = std::numbers::pi / 180.0;
    const int steps = std::max(1, static_cast<int>(std::ceil(radius*sweep*rad*2)));
    auto px = [&](double a) { return cx + static_cast<int>(std::lround(radius*std::cos(a*rad))); };
    auto py = [&](double a) { return cy - static_cast<int>(std::lround(radius*std::sin(a*rad))); };
    int x = px(start), y = py(start);
    for (int i = 1; i <= steps; ++i) {
        const double a = start + sweep*i/steps;
        int nx = px(a);
        int ny = py(a);
        DrawLine(c, x, y, nx, ny, color);
        x = nx;
        y = ny;
    }
}

// Copy a rectangular source; optional color-key transparency.
// Source and destination must not overlap.
void Blit(Canvas dst, std::span<const Color> src, int w, int h, int dx, int dy, std::optional<Color> key) {
    if (w <= 0 || h <= 0) {
        return;
    }
    assert(src.size() >= static_cast<std::size_t>(w)*h);
    const int left = std::max(0, -dx), right = std::min(w, dst.width-dx);
    const int top = std::max(0, -dy), bottom = std::min(h, dst.height-dy);
    if (left >= right || top >= bottom) {
        return;
    }
    for (int y = top; y < bottom; ++y) {
        const auto* from = src.data() + static_cast<std::size_t>(y)*w;
        auto* to = dst.pixels.data() + static_cast<std::size_t>(dy+y)*dst.width;
        if (!key) {
            std::copy(from+left, from+right, to+(dx+left));
        } else {
            for (int x = left; x < right; ++x) {
                if (from[x] != *key) {
                    to[dx+x] = from[x];
                }
            }
        }
    }
}

struct GorillaColorOptions {
    PaletteIndex fur;
    PaletteIndex ink;
};

// Returns size*size bytes. Draw the original-style arms-down pose
// on a reference grid, then scale it with nearest-neighbor sampling.
std::vector<Color> DrawGorilla(int size, const GorillaColorOptions& colors) {
    if (size <= 0) {
        return {};
    }
    constexpr int N = 32;
    const Color fur = static_cast<Color>(colors.fur);
    const Color ink = static_cast<Color>(colors.ink);
    std::vector<Color> base(N*N, Transparent);
    Canvas c(base, N, N);
    constexpr int x = 16, y = 2;

    // Head, ears, neck and torso.
    FillRect(c, x-4, y,    8, 7, fur);
    FillRect(c, x-5, y+2, 10, 3, fur);
    FillRect(c, x-3, y+7,  6, 1, fur);
    FillRect(c, x-8, y+8, 16, 7, fur);
    FillRect(c, x-6, y+15,12, 6, fur);

    // Bent legs and curved arms, using horizontally offset arcs.
    for (int i = 0; i < 5; ++i) {
        DrawArc(c, x+i,   y+25, 10, 135, 202.5, fur);
        DrawArc(c, x-6+i, y+25, 10, 337.5, 45, fur);
        DrawArc(c, x-5+i, y+14,  9, 135, 225, fur);
        DrawArc(c, x+i,   y+14,  9, 315, 45, fur);
    }

    // Facial details and curved chest markings.
    DrawLine(c, x-3, y+2, x+2, y+2, ink);
    SetPixel(c, x-2, y+4, ink);
    SetPixel(c, x+1, y+4, ink);
    DrawArc(c, x-5, y+10, 5, 270, 360, ink);
    DrawArc(c, x+5, y+10, 5, 180, 270, ink);

    std::vector<Color> result(static_cast<std::size_t>(size)*size);
    for (int row = 0; row < size; ++row) {
        for (int col = 0; col < size; ++col) {
            int sy = static_cast<int>(std::int64_t(row)*N/size);
            int sx = static_cast<int>(std::int64_t(col)*N/size);
            result[static_cast<std::size_t>(row)*size+col] = base[sy*N+sx];
        }
    }
    return result;
}

struct BuildingColorOptions {
    PaletteIndex wall;
    PaletteIndex edge;
    PaletteIndex lit;
    PaletteIndex dark;
};

// Returns w*h opaque palette indices.
std::vector<Color> DrawBuilding(int w, int h, const BuildingColorOptions& colors) {
    if (w <= 0 || h <= 0) {
        return {};
    }
    const Color wall = static_cast<Color>(colors.wall);
    const Color edge = static_cast<Color>(colors.edge);
    const Color lit = static_cast<Color>(colors.lit);
    const Color dark = static_cast<Color>(colors.dark);
    std::vector<Color> result(static_cast<std::size_t>(w)*h, wall);
    Canvas c(result, w, h);
    DrawRect(c, 0, 0, w, h, edge);

    constexpr int ww = 4;
    constexpr int wh = 7;
    constexpr int gx = 5;
    constexpr int gy = 6;
    const int columns = (w - 4 + gx)/(ww+gx);
    const int rows = (h - 6 + gy)/(wh+gy);
    if (columns <= 0 || rows <= 0) {
        return result;
    }
    const int left = (w - (columns*ww + (columns-1)*gx))/2;
    constexpr int top = 4;
    for (int row = 0; row < rows; ++row) {
        for (int col = 0; col < columns; ++col) {
            // Deterministic variation; no RNG state needed.
            std::uint32_t hash = std::uint32_t(row)*0x9e3779b9u
                               ^ std::uint32_t(col)*0x85ebca6bu
                               ^ std::uint32_t(w)*0xc2b2ae35u
                               ^ std::uint32_t(h);
            hash ^= hash >> 16; hash *= 0x7feb352du; hash ^= hash >> 15;
            Color color = hash%4 == 0 ? dark : lit;
            FillRect(c, left+col*(ww+gx), top+row*(wh+gy), ww, wh, color);
        }
    }
    return result;
}

struct BananaColorOptions {
    PaletteIndex peel;
    PaletteIndex shade;
    PaletteIndex highlight;
};

std::vector<Color> DrawBanana(int size, int quarterTurns, const BananaColorOptions& colors) {
    if (size <= 0) {
        return {};
    }

    constexpr int N = 12;

    const Color peel = static_cast<Color>(colors.peel);
    const Color shade = static_cast<Color>(colors.shade);
    const Color highlight = static_cast<Color>(colors.highlight);

    std::vector<Color> base(N*N, Transparent);
    Canvas c(base, N, N);

    // Construct the crescent using concentric arcs.
    DrawArc(c, 5, 3, 5, 185, 355, shade);
    DrawArc(c, 5, 3, 4, 185, 355, peel);
    DrawArc(c, 5, 3, 3, 200, 340, highlight);

    // Draw the tips.
    DrawLine(c, 0, 3, 2, 4, peel);
    DrawLine(c, 9, 4, 10, 3, peel);

    const int turns = ((quarterTurns % 4) + 4) % 4;

    std::vector<Color> result(static_cast<std::size_t>(size)*size);

    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {

            // Nearest-neighbor sampling at pixel centers.
            int sx = static_cast<int>(
                (2*std::int64_t(x)+1)*N /
                (2*std::int64_t(size)));

            int sy = static_cast<int>(
                (2*std::int64_t(y)+1)*N /
                (2*std::int64_t(size)));

            // Inverse rotation of the source coordinates.
            for (int i = 0; i < turns; ++i) {
                int oldX = sx;
                sx = sy;
                sy = N-1-oldX;
            }

            result[static_cast<std::size_t>(y)*size+x] = base[sy*N+sx];
        }
    }

    return result;
}

} // namespace gfx
