#include "../src/game/shoulder_aim.cpp"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <vector>

#define CHECK(x) do { if (!(x)) { std::fprintf(stderr,"line %d: %s\n",__LINE__,#x); std::exit(90); } } while (0)
std::vector<uint8_t> guest(0x400000);
bool enabled=true, camera_active=true, input_active=true, native_hooks=true;
uint32_t manual_target=0;
uint32_t denied=UINT32_MAX;
pc::ShoulderLook sample{1,2};
Vec3 view_position{.55f,1.5f,-2.6f}, view_direction{0,0,1};
constexpr uint32_t hero=0x6000, body=0x8000, controller=0xa000, camera=0x3000, registry=0x10000;
constexpr uint32_t weapon=0x40000,weapon_component=0x41000,weapon_properties=0x42000,procedure=0x43000;
std::vector<uint32_t> entities;
unsigned ray_calls=0, intersections=0, hero_intersections=0,last_region=0;
unsigned actor_turns=0;
unsigned log_rows=0;
unsigned reticle_rows=0;
float world_distance=30;
namespace mem { bool IsCommitted(uint32_t a) { return a>=0x1000 && a<0x400000 && a!=denied; } }
namespace pc {
bool ShoulderCameraEnabled() { return enabled; }
bool ShoulderLookSnapshot(ShoulderLook& value) { value=sample;return input_active; }
void FirearmReticle(uint64_t serial,uint64_t epoch) { CHECK(serial==sample.serial&&epoch==sample.epoch);++reticle_rows; }
}
namespace logx { void Write(Level,const char*,...) { ++log_rows; } }
bool MinorityShoulderLockTarget(uint8_t*,uint32_t h,uint32_t& handle) { handle=manual_target;return h==hero&&manual_target; }
bool MinorityShoulderView(uint8_t*,uint32_t h,float& px,float& py,float& pz,float& dx,float& dy,float& dz) {
    px=view_position.x;py=view_position.y;pz=view_position.z;dx=view_direction.x;dy=view_direction.y;dz=view_direction.z;
    return camera_active && h==hero;
}
template<class T> void W(uint32_t a,T v) { std::memcpy(guest.data()+a,&v,sizeof(v)); }
template<class T> T R(uint32_t a) { T v;std::memcpy(&v,guest.data()+a,sizeof(v));return v; }
bool Near(float a,float b,float e=.0001f) { return std::abs(a-b)<e; }
bool Near(Vec3 a,Vec3 b) { return Near(a.x,b.x) && Near(a.y,b.y) && Near(a.z,b.z); }
void MinorityWeaponReloadAccepted(X86Context&,uint8_t*){} // Magazine accounting is outside the aiming fixture.
#include "../analysis/shoulder_aim_native_fixture.inc"
X86_FUNC(sub_00028F20) { CHECK(false); }
X86_FUNC(sub_00035C20) { ctx.esp+=4; }
X86_FUNC(sub_00056310) { CHECK(false); }
X86_FUNC(sub_000F6CA0) { CHECK(false); }
X86_FUNC(sub_00055810) { CHECK(false); }
X86_FUNC(sub_001076B0) {
    ++actor_turns;CHECK(R<uint32_t>(ctx.esp+4)==hero);CHECK(Near(R<Vec3>(R<uint32_t>(ctx.esp+8)),Vec3{1,0,0}));ctx.esp+=20;
}
X86_FUNC(sub_000503C0) { W(R<uint32_t>(ctx.esp+4),std::array<float,2>{127,-127});ctx.esp+=12; }
X86_FUNC(sub_000F7BA0) { CHECK(R<uint32_t>(ctx.esp+4)==0x21);ctx.eax=0x22000;ctx.esp+=8; }
X86_FUNC(sub_00141F20) { CHECK(false); }
X86_FUNC(sub_00142910) { CHECK(false); }
X86_FUNC(sub_001F2740) { CHECK(false); }
X86_FUNC(sub_001F2F25) { CHECK(false); }
X86_FUNC(sub_00153830) {
    last_region=R<uint32_t>(ctx.esp+4);
    W(ctx.ecx,std::array<uint32_t,4>{0x25000+uint32_t(entities.size()*4),0x25000,0,0});ctx.esp+=16;
}
bool Intersect(uint32_t start,uint32_t end,uint32_t output,float distance) {
    const Vec3 a=R<Vec3>(start),b=R<Vec3>(end);
    const double x=double(b.x)-a.x,y=double(b.y)-a.y,z=double(b.z)-a.z;
    const double denominator=x*view_direction.x+y*view_direction.y+z*view_direction.z;
    const double depth=distance+(view_position.x-a.x)*view_direction.x+(view_position.y-a.y)*view_direction.y+(view_position.z-a.z)*view_direction.z;
    const double along=depth/denominator;
    if(distance<=0||!std::isfinite(along)||along<=0||along>1)return false;
    W(output,Vec3{a.x+float(x*along),a.y+float(y*along),a.z+float(z*along)});return true;
}
X86_FUNC(sub_00185560) {
    ++ray_calls;ctx.eax=Intersect(R<uint32_t>(ctx.esp+4),R<uint32_t>(ctx.esp+8),R<uint32_t>(ctx.esp+12),world_distance);ctx.esp+=20;
}
X86_FUNC(sub_00146180) {
    const uint32_t entity=R<uint32_t>(ctx.esp+12);++intersections;if(entity==hero)++hero_intersections;
    ctx.eax=Intersect(R<uint32_t>(ctx.esp+4),R<uint32_t>(ctx.esp+8),R<uint32_t>(ctx.esp+16),R<float>(entity+0x150));ctx.esp+=4;
}
void x86_icall(X86Context& ctx,uint8_t* base,uint32_t target) {
    if(target==0x35c20) { sub_00035C20(ctx,base);return; }
    if(target==0x2d080) { sub_0002D080(ctx,base);return; }
    if(target==0x147b30) { sub_00147B30(ctx,base);return; }
    if(target==0x1855a0) { sub_001855A0(ctx,base);return; }
    if(target==0x12c00) { sub_00012C00(ctx,base);return; }
    if(target==0x12c90) { sub_00012C90(ctx,base);return; }
    if(target==0x111111) { ctx.eax=1;ctx.esp+=4;return; }
    std::fprintf(stderr,"unhandled %x ecx=%x esi=%x ret=%x\n",target,ctx.ecx,ctx.esi,R<uint32_t>(ctx.esp));CHECK(false);
}
void Entity(uint32_t entity,unsigned slot,float distance) {
    const uint32_t handle=0x2000+slot*8;
    W(entity+0x134,handle);W(registry+0xa0+slot*8,entity);W(registry+0xa4+slot*8,1u);
    W(entity,0x27000u);W(entity+0xd0,0x28000u);W(entity+0x150,distance);
    W(0x25000+uint32_t(entities.size())*4,handle);entities.push_back(entity);
}
void Setup() {
    std::fill(guest.begin(),guest.end(),0);LoadNativeConstants();entities.clear();ray={};cache={};
    enabled=camera_active=input_active=native_hooks=true;denied=UINT32_MAX;sample={1,2};manual_target=0;reticle_rows=0;
    view_position={.55f,1.5f,-2.6f};view_direction={0,0,1};world_distance=30;ray_calls=intersections=hero_intersections=actor_turns=0;
    W(0x2dafe8,0x5000u);W(0x510c,0x9000u);W(0x2dbd1c,camera);W(0x2db9f8,registry);
    W(0x9034,0x9100u);W(0x9110,0x9200u);W(0x9208,-1.f);W(0x9218,0x9300u);W(0x9300,0x23000u);
    W(camera+0xe4,0x23000u);W(0x23004,0x24000u);W(0x23000,0x23100u);W(0x23100,0x23100u);
    W(hero+0xe4,0x23000u);
    W(0x27064,0x111111u);W(0x28000,0x29000u);W(0x2903c,0x111111u);
    Entity(hero,1,1);Entity(0x30000,2,8);Entity(0x31000,3,12);
    W(hero+0x13c,controller);W(hero+0x130,body);W(hero+0x54,hero+0x14);W(hero+0x34,Vec3{0,0,1});W(hero+0x44,Vec3{});
    W(body+0x140,procedure);W(procedure+4,hero);W(procedure+0x84,0x2080u);W(registry+0x120,weapon);W(registry+0x124,1u);
    W(weapon+0x134,0x2080u);W(weapon+0x13c,weapon_component);W(weapon_component,0x28c560u);W(weapon_component+4,weapon);W(weapon_component+0x18,0x2008u);
    W(weapon+0x140,weapon_properties);W(weapon_properties+0xe4,.5f);W(weapon+0x54,weapon+0x14);
    W(weapon+0x34,Vec3{0,0,1});W(weapon+0x44,Vec3{.2f,1.25f,.1f});
    W(controller+4,0x40000u); // Original equip56B50 sets this armed bit; it must not exclude aiming.
    W(hero+0x140,0xb000u);W(0xb2f8,1.f);W(0x517c,1.f/60);W(0x2dc0c0,1.f);
    W(0x22000,0x287738u);W(0x2200c,0x21u);W(0x22010,Vec3{1,0,0});
    W(0x2e20d0,0x50000u);W(0x50000,0x50020u);W(0x50004,0x50024u);W(0x50020,0x50100u);
    W(0x50100,0x24u);W(0x50108,uint16_t(2));W(0x50114,0x60004u);W(0x60004,0x60104u);W(0x60104,0u);
    W(body,body+4);W(body+8,body);
}
X86Context Context() { X86Context c{};c.esp=0x18000;c.fcw=0x27f;return c; }
void Preserve(X86Context& c,void(*fn)(X86Context&,uint8_t*)) {
    const auto before=c;fn(c,guest.data());CHECK(!std::memcmp(&before,&c,sizeof(c)));
}
void RayAndScope() {
    Setup();auto c=Context();Vec3 point{};
    const auto scratch=std::vector<uint8_t>(guest.begin()+c.esp-0x2000,guest.begin()+c.esp);
    CHECK(AimPoint(c,guest.data(),hero,view_position,view_direction,point));
    CHECK(Near(point,Vec3{.55f,1.5f,5.4f}));CHECK(hero_intersections==0 && intersections==2 && ray_calls==1);
    CHECK(std::equal(scratch.begin(),scratch.end(),guest.begin()+c.esp-0x2000));
    CHECK(!ray.base);c.esi=hero;CHECK(!MinorityShoulderAimExcludeHero(c,guest.data()));
    CHECK(AimPoint(c,guest.data(),hero,view_position,view_direction,point));CHECK(ray_calls==1);
    ++sample.serial;world_distance=5;CHECK(AimPoint(c,guest.data(),hero,view_position,view_direction,point));CHECK(Near(point.z,2.4f));CHECK(ray_calls==2);
    ++sample.epoch;world_distance=30;W(0x31150,3.f);CHECK(AimPoint(c,guest.data(),hero,view_position,view_direction,point));CHECK(Near(point.z,5.4f));CHECK(ray_calls==3);
    Setup();native_hooks=false;CHECK(AimPoint(c,guest.data(),hero,view_position,view_direction,point));CHECK(Near(point.z,5.4f));CHECK(hero_intersections==1);
    Setup();world_distance=0;entities.clear();CHECK(AimPoint(c,guest.data(),hero,view_position,view_direction,point));CHECK(Near(point.z,497.4f));
}
void Firearm() {
    for(const Vec3 direction:{Vec3{0,0,1},Vec3{1,0,0},Vec3{0,.6f,.8f},Vec3{0,-.6f,.8f}}) {
        Setup();view_direction=direction;auto c=Context();c.ecx=controller;W(c.esp,0xfffffff0u);W(c.esp+4,hero);
        sub_00057730(c,guest.data());CHECK(c.esp==0x18008);CHECK(Near(R<Vec3>(0x22010),direction));
        CHECK(R<uint32_t>(0x60000)==0x287770);CHECK(R<uint32_t>(0x6000c)==0xa && R<uint32_t>(0x60010)==2);
        CHECK(Near(R<Vec3>(0x60014),Vec3{view_position.x+direction.x*8,view_position.y+direction.y*8,view_position.z+direction.z*8}));
        CHECK(R<uint32_t>(0x60100)==0x2874e8 && R<uint32_t>(0x60110)==4);CHECK(Near(R<Vec3>(0x60114),direction));
        CHECK(R<uint16_t>(0x50108)==0);CHECK(ray_calls==1 && hero_intersections==0);
        CHECK(reticle_rows==1);
    }
}
void Targeted() {
    Setup();auto c=Context();W(c.esp,c.esp+0x18);W(c.esp+4,1u);W(c.esp+0x10,controller);W(c.esp+0x58,hero);
    W(c.esp+0x18,Vec3{0,0,-10});Preserve(c,MinorityShoulderGunTarget);
    CHECK(Near(R<Vec3>(c.esp+0x18),Vec3{.55f,1.5f,5.4f}));
    c.ecx=0x60200;c.esp-=4;W(c.esp,0x576b6u);sub_0005B650(c,guest.data());CHECK(c.esp==0x18008);
    CHECK(R<uint32_t>(0x60200)==0x287770 && R<uint32_t>(0x6020c)==0xa && R<uint32_t>(0x60210)==2);
    CHECK(R<uint8_t>(0x60220)==1);CHECK(Near(R<Vec3>(0x60214),Vec3{.55f,1.5f,5.4f}));
    Setup();c=Context();W(c.esp,c.esp+0x18);W(c.esp+0x10,controller);W(c.esp+0x58,hero);
    W(c.esp+0x18,Vec3{.55f,1.5f,6});Preserve(c,MinorityShoulderGunTarget);CHECK(Near(R<Vec3>(c.esp+0x18),Vec3{.55f,1.5f,5.4f}));
    W(c.esp+0x18,Vec3{.65f,1.5f,4});Preserve(c,MinorityShoulderGunTarget);CHECK(Near(R<Vec3>(c.esp+0x18),Vec3{.55f,1.5f,5.4f}));CHECK(ray_calls==1);
    // Execute the original targeted function from its allocator through constructor, queue and return.
    Setup();c=Context();c.ecx=0x50000;W(c.esp,0x24u);W(c.esp+4,0u);
    W(c.esp+0x14,controller);W(c.esp+0x18,1u);W(c.esp+0x1c,Vec3{0,0,-10});W(c.esp+0x5c,hero);
    sub_0005769B(c,guest.data());CHECK(c.esp==0x18064);
    CHECK(R<uint16_t>(0x50108)==1);CHECK(R<uint32_t>(body)==0x60004);CHECK(R<uint32_t>(0x60004)==body+4);
    CHECK(Near(R<Vec3>(0x60014),Vec3{.55f,1.5f,5.4f}));CHECK(R<uint8_t>(0x60020)==1);
    Setup();c=Context();c.edi=0x30000;manual_target=R<uint32_t>(c.edi+0x134);
    W(c.esp,c.esp+0x18);W(c.esp+0x10,controller);W(c.esp+0x58,hero);W(c.esp+0x18,Vec3{2,3,4});
    Preserve(c,MinorityShoulderGunTarget);CHECK(Near(R<Vec3>(c.esp+0x18),Vec3{2,3,4}));CHECK(ray_calls==0&&reticle_rows==0);
    manual_target=R<uint32_t>(0x31000+0x134);Preserve(c,MinorityShoulderGunTarget);
    CHECK(Near(R<Vec3>(c.esp+0x18),Vec3{.55f,1.5f,5.4f}));CHECK(ray_calls==1&&reticle_rows==0);
    manual_target=0;Preserve(c,MinorityShoulderGunTarget);CHECK(reticle_rows==1);
}
void GunFacing() {
    for(unsigned n=0;n<8;++n) {
        Setup();auto c=Context();c.ecx=0x50000;W(c.esp,0x24u);W(c.esp+4,0u);
        W(c.esp+0x14,controller);W(c.esp+0x18,1u);W(c.esp+0x1c,Vec3{0,0,-10});W(c.esp+0x5c,hero);sub_0005769B(c,guest.data());
        W(body+0x30,0u);W(body+0x34,0xc000u);W(0xc000,0x28cc8cu);W(0xc03c,Vec3{1,0,0});W(0xc054,3.5f);W(0xb010,0u);
        if(n==1)enabled=false;if(n==2)camera_active=false;if(n==3)input_active=false;
        if(n==4){W(body,body+4);W(body+8,body);W(body+0xc,0u);W(body+0x130,0x40u);}
        if(n==5){W(body,body+4);W(body+8,body);W(body+0x130,0x40u);} // stale type bit, no command
        if(n==6)W(body+0x34,0xc100u);
        c=Context();c.ecx=0xc000;W(c.esp,0xfffffff0u);W(c.esp+4,hero);W(c.esp+8,body);W(c.esp+12,1.f/60);
        if(n==7){W(c.esp+4,0x34000u);W(0x34140,0xb000u);W(0x34130,body);W(0x3413c,controller);W(0x34054,0x34014u);}
        sub_001102A0(c,guest.data());CHECK(c.esp==0x18010);CHECK(actor_turns==(n==0?1u:0u));
    }
}
void Attachments() {
    Setup();Entity(0x32000,4,.5f);W(0x3200c,0x33000u);W(0x33008,hero);
    auto c=Context();Vec3 point{};CHECK(AimPoint(c,guest.data(),hero,view_position,view_direction,point));CHECK(Near(point.z,5.4f));
    ++sample.serial;W(0x33008,0x31000u);CHECK(AimPoint(c,guest.data(),hero,view_position,view_direction,point));CHECK(Near(point.z,5.4f));
    ++sample.serial;W(0x33008,0x32000u);CHECK(AimPoint(c,guest.data(),hero,view_position,view_direction,point));CHECK(Near(point.z,5.4f));
    ++sample.serial;W(0x3200c,0xfffffffcu);CHECK(AimPoint(c,guest.data(),hero,view_position,view_direction,point));CHECK(Near(point.z,5.4f));
    // The exact self/attachment filter cannot affect another ray outside our bounded stack scope.
    ray={guest.data(),hero,0x14000,0x17000};c.esi=hero;c.esp=0x18000;CHECK(!MinorityShoulderAimExcludeHero(c,guest.data()));ray={};
}
Vec3 NativeMuzzle(){
    W(0x44000,Vec3{0,0,R<float>(weapon_properties+0xe4)});auto c=Context();c.ecx=R<uint32_t>(weapon+0x54);
    W(c.esp+4,0x44010u);W(c.esp+8,0x44000u);sub_000AE820(c,guest.data());CHECK(c.esp==0x1800c&&c.top==0);return R<Vec3>(0x44010);
}
Vec3 NativeRay(Vec3 from,Vec3 to){
    W(0x45000,from);W(0x45010,to);W(0x45020,to);W(0x45030,Vec3{});auto c=Context();
    W(c.esp,std::array<uint32_t,9>{0xfffffff0u,0x45000,0x45010,0x23000,3,0x45020,0x45030,0,0});
    ray={guest.data(),hero,0x16000,0x18000};sub_00147B30(c,guest.data());ray={};CHECK(c.esp==0x18004&&c.top==0);
    return R<Vec3>((c.eax&255)?0x45020:0x45010);
}
void Convergence(){
    for(Vec3 direction:{Vec3{0,0,1},Vec3{1,0,0},Vec3{-1,0,0},Vec3{0,.6f,.8f},Vec3{0,-.6f,.8f}}){
        Setup();view_direction=direction;Vec3 origin{},minimum{},player{};uint32_t equipped=0;auto c=Context();
        CHECK(ForwardOrigin(c,guest.data(),hero,view_position,direction,origin,minimum,player,equipped));const Vec3 muzzle=NativeMuzzle();
        CHECK(equipped==0x2080);CHECK((minimum.x-muzzle.x)*direction.x+(minimum.y-muzzle.y)*direction.y+(minimum.z-muzzle.z)*direction.z>=.9999f);
        CHECK((origin.x-player.x)*direction.x+(origin.z-player.z)*direction.z>=-.0001f);
        const Vec3 delta{origin.x-view_position.x,origin.y-view_position.y,origin.z-view_position.z};
        CHECK(Near(delta.x*direction.y-delta.y*direction.x,0)&&Near(delta.x*direction.z-delta.z*direction.x,0));
    }
    Setup();W(0x30150,.5f);world_distance=0;
    const Vec3 far{view_position.x,view_position.y,view_position.z+500};
    CHECK(Near(NativeRay(view_position,far).z,-2.1f)); // Original camera-origin query catches the rear NPC.
    auto c=Context();c.ecx=controller;W(c.esp,0xfffffff0u);W(c.esp+4,hero);sub_00057730(c,guest.data());
    CHECK(!manual_target&&Near(R<Vec3>(0x60014).z,9.4f));CHECK(reticle_rows==1);
    c=Context();c.ecx=0x46000;W(c.esp+4,0x60014u);W(c.esp+8,0u);sub_0010B8E0(c,guest.data());
    CHECK(Near(R<Vec3>(0x46010),R<Vec3>(0x60014))&&R<uint8_t>(0x4601c)==0); // Original procedural pose-command transfer.
    Setup();world_distance=3.4f;Vec3 point{};c=Context();CHECK(AimPoint(c,guest.data(),hero,view_position,view_direction,point));
    CHECK(Near(point.z,1.6f));CHECK(Near(NativeRay(NativeMuzzle(),point).z,.8f)); // Close physical cover still wins from the muzzle.
    // Changed gun pose cannot feed the same view publication back into convergence.
    const auto casts=ray_calls;W(weapon+0x44,Vec3{.2f,1.25f,20.f});CHECK(AimPoint(c,guest.data(),hero,view_position,view_direction,point));CHECK(ray_calls==casts);
    W(hero+0x44,Vec3{0,0,.2f});CHECK(AimPoint(c,guest.data(),hero,view_position,view_direction,point));CHECK(ray_calls==casts+1);
    W(weapon+0x134,0x4080u);W(registry+0x124,2u);W(procedure+0x84,0x4080u);
    CHECK(AimPoint(c,guest.data(),hero,view_position,view_direction,point));CHECK(ray_calls==casts+2);
    // Origin lies across the doorway; the actual BSP resolves its region rather than reusing the hero's.
    Setup();W(0x9208,0.f);W(0x9214,1.f);W(0x9200,0x9400u);W(0x9204,0x9500u);
    W(0x9408,-1.f);W(0x9418,0x9300u);W(0x9508,-1.f);W(0x9518,0x9600u);W(0x9600,0x23500u);W(0x23504,0x24500u);
    c=Context();CHECK(AimPoint(c,guest.data(),hero,view_position,view_direction,point));CHECK(last_region==0x24500&&Near(point.z,5.4f));
    for(unsigned failure=0;failure<7;++failure){Setup();
        if(failure==0)W(registry+0x124,2u);if(failure==1)W(weapon_component+0x18,0x4008u);if(failure==2)W(procedure+4,0x31000u);
        if(failure==3)W(weapon_properties+0xe4,std::numeric_limits<float>::quiet_NaN());if(failure==4)W(0x9034,0u);
        if(failure==5)W(0x9208,1.f);if(failure==6)W(0x9300,0u);
        const auto scratch=std::vector<uint8_t>(guest.begin()+0x16000,guest.begin()+0x18000);c=Context();
        CHECK(!AimPoint(c,guest.data(),hero,view_position,view_direction,point));CHECK(std::equal(scratch.begin(),scratch.end(),guest.begin()+0x16000));
    }
    std::puts("PASS native muzzle transform/pose-command transfer, rear-NPC negative control, forward-only convergence, close muzzle-origin wall ray, same-view cache/hero and weapon changes, actual BSP neighboring-region lookup and invalid-owner/resource fallback. Shape intersections controlled; no full projectile world simulation.");
}
void Projectile(){
    for(float near:{3.4f,5.f,12.f})for(float side:{-.55f,.55f})for(float speed:{20.f,80.f})for(float scale:{.5f,1.f}){
        Setup();view_position.x=side;world_distance=0;W(0x30150,near);W(0x31150,40.f);
        W(weapon+0x14,Vec3{1,0,0});W(weapon+0x24,Vec3{0,1,0});W(weapon+0x34,Vec3{0,0,scale});const Vec3 muzzle=NativeMuzzle();
        auto c=Context();c.edi=weapon;W(c.esp+0xcc,weapon);W(c.esp+0xd0,hero);W(0x47000,muzzle);
        const std::array<float,16> original{1,0,0,0,0,1,0,0,0,0,scale,0,muzzle.x,muzzle.y,muzzle.z,1};
        Vec3 pose{};CHECK(AimPoint(c,guest.data(),hero,view_position,view_direction,pose));const auto casts=ray_calls;
        auto build=c;sub_00015FA4(build,guest.data());CHECK(build.esp==c.esp&&build.top==0&&ray_calls==casts);
        const auto corrected=R<std::array<float,16>>(c.esp+0x44);
        for(unsigned i:{3u,7u,11u,12u,13u,14u,15u})CHECK(corrected[i]==original[i]);
        const Vec3 exact{side,view_position.y,view_position.z+near};
        const Vec3 aim{exact.x-muzzle.x,exact.y-muzzle.y,exact.z-muzzle.z};
        const float length=std::sqrt(aim.x*aim.x+aim.y*aim.y+aim.z*aim.z);
        CHECK(Near(Vec3{corrected[8],corrected[9],corrected[10]},Vec3{aim.x/length*scale,aim.y/length*scale,aim.z/length*scale}));
        if(near==3.4f)CHECK(pose.z>exact.z+.5f); // The pose stays stable while the shot converges precisely nearby.
        W(0x48054,c.esp+0x44);W(c.esp+0x28,weapon_properties);W(weapon_properties+0x2c,speed);
        W(c.esp+0xc8,0x49000u);W(0x4902c,99.f);auto velocity=c;velocity.esi=0x48000;sub_0001620A(velocity,guest.data());
        const Vec3 v=R<Vec3>(c.esp+0x2c);CHECK(velocity.esp==c.esp&&velocity.top==0);
        CHECK(Near(v,Vec3{aim.x/length*speed*scale,aim.y/length*speed*scale,aim.z/length*speed*scale}));
        const float time=length/(speed*scale);CHECK(Near(Vec3{muzzle.x+v.x*time,muzzle.y+v.y*time,muzzle.z+v.z*time},exact));
        // Original global-world query still resolves a nearer cover plane from the real muzzle.
        world_distance=3.3f;CHECK(Near(NativeRay(muzzle,exact).z,.7f));
    }
    Setup();world_distance=0;Vec3 target{};auto c=Context();CHECK(AimPoint(c,guest.data(),hero,view_position,view_direction,target,true));
    c.edi=weapon;W(c.esp+0xcc,weapon);W(c.esp+0xd0,hero);
    std::array<float,16> advanced{1,0,0,0,0,1,0,0,0,0,1,0,.2f,1.25f,20.f,1};W(c.esp+0x44,advanced);
    Preserve(c,MinorityShoulderProjectileAim);CHECK(Near(R<Vec3>(c.esp+0x64),view_direction)); // Never fire backward at an old near point.
    for(unsigned rejection=0;rejection<7;++rejection){
        Setup();auto c=Context();c.edi=weapon;W(c.esp+0xcc,weapon);W(c.esp+0xd0,hero);
        std::array<float,16> m{1,0,0,0,0,1,0,0,0,0,1,0,.2f,1.25f,.6f,1};W(c.esp+0x44,m);
        if(rejection==0)manual_target=0x2010;if(rejection==1)enabled=false;if(rejection==2)input_active=false;
        if(rejection==3)W(c.esp+0xd0,0x31000u);if(rejection==4)++c.edi;if(rejection==5)W(registry+0x124,2u);
        if(rejection==6){m[4]=0;m[5]=0;m[6]=1;W(c.esp+0x44,m);world_distance=0;entities.clear();view_position={.2f,1.25f,-2.6f};}
        Preserve(c,MinorityShoulderProjectileAim);CHECK((R<std::array<float,16>>(c.esp+0x44)==m));
    }
    std::puts("PASS original16DD0 spawn matrix and1620A velocity selection:24 near/far/shoulder/speed cases converge on exact reticle point, stable pose is separate, muzzle/scale/speed retained, close world-plane occlusion, manual lock/NPC/off/focus/generation/degenerate no-op. Final native spread and world shape broadphase remain unchanged external boundaries.");
}
void Exclusions() {
    for(unsigned n=0;n<7;++n) {
        Setup();auto c=Context();c.esi=0x22000;W(c.esp+0x38,hero);W(c.esp+8,controller);
        if(n==0)enabled=false;if(n==1)camera_active=false;if(n==2)input_active=false;
        if(n==3)W(c.esp+0x38,0x30000u);if(n==4){W(body+0xf8,0xd000u);W(0xd00c,8u);}
        if(n==5){W(hero+0xc,0x7000u);W(0x7008,0x30000u);}if(n==6)W(c.esp+8,0x34000u);
        const auto before=guest;Preserve(c,MinorityShoulderGunDirection);CHECK(guest==before);
    }
    Setup();native_hooks=false;auto c=Context();c.ecx=controller;W(c.esp,0xfffffff0u);W(c.esp+4,hero);
    sub_00057730(c,guest.data());const auto original=guest;
    for(unsigned n=0;n<3;++n) {
        Setup();if(n==0)enabled=false;if(n==1)camera_active=false;if(n==2)input_active=false;
        c=Context();c.ecx=controller;W(c.esp,0xfffffff0u);W(c.esp+4,hero);sub_00057730(c,guest.data());
        CHECK(guest==original);CHECK(ray_calls==0&&reticle_rows==0);
    }
}
int main() {
    RayAndScope();Firearm();Targeted();GunFacing();Attachments();Convergence();Projectile();Exclusions();
    const char* trace=std::getenv("MR_CAMERA_TRACE");CHECK(trace && !std::strcmp(trace,"1") ? log_rows>0 && log_rows<=315 : log_rows==0);
    std::puts("PASS: original targeted/untargeted commands, allocator/queue and native firearm turn gate, native nearest ray traversal, precise pitches, scoped self/attachment exclusion, cache, native fallback and CPU/stack preservation");
}
