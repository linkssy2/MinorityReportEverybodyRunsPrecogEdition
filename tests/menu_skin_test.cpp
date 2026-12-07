#include "common/menu_skin.h"
#include "common/input_symbols.h"
#include <fstream>
#include <iostream>
#include <stdexcept>
#define CHECK(x) do { if (!(x)) throw std::runtime_error(#x); } while (0)

int main() try {
    {
        const auto dir=std::filesystem::path("analysis/native-menu-assets/hd-weapon-fixture");
        std::filesystem::create_directories(dir);
        uint32_t h[32]{};h[0]=0x20534444;h[1]=124;h[3]=h[4]=512;h[19]=32;h[22]=32;
        h[23]=0xff0000;h[24]=0xff00;h[25]=0xff;h[26]=0xff000000;
        std::vector<uint32_t> pixels(512*512,0x80402010);
        {std::ofstream f(dir/menu_skin::weapon_files[0],std::ios::binary);f.write(reinterpret_cast<char*>(h),128);f.write(reinterpret_cast<char*>(pixels.data()),pixels.size()*4);}
        CHECK(menu_skin::ReadWeaponArt(dir/"missing.dds").empty());
        {std::ofstream f(dir/"short.dds",std::ios::binary);f.write(reinterpret_cast<char*>(h),128);}
        CHECK(menu_skin::ReadWeaponArt(dir/"short.dds").empty());
        auto* context=ImGui::CreateContext();auto* atlas=ImGui::GetIO().Fonts;
        auto* font=menu_skin::Initialize(atlas,false,dir);CHECK(atlas->Build());
        for(const auto& r:atlas->CustomRects)if(r.Font==font&&r.GlyphID>=menu_skin::kWeapon&&r.GlyphID<menu_skin::kWeapon+6){
            CHECK(r.Width==(r.GlyphID==menu_skin::kWeapon?514:130));
            if(r.GlyphID==menu_skin::kWeapon){
                CHECK(atlas->TexPixelsRGBA32[(r.Y+1)*atlas->TexWidth+r.X+1]==IM_COL32(64,32,16,128));
                CHECK(atlas->TexPixelsRGBA32[r.Y*atlas->TexWidth+r.X]==0);
            }
        }
        CHECK(atlas->Build());ImGui::DestroyContext(context);
        std::cout<<"PASS: HD weapon DDS, BGRA conversion, transparent guard, rebuild and missing/truncated fallback.\n";
    }
    for (int pass = 0; pass < 2; ++pass) {
        auto* context = ImGui::CreateContext();
        auto* atlas = ImGui::GetIO().Fonts;
        auto* font = menu_skin::Initialize(atlas);
        CHECK(font && atlas->Fonts.Size == 2 && atlas->Fonts[0] != font);
        CHECK(menu_skin::Initialize(atlas) == font && atlas->Fonts.Size == 2);
        CHECK(atlas->Build());
        CHECK(font->FontSize == 21 && font->Ascent == 17 && font->Descent == -4);
        const auto decoded = menu_skin::DecodeDxt1(menu_skin::data::font_dxt1, 256, 256);
        unsigned checked = 0, opaque = 0;
        for (const auto& rect : atlas->CustomRects) {
            if (rect.Font != font || rect.GlyphID < 31 || rect.GlyphID > 126) continue;
            ++checked;
            const auto& src = menu_skin::data::glyphs[rect.GlyphID - 31];
            const auto* glyph = font->FindGlyphNoFallback(ImWchar(rect.GlyphID));
            CHECK(glyph && glyph->Codepoint == rect.GlyphID && glyph->AdvanceX == src.advance);
            CHECK(glyph->X0 == src.offset_x && glyph->Y0 == src.offset_y);
            CHECK(glyph->X1 - glyph->X0 == src.width && glyph->Y1 - glyph->Y0 == src.height);
            CHECK(rect.Width == src.width + 2 && rect.Height == src.height + 2);
            CHECK(glyph->U0 * atlas->TexWidth == rect.X + 1 && glyph->V0 * atlas->TexHeight == rect.Y + 1);
            CHECK(glyph->U1 * atlas->TexWidth == rect.X + 1 + src.width && glyph->V1 * atlas->TexHeight == rect.Y + 1 + src.height);
            for (int y = 0; y < rect.Height; ++y) for (int x = 0; x < rect.Width; ++x) {
                const bool guard = x == 0 || y == 0 || x == rect.Width - 1 || y == rect.Height - 1;
                const int sx = src.x + x - 1, sy = src.y + y - 1;
                const auto expected = !guard && sx < 256 && sy < 256 ? decoded[sy * 256 + sx] : 0;
                const auto at = (rect.Y + y) * atlas->TexWidth + rect.X + x;
                CHECK(atlas->TexPixelsRGBA32[at] == expected);
                CHECK(atlas->TexPixelsAlpha8[at] == uint8_t(expected >> IM_COL32_A_SHIFT));
                opaque += (expected >> IM_COL32_A_SHIFT) != 0;
            }
        }
        CHECK(checked == 96 && opaque > 1000 && atlas->TexPixelsUseColors);
        unsigned art_checked = 0;
        for (const auto& rect : atlas->CustomRects) {
            if (rect.Font != font || rect.GlyphID < menu_skin::kArrow || rect.GlyphID > menu_skin::kCoin) continue;
            ++art_checked;
            const auto* glyph = font->FindGlyphNoFallback(ImWchar(rect.GlyphID));
            CHECK(glyph && glyph->X1 - glyph->X0 == rect.Width - 2 && glyph->Y1 - glyph->Y0 == rect.Height - 2);
            CHECK(glyph->U0 * atlas->TexWidth == rect.X + 1 && glyph->V0 * atlas->TexHeight == rect.Y + 1);
            CHECK(glyph->U1 * atlas->TexWidth == rect.X + rect.Width - 1 && glyph->V1 * atlas->TexHeight == rect.Y + rect.Height - 1);
            for (int y = 0; y < rect.Height; ++y) for (int x = 0; x < rect.Width; ++x)
                if (x == 0 || y == 0 || x == rect.Width - 1 || y == rect.Height - 1) {
                    const auto at = (rect.Y + y) * atlas->TexWidth + rect.X + x;
                    CHECK(atlas->TexPixelsRGBA32[at] == 0 && atlas->TexPixelsAlpha8[at] == 0);
                }
        }
        CHECK(art_checked == 4);
        unsigned weapons=0;
        for(const auto& rect:atlas->CustomRects) {
            if(rect.Font!=font || rect.GlyphID<menu_skin::kWeapon || rect.GlyphID>=menu_skin::kWeapon+6)continue;
            ++weapons;unsigned visible=0,colored=0;
            for(int y=1;y<129;++y)for(int x=1;x<129;++x) {
                const auto pixel=atlas->TexPixelsRGBA32[(rect.Y+y)*atlas->TexWidth+rect.X+x];
                if(pixel>>IM_COL32_A_SHIFT) {++visible;colored+=((pixel>>IM_COL32_R_SHIFT)&255)!=((pixel>>IM_COL32_B_SHIFT)&255);}
            }
            CHECK(visible>100 && colored>20);
        }
        CHECK(weapons==6);
        std::vector<ImU32> before(atlas->TexPixelsRGBA32, atlas->TexPixelsRGBA32 + size_t(atlas->TexWidth) * atlas->TexHeight);
        unsigned char* uploaded=nullptr;atlas->GetTexDataAsRGBA32(&uploaded,nullptr,nullptr);
        CHECK(uploaded==reinterpret_cast<unsigned char*>(atlas->TexPixelsRGBA32));
        CHECK(std::equal(before.begin(),before.end(),reinterpret_cast<ImU32*>(uploaded)));
        CHECK(atlas->Build());
        CHECK(before.size() == size_t(atlas->TexWidth) * atlas->TexHeight);
        CHECK(std::equal(before.begin(), before.end(), atlas->TexPixelsRGBA32));
        CHECK(menu_skin::Initialize(atlas) == font && atlas->Fonts.Size == 2);
        ImGui::GetIO().DisplaySize = ImVec2(640, 480);
        ImGui::GetIO().DeltaTime = 1.0f / 60.0f;
        ImGui::NewFrame();
        auto* draw = ImGui::GetBackgroundDrawList();
        menu_skin::DrawCursor(draw, ImVec2(100, 100), 2.0f, false);
        const int regular = draw->VtxBuffer.Size;
        CHECK(regular == 20);
        menu_skin::DrawCursor(draw, ImVec2(200, 200), 1.0f, true);
        bool white = false, yellow = false;
        for (const auto& vertex : draw->VtxBuffer) {
            CHECK(vertex.pos.x >= 98 && vertex.pos.x < 224 && vertex.pos.y >= 98 && vertex.pos.y < 232);
            white |= vertex.col == IM_COL32(245, 250, 255, 255);
            yellow |= vertex.col == IM_COL32(255, 226, 34, 255);
        }
        CHECK(white && yellow && draw->VtxBuffer.Size > regular);
        for(const char* label:{"LMB","RMB","MMB","M4","M5","Wheel up","Wheel down","Space","Enter","Left","Right","Up","Down","E","Ctrl","Esc"}) {
            const int first=draw->VtxBuffer.Size;
            menu_skin::InputSymbol(draw,font,label,{300,100},{350,132});
            CHECK(draw->VtxBuffer.Size>first);
            for(int v=first;v<draw->VtxBuffer.Size;++v) {
                const auto p=draw->VtxBuffer[v].pos;CHECK(p.x>=299&&p.x<=351&&p.y>=99&&p.y<=133);
            }
        }
        ImGui::Render();
        if (!pass) {
            std::ofstream out("analysis/native-menu-assets/font-decoded.rgba", std::ios::binary);
            out.write(reinterpret_cast<const char*>(decoded.data()), decoded.size() * sizeof(ImU32));
            const auto arrow = menu_skin::DecodeDxt1(menu_skin::data::arrow_dxt1, 64, 64);
            std::ofstream icon("analysis/native-menu-assets/arrow-decoded.rgba", std::ios::binary);
            icon.write(reinterpret_cast<const char*>(arrow.data()), arrow.size() * sizeof(ImU32));
            const auto coin = menu_skin::DecodeDxt1(menu_skin::data::coin_dxt1, 64, 64);
            std::ofstream badge("analysis/native-menu-assets/coin-decoded.rgba", std::ios::binary);
            badge.write(reinterpret_cast<const char*>(coin.data()), coin.size() * sizeof(ImU32));
        }
        ImGui::DestroyContext(context);
    }
    {
        auto* context=ImGui::CreateContext();auto* atlas=ImGui::GetIO().Fonts;
        auto* font=menu_skin::Initialize(atlas,true);CHECK(atlas->Build());
        unsigned smooth=0;
        for(const auto& r:atlas->CustomRects) {
            if(r.Font!=font||r.GlyphID<31||r.GlyphID>126)continue;
            const auto& g=menu_skin::data::glyphs[r.GlyphID-31];
            const auto* glyph=font->FindGlyphNoFallback(r.GlyphID);
            CHECK(glyph->AdvanceX==g.advance && glyph->X1-glyph->X0==g.width && glyph->Y1-glyph->Y0==g.height);
            CHECK(r.Width==g.width*menu_clean::scale+2 && r.Height==g.height*menu_clean::scale+2);
            for(unsigned y=0;y<r.Height;++y)for(unsigned x=0;x<r.Width;++x){
                const auto a=atlas->TexPixelsAlpha8[(r.Y+y)*atlas->TexWidth+r.X+x];
                if(!x||!y||x+1==r.Width||y+1==r.Height)CHECK(a==0);
                else smooth+=a>0&&a<255;
            }
        }
        CHECK(smooth>100);CHECK(atlas->Build());
        for (bool hd : {false,true,false,true}) {
            CHECK(menu_skin::Refresh(atlas,hd,{}));
            CHECK(!menu_skin::Refresh(atlas,hd,{}));
            for (const auto& r:atlas->CustomRects) if(r.Font==font && r.GlyphID>=31 && r.GlyphID<=126) {
                const auto& g=menu_skin::data::glyphs[r.GlyphID-31];
                const auto* glyph=font->FindGlyphNoFallback(r.GlyphID);
                CHECK(r.Width==g.width*(hd?menu_clean::scale:1)+2);
                CHECK(glyph->AdvanceX==g.advance && glyph->X1-glyph->X0==g.width);
            }
        }
        ImGui::DestroyContext(context);
        std::cout<<"PASS: clean HD glyphs preserve metrics, transparent padding and rebuilds.\n";
    }
    // Known transparent/opaque blocks exercise both BC1 interpolation branches.
    const uint8_t transparent[] = {0,0,255,255,255,255,255,255};
    for (auto pixel : menu_skin::DecodeDxt1(transparent, 4, 4)) CHECK(pixel == 0);
    const uint8_t red[] = {0,248,0,0,0,0,0,0};
    for (auto pixel : menu_skin::DecodeDxt1(red, 4, 4)) CHECK(pixel == IM_COL32(255,0,0,255));
    std::vector<uint8_t> block(16384,0);
    block[0]=0xff;block[1]=0xff;block[8]=0;block[9]=248;
    auto pixels=menu_skin::DecodeWeapon(block.data(),14);
    CHECK(pixels[0]==IM_COL32(255,0,0,255) && pixels[128]==IM_COL32(255,0,0,0));
    block[0]=255;block[1]=0;block[2]=2;
    pixels=menu_skin::DecodeWeapon(block.data(),15);CHECK(pixels[0]==IM_COL32(255,0,0,218));
    block[0]=0;block[1]=255;block[2]=6;
    CHECK(menu_skin::DecodeWeapon(block.data(),15)[0]==IM_COL32(255,0,0,0));
    block[2]=7;CHECK(menu_skin::DecodeWeapon(block.data(),15)[0]==IM_COL32(255,0,0,255));
    {
        ImGui::CreateContext();
        auto* atlas=ImGui::GetIO().Fonts;
        auto* font=menu_skin::Initialize(atlas,true);
        CHECK(atlas->Build());
        const auto pixels=menu_clean::Pixels();
        CHECK(pixels.size()==size_t(menu_clean::width)*menu_clean::height*4);
        unsigned count=0;
        for(const auto& rect:atlas->CustomRects) {
            if(rect.Font!=font || rect.GlyphID<31 || rect.GlyphID>126)continue;
            ++count;
            const auto& g=menu_skin::data::glyphs[rect.GlyphID-31];
            const auto* glyph=font->FindGlyphNoFallback(ImWchar(rect.GlyphID));
            CHECK(glyph->AdvanceX==g.advance && glyph->X0==g.offset_x && glyph->Y0==g.offset_y);
            CHECK(glyph->X1-glyph->X0==g.width && glyph->Y1-glyph->Y0==g.height);
            CHECK(rect.Width==g.width*menu_clean::scale+2 && rect.Height==g.height*menu_clean::scale+2);
            for(int y=0;y<rect.Height;++y)for(int x=0;x<rect.Width;++x) {
                int sx=g.x*menu_clean::scale+x-1,sy=g.y*menu_clean::scale+y-1;
                ImU32 expected=0;
                if(x>0 && y>0 && x<rect.Width-1 && y<rect.Height-1 && sx<menu_clean::width && sy<menu_clean::height) {
                    const auto* p=&pixels[(size_t(sy)*menu_clean::width+sx)*4];
                    expected=IM_COL32(p[0],p[1],p[2],p[3]);
                }
                CHECK(atlas->TexPixelsRGBA32[(rect.Y+y)*atlas->TexWidth+rect.X+x]==expected);
            }
        }
        CHECK(count==96);
        ImGui::DestroyContext();
    }
    std::cout << "PASS: original glyphs retained in standard mode; clean HD pixels shared with native atlas; all96 metrics/UV cells/guards preserved; art, rebuild, cursor and BC1 branches.\n";
} catch (const std::exception& error) {
    std::cerr << "FAIL: " << error.what() << '\n';
    return 1;
}
