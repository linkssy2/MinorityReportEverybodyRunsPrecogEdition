#pragma once
#include <vector>
#include "../../generated/private/clean_menu_font_data.h"

namespace menu_clean {
inline std::vector<uint8_t> Pixels() {
    std::vector<uint8_t> pixels;
    pixels.reserve(size_t(width)*height*4);
    for (const auto& r : runs)
        for (uint32_t i=0;i<r.count;++i) {
            pixels.push_back(r.r);pixels.push_back(r.g);
            pixels.push_back(r.b);pixels.push_back(r.a);
        }
    return pixels;
}
}
