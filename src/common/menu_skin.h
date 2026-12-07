#pragma once
#include <algorithm>
#include <cstring>
#include <vector>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <imgui.h>
#include <imgui_internal.h>
#include "hd_menu_font.h"
#include "clean_menu_font.h"
#include "../../generated/private/menu_skin_data.h"
#include "../../generated/private/precog_title_data.h"

// Original bitmap glyphs/art share the host atlas. Rebuilds refill every custom
// rectangle before the existing renderer uploads it; no guest texture ownership.
namespace menu_skin {
inline bool hd_enabled = false;
inline std::filesystem::path active_hud_pack;
inline constexpr char kFontName[] = "Minority Report Eurostile";
inline constexpr ImWchar kArrow = 0xe000, kStrip = 0xe001, kSlider = 0xe002, kCoin = 0xe003;
inline constexpr ImWchar kEdition = 0xe004;
inline constexpr ImWchar kWeapon = 0xe010;
inline std::vector<ImU32> weapon_art[6];
inline constexpr const char* weapon_files[]={"128x128_66735503f8f358ef_14.dds","128x128_5898276a66c36bbd_15.dds","128x128_239909a75e69cbf2_15.dds","128x128_afbf791b33906e84_15.dds","128x128_fd4fb0e41c40fd4e_15.dds","128x128_cf5135e3f304edb0_14.dds"};

inline std::vector<ImU32> ReadWeaponArt(const std::filesystem::path& path) {
    std::ifstream file(path,std::ios::binary);
    uint32_t h[32]{};
    if(!file.read(reinterpret_cast<char*>(h),sizeof(h)) || h[0]!=0x20534444 || h[1]!=124 ||
       h[3]!=512 || h[4]!=512 || h[19]!=32 || h[21]!=0 || h[22]!=32 ||
       h[23]!=0xff0000 || h[24]!=0xff00 || h[25]!=0xff || h[26]!=0xff000000) return {};
    std::vector<uint8_t> bytes(512*512*4);
    if(!file.read(reinterpret_cast<char*>(bytes.data()),bytes.size()))return {};
    std::vector<ImU32> pixels(512*512);
    for(size_t i=0;i<pixels.size();++i)pixels[i]=IM_COL32(bytes[i*4+2],bytes[i*4+1],bytes[i*4],bytes[i*4+3]);
    return pixels;
}

inline std::vector<ImU32> DecodeDxt1(const uint8_t* data, int width, int height, bool opaque = false) {
    std::vector<ImU32> pixels(size_t(width) * height);
    for (int y = 0; y < height; y += 4) for (int x = 0; x < width; x += 4, data += 8) {
        const unsigned a = data[0] | unsigned(data[1]) << 8, b = data[2] | unsigned(data[3]) << 8;
        unsigned color[4][4]{};
        for (int i = 0; i < 2; ++i) {
            const unsigned v = i ? b : a;
            color[i][0] = ((v >> 11) & 31) * 255 / 31;
            color[i][1] = ((v >> 5) & 63) * 255 / 63;
            color[i][2] = (v & 31) * 255 / 31;
            color[i][3] = 255;
        }
        for (int c = 0; c < 3; ++c) {
            color[2][c] = opaque || a > b ? (2 * color[0][c] + color[1][c]) / 3 : (color[0][c] + color[1][c]) / 2;
            color[3][c] = opaque || a > b ? (color[0][c] + 2 * color[1][c]) / 3 : 0;
        }
        color[2][3] = 255; color[3][3] = opaque || a > b ? 255 : 0;
        unsigned selectors = data[4] | unsigned(data[5]) << 8 | unsigned(data[6]) << 16 | unsigned(data[7]) << 24;
        for (int i = 0; i < 16; ++i, selectors >>= 2) {
            const auto& c = color[selectors & 3];
            pixels[size_t(y + i / 4) * width + x + i % 4] = IM_COL32(c[0], c[1], c[2], c[3]);
        }
    }
    return pixels;
}

inline std::vector<ImU32> DecodeWeapon(const uint8_t* data, int format) {
    std::vector<ImU32> pixels(128*128);
    for(int y=0;y<128;y+=4)for(int x=0;x<128;x+=4,data+=16) {
        auto color=DecodeDxt1(data+8,4,4,true);
        unsigned alpha[8]{data[0],data[1],0,0,0,0,0,255};
        uint64_t bits=0;std::memcpy(&bits,data+(format==15?2:0),format==15?6:8);
        if(format==15) {
            const unsigned n=alpha[0]>alpha[1]?7:5;
            for(unsigned i=1;i<n;++i)alpha[i+1]=((n-i)*alpha[0]+i*alpha[1])/n;
        }
        for(unsigned i=0;i<16;++i) {
            const unsigned a=format==14?unsigned((bits>>(i*4))&15)*17:alpha[(bits>>(i*3))&7];
            pixels[(y+i/4)*128+x+i%4]=(color[i]&~IM_COL32_A_MASK)|(a<<IM_COL32_A_SHIFT);
        }
    }
    return pixels;
}

inline bool IsFont(const ImFont* font) {
    return font && font->ConfigData && std::strcmp(font->ConfigData->Name, kFontName) == 0;
}

inline bool Build(ImFontAtlas* atlas) {
    atlas->TexDesiredWidth = std::max(atlas->TexDesiredWidth, 4096);
    if (!ImFontAtlasGetBuilderForStbTruetype()->FontBuilder_Build(atlas)) return false;
    unsigned char* rgba = nullptr;
    atlas->GetTexDataAsRGBA32(&rgba, nullptr, nullptr);
    auto font = DecodeDxt1(data::font_dxt1, data::font_width, data::font_height);
    if (hd_enabled) {
        auto high = menu_clean::Pixels();
        font.resize(high.size()/4); std::memcpy(font.data(),high.data(),high.size());
    }
    const auto arrow = DecodeDxt1(data::arrow_dxt1, data::arrow_width, data::arrow_height);
    const auto strip = DecodeDxt1(data::strip_dxt1, data::strip_width, data::strip_height);
    const auto slider = DecodeDxt1(data::slider_dxt1, data::slider_width, data::slider_height);
    const auto coin = DecodeDxt1(data::coin_dxt1, data::coin_width, data::coin_height);
    const std::vector<ImU32> weapons[]={DecodeWeapon(data::sgun_dxt,data::sgun_format),DecodeWeapon(data::pcrf_dxt,data::pcrf_format),DecodeWeapon(data::mach_dxt,data::mach_format),DecodeWeapon(data::smfl_dxt,data::smfl_format),DecodeWeapon(data::gren_dxt,data::gren_format),DecodeWeapon(data::hbat_dxt,data::hbat_format)};
    std::vector<ImU32> subtitle;
    subtitle.reserve(size_t(edition::width)*edition::height);
    for(const auto& run : edition::runs)
        subtitle.insert(subtitle.end(),run.count,IM_COL32(run.r,run.g,run.b,run.a));
    for (const auto& rect : atlas->CustomRects) {
        if (!IsFont(rect.Font)) continue;
        const ImU32* source = nullptr; int pitch = 0, height = 0, sx = 0, sy = 0;
        if (rect.GlyphID >= 31 && rect.GlyphID <= 126) {
            const auto& glyph = data::glyphs[rect.GlyphID - 31];
            const int factor = hd_enabled ? menu_clean::scale : 1;
            pitch = data::font_width*factor; height = data::font_height*factor; source = font.data(); sx = glyph.x*factor; sy = glyph.y*factor;
        } else if (rect.GlyphID == kArrow) { source = arrow.data(); pitch = data::arrow_width; height = data::arrow_height; }
        else if (rect.GlyphID == kStrip) { source = strip.data(); pitch = data::strip_width; height = data::strip_height; }
        else if (rect.GlyphID == kSlider) { source = slider.data(); pitch = data::slider_width; height = data::slider_height; }
        else if (rect.GlyphID == kCoin) { source = coin.data(); pitch = data::coin_width; height = data::coin_height; }
        else if (rect.GlyphID == kEdition) { source = subtitle.data(); pitch = edition::width; height = edition::height; }
        else if (rect.GlyphID >= kWeapon && rect.GlyphID < kWeapon+6) {
            const auto i=rect.GlyphID-kWeapon;
            source=weapon_art[i].empty()?weapons[i].data():weapon_art[i].data();pitch=height=weapon_art[i].empty()?128:512;
        }
        if (!source || !rect.IsPacked()) continue;
        for (int y = 0; y < rect.Height; ++y) for (int x = 0; x < rect.Width; ++x) {
            const bool guard = x == 0 || y == 0 || x == rect.Width - 1 || y == rect.Height - 1;
            const auto pixel = !guard && sx + x - 1 < pitch && sy + y - 1 < height ? source[(sy + y - 1) * pitch + sx + x - 1] : 0;
            const size_t target = size_t(rect.Y + y) * atlas->TexWidth + rect.X + x;
            atlas->TexPixelsRGBA32[target] = pixel;
            atlas->TexPixelsAlpha8[target] = uint8_t(pixel >> IM_COL32_A_SHIFT);
        }
        // Custom rectangles have no automatic padding; keep linear sampling inside our transparent guard.
        auto* glyph = const_cast<ImFontGlyph*>(rect.Font->FindGlyphNoFallback(ImWchar(rect.GlyphID)));
        glyph->X1 -= 2; glyph->Y1 -= 2;
        if (hd_enabled && rect.GlyphID >= 31 && rect.GlyphID <= 126) {
            const auto& original = data::glyphs[rect.GlyphID - 31];
            glyph->X1 = glyph->X0 + original.width; glyph->Y1 = glyph->Y0 + original.height;
        }
        glyph->U0 = (rect.X + 1) * atlas->TexUvScale.x; glyph->V0 = (rect.Y + 1) * atlas->TexUvScale.y;
        glyph->U1 = (rect.X + rect.Width - 1) * atlas->TexUvScale.x;
        glyph->V1 = (rect.Y + rect.Height - 1) * atlas->TexUvScale.y;
    }
    for (auto* font : atlas->Fonts) if (IsFont(font)) { font->Ascent = 17; font->Descent = -4; }
    atlas->TexPixelsUseColors = true;
    return true;
}

// Call before the first atlas upload (pc::Window), keeping the normal font first.
inline ImFont* Initialize(ImFontAtlas* atlas, bool hd = false, const std::filesystem::path& hud_pack = {}) {
    for (const auto& config : atlas->ConfigData)
        if (std::strcmp(config.Name, kFontName) == 0) return config.DstFont;
    hd_enabled = hd;
    active_hud_pack = hud_pack;
    for(unsigned i=0;i<6;++i)weapon_art[i]=hud_pack.empty()?std::vector<ImU32>{}:ReadWeaponArt(hud_pack/weapon_files[i]);
    if (atlas->Fonts.empty()) atlas->AddFontDefault();
    static constexpr ImWchar ranges[] = {32, 32, 0};
    ImFontConfig config;
    config.SizePixels = 21; config.GlyphRanges = ranges;
    static_assert(sizeof(kFontName) <= sizeof(config.Name));
    std::memcpy(config.Name, kFontName, sizeof(kFontName));
    auto* font = atlas->AddFontDefault(&config);
    font->FallbackChar = '?';
    for (const auto& glyph : data::glyphs)
        atlas->AddCustomRectFontGlyph(font, ImWchar(glyph.code), glyph.width * (hd ? menu_clean::scale : 1) + 2, glyph.height * (hd ? menu_clean::scale : 1) + 2,
                                    float(glyph.advance), ImVec2(float(glyph.offset_x), float(glyph.offset_y)));
    atlas->AddCustomRectFontGlyph(font, kArrow, data::arrow_width + 2, data::arrow_height + 2, float(data::arrow_width));
    atlas->AddCustomRectFontGlyph(font, kStrip, data::strip_width + 2, data::strip_height + 2, float(data::strip_width));
    atlas->AddCustomRectFontGlyph(font, kSlider, data::slider_width + 2, data::slider_height + 2, float(data::slider_width));
    atlas->AddCustomRectFontGlyph(font, kCoin, data::coin_width + 2, data::coin_height + 2, float(data::coin_width));
    atlas->AddCustomRectFontGlyph(font, kEdition, edition::width + 2, edition::height + 2, float(edition::width));
    for(int i=0;i<6;++i){const int size=weapon_art[i].empty()?128:512;atlas->AddCustomRectFontGlyph(font,ImWchar(kWeapon+i),size+2,size+2,128);}
    static const ImFontBuilderIO builder{Build};
    atlas->FontBuilderIO = &builder;
    return font;
}

// Rebuild only between ImGui frames; the renderer flushes before replacing its GPU atlas.
inline bool Refresh(ImFontAtlas* atlas, bool hd, const std::filesystem::path& hud_pack) {
    if (hd_enabled == hd && active_hud_pack == hud_pack) return false;
    hd_enabled = hd; active_hud_pack = hud_pack;
    for (unsigned i=0;i<6;++i) weapon_art[i]=hud_pack.empty()?std::vector<ImU32>{}:ReadWeaponArt(hud_pack/weapon_files[i]);
    for (auto& rect : atlas->CustomRects) {
        if (!IsFont(rect.Font)) continue;
        if (rect.GlyphID>=31 && rect.GlyphID<=126) {
            const auto& glyph=data::glyphs[rect.GlyphID-31];
            rect.Width=glyph.width*(hd?menu_clean::scale:1)+2;
            rect.Height=glyph.height*(hd?menu_clean::scale:1)+2;
        } else if (rect.GlyphID>=kWeapon && rect.GlyphID<kWeapon+6) {
            rect.Width=rect.Height=(weapon_art[rect.GlyphID-kWeapon].empty()?128:512)+2;
        }
    }
    atlas->ClearTexData();
    if (!atlas->Build()) throw std::runtime_error("Menu atlas rebuild failed");
    return true;
}

// Draw an original icon at explicit screen bounds, independent of font size.
inline void Art(ImDrawList* draw, ImFont* font, ImWchar code, ImVec2 min, ImVec2 max, ImU32 color = IM_COL32_WHITE) {
    if (!font) return;
    const auto* glyph = font->FindGlyphNoFallback(code);
    if (glyph) draw->AddImage(font->ContainerAtlas->TexID, min, max, ImVec2(glyph->U0, glyph->V0), ImVec2(glyph->U1, glyph->V1), color);
}

// Screen position is the visible tip/hotspot. Geometry is independent of OS cursor state.
inline void DrawCursor(ImDrawList* draw, ImVec2 position, float scale, bool pressed = false) {
    scale = std::clamp(scale, 0.5f, 4.0f);
    const auto flags = draw->Flags;
    // Avoid an acute antialiasing miter extending the visible tip past its hotspot.
    draw->Flags &= ~ImDrawListFlags_AntiAliasedFill;
    auto point = [&](float x, float y) { return ImVec2(position.x + x * scale, position.y + y * scale); };
    const auto outline = IM_COL32(5, 13, 23, 255);
    const auto white = pressed ? IM_COL32(255, 226, 34, 255) : IM_COL32(245, 250, 255, 255);
    const auto blue = pressed ? IM_COL32(214, 174, 12, 255) : IM_COL32(126, 175, 204, 255);
    const ImVec2 stem[] = {point(6, 14), point(10, 13), point(17, 27), point(12, 30)};
    draw->AddConvexPolyFilled(stem, 4, outline);
    const ImVec2 inner_stem[] = {point(7, 15), point(10, 15), point(15, 27), point(12.5f, 28)};
    draw->AddConvexPolyFilled(inner_stem, 4, blue);
    draw->AddTriangleFilled(point(0, 0), point(2, 25), point(10, 16), outline);
    draw->AddTriangleFilled(point(0, 0), point(10, 16), point(22, 16), outline);
    draw->AddTriangleFilled(point(2, 4), point(3.2f, 21), point(9, 14.5f), white);
    draw->AddTriangleFilled(point(2, 4), point(9, 14.5f), point(17, 14.5f), blue);
    draw->Flags = flags;
}
}
