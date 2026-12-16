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
    Canvas(int w, int h);

    std::optional<gfx::Color> GetPixel(int dx, int dy) const;
    std::optional<gfx::Color> GetPixel(int i) const;
    bool SetPixel(int dx, int dy, gfx::Color c);
    bool SetPixel(int i, gfx::Color c);

    void DrawLine(int x0, int y0, int x1, int y1, Color color);
    void FillRect(int x, int y, int w, int h, Color color);
    void DrawRect(int x, int y, int w, int h, Color color);
    void DrawCircle(int cx, int cy, int radius, Color color);
    void FillCircle(int cx, int cy, int radius, Color color);
    void DrawArc(int cx, int cy, int radius, double start, double end, Color color);

    std::span<gfx::Color> GetAll();
    std::span<const Color> Getall() const;
    bool Blit(std::span<const Color> src, int w, int h, int dx, int dy, std::optional<Color> key);
    int GetWidth() const;
    int GetHeight() const;
    int NumPixels() const;
};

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
