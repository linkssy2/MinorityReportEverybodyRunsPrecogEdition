#include "../src/game/combat_smoothing.cpp"
#include "cpu/x86_ops.h"
#include "../sdk/runtime/xdk/crt_math.cpp"
#include <array>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <vector>

#define CHECK(...) do {if (!(__VA_ARGS__)){std::fprintf(stderr,"line %d: %s\n",__LINE__,#__VA_ARGS__);std::exit(90);}} while(0)
std::vector<uint8_t> guest(0x400000),original;
constexpr uint32_t hero=0x6000,body=0x8000,state=0x8200,tree=0xa000,node=0xa200,track=0xa400;
constexpr uint32_t channel=0xa700,header=0xa800,keys=0xb000,bone=0xc000,output=0xd000,stack=0x380000;
bool hooks=true,enabled=true,focused=true,owner_valid=true;
unsigned seam_calls=0,applied=0,memory_reads=0;
uint32_t unavailable=0;
X86Context last_seam{};
std::array<uint8_t,80> last_stack{};
bool check_guest=false;
template<class T> void W(uint32_t a,T v){CHECK(a+sizeof(v)<=guest.size());std::memcpy(guest.data()+a,&v,sizeof(v));}
template<class T> T R(uint32_t a){CHECK(a+sizeof(T)<=guest.size());T v;std::memcpy(&v,guest.data()+a,sizeof(v));return v;}
namespace mem {bool IsCommitted(uint32_t a){++memory_reads;return a>=0x1000&&a<0x400000&&a!=unavailable;}}
namespace pc {bool ShoulderCameraEnabled(){return enabled;}bool ShoulderLookSnapshot(ShoulderLook& s){s={};s.serial=1;s.epoch=1;return focused;}}
namespace logx {void Write(Level,const char*,...) {}}
bool MinorityShoulderGameplayOwner(uint8_t* b,uint32_t h){CHECK(b==guest.data());return owner_valid&&h==hero;}
bool CheckedInterpolate(X86Context& c,uint8_t* b){
    last_seam=c;
    std::memcpy(last_stack.data(),b+c.esp,last_stack.size());
    if(!hooks)return false;
    const auto before=c;
    const auto memory=check_guest?guest:std::vector<uint8_t>{};
    const bool result=MinorityShoulderCombatInterpolate(c,b);
    CHECK(!std::memcmp(&before,&c,sizeof(c)));
    if(check_guest){CHECK(memory==guest);check_guest=false;}
    applied+=result;return result;
}
#include "../analysis/combat_smoothing_native_fixture.inc"
void x86_icall(X86Context&,uint8_t*,uint32_t target){std::fprintf(stderr,"unexpected virtual %08x\n",target);CHECK(false);}
void Push(X86Context& c,uint32_t v){c.esp-=4;W(c.esp,v);}
void PushF(X86Context& c,float v){uint32_t u;std::memcpy(&u,&v,4);Push(c,u);}
X86Context Context(){X86Context c{};c.esp=stack;c.fcw=0x27f;return c;}
void LoadOriginal(){
    std::ifstream f("assets/default.xbe",std::ios::binary);CHECK(f.good());
    std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(f)),{});
    auto u=[&](size_t a){uint32_t v;std::memcpy(&v,bytes.data()+a,4);return v;};
    const auto base=u(0x104),count=u(0x11c),table=u(0x120);
    for(uint32_t i=0;i<count;++i){const auto a=table-base+56*i,start=u(a+4),raw=u(a+12),size=u(a+16);CHECK(start+size<=guest.size());std::memcpy(guest.data()+start,bytes.data()+raw,size);}
    original=guest;
}
void Name(const char* name){std::array<char,16> text{};CHECK(std::strlen(name)<text.size());std::memcpy(text.data(),name,std::strlen(name));W(0x9804,text);}
void Setup(const AuthoredTrack& a){
    guest=original;hooks=enabled=focused=owner_valid=true;seam_calls=applied=memory_reads=unavailable=0;
    std::fill(guest.begin()+0x4000,guest.begin()+0x10000,0);
    W(0x2dafe8,0x5000u);W(0x5110,hero);W(0x2dbc08,0x4000u);W(0x40a4,1.f);
    W(0x2db9f8,0x7000u);W(hero+0x134,0x2000u);W(0x70a0,hero);W(0x70a4,1u);
    W(hero+0x130,body);W(body+0x30,0x15u);W(body+0x88,state);W(state,0x28cdfcu);W(state+0x80,.321f);
    W(body+0xf8,0x8600u);W(hero+0xa0,0x9000u);W(0x9000,tree);
    W(tree+4,uint16_t(0x1010));W(tree+8,hero);W(tree+0x44,0x9800u);Name(a.name);
    W(tree+0x48,0x9700u);W(tree+0x4c,1.f);W(tree+0x74,0x9100u);W(tree+0x78,0x9104u);W(0x9100,node);
    W(tree+0x50,0.f);W(tree+0x54,1.f/60);W(tree+0x58,a.duration);W(tree+0x5c,1.f);W(tree+0x60,0u);
    W(node+8,bone);W(node+0xc,track);W(node+0x38,.06f);W(node+0x3c,.12f);
    W(bone+0x108,int16_t(a.bone));W(bone+0xc,0xc300u);W(0xc308,hero);
    W(track,0x28d40cu);W(track+4,uint16_t(0x1000));W(track+0xc,channel);W(track+0x20,1.f);W(track+0x30,1.f);
    W(channel+4,uint16_t(0x1000));W(channel+8,header);W(channel+0xc,keys);
    W(header,a.count);W(header+4,keys);CHECK(sizeof(*a.keys)*a.count<0x1000);std::memcpy(guest.data()+keys,a.keys,sizeof(*a.keys)*a.count);
}
using Result=std::array<float,16>;
Result Sample(float time,bool components){
    W(tree+0x50,time);W(channel+0xc,keys);std::fill(guest.begin()+output,guest.begin()+output+64,0);
    const auto clock=R<std::array<uint8_t,36>>(tree+0x50);const auto root=R<std::array<uint8_t,64>>(hero+0x14);
    const auto timer=R<float>(state+0x80);const auto blend=R<std::array<float,2>>(node+0x38);
    auto c=Context();c.ecx=track;
    if(components){Push(c,output+28);Push(c,output+12);Push(c,output);Push(c,tree+0x50);}
    else {Push(c,output);Push(c,tree+0x50);}
    Push(c,0xf00d);
    if(components)sub_00133200(c,guest.data());else sub_00133080(c,guest.data());
    CHECK(c.esp==stack&&c.top==0&&c.fcw==0x27f);
    CHECK(clock==R<std::array<uint8_t,36>>(tree+0x50)&&root==R<std::array<uint8_t,64>>(hero+0x14));
    CHECK(timer==R<float>(state+0x80)&&blend==R<std::array<float,2>>(node+0x38));
    auto result=R<Result>(output);
    for(float x:result)CHECK(std::isfinite(x));
    if(components){float norm=0;for(unsigned i=3;i<7;++i)norm+=result[i]*result[i];CHECK(std::abs(norm-1)<.001f);}
    return result;
}
bool Near(const Result& a,const Result& b){for(unsigned i=0;i<16;++i)if(std::abs(a[i]-b[i])>.00002f)return false;return true;}
float Time(const AuthoredTrack& a,unsigned i){float t;std::memcpy(&t,&a.keys[i][0],4);return t;}
void Authored(const AuthoredTrack& a,bool components){
    Setup(a);check_guest=true;const float start=Time(a,a.interval),end=Time(a,a.interval+1);
    for(unsigned k=0;k<a.count;++k){const auto t=Time(a,k);hooks=false;const auto old=Sample(t,components);hooks=true;CHECK(old==Sample(t,components));}
    for(float f:{.2f,.49f,.51f,.8f}){
        const float time=start+(end-start)*f;
        hooks=false;W(0x40a4,1.f);const auto old=Sample(time,components);
        hooks=true;const auto smooth=Sample(time,components);CHECK(applied>0&&!Near(old,smooth));
        W(0x40a4,.5f);const auto native_interpolated=Sample(time,components);CHECK(Near(smooth,native_interpolated));W(0x40a4,1.f);
    }
    CHECK(!check_guest);
}
void Excluded(unsigned kind,bool components){
    const auto& a=authored[0];Setup(a);
    switch(kind){
    case 0:enabled=false;break;case 1:focused=false;break;case 2:owner_valid=false;break;
    case 3:W(0x5110,hero+0x400);break;case 4:W(0x70a4,2u);break;
    case 5:W(0x9000,tree+0x100);break;case 6:W(tree+8,hero+0x400);break;
    case 7:W(tree+0x84,0x9900u);break;case 8:W(body+0x30,0u);break;
    case 9:W(state,0x28cc8cu);break;case 10:W(0x860c,8u);break;
    case 11:Name("JB_MELEE_QQG");break;case 12:Name("JB_MELEE_QQQx");break;
    case 13:Name("JB_CALM_RUN");break;case 14:W(node+8,hero);break;
    case 15:W(bone+0x108,int16_t(-1));break;case 16:W(0xc308,bone);break;
    case 17:W(0xc308,hero+0x400);break;case 18:W(tree+0x78,0x9100u+97*4);break;
    case 19:W(tree+0x5c,.75f);break;case 20:W(0x40a4,.75f);break;
    case 21:W(node+0xc,track+0x80);break;case 22:unavailable=0xc000;break;
    case 23:W(track+4,uint16_t(0x1001));break;
    }
    const float t=(Time(a,a.interval)+Time(a,a.interval+1))*.5f;
    hooks=false;const auto old=Sample(t,components);hooks=true;CHECK(old==Sample(t,components)&&applied==0);
}
void Timing(){
    const auto& a=authored[0];Setup(a);
    for(float dt:{1.f/30,1.f/60,.011f,.022f,.014f,.019f}){
        W(tree+0x50,.2f);auto initial=guest;
        auto advance=[&]{auto c=Context();c.ecx=tree+0x50;PushF(c,dt);Push(c,0xf00d);sub_0010F7E0(c,guest.data());CHECK(c.top==0&&c.esp==stack);};
        hooks=false;advance();Sample(R<float>(tree+0x50),true);auto clock=R<std::array<uint8_t,36>>(tree+0x50);
        guest=initial;hooks=true;advance();Sample(R<float>(tree+0x50),true);CHECK(clock==R<std::array<uint8_t,36>>(tree+0x50));
    }
}
void Cost(){
    const auto& a=authored[0];Setup(a);Sample((Time(a,a.interval)+Time(a,a.interval+1))*.5f,true);
    auto c=last_seam;std::memcpy(guest.data()+c.esp,last_stack.data(),last_stack.size());
    memory_reads=0;CHECK(MinorityShoulderCombatInterpolate(c,guest.data()));const auto reads=memory_reads;
    constexpr unsigned n=100000;const auto start=std::chrono::steady_clock::now();
    for(unsigned i=0;i<n;++i)CHECK(MinorityShoulderCombatInterpolate(c,guest.data()));
    const auto ns=std::chrono::duration<double,std::nano>(std::chrono::steady_clock::now()-start).count()/n;
    std::printf("guard fixture: %.0f ns/call, %u committed-page checks (one-node list; host snapshot/camera ownership are controlled)\n",ns,reads);
    for(unsigned i=0;i<95;++i){const auto dummy=0x12000u+i*16;W(0x9100+i*4,dummy);W(dummy+12,track+0x80);}
    W(0x9100+95*4,node);W(tree+0x78,0x9100+96*4);memory_reads=0;
    CHECK(MinorityShoulderCombatInterpolate(c,guest.data()));const auto worst_reads=memory_reads;
    const auto worst_start=std::chrono::steady_clock::now();
    for(unsigned i=0;i<n;++i)CHECK(MinorityShoulderCombatInterpolate(c,guest.data()));
    const auto worst_ns=std::chrono::duration<double,std::nano>(std::chrono::steady_clock::now()-worst_start).count()/n;
    std::printf("guard fixture: %.0f ns/call, %u committed-page checks (96-node bound, matching last)\n",worst_ns,worst_reads);
}
int main(){
    LoadOriginal();for(const auto& a:authored)for(bool components:{false,true})Authored(a,components);
    for(unsigned i=0;i<24;++i)for(bool components:{false,true})Excluded(i,components);
    Timing();Cost();
    std::puts("PASS original single/component pose evaluators, authored dense quaternion intervals, native interpolation equality, endpoints/unit quaternions, no guest/context mutation, clock/root/transition parity and exclusions");
}
