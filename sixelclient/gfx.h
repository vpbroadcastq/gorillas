#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace gfx {

using Color = std::uint8_t;
inline constexpr Color Transparent = 255;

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


// Coordinates: (0,0) is top-left; +x right, +y down.
class Canvas {
    std::vector<Color> pixels_;
    int w_ {};
    int h_ {};

public:
    Canvas(int w, int h) : w_(w), h_(h) {
        pixels_.resize(w_*h_);
    }

    std::optional<gfx::Color> GetPixel(int dx, int dy) const {
        if (dx < 0 || dx >= w_ || dy < 0 || dy >= h_) {
            return std::nullopt;
        }
        return pixels_[w_*dy + dx];
    }

    std::optional<gfx::Color> GetPixel(int i) const {
        if (i < 0 || i >= pixels_.size()) {
            return std::nullopt;
        }
        return pixels_[i];
    }

    bool SetPixel(int dx, int dy, gfx::Color c) {
        if (dx < 0 || dx >= w_ || dy < 0 || dy >= h_) {
            return false;
        }
        pixels_[w_*dy + dx] = c;
        return true;
    }

    bool SetPixel(int i, gfx::Color c) {
        if (i < 0 || i >= pixels_.size()) {
            return false;;
        }
        pixels_[i] = c;
        return true;
    }

    std::span<gfx::Color> GetAll() {
        return pixels_;
    }

    std::span<const Color> Getall() const {
        return pixels_;
    }

    bool Blit(std::span<const Color> src, int w, int h, int dx, int dy, std::optional<Color> key) {
        if (w <= 0 || h <= 0) {
            return false;
        }
        //assert(src.size() >= static_cast<std::size_t>(w)*h);
        const int left = std::max(0, -dx), right = std::min(w, w_-dx);
        const int top = std::max(0, -dy), bottom = std::min(h, h_-dy);
        if (left >= right || top >= bottom) {
            return false;
        }
        for (int y = top; y < bottom; ++y) {
            const auto* from = src.data() + static_cast<std::size_t>(y)*w;
            gfx::Color* to = pixels_.data() + static_cast<std::size_t>(dy+y)*w_;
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
        return true;
    }

    int GetWidth() const {
        return w_;
    }

    int GetHeight() const {
        return h_;
    }

    int NumPixels() const {
        return static_cast<int>(pixels_.size());
    }
};

// TODO:  Move these onto Canvas
void SetPixel(Canvas& c, int x, int y, Color color);
void DrawLine(Canvas& c, int x0, int y0, int x1, int y1, Color color);
void FillRect(Canvas& c, int x, int y, int w, int h, Color color);
void DrawRect(Canvas& c, int x, int y, int w, int h, Color color);
void DrawCircle(Canvas& c, int cx, int cy, int radius, Color color);
void FillCircle(Canvas& c, int cx, int cy, int radius, Color color);
void DrawArc(Canvas& c, int cx, int cy, int radius, double start, double end, Color color);


struct GorillaColorOptions {
    PaletteIndex fur;
    PaletteIndex ink;
};

std::vector<Color> DrawGorilla(int size, const GorillaColorOptions& colors);

struct BuildingColorOptions {
    PaletteIndex wall;
    PaletteIndex edge;
    PaletteIndex lit;
    PaletteIndex dark;
};

std::vector<Color> DrawBuilding(int w, int h, const BuildingColorOptions& colors);

struct BananaColorOptions {
    PaletteIndex peel;
    PaletteIndex shade;
    PaletteIndex highlight;
};

std::vector<Color> DrawBanana(int size, int quarterTurns, const BananaColorOptions& colors);

} // namespace gfx
