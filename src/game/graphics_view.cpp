#include "../common/graphics_view.h"
#include "cpu/x86_context.h"
#include "kernel/memory.h"
#include <array>
#include <cstring>

namespace {
template<class T> bool Read(uint8_t* base, uint32_t address, T& value) {
    if (!base || !address || address > UINT32_MAX-(sizeof(T)-1)) return false;
    const auto end = (address+sizeof(T)-1)&~(mem::kPage-1);
    for (auto page=address&~(mem::kPage-1);;page+=mem::kPage) {
        if (!mem::IsCommitted(page)) return false;
        if (page==end) break;
    }
    std::memcpy(&value,base+address,sizeof(value)); return true;
}
template<class T> void Write(uint8_t* base,uint32_t address,const T& value) { std::memcpy(base+address,&value,sizeof(value)); }
thread_local bool menu = false, startup_movie = false;
thread_local uint32_t hud_stack = 0;
thread_local bool hud_corners = false;
struct Projection { uint32_t renderer = 0; std::array<float,2> original{}; };
thread_local Projection projection;
graphics_view::Fit Layout() {
    const auto& settings = app::Get(); const float aspect = app::RenderAspect();
    if (startup_movie) return settings.movie_aspect_fit ? graphics_view::FitAspect(4.f/3,aspect) : graphics_view::Fit{};
    if(!hud_stack)return graphics_view::Menu(settings,aspect);
    if(hud_corners)return graphics_view::Hud(settings,aspect);
    auto fit=graphics_view::FitAspect(std::min(aspect,16.f/9),aspect);
    fit.x*=settings.hud_scale*settings.hud_safe_area/10000.f;
    fit.y*=settings.hud_scale*settings.hud_safe_area/10000.f;
    return fit;
}
void CornerPoint(float& x,float& y,const graphics_view::Fit& fit,float cx,float cy) {
    // Replace native television overscan with an eight-pixel widescreen inset.
    if(app::RenderAspect()>4.f/3+.01f) {
        x += cx<.4f ? -32.f : cx>.6f ? 32.f : 0.f;
        y += cy<.4f ? -18.f : cy>.6f ? 18.f : 0.f;
    }
    x/=640;y/=480;
    graphics_view::HudPoint(x,y,fit,cx,cy,app::Get().hud_safe_area);
    x*=640;y*=480;
}
void Point(float& x,float& y,const graphics_view::Fit& fit) {
    x /= 640; y /= 480; fit.Point(x,y); x *= 640; y *= 480;
}
}

void MinorityGraphicsMenu(bool active, bool startup = false) { menu = active; startup_movie = startup; }

void MinorityGraphicsHudBegin(X86Context& ctx,uint8_t* base) {
    if(hud_stack)return;
    uint32_t hud=0; std::array<float,2> scale{};
    if (Read(base,0x2ef9cc,hud) && hud && hud<=UINT32_MAX-12 && Read(base,hud+4,scale) &&
        scale[0]>0 && scale[0]<=4 && scale[1]>0 && scale[1]<=4) {
        hud_stack=ctx.esp;hud_corners=true;

    }
}
void MinorityGraphicsHudCenter(X86Context&,uint8_t* base) {
    if(!hud_stack)return;
    // Native target health and auxiliary HUD follow the corner weapon/health group.
    hud_corners=false;
}
void MinorityGraphicsHudEnd(X86Context& ctx,uint8_t* base) {
    if (hud_stack==ctx.esp) {
        hud_corners=false;hud_stack=0;
    }
}

void MinorityGraphicsProjectionBegin(X86Context& ctx,uint8_t* base) {
    uint32_t renderer=0; uint8_t ortho=1; std::array<float,2> values{};
    if (projection.renderer || !Read(base,0x2d98ac,renderer) || renderer!=ctx.eax || renderer!=ctx.ebx ||
        renderer>UINT32_MAX-0x251 || !Read(base,renderer+0x250,ortho) || ortho ||
        !Read(base,renderer+0x240,values) || !std::isfinite(values[0]) || !std::isfinite(values[1]) ||
        values[0]<1 || values[0]>4 || values[1]<1 || values[1]>175) return;
    const float aspect=app::RenderAspect();
    if (std::abs(values[0]-aspect)<.0001f) return;
    projection={renderer,values};
    // Native projection AND culling planes use horizontal degrees. Preserve vertical coverage.
    const std::array<float,2> adjusted{aspect,graphics_view::HorizontalFov(values[1],values[0],aspect)};
    Write(base,renderer+0x240,adjusted);
}
void MinorityGraphicsProjectionEnd(X86Context& ctx,uint8_t* base) {
    if (projection.renderer && projection.renderer==ctx.ebx) {
        Write(base,projection.renderer+0x240,projection.original); projection={};
    }
}

void MinorityGraphicsDistortionProjection(X86Context& ctx,uint8_t* base) {
    uint32_t renderer=0; std::array<float,16> matrix{};
    if (!ctx.esi || ctx.esi>UINT32_MAX-0x194 || !Read(base,0x2d98ac,renderer) ||
        !renderer || renderer>UINT32_MAX-0x80 || !Read(base,renderer+0x40,matrix)) return;
    for(float v:matrix) if(!std::isfinite(v)) return;
    if(matrix[0]<=.01f || matrix[5]<=.01f || matrix[0]>100 || matrix[5]>100 ||
       std::abs(matrix[11]-1)>0.0001f || std::abs(matrix[15])>0.0001f ||
       std::abs(matrix[8])>0.0001f || std::abs(matrix[9])>0.0001f) return;
    std::array<float,2> slopes{};
    if(!Read(base,ctx.esi+0x18c,slopes)) return;
    // Refraction must sample the projection actually drawn, not restored camera FOV/aspect fields.
    slopes={1/matrix[0],1/matrix[5]};
    Write(base,ctx.esi+0x18c,slopes);
}

void MinorityGraphicsQuad(X86Context& ctx,uint8_t* base) {
    // 1E240D: modify the queue-owned copy, never the caller's reusable geometry.
    uint32_t caller=0;
    const bool movie=startup_movie || (Read(base,ctx.esp+0x18,caller) && caller==0x1d70bd);
    if (!hud_stack && !menu && !movie) return;
    struct Vertex {float x,y,u,v; uint32_t color;};
    std::array<Vertex,4> quad{};
    if (!Read(base,ctx.eax,quad)) return;
    for (const auto& v:quad) if (!std::isfinite(v.x) || !std::isfinite(v.y) || std::abs(v.x)>16384 || std::abs(v.y)>16384) return;
    const auto fit=movie ? (app::Get().movie_aspect_fit ? graphics_view::FitAspect(4.f/3,app::RenderAspect()) : graphics_view::Fit{}) : Layout();
    float center_x=0,center_y=0;
    for(const auto& v:quad){center_x+=v.x/(4*640.f);center_y+=v.y/(4*480.f);}
    for (auto& v:quad) {
        if(hud_corners && !movie) {
            CornerPoint(v.x,v.y,fit,center_x,center_y);
        } else Point(v.x,v.y,fit);
        if (hud_stack && !app::Get().show_hud) v.color &= 0x00ffffff;
    }
    Write(base,ctx.eax,quad);
}
void MinorityGraphicsText(X86Context& ctx,uint8_t* base) {
    if (!hud_stack && !menu && !startup_movie) return;
    // Both native font enqueue paths own the same pixel-coordinate record.
    struct Text {float x,y,z; uint32_t string,color; float sx,sy; uint32_t font; } text{};
    if (!Read(base,ctx.ebx,text) || !std::isfinite(text.x) || !std::isfinite(text.y) ||
        !std::isfinite(text.sx) || !std::isfinite(text.sy) || text.sx<=0 || text.sy<=0) return;
    const auto fit=Layout();
    if(hud_corners) {
        CornerPoint(text.x,text.y,fit,text.x/640,text.y/480);
    } else Point(text.x,text.y,fit);
    text.sx*=fit.x; text.sy*=fit.y;
    if (hud_stack && !app::Get().show_hud) text.color &= 0x00ffffff;
    Write(base,ctx.ebx,text);
}

void MinorityGraphicsHudText(X86Context& ctx,uint8_t* base) {
    if(hud_stack)MinorityGraphicsText(ctx,base);
}
