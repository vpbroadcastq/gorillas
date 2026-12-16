#include <sixel.h>
#include <print>
#include <cstdio>
#include <vector>
#include <cstdint>
#include <random>
#include <limits>
#include "blah.h"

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


    sixel_dither_t* dither = sixel_dither_get(SIXEL_BUILTIN_XTERM256);
    sixel_dither_set_pixelformat(dither, SIXEL_PIXELFORMAT_PAL8);

    int w_image = 1000;
    int h_image = 1000;
    std::vector<uint8_t> pixels {};
    pixels.resize(w_image*h_image);
    {
        std::random_device rd {};
        std::mt19937 re(rd());
        uint8_t min = std::numeric_limits<uint8_t>::min();
        uint8_t max = std::numeric_limits<uint8_t>::max();
        std::uniform_int_distribution<uint8_t> rdist(min,max);
        for (size_t i=0; i<pixels.size(); ++i) {
            pixels[i] = static_cast<uint8_t>(i*rdist(re));
        }
    }
    
    gfx::Canvas c(pixels,w_image,h_image);
    int g_wh = 150;
    std::vector<gfx::Color> g = gfx::DrawGorilla(g_wh);
    gfx::Blit(c, g, g_wh, g_wh, 50, 50, 255); 

    int b_w = 100;
    int b_h = 200;
    std::vector<gfx::Color> b = gfx::DrawBuilding(b_w, b_h);
    gfx::Blit(c, b, b_w, b_h, 250, 100, 255); 

    int b_sz = 150;
    std::vector<gfx::Color> bna = gfx::DrawBanana(b_sz, 1);
    gfx::Blit(c, bna, b_sz, b_sz, 250, 250, 255);

    SIXELSTATUS encode_status = sixel_encode(pixels.data(), w_image, h_image, 0, dither, output);

    return 0;
}


