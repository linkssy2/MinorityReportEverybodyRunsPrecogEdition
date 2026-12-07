#include "../src/game/weapon_hud.cpp"
#include "cpu/x86_ops.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>

#define CHECK(x) do { if (!(x)) { std::fprintf(stderr,"line %d: %s\n",__LINE__,#x);std::exit(90); } } while(0)
std::vector<uint8_t> guest(0x400000);
template<class T> void W(uint32_t a,T v){std::memcpy(guest.data()+a,&v,sizeof(v));}
template<class T> T R(uint32_t a){T v;std::memcpy(&v,guest.data()+a,sizeof(v));return v;}
bool hud_hook=true, display_available=true;
unsigned display_calls=0;
int loaded=7,reserve=23,native_capacity=60;
std::map<uint32_t,std::string> strings;
std::vector<int> numbers;
constexpr uint32_t weapon=0x6000, component=0x7000, stack=0x10000;
namespace pc { bool ShoulderCameraEnabled(){return false;} }
namespace mem { bool IsCommitted(uint32_t){return true;} }
void x86_icall(X86Context&,uint8_t*,uint32_t){CHECK(false);}
void x86_trap(X86Context&,uint32_t pc,const char* why){std::fprintf(stderr,"native trap %08x: %s\n",pc,why);std::exit(90);}
bool MinorityWeaponAmmoDisplay(uint8_t* base,uint32_t w,uint32_t c,int capacity,int& out_loaded,int& out_reserve){
    CHECK(base==guest.data()&&w==weapon&&c==component&&capacity==native_capacity);++display_calls;
    if(!display_available)return false;
    out_loaded=loaded;out_reserve=reserve;return true;
}
#include "../analysis/weapon_hud_native_fixture.inc"
X86_FUNC(sub_000E7590){CHECK(ctx.ecx==component);ctx.eax=uint32_t(native_capacity);ctx.esp+=4;}
X86_FUNC(sub_000B0970){const int n=R<int>(ctx.esp+4);numbers.push_back(n);strings[ctx.ecx]=std::to_string(n);ctx.eax=ctx.ecx;ctx.esp+=8;}
X86_FUNC(sub_000132A0){strings[ctx.ecx]=strings.at(R<uint32_t>(ctx.esp+4));ctx.eax=ctx.ecx;ctx.esp+=8;}
X86_FUNC(sub_000B0890){strings.erase(R<uint32_t>(ctx.esp+4));ctx.esp+=4;}
X86_FUNC(sub_000B0BE0){const auto p=R<uint32_t>(ctx.esp+4);CHECK(p==0x2bdcb4||p==0x2bdcb8);strings[ctx.ecx]=p==0x2bdcb8?"/":"%";ctx.eax=ctx.ecx;ctx.esp+=8;}
X86_FUNC(sub_000B0D80){strings[ctx.ecx]+=strings.at(R<uint32_t>(ctx.esp+4));ctx.eax=ctx.ecx;ctx.esp+=8;}
X86Context Setup(bool bat=false){
    std::fill(guest.begin(),guest.end(),0);strings.clear();numbers.clear();display_calls=0;
    W(component+0x1c,uint32_t(loaded+reserve));W(0x2ac67a,uint8_t(5));
    X86Context c{};c.esp=stack;c.esi=weapon;c.edi=component;c.ebx=bat?0x42424154:0x50475246;c.ecx=0xabcdef;c.edx=0x12345;c.fcw=0x27f;
    c.cf=1;c.zf=1;c.sf=1;c.of=1;c.pf=1;return c;
}
std::string Format(X86Context& c){NativeAmmoFormat(c,guest.data());CHECK(c.esp==stack-4&&c.top==0);CHECK(strings.size()==1&&strings.contains(stack+0x18));return strings.at(stack+0x18);}
int main(){
    for(const auto pair:{std::pair{7,23},std::pair{0,30},std::pair{30,0},std::pair{0,0},std::pair{1,59}}){
        loaded=pair.first;reserve=pair.second;hud_hook=display_available=true;auto c=Setup();const auto total=R<uint32_t>(component+0x1c);
        CHECK(Format(c)==std::to_string(loaded)+"/"+std::to_string(reserve));CHECK(display_calls==1);
        CHECK((numbers==std::vector<int>{loaded,reserve}));CHECK(R<uint32_t>(component+0x1c)==total);
    }
    loaded=7;reserve=23;
    for(bool bat:{false,true}){
        hud_hook=false;display_available=false;auto old=Setup(bat);auto original=Format(old);const auto bytes=guest;const auto values=numbers;
        hud_hook=true;auto now=Setup(bat);CHECK(Format(now)==original);CHECK(guest==bytes&&!std::memcmp(&old,&now,sizeof(old)));CHECK(numbers==values);
        CHECK(display_calls==unsigned(!bat));CHECK(original==(bat?"50%":"30/60"));
    }
    auto c=Setup();c.eax=native_capacity;c.ebp=loaded+reserve;const auto before=c;const auto bytes=guest;
    display_available=true;MinorityWeaponAmmoHud(c,guest.data());auto expected=before;expected.eax=reserve;expected.ebp=loaded;
    CHECK(!std::memcmp(&c,&expected,sizeof(c))&&guest==bytes);
    c=before;MinorityWeaponAmmoHud(c,nullptr);CHECK(!std::memcmp(&c,&before,sizeof(c))&&guest==bytes);
    std::puts("PASS original HUD formatting: loaded/reserve, empty/full/no-reserve states, unchanged bat percentage and unavailable-record/native fallback; only EAX/EBP substitution and no ammo/guest writes.");
    std::puts("LIMIT: capacity getter and native string allocation leaves controlled; original number/branch/concatenation sequence runs. Native font/layout/render unchanged; no live visual acceptance.");
}
