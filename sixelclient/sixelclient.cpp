#include <sixel.h>
#include <print>
#include <cstdio>
#include <algorithm>
#include <array>
#include <vector>
#include <cstdint>
#include <random>
#include "gfx.h"

int Write(char* data, int size, void* user) {
    return std::fwrite(data, 1, size, stdout);
    //return 0;
}

int main(int argc, char* argv[]) {
    sixel_output_t* output {nullptr};

    // Note the write callback
    // Arg 3 is "user data" (the voi* that is passed to the callback)
    // Arg 4 is an allocator
    SIXELSTATUS s = sixel_output_new(&output, Write, nullptr, nullptr);


    constexpr std::array<uint8_t, static_cast<std::size_t>(gfx::PaletteIndex::Count)> indices {
        0,    // Black
        15,   // White
        18,   // Sky
        240,  // BuildingGray
        95,   // BuildingBrown
        67,   // BuildingBlue
        238,  // BuildingEdge
        221,  // WindowLit
        235,  // WindowDark
        130,  // GorillaFur
        226,  // BananaYellow
        178,  // BananaShade
        229,  // BananaHighlight
        196,  // ExplosionRed
        208,  // ExplosionOrange
        227   // ExplosionYellow
    };

    sixel_dither_t* xterm = sixel_dither_get(SIXEL_BUILTIN_XTERM256);
    unsigned char* xtermPalette = sixel_dither_get_palette(xterm);

    std::array<uint8_t, indices.size() * 3> palette {};

    for (int i = 0; i < indices.size(); ++i) {
        std::copy_n(xtermPalette+indices[i]*3, 3, palette.data()+i*3);
    }

    sixel_dither_t* dither = nullptr;

    sixel_dither_new(&dither, indices.size(), nullptr);
    sixel_dither_set_palette(dither, palette.data());
    sixel_dither_set_pixelformat(dither, SIXEL_PIXELFORMAT_PAL8);
    sixel_dither_unref(xterm);

    int w_image = 2000;
    int h_image = 2000;
    std::vector<uint8_t> pixels {};
    pixels.resize(w_image*h_image);
    {
        std::random_device rd {};
        std::mt19937 re(rd());
        std::uniform_int_distribution<unsigned int> rdist(0, indices.size()-1);
        for (size_t i=0; i<pixels.size(); ++i) {
            pixels[i] = static_cast<uint8_t>(rdist(re));
        }
    }
    
    gfx::Canvas c(pixels,w_image,h_image);
    int g_wh = 150;
    std::vector<gfx::Color> g = gfx::DrawGorilla(g_wh, {
        .fur = gfx::PaletteIndex::GorillaFur,
        .ink = gfx::PaletteIndex::Black
    });
    gfx::Blit(c, g, g_wh, g_wh, 50, 50, gfx::Transparent);

    int b_w = 100;
    int b_h = 200;
    std::vector<gfx::Color> b = gfx::DrawBuilding(b_w, b_h, {
        .wall = gfx::PaletteIndex::BuildingGray,
        .edge = gfx::PaletteIndex::BuildingEdge,
        .lit = gfx::PaletteIndex::WindowLit,
        .dark = gfx::PaletteIndex::WindowDark
    });
    gfx::Blit(c, b, b_w, b_h, 250, 100, gfx::Transparent);

    int b_sz = 150;
    std::vector<gfx::Color> bna = gfx::DrawBanana(b_sz, 1, {
        .peel = gfx::PaletteIndex::BananaYellow,
        .shade = gfx::PaletteIndex::BananaShade,
        .highlight = gfx::PaletteIndex::BananaHighlight
    });
    gfx::Blit(c, bna, b_sz, b_sz, 250, 250, gfx::Transparent);

    SIXELSTATUS encode_status = sixel_encode(pixels.data(), w_image, h_image, 0, dither, output);

    return 0;
}


