#include <sixel.h>
#include <print>
#include <cstdio>

int Write(char* data, int size, void* user) {
    return std::fwrite(data, 1, size, stdout);
}

int main(int argc, char* argv[]) {
    sixel_output_t* output {nullptr};

    SIXELSTATUS s = sixel_output_new(&output, Write, nullptr, nullptr);
    // sixel_output_set_8bit_availability(...);
    // sixel_output_set_palette_type(...);
    // sixel_output_set_encode_policy(...);
    // sixel_output_set_penetrate_multiplexer(...);


    sixel_dither_t* dither {nullptr};
    sixel_dither_new(&dither, 16, nullptr);
    // sixel_dither_set_palette(dither, palette);
    // sixel_dither_set_pixelformat(dither, SIXEL_PIXELFORMAT_PAL8);

    return 0;
}


