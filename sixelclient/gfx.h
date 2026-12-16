#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace gfx {

using Color = std::uint8_t;
extern const Color Transparent;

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

    Canvas(std::span<Color> p, int w, int h);
};

void SetPixel(Canvas c, int x, int y, Color color);
void DrawLine(Canvas c, int x0, int y0, int x1, int y1, Color color);
void FillRect(Canvas c, int x, int y, int w, int h, Color color);
void DrawRect(Canvas c, int x, int y, int w, int h, Color color);
void DrawCircle(Canvas c, int cx, int cy, int radius, Color color);
void FillCircle(Canvas c, int cx, int cy, int radius, Color color);
void DrawArc(Canvas c, int cx, int cy, int radius, double start, double end, Color color);

// Source and destination must not overlap.
void Blit(Canvas dst, std::span<const Color> src, int w, int h, int dx, int dy, std::optional<Color> key);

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
