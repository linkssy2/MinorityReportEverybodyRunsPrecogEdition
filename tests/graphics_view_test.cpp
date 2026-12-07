#include "../src/game/graphics_view.cpp"
#include <cstdio>
#include <cstdlib>
#include <vector>
#define CHECK(x) do {if(!(x)){std::fprintf(stderr,"line %d: %s\n",__LINE__,#x);std::exit(1);}}while(0)
namespace app {Settings& Get(){static Settings s;return s;} float RenderAspect(){return 21.f/9;}}
namespace mem {bool IsCommitted(uint32_t p){return p>=0x1000&&p<0x400000;}}
std::vector<uint8_t> memory(0x400000);
template<class T>void W(uint32_t a,T v){std::memcpy(memory.data()+a,&v,sizeof(v));}
template<class T>T R(uint32_t a){T v;std::memcpy(&v,memory.data()+a,sizeof(v));return v;}
bool Near(float a,float b){return std::abs(a-b)<.0001f;}
int main(){
    for(float aspect:{4.f/3,16.f/9,16.f/10,21.f/9,32.f/9}) {
        for(unsigned layout=0;layout<3;++layout){app::Get().menu_aspect=layout;auto fit=graphics_view::Menu(app::Get(),aspect);
            for(auto p:std::array<std::array<float,2>,3>{{{0,0},{.33f,.73f},{1,1}}}) {
                float x=p[0],y=p[1];fit.Point(x,y);CHECK(x>=0&&x<=1&&y>=0&&y<=1);fit.Inverse(x,y);CHECK(Near(x,p[0])&&Near(y,p[1]));
            }
        }
        const float fov=graphics_view::HorizontalFov(90,16.f/9,aspect);
        CHECK(Near(std::tan(fov*3.14159265358979323846f/360)/aspect,1/(16.f/9)));
        auto fit=graphics_view::Hud(app::Get(),aspect);
        float left=.02f,right=.98f,y=.02f,ry=y;
        graphics_view::HudPoint(left,y,fit,left,y);
        graphics_view::HudPoint(right,ry,fit,right,ry);
        CHECK(left<=.02001f && right>=.97999f && Near(left,1-right));
        CHECK(Near(fit.x*aspect,fit.y*4.f/3));
        float safe=left,sy=y;
        graphics_view::HudPoint(safe,sy,{1,1},safe,sy,80);
        CHECK(safe>left && sy>y);
    }
    app::Get()={};X86Context ctx{};auto* base=memory.data();ctx.eax=ctx.ebx=0x10000;
    W(0x2d98ac,ctx.eax);W(0x10240,std::array<float,2>{16.f/9,90});
    auto before=memory;auto cpu=ctx;
    MinorityGraphicsProjectionBegin(ctx,base);CHECK(R<float>(0x10240)==21.f/9);CHECK(R<float>(0x10244)>90);
    MinorityGraphicsProjectionEnd(ctx,base);CHECK(before==memory&&!std::memcmp(&cpu,&ctx,sizeof(ctx)));
    W(0x10250,uint8_t(1));before=memory;MinorityGraphicsProjectionBegin(ctx,base);CHECK(before==memory);
    W(0x10250,uint8_t(0));before=memory;ctx.eax=0xfffffff0;MinorityGraphicsProjectionBegin(ctx,base);CHECK(before==memory);
    ctx.esi=0x60000;cpu=ctx;
    for(float aspect:{4.f/3,16.f/9,21.f/9})for(float vfov:{45.f,65.f,90.f}) {
        const float ty=std::tan(vfov*3.14159265358979323846f/360),tx=ty*aspect;
        std::array<float,16> p{};p[0]=1/tx;p[5]=1/ty;p[10]=1.01f;p[11]=1;p[14]=-.1f;
        W(0x10040,p);W(ctx.esi+0x18c,std::array<float,2>{1,.75f});before=memory;
        MinorityGraphicsDistortionProjection(ctx,base);
        const auto slopes=R<std::array<float,2>>(ctx.esi+0x18c);
        CHECK(Near(slopes[0],tx)&&Near(slopes[1],ty));
        for(float x:{-1.f,-.5f,0.f,.5f,1.f})for(float z:{1.f,5.f,30.f}) {
            // Undistorted border vertices must read their own screen pixel.
            CHECK(Near(.5f+x/(2*z*slopes[0]),.5f+x*p[0]/(2*z)));
            CHECK(Near(.5f-x/(2*z*slopes[1]),.5f-x*p[5]/(2*z)));
        }
        W(ctx.esi+0x18c,std::array<float,2>{1,.75f});CHECK(before==memory);
        CHECK(!std::memcmp(&cpu,&ctx,sizeof(ctx)));
    }
    for(int invalid:{0,1,2,3}) {
        std::array<float,16> p{};p[0]=p[5]=p[11]=1;
        if(invalid==0)p[0]=0;if(invalid==1)p[15]=1;if(invalid==2)p[8]=.1f;
        if(invalid==3)p[5]=NAN;
        W(0x10040,p);before=memory;MinorityGraphicsDistortionProjection(ctx,base);CHECK(before==memory);
    }
    struct Vertex{float x,y,u,v;uint32_t color;};
    const std::array<Vertex,4> quad{{{0,0,0,0,0xffffffff},{640,0,1,0,0xffffffff},{0,480,0,1,0xffffffff},{640,480,1,1,0xffffffff}}};
    ctx.eax=0x20000;ctx.esp=0x30000;W(ctx.eax,quad);
    MinorityGraphicsMenu(false);before=memory;MinorityGraphicsQuad(ctx,base);CHECK(before==memory);
    MinorityGraphicsMenu(true);MinorityGraphicsQuad(ctx,base);
    auto result=R<std::array<Vertex,4>>(ctx.eax);CHECK(result[0].x>0&&result[1].x<640&&result[0].y==0&&result[3].v==1);
    W(0x2ef9cc,0x40000u);W(0x40004,std::array<float,2>{1,1});
    W(0x2bdcf8,std::array<float,2>{40,26});
    MinorityGraphicsHudBegin(ctx,base);CHECK(R<float>(0x2bdcf8)==40 && R<float>(0x2bdcfc)==26);
    app::Get().show_hud=false;W(ctx.eax,quad);MinorityGraphicsQuad(ctx,base);
    CHECK((R<std::array<Vertex,4>>(ctx.eax)[0].color>>24)==0);
    struct Text{float x,y,z;uint32_t string,color;float sx,sy;uint32_t font;};
    ctx.ebx=0x50000;const Text text{100,100,.5f,0x60000,0xffffffff,1,1,0x70000};W(ctx.ebx,text);
    MinorityGraphicsText(ctx,base);auto t=R<Text>(ctx.ebx);CHECK(t.x<text.x&&t.sy==1&&t.sx<1&&t.string==text.string&&t.font==text.font&&t.color==0xffffff);
    MinorityGraphicsHudCenter(ctx,base);W(ctx.ebx,text);MinorityGraphicsText(ctx,base);
    CHECK(R<Text>(ctx.ebx).x>text.x && R<float>(0x2bdcf8)==40 && R<float>(0x2bdcfc)==26);
    MinorityGraphicsHudEnd(ctx,base);W(ctx.eax,quad);MinorityGraphicsQuad(ctx,base);CHECK((R<std::array<Vertex,4>>(ctx.eax)[0].color==0xffffffff));
    CHECK(R<float>(0x2bdcf8)==40 && R<float>(0x2bdcfc)==26);
    MinorityGraphicsMenu(false);W(ctx.esp+0x18,0x1d70bdu);W(ctx.eax,quad);MinorityGraphicsQuad(ctx,base);
    CHECK(Near(R<std::array<Vertex,4>>(ctx.eax)[0].x,320*(1-(4.f/3)/(21.f/9))));
    app::Get().movie_aspect_fit=false;W(ctx.eax,quad);before=memory;MinorityGraphicsQuad(ctx,base);CHECK(before==memory);
    app::Get().movie_aspect_fit=true;W(ctx.esp+0x18,0u);MinorityGraphicsMenu(false,true);
    W(ctx.eax,quad);MinorityGraphicsQuad(ctx,base);CHECK((R<std::array<Vertex,4>>(ctx.eax)[0].x>0));
    MinorityGraphicsMenu(false,false);W(ctx.eax,quad);before=memory;MinorityGraphicsQuad(ctx,base);CHECK(before==memory);
    std::puts("PASS aspect/vertical-FOV coverage, distortion border projection, menu pointer round trips, queue-owned HUD/text scaling and visibility, movie isolation, projection restoration and invalid/orthographic exclusions");
}

