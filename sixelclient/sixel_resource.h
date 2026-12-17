#pragma once
#include <sixel.h>
#include <vector>
#include <algorithm>
#include <span>
#include "gfx.h"


int Write(char* data, int size, void* user);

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
        if (s != SIXEL_OK) {
            return;
        }

        // Dither and palette.  Get crap off of the xterm dither
        // TODO:  This sholud probably move out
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

    ~sixel_resource() {
        if (!ready_) {
            return;
        }
        sixel_dither_unref(dither_);
        sixel_output_destroy(out_);
    }
};








