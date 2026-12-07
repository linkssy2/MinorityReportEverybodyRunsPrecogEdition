#include "../src/game/weapon_hud.cpp"
#include "../src/game/graphics_view.cpp"
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <limits>
#include <vector>
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"line %d: %s\n",__LINE__,#x);std::exit(90);}}while(0)
std::vector<uint8_t> guest(0x400000);
template<class T> void W(uint32_t a,T v){std::memcpy(guest.data()+a,&v,sizeof(v));}
template<class T> T R(uint32_t a){T v;std::memcpy(&v,guest.data()+a,sizeof(v));return v;}
bool fist_hook=true,shoulder=true,bad_cleanup=false;
uint32_t denied=UINT32_MAX,next_draw=0x80000;
int width=640,height=480;
namespace app {Settings& Get(){static Settings s;return s;}float RenderAspect(){return float(width)/height;}}
unsigned gun_draws=0,remaining_hud=0;
std::vector<std::array<uint8_t,108>> draws;
constexpr uint32_t world=0x6000,hero=0x7000,controller=0x8000,registry=0x10000,flow=0x13000,child=0x14000,hud=0x15000,stack=0x20000,handle=0x2010;
namespace pc { bool ShoulderCameraEnabled(){return shoulder;} }
namespace mem { bool IsCommitted(uint32_t p){return p!=denied;} }
bool MinorityWeaponAmmoDisplay(uint8_t*,uint32_t,uint32_t,int,int&,int&){return false;}
void x86_trap(X86Context&,uint32_t pc,const char* why){std::fprintf(stderr,"trap %x %s\n",pc,why);std::exit(90);}
#include "../analysis/weapon_fist_hud_native_fixture.inc"
X86_FUNC(sub_001E0F80){ctx.eax=height;ctx.esp+=4;}
X86_FUNC(sub_001E0F70){ctx.eax=width;ctx.esp+=4;}
X86_FUNC(sub_001CC030){++gun_draws;ctx.esp+=4;}
X86_FUNC(sub_001CB830){++remaining_hud;ctx.esp+=4;}
X86_FUNC(sub_001CC270){ctx.esp+=4;}
X86_FUNC(sub_001CBAF0){ctx.esp+=4;}
X86_FUNC(sub_000F7BA0){CHECK(false);}
X86_FUNC(sub_000F7450){CHECK(false);}
X86_FUNC(sub_00035E00){CHECK(false);}
X86_FUNC(sub_001CBB70){CHECK(false);}
X86_FUNC(sub_001E0FD0){CHECK(R<uint32_t>(ctx.esp+4)==108&&R<uint32_t>(ctx.esp+8)==16);ctx.eax=next_draw;next_draw+=128;ctx.esp+=4;}
X86_FUNC(sub_001E1190){
    CHECK(R<uint32_t>(ctx.esp+4)==2&&R<uint32_t>(ctx.esp+8)==0x1ed430);
    std::array<uint8_t,108> d{};std::memcpy(d.data(),base+R<uint32_t>(ctx.esp+12),108);draws.push_back(d);
    CHECK(R<uint32_t>(R<uint32_t>(ctx.esp+16))==1);ctx.esp+=4;
}
void x86_icall(X86Context& ctx,uint8_t* base,uint32_t at){
    if(bad_cleanup)return;
    switch(at){
    case 0x1cb390:sub_001CB390(ctx,base);break;
    case 0x1ee020:sub_001EE020(ctx,base);break;
    case 0x1e23f0:sub_001E23F0(ctx,base);break;
    case 0x1ca8c0:sub_001CA8C0(ctx,base);break;
    default:std::fprintf(stderr,"unknown icall %x\n",at);CHECK(false);
    }
}
X86Context Setup(){
    std::fill(guest.begin(),guest.end(),0);draws.clear();gun_draws=remaining_hud=0;next_draw=0x80000;denied=UINT32_MAX;
    W(0x2dafe8,world);W(world+0x110,hero);W(hero+0x13c,controller);W(hero+0x134,handle);
    W(0x2db9f8,registry);W(registry+0xa0+((handle>>3)&0x3ff)*8,hero);W(registry+0xa4+((handle>>3)&0x3ff)*8,handle>>13);
    W(0x2df858,flow);W(flow,uint32_t(3));W(flow+0x10,child);W(child+0xc,uint32_t(3));
    W(0x2ef9cc,hud);W(hud+4,float(width-80)/560.f);W(hud+8,float(height-52)/428.f);
    W(hud+0xa0,uint32_t(0x28f834));W(hud+0xa8,102.4f);W(hud+0xac,102.4f);
    W(hud+0xf0,uint32_t(0x28f834));W(hud+0xf8,102.4f);W(hud+0xfc,102.4f);W(0x28f838,uint32_t(0x1ca8c0));
    W(0x2bdcf8,40.f);W(0x2bdcfc,26.f);W(0x28f808,10.f);W(0x28f7e8,10.f);W(0x28f7ec,-15.f);W(0x28f80c,10.f);W(0x285a54,1.f);
    W(controller+0xd8,uint32_t(4));W(0x2f5b64,uint32_t(0x1234));
    X86Context c{};c.esp=stack;c.edi=controller;c.eax=0xabcd;c.ebx=0x1234;c.ecx=0x4567;c.edx=0x89ab;c.esi=0x9988;c.ebp=0x5566;c.fcw=0x27f;
    c.cf=1;c.zf=1;c.sf=1;c.of=1;c.pf=1;return c;
}
template<class T> T D(const std::array<uint8_t,108>& d,size_t offset){T value;std::memcpy(&value,d.data()+offset,sizeof(value));return value;}
void CheckDraws(){
    CHECK(draws.size()==std::size(weapon_hud::fist));
    for(const auto& d:draws){
        CHECK(D<uint32_t>(d,0x60)==0&&D<uint32_t>(d,0x68)==0x1ed430&&D<uint32_t>(d,0x54)==0x31000&&D<uint32_t>(d,0x58)==2);
        CHECK(D<float>(d,0x50)==0&&D<uint32_t>(d,0x64)==0x1234);
        for(unsigned i=0;i<4;++i){CHECK(std::isfinite(D<float>(d,i*20))&&std::isfinite(D<float>(d,i*20+4)));CHECK(D<uint32_t>(d,i*20+16)>>24==128);}
    }
}
int main(){
    shoulder=fist_hook=true;
    for(const auto dim:{std::pair{640,480},std::pair{1280,720},std::pair{2560,1440}}){
        width=dim.first;height=dim.second;auto c=Setup();auto before=c;
        const auto saved=std::vector<uint8_t>(guest.begin()+stack-4096,guest.begin()+stack);
        CHECK(MinorityUnarmedWeaponHud(c,guest.data()));CheckDraws();CHECK(!std::memcmp(&c,&before,sizeof(c)));
        CHECK(std::equal(saved.begin(),saved.end(),guest.begin()+stack-4096));
    }
    width=640;height=480;
    for(unsigned mode=0;mode<9;++mode){
        auto c=Setup();shoulder=true;
        if(mode==0)W(controller+4,uint32_t(0x40000)); // Gun or carried actor: neither is bare hands.
        if(mode==1)shoulder=false;
        if(mode==2)W(flow,uint32_t(2));
        if(mode==3)W(child+0xc,uint32_t(4));
        if(mode==4)W(registry+0xa4+((handle>>3)&0x3ff)*8,uint32_t(9));
        if(mode==5)W(hud+0xc,uint32_t(1));
        if(mode==6)W(hud+0xa0,uint32_t(0));
        if(mode==7)denied=hud&~(mem::kPage-1);
        if(mode==8)W(hud+4,std::numeric_limits<float>::quiet_NaN());
        const auto before=c;const auto bytes=guest;CHECK(!MinorityUnarmedWeaponHud(c,guest.data()));CHECK(draws.empty()&&guest==bytes&&!std::memcmp(&c,&before,sizeof(c)));
    }
    shoulder=true;
    for(unsigned state:{3u,5u})for(unsigned hud_flags:{0u,4u,8u,12u}){auto c=Setup();W(child+0xc,state);W(controller+0xd8,hud_flags);sub_001CC780(c,guest.data());CheckDraws();CHECK(gun_draws==0&&remaining_hud==1&&c.esp==stack+4&&c.top==0);}
    for(unsigned mode=0;mode<3;++mode){auto c=Setup();if(mode==0)W(controller+4,uint32_t(0x40000));if(mode==1)shoulder=false;if(mode==2)W(hud+0xc,uint32_t(1));sub_001CC780(c,guest.data());CHECK(draws.empty());CHECK(gun_draws==(mode==2?0u:1u));CHECK(remaining_hud==(mode==2?0u:1u));shoulder=true;}
    for(unsigned mode=0;mode<2;++mode){
        auto c=Setup();if(mode==0)bad_cleanup=true;else denied=(stack-4096)&~(mem::kPage-1);
        const auto before=c;const auto bytes=guest;CHECK(!MinorityUnarmedWeaponHud(c,guest.data()));CHECK(draws.empty()&&guest==bytes&&!std::memcmp(&c,&before,sizeof(c)));bad_cleanup=false;
    }
    for(bool armed:{false,true}){
        fist_hook=false;auto old=Setup();shoulder=armed;W(controller+4,armed?uint32_t(0x40000):0);sub_001CC780(old,guest.data());const auto bytes=guest;const auto guns=gun_draws,rest=remaining_hud;
        fist_hook=true;auto now=Setup();W(controller+4,armed?uint32_t(0x40000):0);sub_001CC780(now,guest.data());CHECK(guest==bytes&&!std::memcmp(&old,&now,sizeof(old)));CHECK(draws.empty()&&gun_draws==guns&&remaining_hud==rest);
    }
    shoulder=true;auto c=Setup();MinorityUnarmedWeaponHud(c,guest.data());
    std::ofstream output("analysis/fist-hud-20261119/quad-preview.json");output<<"[";
    for(size_t n=0;n<draws.size();++n){if(n)output<<",";output<<"{\"color\":"<<D<uint32_t>(draws[n],16)<<",\"xy\":[";constexpr unsigned order[]={0,1,3,2};for(unsigned i=0;i<4;++i){if(i)output<<",";output<<D<float>(draws[n],order[i]*20)<<","<<D<float>(draws[n],order[i]*20+4);}output<<"]}";}output<<"]\n";
    std::puts("PASS fist HUD: original dispatcher visibility and post-weapon HUD; native slot origin/scale, quad initialization and copied queue; armed/carry/classic/menu/stale-owner/invalid geometry exclusions; CPU/x87/scratch preserved. 21 untextured same-state quads, no ammo text.");
    std::puts("LIMIT: queue consumer/GPU pixels and live controls not run; raster preview derives from actual captured native queue records.");
}
