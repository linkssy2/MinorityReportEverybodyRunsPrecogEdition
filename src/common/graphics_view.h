#pragma once
#include "app/app.h"
#include <algorithm>
#include <cmath>

namespace graphics_view {
struct Fit {
    float x = 1, y = 1;
    void Point(float& px, float& py) const { px = .5f + (px-.5f)*x; py = .5f + (py-.5f)*y; }
    void Inverse(float& px, float& py) const { px = .5f + (px-.5f)/x; py = .5f + (py-.5f)/y; }
};
inline Fit FitAspect(float content, float output) {
    return {std::min(1.f, content/output), std::min(1.f, output/content)};
}
inline Fit Menu(const app::Settings& s, float aspect) {
    return FitAspect(s.menu_aspect == 0 ? 4.f/3 : s.menu_aspect == 1 ? std::min(aspect,16.f/9) : aspect, aspect);
}
inline Fit Hud(const app::Settings& s, float aspect) {
    auto fit = FitAspect(4.f/3, aspect);
    const float scale = s.hud_scale / 100.f;
    fit.x *= scale; fit.y *= scale;
    return fit;
}
inline void HudPoint(float& x,float& y,const Fit& fit,float center_x,float center_y,float safe_area=100) {
    const float ax=center_x<.4f?0.f:center_x>.6f?1.f:.5f;
    const float ay=center_y<.4f?0.f:center_y>.6f?1.f:.5f;
    x=ax+(x-ax)*fit.x;y=ay+(y-ay)*fit.y;
    x=.5f+(x-.5f)*safe_area/100; y=.5f+(y-.5f)*safe_area/100;
}
inline float HorizontalFov(float degrees, float old_aspect, float new_aspect) {
    constexpr double radians = 3.14159265358979323846 / 180;
    return float(2 * std::atan(std::tan(degrees*radians*.5) * new_aspect/old_aspect) / radians);
}
}
