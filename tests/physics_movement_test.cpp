#include "game/physics.cpp"
#include "cpu/x86_ops.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#define CHECK(x) do { if(!(x)){std::fprintf(stderr,"line %d: %s\n",__LINE__,#x);std::exit(90);} }while(0)
std::vector<uint8_t> guest(0x1000000,0);
bool enabled=true;
namespace pc { bool PersistentPhysicsEnabled(){return enabled;} }
namespace mem { bool IsCommitted(uint32_t p){return p>=0x1000&&p<guest.size();} }
namespace logx { void Write(Level,const char*,...){} }
template<class T>void W(uint32_t p,T v){std::memcpy(guest.data()+p,&v,sizeof(v));}
uint32_t R(uint32_t p){uint32_t v;std::memcpy(&v,guest.data()+p,4);return v;}
float F(uint32_t p){float v;std::memcpy(&v,guest.data()+p,4);return v;}
#include "physics_armed_fixture.h"
bool Near(float a,float b){return std::abs(a-b)<0.00003f;}
// GENERATED_DECLARATIONS
unsigned invalidated=0,events=0,world_queries=0;
bool plane=false;
constexpr uint32_t hero=0x10000,other=0x11000,hero_shape=0x20000,other_shape=0x21000;
constexpr uint32_t world=0x80000,ragdoll=0x81000,bone=0x82000,vertex=0x83000,component=0x84000;
constexpr uint32_t compound=0x90000,head=0x90100,bounds=0x90200,node=0x90300,bound=0x90400,limb_shape=0x91000;
X86_FUNC(sub_001D62A0){CHECK(false);}
X86_FUNC(sub_0001D730){CHECK(false);}
X86_FUNC(sub_000B49A0){++events;ctx.eax=0;ctx.esp+=12;}
X86_FUNC(sub_000BDE30){CHECK(false);}
X86_FUNC(sub_0005FD10){CHECK(false);}
X86_FUNC(sub_000BE080){CHECK(R(ctx.esp+4)==0);ctx.esp+=8;}
X86_FUNC(sub_001853A0){ctx.eax=0;ctx.esp+=4;}
X86_FUNC(sub_00185AD0){
 ++world_queries;CHECK(movement_pass.hero==0); // TLS must end before original world correction.
 const auto point=R(ctx.esp+4),normal=R(ctx.esp+16),contact=R(ctx.esp+20);
 // Controlled world-query boundary, not the game's mesh acceleration structure.
 // Plane x=-0.5, with allowed space on +X; native1EA40 computes/sets correction.
 if(plane&&F(point)<-.19f){W(normal,1.0f);W(normal+4,0.0f);W(normal+8,0.0f);
  W(contact,-.5f);W(contact+4,F(point+4));W(contact+8,F(point+8));ctx.eax=0;
 }else ctx.eax=1;
 ctx.esp+=24;
}
void x86_icall(X86Context& ctx,uint8_t* base,uint32_t target){
 switch(target){
 case 0x1dca0:sub_0001DCA0(ctx,base);return;
 case 0x1ea40:sub_0001EA40(ctx,base);return;
 case 0x28ef0:sub_00028EF0(ctx,base);return;
 case 0x2ad40:sub_0002AD40(ctx,base);return;
 case 0x1552f0:sub_001552F0(ctx,base);return;
 case 0x155c10:sub_00155C10(ctx,base);return;
 case 0x17fee0:sub_0017FEE0(ctx,base);return;
 case 0x1d860:sub_0001D860(ctx,base);return;
 case 0x12c90:sub_00012C90(ctx,base);return;
 case 0x12c00:sub_00012C00(ctx,base);return;
 case 0x16f80:sub_00016F80(ctx,base);return;
 case 0x100:++invalidated;W(R(ctx.ecx+0xd0)+8,uint8_t(0));ctx.esp+=4;return; // observable collider invalidation leaf
 default:std::fprintf(stderr,"unexpected virtual %x ecx=%x ret=%x\n",target,ctx.ecx,R(ctx.esp));CHECK(false);
 }
}
X86Context C(uint32_t receiver=0){X86Context c{};c.esp=0x300000;c.ecx=receiver;W(c.esp,0xfffffff0u);return c;}
void Vec(uint32_t p,float x,float y,float z){W(p,x);W(p+4,y);W(p+8,z);}
void Identity(uint32_t p){for(unsigned i=0;i<16;++i)W(p+i*4,(i%5==0)?1.0f:0.0f);}
void Setup(float x=.4f,float y=.5f,float z=0){
 std::fill(guest.begin(),guest.end(),0);invalidated=events=world_queries=0;enabled=true;plane=false;movement_pass={};
 // ORIGINAL_CONSTANTS
 for(uint32_t actor:{hero,other}){
  W(actor,0x40000u);W(actor+0x54,actor+0x14);W(actor+0x64,uint8_t(1));Identity(actor+0x14);
 }
 W(0x40074,0x12c00u);W(0x400ac,0x100u);
 W(0x40064,0x1d860u);W(0x28d794,0x12c90u);
 W(hero+0x68,0x50000u);W(0x5000c,1.0f); // original movable actor, second remains immovable
 W(hero+0xd0,hero_shape);W(other+0xd0,other_shape);
 W(hero_shape,0x28d758u);W(other_shape,0x28d758u);W(0x28d78c,0x16f80u);W(0x28d760,0x17fee0u);
 W(hero_shape+4,hero);W(other_shape+4,other);
 W(hero_shape+8,uint8_t(1));W(other_shape+8,uint8_t(1));
 Vec(hero_shape+0x28,0,0,0);Vec(hero_shape+0x34,0,1,0);W(hero_shape+0x40,.3f);
 Vec(other_shape+0x28,x,y,z);Vec(other_shape+0x34,x,y,z);W(other_shape+0x40,.3f);
 Vec(hero_shape+0xc,0,0,0);Vec(hero_shape+0x18,0,1,0);W(hero_shape+0x24,.3f);
 Vec(other_shape+0xc,x,y,z);Vec(other_shape+0x18,x,y,z);W(other_shape+0x24,.3f);
}
bool Pair(){auto c=C();W(c.esp+4,hero);W(c.esp+8,other);sub_0001DCA0(c,guest.data());CHECK(c.esp==0x300004);return (c.eax&0xff)!=0;}
X86Context HostContext(){auto c=C();c.eax=0x12345678;c.ebx=0x87654321;c.esi=0xabcdef01;c.edi=0x10203040;
 c.ebp=0x12344321;c.edx=0x34567890;c.cf=c.of=c.pf=1;c.st[5]=2.75;c.xmm[3].u[2]=0x12345678;c.mm[4]=0xabcdef1234567890ULL;
 return c;}
void DriverSetup(){
 Setup();
 W(0x2df858,0xa0000u);W(0xa0000,3u);W(0xa0010,0xa1000u);W(0xa1000,0x2896e4u);W(0xa100c,3u);
 W(0x2dbc08,0xa2000u);W(0xa2040,world);W(0x2dafe8,world);W(world+0x110,hero);
 W(0x2db9f8,0xa3000u);W(hero+0x134,0x6012u);W(0xa30b0,hero);W(0xa30b4,3u);
 W(other+0x134,0x400au);W(0xa30a8,other);W(0xa30ac,2u);W(hero+0x80,2u);W(hero+0x13c,0xa4000u);
 W(other+0xb8,component);W(component+4,other);W(component+0x534,ragdoll);
 W(ragdoll,uint8_t(1));W(ragdoll+0x20,other);W(ragdoll+0x24,0x28d65cu);W(ragdoll+0x28,bone);W(ragdoll+0x30,1u);
 W(0x2e25c0,0xa5000u);W(0x2e25c4,0xa5004u);W(0xa5000,ragdoll);
 Identity(bone+0x1c);Vec(bone+0x4c,.4f,.5f,0);W(bone+0x128,.3f);W(bone+0xf8,vertex);W(bone+0xfc,vertex+0x2cu);W(vertex+0x24,.3f);
 // Deliberately stale cached world points: production must use the solved matrix.
 Vec(vertex,100,100,100);Vec(bone+0x104,100,100,100);
 W(hero+0xb4,compound);W(compound,0x28d7a0u);W(compound+4,hero);W(compound+0xc,head);W(compound+0x10,bounds);
 W(head,node);W(head+4,node);W(bounds,bound);W(bounds+4,bound);
 W(node,head);W(node+4,head);W(node+8,hero);W(node+12,limb_shape);
 W(bound,bounds);W(bound+4,bounds);W(bound+8,.8f);Vec(bound+0xc,0,.5f,0);
 W(limb_shape,0x28d758u);W(limb_shape+4,hero);Vec(limb_shape+0xc,0,0,0);Vec(limb_shape+0x18,0,1,0);W(limb_shape+0x24,.3f);
 // Native root collision stays above the posed test part, so only borrowed geometry overlaps.
 Vec(hero_shape+0xc,0,3,0);Vec(hero_shape+0x18,0,4,0);Vec(hero_shape+0x28,0,3,0);Vec(hero_shape+0x34,0,4,0);
 W(0x300014,world);
}
void ScopedTests(){
 Setup();W(other+0x68,0x51000u);W(0x5100c,1.0f);
 // Original actor roots deliberately do not overlap: both borrowed getters are necessary.
 Vec(hero_shape+0x28,0,3,0);Vec(hero_shape+0x34,0,4,0);
 Vec(other_shape+0x28,8,.5f,0);Vec(other_shape+0x34,8,.5f,0);
 const AuthoredCapsule capsule{0,0,0,{0,0,0},{0,1,0},{0,.5f,0},.3f,.8f};
 auto c=HostContext();const auto cpu=c;std::array<uint8_t,0xac> scratch{};
 std::fill(guest.begin()+c.esp-0xac,guest.begin()+c.esp,0x5a);std::memcpy(scratch.data(),guest.data()+c.esp-0xac,scratch.size());
 CHECK(MoveHeroAgainstSphere(c,guest.data(),hero,other,capsule,{.4f,.5f,0},.3f));
 std::printf("scoped pair: heroX=%.6f otherX=%.6f events=%u\n",F(hero+0x44),F(other+0x44),events);
 CHECK(Near(F(hero+0x44),-.2f)&&Near(F(other+0x44),0)&&events==0);
 CHECK(std::memcmp(&c,&cpu,sizeof(c))==0&&std::memcmp(scratch.data(),guest.data()+c.esp-0xac,scratch.size())==0&&movement_pass.hero==0);
 for(auto hook:{MinorityRagdollHeroShape,MinorityRagdollBodyShape,MinorityRagdollImmovable}){
  auto q=HostContext();const auto original=q;const auto memory=guest;hook(q,guest.data());CHECK(std::memcmp(&q,&original,sizeof(q))==0&&guest==memory);
 }
 CHECK(!MinorityRagdollCollisionEvent(c,guest.data()));
 // An unrelated reentrant native pair must not borrow this call's shapes.
 const auto q0=HostContext();movement_pass={hero,other,q0.esp,0x70000,0x71000};
 for(unsigned kind=0;kind<3;++kind){auto q=q0;q.ebx=hero;q.ebp=other;q.esi=0x70028;q.edi=0x71028;
  W(q.esp+0x50,0xfffffff0u);if(kind==0)q.esp-=4;if(kind==1)q.ebx=other;if(kind==2)W(q.esp+0x50,0u);
  const auto before=q;const auto memory=guest;MinorityRagdollImmovable(q,guest.data());
  CHECK(!MinorityRagdollCollisionEvent(q,guest.data())&&std::memcmp(&before,&q,sizeof(q))==0&&guest==memory);
 }movement_pass={};
 std::puts("PASS: production scoped adapter uses actual1DCA0, forces target immovable, skips events, restores full CPU/scratch/TLS; callbacks outside scope unchanged");
}
void DriverTests(){
 DriverSetup();auto c=HostContext();const auto cpu=c;MinorityHeroBodyBlock(c,guest.data());
 CHECK(Near(F(hero+0x44),-.2f)&&Near(F(other+0x44),0)&&events==0&&world_queries>=2);
 CHECK(std::memcmp(&cpu,&c,sizeof(c))==0&&movement_pass.hero==0);
 CHECK(Near(F(limb_shape+0x28),-.2f)); // invalidation + actual1552F0 refresh follows correction
 for(auto [p,v]:std::vector<std::pair<uint32_t,uint32_t>>{{0xa4004,0x40000u},{hero+0x80,0u},{other+0x80,2u},
   {component+0x534,0u},{ragdoll+0x20,hero},{0x300014,0u},{hero+0xc,0xb0000u},{node+4,0u}}){
  DriverSetup();W(0xb0008,other);W(p,v);auto q=HostContext();MinorityHeroBodyBlock(q,guest.data());CHECK(Near(F(hero+0x44),0)&&invalidated==0&&world_queries==0);
 }
 DriverSetup();enabled=false;auto q=HostContext();const auto memory=guest;MinorityHeroBodyBlock(q,guest.data());CHECK(guest==memory);
 DriverSetup();W(0x50008,0x100u);q=HostContext();MinorityHeroBodyBlock(q,guest.data());CHECK(Near(F(hero+0x44),0)&&Near(F(other+0x44),0)&&world_queries==0);
 DriverSetup();plane=true;q=HostContext();MinorityHeroBodyBlock(q,guest.data());
 CHECK(F(hero+0x44)>-.2f&&F(hero+0x44)<-.15f&&Near(F(other+0x44),0)&&world_queries>2);
 std::printf("world plane boundary: final heroX=%.6f; target root fixed; queries=%u\n",F(hero+0x44),world_queries);
 std::puts("PASS: production driver off/carry/normal actor/ownership/parent/list guards, solved geometry, blocked mover, native1EA40 correction then compound refresh");
 for(bool robot:{false,true})for(uint32_t tag:{0x5347554eu,0x50435246u,0x4d414348u,0x534d464cu,0x474c4348u,0x534b474cu}){
  DriverSetup();ArmedContactSetup(hero,other,tag,robot);auto call=HostContext();const auto before=call;
  MinorityHeroBodyBlock(call,guest.data());CHECK(Near(F(hero+0x44),-.2f)&&events==0);
  CHECK(R(contact_other_body+0x30)==(robot?1u:8u)&&std::memcmp(&call,&before,sizeof(call))==0);
 }
 for(uint32_t state:{0x12u,0x13u}){
  DriverSetup();ArmedContactSetup(hero,other);W(contact_hero_body+0x30,state);auto call=HostContext();
  MinorityHeroBodyBlock(call,guest.data());CHECK(Near(F(hero+0x44),0)&&invalidated==0);
 }
 std::puts("PASS: armed player is blocked by human/robot solved body geometry through actual native1DCA0; grapple states remain excluded");
}
int main(){
 Setup();
 Vec(0x60000,0,0,0);Vec(0x60010,0,1,0);Vec(0x60020,.4f,.5f,0);Vec(0x60030,0,0,0);
 auto c=C();const uint32_t args[]{0x60000,0x60010,0x60020,0x60030,0x60040,0x60050};
 for(unsigned i=0;i<6;++i)W(c.esp+4+4*i,args[i]);sub_00143840(c,guest.data());
 CHECK((c.eax&0xff)==1&&c.esp==0x300004);
 CHECK(Near(F(0x60040),0)&&Near(F(0x60044),.5f)&&Near(F(0x60050),.4f)&&Near(F(0x60054),.5f));
 std::puts("PASS: actual143840 handles exact zero-axis target sphere without invented endpoints");
 Setup();CHECK(Pair());CHECK(Near(F(hero+0x44),-.2f)&&Near(F(other+0x44),0));CHECK(invalidated==1);
 std::printf("native pinned sphere: heroX=%.6f otherRootX=%.6f\n",F(hero+0x44),F(other+0x44));
 Setup();W(hero+0xd4,hero_shape);W(other+0xd4,other_shape);CHECK(Pair());CHECK(Near(F(hero+0x44),-.2f));
 Setup();W(other+0x68,0x51000u);W(0x5100c,1.0f);CHECK(Pair());CHECK(Near(F(hero+0x44),-.1f)&&Near(F(other+0x44),.1f));
 Setup();W(0x50008,0x100u);CHECK(Pair());CHECK(Near(F(hero+0x44),0)&&Near(F(other+0x44),0)&&invalidated==0);
 Setup(.9f);CHECK(!Pair());CHECK(Near(F(hero+0x44),0)&&invalidated==0&&events==0);
 Setup(0);CHECK(!Pair());CHECK(Near(F(hero+0x44),0)&&invalidated==0); // native coincident-axis exclusion
 Setup(.4f,-.2f);CHECK(Pair());CHECK(F(hero+0x44)<0&&F(hero+0x48)>0&&std::isfinite(F(hero+0x48)));
 std::puts("PASS: actual1DCA0/29CF0 separation, fixed target, D4 choice, native two-movable sharing, blocked mover, distant and coincident exclusions");
 ScopedTests();DriverTests();
 std::puts("LIMIT: controlled world-query boundary; full level mesh, articulated dynamics, performance and visible nonpenetration require live acceptance");
}
