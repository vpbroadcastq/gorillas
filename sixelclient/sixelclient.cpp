#include <sixel.h>
#include <print>
#include <cstdio>
#include <algorithm>
#include <array>
#include <vector>
#include <cstdint>
#include <random>
#include <sys/ioctl.h>
#include <unistd.h>
#include "gfx.h"

int Write(char* data, int size, void* user) {
    return std::fwrite(data, 1, size, stdout);
    //return 0;
}

class sixel_resource {
    std::vector<uint8_t> palette_ {};
    sixel_output_t* out_ {};
    sixel_dither_t* dither_ {};
    int w_ {};
    int h_ {};
    bool ready_ {false};

public:
    // SIXEL_BUILTIN_XTERM256
    // TODO:  palette_idx are wrt the xterm256 palette
    sixel_resource(int dither, std::span<const uint8_t> palette_idx, int w, int h) : w_(w), h_(h) {
        // Note the write callback
        // Arg 3 is "user data" (the voi* that is passed to the callback)
        // Arg 4 is an allocator
        SIXELSTATUS s = sixel_output_new(&out_, Write, nullptr, nullptr);
        // TODO:  Handle error

        // Dither and palette.  Get crap off of the xterm dither
        // TODO:  This shoud probably move out
        sixel_dither_t* xterm_dither = sixel_dither_get(dither);
        unsigned char* xtermPalette = sixel_dither_get_palette(xterm_dither);
        // Copy into palette_
        size_t num_colors = palette_idx.size();
        palette_.resize(num_colors*3);
        for (int i = 0; i < num_colors; ++i) {
            std::copy_n(xtermPalette+palette_idx[i]*3, 3, palette_.data()+i*3);
        }

        sixel_dither_new(&dither_, palette_idx.size(), nullptr);
        sixel_dither_set_palette(dither_, palette_.data());
        sixel_dither_set_pixelformat(dither_, SIXEL_PIXELFORMAT_PAL8);
        sixel_dither_unref(xterm_dither);

        ready_ = true;
    }

    bool encode(std::span<gfx::Color> pixels) {
        if (!ready_) {
            return false;
        }

        // The 0 is "depth"
        SIXELSTATUS encode_status = sixel_encode(pixels.data(), w_, h_, 0, dither_, out_);
        return encode_status == SIXEL_OK;
    }
};


int main(int argc, char* argv[]) {
    winsize ws{};
    int result = ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws);
    std::println("Columns:      {}", ws.ws_col);
    std::println("Rows:         {}", ws.ws_row);
    std::println("Pixel width:  {}", ws.ws_xpixel);
    std::println("Pixel height: {}", ws.ws_ypixel);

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

    sixel_resource sxl(SIXEL_BUILTIN_XTERM256, indices, ws.ws_xpixel, ws.ws_ypixel);

    int w_image = 2538;
    int h_image = 1276;
    gfx::Canvas c(w_image,h_image);
    {
        std::random_device rd {};
        std::mt19937 re(rd());
        std::uniform_int_distribution<unsigned int> rdist(0, indices.size()-1);
        for (size_t i=0; i<c.NumPixels(); ++i) {
            c.SetPixel(i, static_cast<uint8_t>(rdist(re)));
        }
    }
    
    int g_wh = 150;
    std::vector<gfx::Color> g = gfx::DrawGorilla(g_wh, {
        .fur = gfx::PaletteIndex::GorillaFur,
        .ink = gfx::PaletteIndex::Black
    });
    c.Blit(g, g_wh, g_wh, 50, 200, gfx::Transparent);

    int b_w = 200;
    int b_h = 400;
    std::vector<gfx::Color> b = gfx::DrawBuilding(b_w, b_h, {
        .wall = gfx::PaletteIndex::BuildingGray,
        .edge = gfx::PaletteIndex::BuildingEdge,
        .lit = gfx::PaletteIndex::WindowLit,
        .dark = gfx::PaletteIndex::WindowDark
    });
    c.Blit(b, b_w, b_h, 250, 100, gfx::Transparent);

    int b_sz = 50;
    std::vector<gfx::Color> bna = gfx::DrawBanana(b_sz, 1, {
        .peel = gfx::PaletteIndex::BananaYellow,
        .shade = gfx::PaletteIndex::BananaShade,
        .highlight = gfx::PaletteIndex::BananaHighlight
    });
    c.Blit(bna, b_sz, b_sz, 450, 400, gfx::Transparent);

    sxl.encode(c.GetAll());

    return 0;
}


