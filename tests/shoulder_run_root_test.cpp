#include "../src/game/shoulder_movement.cpp"
#ifndef MR_ROOT_TEST_EXTERNAL_POSE
namespace shoulder_pose { uint32_t Clip(uint8_t*,uint32_t,const char*,bool){return 0;} bool Owned(uint8_t*,uint32_t){return false;} bool Matches(uint8_t*,uint32_t,bool){return false;} bool Active(uint8_t*){return false;} uint32_t TurnClip(uint8_t*,uint32_t,const char*,int){return 0;} bool TurnOwned(uint8_t*,uint32_t){return false;} uint32_t CrouchClip(uint8_t*,uint32_t,const char*){return 0;} bool CrouchOwned(uint8_t*,uint32_t){return false;} }
#endif
#include "../sdk/runtime/xdk/crt_math.cpp"
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <limits>
#include <vector>

#define CHECK(x) do { if (!(x)) { std::fprintf(stderr,"line %d: %s\n",__LINE__,#x); std::exit(90); } } while(0)
std::vector<uint8_t> guest(0x400000), original;
constexpr uint32_t hero=0x6000, body=0x8000, state=0x8200, controller=0x8400, row=0x8600;
constexpr uint32_t tree=0xa000, node=0xa200, node2=0xa280, track=0xa400, track2=0xa500;
constexpr uint32_t channel=0xa700, channel2=0xa740, header=0xa800, header2=0xa840;
constexpr uint32_t keys=0xb000, keys2=0xb100, accumulator=0xd000, stack=0x380000;
bool native_hooks=true, enabled=true, focused=true, run_held=true, pending=false, view_valid=true;
bool keyboard_move=false;
uint64_t epoch=1;
float view_x=0,view_z=1;
unsigned seam_calls[2]{}, dispatch_calls=0, evaluations=0;
template<class T> void W(uint32_t a,T v){CHECK(a+sizeof(v)<=guest.size());std::memcpy(guest.data()+a,&v,sizeof(v));}
template<class T> T R(uint32_t a){CHECK(a+sizeof(T)<=guest.size());T v;std::memcpy(&v,guest.data()+a,sizeof(v));return v;}
bool Near(float a,float b,float e=.0001f){return std::isfinite(a)&&std::isfinite(b)&&std::abs(a-b)<e;}
namespace mem { bool IsCommitted(uint32_t a){return a>=0x1000 && a<0x400000;} }
namespace pc {
bool ShoulderCameraEnabled(){return enabled;}
bool ShoulderLookSnapshot(ShoulderLook& s){s={};s.serial=1;s.epoch=epoch;s.run_held=run_held;s.keyboard_move=keyboard_move;return focused;}
}
namespace logx { void Write(Level,const char*,...){} }
bool MinorityShoulderHeading(uint8_t* b,uint32_t h,float& x,float& z){CHECK(b==guest.data());x=view_x;z=view_z;return view_valid&&h==hero;}
bool MinorityShoulderPendingHeading(uint8_t*,uint32_t,float& x,float& z){x=-1;z=0;return pending;}
bool MinorityShoulderLockHeading(uint8_t*,uint32_t,float&,float&){return false;}
void Push(X86Context& c,uint32_t v){c.esp-=4;W(c.esp,v);}
void PushF(X86Context& c,float v){uint32_t u;std::memcpy(&u,&v,4);Push(c,u);}
X86Context Context(){X86Context c{};c.esp=stack;c.fcw=0x27f;return c;}
#include "../analysis/shoulder_run_root_native_fixture.inc"
X86_FUNC(sub_00037B00){ctx.eax=1;ctx.esp+=4;} // Fixed true auxiliary player-state boundary.
void x86_icall(X86Context& c,uint8_t* b,uint32_t target){
    switch(target){
    case 0x133080:++evaluations;sub_00133080(c,b);return;
    case 0x133200:++evaluations;sub_00133200(c,b);return;
    case 0x133830:sub_00133830(c,b);return;
    case 0x1338d0:sub_001338D0(c,b);return;
    case 0x133a00:sub_00133A00(c,b);return;
    case 0x2d540:++dispatch_calls;sub_0002D540(c,b);return;
    case 0x2b760:sub_0002B760(c,b);return;
    case 0x28cd0:sub_00028CD0(c,b);return;
    default:std::fprintf(stderr,"unhandled virtual %08x\n",target);CHECK(false);
    }
}
void LoadOriginal(){
    std::ifstream f("assets/default.xbe",std::ios::binary);CHECK(f.good());
    std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(f)),{});
    auto u=[&](size_t a){uint32_t v;std::memcpy(&v,bytes.data()+a,4);return v;};
    const auto base=u(0x104),count=u(0x11c),table=u(0x120);
    for(uint32_t i=0;i<count;++i){const auto a=table-base+56*i,start=u(a+4),raw=u(a+12),size=u(a+16);CHECK(start+size<=guest.size());std::memcpy(guest.data()+start,bytes.data()+raw,size);}
    original=guest;
}
void Matrix(uint32_t a,float yaw=0,MoveVector p={}){
    std::array<float,16> m{std::cos(yaw),0,-std::sin(yaw),0, 0,1,0,0, std::sin(yaw),0,std::cos(yaw),0, p.x,p.y,p.z,1};W(a,m);
}
void Clock(uint32_t a){W(a,0.f);W(a+4,1.f/60);W(a+8,run_duration);W(a+12,1.f);W(a+16,4u);W(a+20,int16_t(-1));W(a+24,MoveVector{1,1,1});}
void Track(uint32_t n,uint32_t t,uint32_t ch,uint32_t hd,uint32_t k){
    W(n+4,uint16_t(0x1011));W(n+8,hero);W(n+12,t);
    W(t,0x28d40cu);W(t+4,uint16_t(0x1001));W(t+8,ch);W(t+0x20,1.f);W(t+0x30,1.f);
    W(ch,0x28d44cu);W(ch+4,uint16_t(0x1000));W(ch+8,hd);W(ch+12,k);
    W(hd,uint32_t(std::size(run_keys)));W(hd+4,k);std::memcpy(guest.data()+k,run_keys,sizeof(run_keys));
}
void Setup(bool blend=false){
    guest=original;enabled=focused=run_held=view_valid=native_hooks=true;pending=false;epoch=1;view_x=0;view_z=1;
    keyboard_move=false;
    seam_calls[0]=seam_calls[1]=dispatch_calls=evaluations=0;
    std::fill(guest.begin()+0x4000,guest.begin()+0x10000,0);
    W(0x2dafe8,0x5000u);W(0x5110,hero);W(0x2dbc08,0x4000u);W(0x40a4,1.f);
    W(0x2dbd1c,0x4500u);W(0x29ded8,uint8_t(0));W(0x2df818,0u);
    W(0x2e21f0,uint8_t(0));W(0x2e220c,0xe000u);W(0x2e2210,0xe000u);W(0x2e2214,0xf000u);
    W(0x2e2310,0u);W(0x2e23e0,0u);
    W(hero,0x287238u);W(hero+0x10,1u);Matrix(hero+0x14);W(hero+0x54,hero+0x14);
    W(hero+0x108,int16_t(-1));W(hero+0x130,body);W(hero+0x134,0x10001u);W(hero+0x13c,controller);
    W(hero+0xa0,0x9000u);W(0x9000,tree);W(hero+0xd8,accumulator);
    W(body+0x34,state);W(body+0xf8,row);W(state,0x28cc8cu);W(state+8,0x2000u);
    W(state+0x2c,MoveVector{1,0,0});W(state+0x4c,1.f);
    W(tree+4,uint16_t(0x1010));W(tree+8,hero);W(tree+0x48,0x9800u);W(tree+0x4c,blend?.65f:1.f);
    W(tree+0x74,0x9100u);W(tree+0x78,0x9104u);W(0x9100,node);Clock(tree+0x50);
    Track(node,track,channel,header,keys);
    if(blend){
        W(tree+0x84,0x9900u);W(tree+0x88,.35f);W(tree+0x8c,0x9200u);W(tree+0x90,0x9204u);W(0x9200,node2);Clock(tree+0x98);
        Track(node2,track2,channel2,header2,keys2);
    }
    forward_run={guest.data(),hero,body,state,0x10001,tree,0x9800,row,epoch,true};
}
#include "shoulder_carry_fixture.h"
void SetupCarryRoot(bool blend){
    Setup(blend);CarryPair(tree,node);forward_run={};W(tree+0x58,1.f);W(tree+0xa0,1.f);
    if(blend)W(tree+0x84,0x9800u); // Only an identical secondary root is accepted.
    const uint32_t carry_a=0x120000,carry_b=0x122000;
    for(auto p:std::array<std::array<uint32_t,3>,2>{{{channel,header,carry_a},{channel2,header2,carry_b}}}){
        W(p[0]+12,p[2]);W(p[1],uint32_t(std::size(carry_keys)));W(p[1]+4,p[2]);
        std::memcpy(guest.data()+p[2],carry_keys,sizeof(carry_keys));
    }
}
void Rebase(){auto c=Context();c.ecx=tree;Push(c,0xf00d);sub_0012FFA0(c,guest.data());CHECK(c.esp==stack&&c.top==0);}
MoveVector Velocity(){auto c=Context();c.ecx=hero;Push(c,0xd100);Push(c,0xf00d);sub_0002B760(c,guest.data());CHECK(c.esp==stack&&c.top==0);return R<MoveVector>(0xd100);}
struct Result { MoveVector delta,velocity,position;std::array<float,12> rotation;float time;unsigned single,dual,dispatch,eval; };
Result Step(float dt){
    const auto old=R<MoveVector>(hero+0x44);
    W(accumulator,uint8_t(0));W(0x2e2210,0xe000u);seam_calls[0]=seam_calls[1]=dispatch_calls=evaluations=0;
    Rebase();auto c=Context();c.ecx=tree;PushF(c,dt);Push(c,0xf00d);sub_00130C60(c,guest.data());CHECK(c.esp==stack&&c.top==0);
    const auto p=R<MoveVector>(hero+0x44),v=Velocity();
    const auto d=R<MoveVector>(accumulator+0x34);
    CHECK(Near(p.x-old.x,d.x)&&Near(p.y-old.y,d.y)&&Near(p.z-old.z,d.z));
    CHECK(Near(v.x*dt,d.x)&&Near(v.y*dt,d.y)&&Near(v.z*dt,d.z));
    return {d,v,p,R<std::array<float,12>>(hero+0x14),R<float>(tree+0x50),seam_calls[0],seam_calls[1],dispatch_calls,evaluations};
}
void NativeComparison(bool blend,float yaw,MoveVector travel,float dt=1.f/60){
    Setup(blend);Matrix(hero+0x14,yaw,{2,3,4});W(state+0x2c,travel);
    const auto initial=guest;
    native_hooks=false;const auto baseline=Step(dt);
    guest=initial;native_hooks=true;const auto corrected=Step(dt);
    CHECK(corrected.dispatch==1&&corrected.single==unsigned(!blend)&&corrected.dual==unsigned(blend));
    CHECK(corrected.eval==unsigned(blend?2:1));
    CHECK(corrected.rotation==baseline.rotation&&corrected.time==baseline.time);
    const float len=std::hypot(travel.x,travel.z),tx=travel.x/len,tz=travel.z/len;
    const float co=std::sin(yaw)*tx+std::cos(yaw)*tz,si=std::cos(yaw)*tx-std::sin(yaw)*tz;
    CHECK(Near(corrected.delta.x,co*baseline.delta.x+si*baseline.delta.z));
    CHECK(Near(corrected.delta.z,-si*baseline.delta.x+co*baseline.delta.z));
    CHECK(Near(corrected.delta.y,baseline.delta.y));
    CHECK(Near(std::hypot(corrected.delta.x,corrected.delta.z),std::hypot(baseline.delta.x,baseline.delta.z)));
    CHECK(std::hypot(corrected.delta.x,corrected.delta.z)>.1f);
    CHECK(Near(corrected.delta.x/len*travel.x+corrected.delta.z/len*travel.z,std::hypot(corrected.delta.x,corrected.delta.z)));
}
void SeamNoOp(unsigned exclusion,bool blend){
    Setup(blend);Matrix(0x2e22d0);Matrix(0x2e23a0);Matrix(hero+0x14,0,{0,.2f,.15f});
    auto c=Context();c.esi=node;c.edi=tree+0x50;c.ebp=hero+0x14;c.ebx=1;W(c.esp+0x10,tree);
    switch(exclusion){
    case 0:enabled=false;break;case 1:run_held=false;break;case 2:focused=false;break;case 3:++epoch;break;
    case 4:pending=true;break;case 5:W(hero+0x134,0x20001u);break;case 6:W(0x5110,hero+0x1000);break;
    case 7:W(hero+0xc,0x9400u);W(0x9408,0x9600u);break;
    case 8:W(controller+4,0x40000u);break;case 9:W(row+12,8u);break;
    case 10:W(body+0x30,1u);break;case 11:W(state+8,0x2002u);break;case 12:W(state+8,0x2004u);break;
    case 13:W(0x9000,tree+0x100);break;case 14:W(tree+0x48,0x9804u);break;case 15:W(body+0xf8,row+0x100);break;
    case 16:W(node+8,hero+0x1000);break;case 17:c.ebp=0xd200;break;case 18:c.ebx=0;break;
    case 19:W(hero+0x108,int16_t(0));break;case 20:W(hero+0x10,0u);break;case 21:W(tree+4,uint16_t(0x1000));break;
    case 22:W(0x9100,node2);break;case 23:W(tree+0x78,0x9100u);break;case 24:W(tree+0x54,0.f);break;
    case 25:W(tree+0x54,.2f);break;case 26:W(state+0x2c,MoveVector{});break;
    case 27:W(state+0x64,int16_t(1));break;case 28:W(hero+0x54,0x9600u);break;
    case 29:W(body+0x130,0x40u);break;case 30:forward_run.run=false;break;
    case 31:view_valid=false;break;case 32:W(tree+8,hero+0x1000);break;
    case 33:W(state+0x4c,0.f);break;case 34:W(state+8,0u);break;
    case 35:W(tree+0x54,std::numeric_limits<float>::quiet_NaN());break;
    case 36:W(state+0x2c,MoveVector{std::numeric_limits<float>::infinity(),0,1});break;
    case 37:W(state+0x2c,MoveVector{1,std::numeric_limits<float>::quiet_NaN(),0});break;
    case 38:W(0x2e22f0,MoveVector{});W(0x2e23c0,MoveVector{});break;
    case 39:forward_run.tree=tree+0x100;break;
    case 40:forward_run.base=nullptr;break;
    case 41:W(state,0x28cc90u);break;
    }
    const auto before=guest;const auto cpu=c;
    if(blend)MinorityShoulderRunRootBlend(c,guest.data());else MinorityShoulderRunRootSingle(c,guest.data());
    CHECK(before==guest&&std::memcmp(&cpu,&c,sizeof(c))==0);
}
void PoseContract(bool blend){
    Setup(blend);Matrix(0x2e22d0,.3f,{1,2,3});Matrix(0x2e23a0,.3f,{1,2,3});Matrix(hero+0x14,.7f,{1.1f,2.2f,3.3f});
    W(state+0x2c,MoveVector{0,0,-1});auto c=Context();c.esi=node;c.edi=tree+0x50;c.ebp=hero+0x14;c.ebx=1;W(c.esp+0x10,tree);
    const auto before=guest;const auto cpu=c;
    if(blend)MinorityShoulderRunRootBlend(c,guest.data());else MinorityShoulderRunRootSingle(c,guest.data());
    CHECK(std::memcmp(&cpu,&c,sizeof(c))==0);
    for(size_t i=0;i<guest.size();++i)if(i<hero+0x44||i>=hero+0x50||(i>=hero+0x48&&i<hero+0x4c))CHECK(guest[i]==before[i]);
    const auto p=R<MoveVector>(hero+0x44);CHECK(p.y==2.2f);CHECK(Near(std::hypot(p.x-1,p.z-3),std::hypot(.1f,.3f)));
}
void NativeRootVariants(bool blend){
    // Synthetic lateral/vertical samples extend the original decoder fixture to
    // axes absent from John's forward root keys; they are not shipped asset edits.
    Setup(blend);Matrix(hero+0x14,.4f,{2,3,4});W(state+0x2c,MoveVector{-1,9,0});
    for(uint32_t k:{keys,keys2})for(unsigned i=0;i<std::size(run_keys);++i){
        const float z=R<float>(k+16*i+12);W(k+16*i+4,z*.2f);W(k+16*i+8,z*.3f);
    }
    W(tree+0x50,.2f);if(blend)W(tree+0x98,.60f);
    const auto initial=guest;native_hooks=false;const auto baseline=Step(1.f/60);
    guest=initial;native_hooks=true;const auto corrected=Step(1.f/60);
    const float co=-std::sin(.4f),si=-std::cos(.4f);
    CHECK(Near(corrected.delta.x,co*baseline.delta.x+si*baseline.delta.z));
    CHECK(Near(corrected.delta.z,-si*baseline.delta.x+co*baseline.delta.z));
    CHECK(corrected.rotation==baseline.rotation&&corrected.time==baseline.time);
    CHECK(corrected.delta.y>0&&Near(corrected.delta.y,baseline.delta.y));
    CHECK(Near(std::hypot(corrected.delta.x,corrected.delta.z),std::hypot(baseline.delta.x,baseline.delta.z)));
    Setup(blend);for(uint32_t k:{keys,keys2})for(unsigned i=0;i<std::size(run_keys);++i)W(k+16*i+4,MoveVector{});
    const auto zero=Step(1.f/60);CHECK(Near(zero.delta.x,0)&&Near(zero.delta.y,0)&&Near(zero.delta.z,0));
    CHECK(zero.dispatch==1&&zero.single==unsigned(!blend)&&zero.dual==unsigned(blend));
}
void NativeFallbacks(){
    for(unsigned mode=0;mode<4;++mode){
        Setup(true);
        if(mode==0)W(tree+0x88,0.f);
        if(mode==1)W(tree+0x90,0x9200u);
        if(mode==2)W(0x9200,0u);
        if(mode==3){W(tree+0x4c,0.f);W(tree+0x88,1.f);}
        const auto r=Step(1.f/60);
        CHECK(r.single==unsigned(mode<3)&&r.dual==unsigned(mode==3)&&r.dispatch==1&&r.eval==1);
        CHECK(r.delta.x>.1f&&Near(r.delta.z,0));
    }
    // Real path switching on consecutive updates cannot apply both corrections.
    Setup(true);const auto first=Step(1.f/60);W(tree+0x88,0.f);const auto second=Step(1.f/60);
    CHECK(first.dual==1&&first.single==0&&second.single==1&&second.dual==0);
    W(tree+0x88,.35f);const auto third=Step(1.f/60);CHECK(third.dual==1&&third.single==0);
}
void NativeDisabled(){
    for(bool blend:{false,true})for(unsigned why=0;why<6;++why){
        Setup(blend);const auto initial=guest;native_hooks=false;const auto baseline=Step(1.f/60);
        guest=initial;native_hooks=true;
        if(why==0)enabled=false;if(why==1)run_held=false;if(why==2)focused=false;
        if(why==3)++epoch;if(why==4)pending=true;if(why==5)forward_run.run=false;
        const auto rejected=Step(1.f/60);
        CHECK(rejected.rotation==baseline.rotation&&rejected.time==baseline.time);
        CHECK(std::memcmp(&rejected.delta,&baseline.delta,sizeof(MoveVector))==0);
        CHECK(std::memcmp(&rejected.position,&baseline.position,sizeof(MoveVector))==0);
        CHECK(std::memcmp(&rejected.velocity,&baseline.velocity,sizeof(MoveVector))==0);
    }
}
void NativeTransition(bool blend){
    Setup(blend);W(hero+0x10,3u);Matrix(hero+0x14,.4f,{2,3,4});
    W(tree+0x60,0x8804u);W(node+0x1c,std::array<float,4>{1,0,0,0});
    W(node+0x2c,MoveVector{2,3,4});W(node+0x38,0.f);W(node+0x3c,.12f);
    // Native transition interpolation is executed, with a controlled prior pose;
    // this does not pretend to be a full authored strafe-to-run animation fixture.
    for(unsigned i=0;i<10;++i){
        W(state+0x2c,MoveVector{i<5?1.f:-1.f,0,0});
        const auto old_forward=R<MoveVector>(hero+0x34);
        const auto initial=guest;native_hooks=false;const auto baseline=Step(1.f/60);
        const auto phase=R<float>(node+0x38);
        guest=initial;native_hooks=true;const auto corrected=Step(1.f/60);
        const float tx=i<5?1.f:-1.f;
        const float length=std::hypot(old_forward.x,old_forward.z);
        const float co=old_forward.x*tx/length,si=old_forward.z*tx/length;
        CHECK(Near(corrected.delta.x,co*baseline.delta.x+si*baseline.delta.z));
        CHECK(Near(corrected.delta.z,-si*baseline.delta.x+co*baseline.delta.z));
        CHECK(Near(corrected.delta.y,baseline.delta.y));
        CHECK(corrected.rotation==baseline.rotation&&corrected.time==baseline.time&&R<float>(node+0x38)==phase);
        CHECK(corrected.dispatch==1&&corrected.single==unsigned(!blend)&&corrected.dual==unsigned(blend));
    }
    CHECK(R<float>(node+0x38)>=.12f);
}
float Continuous(unsigned hz,bool blend){
    Setup(blend);float distance=0;unsigned wraps=0;float last_time=0;
    for(unsigned i=0;i<hz*2;++i){
        const float desired=float((i/(hz/4))%8)*.7853981633974483f;
        const float actor=float(i)*.08f; // Already-bounded body orientation is an independent contract.
        Matrix(hero+0x14,actor,R<MoveVector>(hero+0x44));
        view_x=std::sin(float(i)*1.9f);view_z=std::cos(float(i)*1.9f);
        W(state+0x2c,MoveVector{std::sin(desired),0,std::cos(desired)});
        const auto r=Step(1.f/hz);const float d=std::hypot(r.delta.x,r.delta.z);distance+=d;
        CHECK(d>0&&d<.4f);CHECK(Near(r.delta.x,std::sin(desired)*d,.0002f)&&Near(r.delta.z,std::cos(desired)*d,.0002f));
        CHECK(r.single==unsigned(!blend)&&r.dual==unsigned(blend)&&r.dispatch==1);
        CHECK(forward_run.run&&forward_run.tree==tree&&R<uint32_t>(tree+0x48)==0x9800);
        if(r.time<last_time)++wraps;last_time=r.time;
    }
    CHECK(wraps>=2);return distance;
}
void CarryRoot(bool blend){
    for(float dt:{1.f/30,1.f/60,.023f})for(float yaw:{0.f,.8f,3.1415926536f})
    for(MoveVector travel:std::array<MoveVector,5>{{{0,0,1},{0,0,-1},{1,0,0},{-1,0,0},{1,0,-1}}}){
        SetupCarryRoot(blend);Matrix(hero+0x14,yaw,{2,3,4});W(state+0x20,travel);
        const auto before=guest;native_hooks=false;const auto baseline=Step(dt);
        guest=before;native_hooks=true;const auto corrected=Step(dt);
        CHECK(corrected.rotation==baseline.rotation&&corrected.time==baseline.time);
        CHECK(corrected.single==unsigned(!blend)&&corrected.dual==unsigned(blend)&&corrected.dispatch==1);
        const float length=std::hypot(travel.x,travel.z),d=std::hypot(corrected.delta.x,corrected.delta.z);
        CHECK(d>0&&Near(d,std::hypot(baseline.delta.x,baseline.delta.z))&&Near(corrected.delta.y,baseline.delta.y));
        CHECK(Near(corrected.delta.x,travel.x/length*d)&&Near(corrected.delta.z,travel.z/length*d));
        CHECK(R<float>(carry_target+0x154)==-20.f&&R<uint32_t>(carry_state+0x10)==0x10001);
        // Actual native matrix composition used by121084 keeps the held offset
        // relative to the holder's facing, independently of the travel vector.
        auto c=Context();c.ecx=0x2b3b00;Push(c,hero+0x14);Push(c,0x124000);Push(c,0xf00d);
        sub_000B01F0(c,guest.data());CHECK(c.esp==stack&&c.top==0);
        const auto held=R<MoveVector>(0x124030),offset=R<MoveVector>(0x2b3b30);
        CHECK(Near(held.x,corrected.position.x+std::cos(yaw)*offset.x+std::sin(yaw)*offset.z));
        CHECK(Near(held.z,corrected.position.z-std::sin(yaw)*offset.x+std::cos(yaw)*offset.z));
    }
    for(unsigned why=0;why<14;++why){
        SetupCarryRoot(blend);Matrix(0x2e22d0);Matrix(0x2e23a0);Matrix(hero+0x14,0,{0,.2f,.15f});
        auto c=Context();c.esi=node;c.edi=tree+0x50;c.ebp=hero+0x14;c.ebx=1;W(c.esp+0x10,tree);
        switch(why){
        case 0:enabled=false;break;case 1:focused=false;break;case 2:W(state+8,5u);break;
        case 3:W(tree+0x84,0x9900u);break;case 4:W(carry_name+4,uint8_t('X'));break;
        case 5:W(carry_registry+0xac,9u);break;case 6:W(carry_state+0xc,2u);break;
        case 7:c.esi=node2;W(node2+8,hero);break;case 8:c.ebp=0x124000;break;case 9:c.ebx=0;break;
        case 10:W(tree+0x54,0.f);break;case 11:W(tree+0x54,.2f);break;case 12:view_valid=false;break;
        case 13:W(state+0x34,1u);break;
        }
        const auto before=guest,cpu=std::vector<uint8_t>((uint8_t*)&c,(uint8_t*)&c+sizeof(c));
        if(blend)MinorityShoulderRunRootBlend(c,guest.data());else MinorityShoulderRunRootSingle(c,guest.data());
        CHECK(before==guest&&std::memcmp(cpu.data(),&c,sizeof(c))==0);
    }
    float distances[2]{};
    for(unsigned hz:{30u,60u}){
        SetupCarryRoot(blend);float distance=0;
        for(unsigned frame=0;frame<hz*2;++frame){
            const float heading=float(frame)*.07f,travel=float(frame/(hz/4))*1.5707963268f;
            Matrix(hero+0x14,heading,R<MoveVector>(hero+0x44));W(state+0x20,MoveVector{std::sin(travel),0,std::cos(travel)});
            const auto r=Step(1.f/hz);const float d=std::hypot(r.delta.x,r.delta.z);distance+=d;
            CHECK(d>0&&Near(r.delta.x,std::sin(travel)*d)&&Near(r.delta.z,std::cos(travel)*d));
        }
        distances[hz==60]=distance;
    }
    CHECK(Near(distances[0],distances[1],.001f)&&Near(distances[0],2*1.537078261f,.001f));
    std::printf("PASS carry %s original root/delta/velocity:45 heading/dt/direction cases,14 exclusions, holder-relative native attachment composition,2s distance30Hz %.8f/60Hz %.8f\n",blend?"blend":"single",distances[0],distances[1]);
}
#ifndef MR_ROOT_TEST_NO_MAIN
int main(){
    LoadOriginal();
    for(bool blend:{false,true}){
        for(float yaw:{0.f,.4f,1.5707963268f,3.1415926536f})
            for(MoveVector d:std::array<MoveVector,8>{{{0,0,1},{1,0,1},{1,0,0},{1,0,-1},{0,0,-1},{-1,0,-1},{-1,0,0},{-1,0,1}}})NativeComparison(blend,yaw,d);
        PoseContract(blend);for(unsigned i=0;i<42;++i)SeamNoOp(i,blend);NativeRootVariants(blend);
        const float a=Continuous(30,blend),b=Continuous(60,blend);
        std::printf("native %s 2s distance: 30Hz %.8f, 60Hz %.8f\n",blend?"blend":"single",a,b);
        CHECK(Near(a,b,.001f));CHECK(Near(a,3*4.798687458f,.001f));
    }
    NativeFallbacks();NativeDisabled();NativeTransition(false);NativeTransition(true);
    CarryRoot(false);CarryRoot(true);
    Setup();native_hooks=false;const auto without=Step(1.f/60);CHECK(Near(without.delta.x,0)&&without.delta.z>.1f);
    Setup();const auto with=Step(1.f/60);CHECK(with.delta.x>.1f&&Near(with.delta.z,0));
    CHECK(!Near(with.delta.x,without.delta.x));
    std::puts("PASS actual original rebase/evaluator/single+blend pose/delta/velocity, 64 direction cases, 84 exclusions, lateral/Y/zero preservation, native fallback/transition and lifecycle no-op, loop wrap and 30/60 parity; omitted-hook negative control fails desired travel");
}
#endif
