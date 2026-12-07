#include "game/physics.cpp"
#include "cpu/x86_ops.h"
#include <cstdio>
#include <cstdarg>
#include <vector>
#define CHECK(x) do { if(!(x)){std::fprintf(stderr,"line %d: %s\n",__LINE__,#x);std::exit(90);} }while(0)
std::vector<uint8_t> guest(0x1000000,0);
bool enabled=true;
namespace pc { bool PersistentPhysicsEnabled(){return enabled;} }
namespace mem { bool IsCommitted(uint32_t p){return p>=0x1000&&p<guest.size();} }
namespace logx { void Write(Level,const char* fmt,...){ va_list args; va_start(args,fmt);std::vprintf(fmt,args);va_end(args);std::puts("");} }
template<class T>void W(uint32_t p,T value){std::memcpy(guest.data()+p,&value,sizeof(value));}
uint32_t R(uint32_t p){uint32_t v;std::memcpy(&v,guest.data()+p,4);return v;}
float F(uint32_t p){float v;std::memcpy(&v,guest.data()+p,4);return v;}
#include "physics_armed_fixture.h"
// GENERATED_DECLARATIONS
X86_FUNC(sub_0001D730){std::fprintf(stderr,"unexpected parent transform\n");CHECK(false);}
X86_FUNC(sub_001D6290){std::fprintf(stderr,"unexpected capacity ecx=%x count=%u cap=%u\n",ctx.ecx,R(ctx.ecx+12),R(ctx.ecx+8));CHECK(false);}
X86_FUNC(sub_001D62A0){CHECK(false);}
X86_FUNC(sub_00156550){CHECK(false);}
X86_FUNC(sub_0002D3C0){CHECK(false);}
void x86_icall(X86Context& ctx,uint8_t* base,uint32_t target){
 switch(target){
 case 0x28ef0:sub_00028EF0(ctx,base);return;
 case 0x2ad40:sub_0002AD40(ctx,base);return;
 case 0x29d60:sub_00029D60(ctx,base);return;
 case 0x29db0:sub_00029DB0(ctx,base);return;
 case 0x156910:sub_00156910(ctx,base);return;
 case 0x1552f0:sub_001552F0(ctx,base);return;
 case 0x16f80:sub_00016F80(ctx,base);return;
 case 0x12c90:sub_00012C90(ctx,base);return;
 case 0x1d860:sub_0001D860(ctx,base);return;
 case 0x2d7d0:sub_0002D7D0(ctx,base);return;
 case 0x16f90:sub_00016F90(ctx,base);return;
 case 0x1816a0:sub_001816A0(ctx,base);return;
 case 0x100: {const auto out=R(ctx.esp+4); W(out,1.0f);W(out+4,0.0f);W(out+8,0.0f);ctx.eax=out;ctx.esp+=8;return;}
 case 0x102:ctx.eax=R(ctx.ecx+0xd0);ctx.esp+=4;return;
 default:std::fprintf(stderr,"unexpected virtual %x\n",target);CHECK(false);
 }
}
X86Context C(uint32_t receiver){X86Context c{};c.esp=0x300000;c.ecx=receiver;W(c.esp,0xfffffff0u);return c;}
constexpr uint32_t hero=0x10000,world=0x11000,ragdoll=0x12000,bone=0x14000,
 vertex=0x15000,array=0x16000,contacts=0x17000,shape=0x18000,velocity=0x19000,
 entity=0x22000,component=0x23000,cache=0x24000,nearby=0x25000;
void Setup(bool cached=false){
 std::fill(guest.begin(),guest.end(),0);enabled=true;
 // ORIGINAL_CONSTANTS
 W(0x2df858,0x31000u);W(0x31000,3u);W(0x31010,0x32000u);W(0x32000,0x2896e4u);W(0x3200c,3u);
 W(0x2dbc08,0x33000u);W(0x33040,world);W(0x2db9f8,0x34000u);
 W(entity+0x134,0x400au);W(0x340a8,entity);W(0x340ac,2u);
 W(hero+0x134,0x6012u);W(0x340b0,hero);W(0x340b4,3u);
 W(0x2dafe8,world);W(world+0x110,hero);W(hero,0x20000u);W(0x200c0,0x100u);
 W(0x20064,0x1d860u);W(0x20068,0x2d7d0u);W(0x200a4,0x102u);W(entity,0x20000u);
 W(hero+0x80,2u);W(entity+0x80,2u);
 W(hero+0x13c,0x35000u);
 W(hero+0x54,0x21000u);W(hero+0x64,uint8_t(1));
 W(hero+0xd0,shape);W(entity+0xd0,shape+0x100);
 W(entity+0xb8,component);W(component+4,entity);W(component+0x534,ragdoll);
 W(entity+0xbc,cache);W(cache+0xc,nearby);W(cache+0x10,nearby+(cached?4:0));W(nearby,hero);
 W(shape+0x100,0x28d758u);W(shape+0x104,entity);
 W(shape,0x28d758u);W(shape+4,hero);W(0x28d770,0x16f90u);W(0x28d778,0x1816a0u);
 W(shape+8,uint8_t(1));W(0x28d78c,0x16f80u);W(0x28d794,0x12c90u);
 W(shape+0x2c,-0.5f);W(shape+0x38,0.5f);W(shape+0x40,0.5f);
 W(0x2e25cc,ragdoll);W(0x2e25d0,0.6f);W(0x2e25dc,1.3f);
 W(ragdoll+0x28,bone);W(ragdoll+0x30,1u);W(ragdoll+0x84,array);
 W(ragdoll,uint8_t(1));W(ragdoll+0x20,entity);W(ragdoll+0x24,0x28d65cu);
 W(array+4,contacts);W(array+8,8u);
 W(bone+0x1c,1.0f);W(bone+0x30,1.0f);W(bone+0x44,1.0f);
 W(bone+0x4c,0.6f);W(bone+0x104,0.6f);W(bone+0x128,1.0f);
 W(bone+0x90,1.0f);W(bone+0x94,1.0f);
 W(bone+0xf8,vertex);W(bone+0xfc,vertex+0x2cu);
 W(vertex,0.6f);W(vertex+0x24,0.3f);
 W(ragdoll+0x2f10,entity);auto activate=C(ragdoll);sub_0013B850(activate,guest.data());CHECK(R(entity+0x80)==0);
}
void NativePass(){
 auto ctx=C(0x2e25cc);W(ctx.esp,0x14b045u);W(ctx.esp+4,entity);W(ctx.esp+8,ragdoll);
 W(ctx.esp+12,bone+0x4cu);W(ctx.esp+16,1.3f);sub_00156E00(ctx,guest.data());
 CHECK(ctx.esp==0x300014);
}
float Resolve(){
 auto ctx=C(contacts);sub_0014A620(ctx,guest.data());
 ctx=C(contacts);sub_0014FC30(ctx,guest.data());
 ctx=C(bone);W(ctx.esp+4,0x1a000u);W(ctx.esp+8,0x1a004u);sub_00152CE0(ctx,guest.data());
 ctx=C(0);ctx.esi=ragdoll;MinorityPhysicsResponse(ctx,guest.data());
 return F(bone+0x4c);
}
X86Context HookContext(){
 auto ctx=C(0);ctx.esi=0x2e25cc;ctx.eax=0x12345678;ctx.ebx=0x98765432;
 ctx.edx=0x10203040;ctx.edi=0xaabbccdd;ctx.ebp=0x50607080;ctx.cf=ctx.of=ctx.pf=1;
 ctx.xmm[3].u[2]=0x12345678;ctx.mm[5]=0x123456789abcdef0ULL;ctx.st[4]=2.75;
 W(ctx.esp+12,0x14b045u);W(0x2e25e0,entity);
 return ctx;
}
void AddFloor(float x,float y,float z,float radius){
 W(0x40000,0.0f);W(0x40004,-radius);W(0x40008,0.0f);
 W(0x40010,0.0f);W(0x40014,-1.0f);W(0x40018,0.0f);
 W(0x40030,x);W(0x40034,y-radius);W(0x40038,z);
 auto ctx=C(array);const uint32_t args[]{bone,0x40000,0x40010,0x40020,0x40030,0xbf800000,0,0,0x3f000000};
 for(unsigned i=0;i<9;++i)W(ctx.esp+4+i*4,args[i]);
 sub_00151F60(ctx,guest.data());CHECK(R(array+0xc)==2);
}
void SolveWithFloor(){
 for(unsigned i=0;i<2;++i){auto ctx=C(contacts+i*0x9c);sub_0014A620(ctx,guest.data());}
 // Same native position constraints/integrator as the title's 3+2 iterations.
 for(unsigned iteration=0;iteration<5;++iteration){
  for(uint32_t p=bone+0xcc;p<=bone+0xe8;p+=4)W(p,0u);
  for(unsigned i=0;i<2;++i){auto ctx=C(contacts+i*0x9c);sub_0014FC30(ctx,guest.data());}
  auto ctx=C(bone);W(ctx.esp+4,0x1a000u);W(ctx.esp+8,0x1a004u);sub_00152CE0(ctx,guest.data());
 }
}
void RecordedGeometry(){
 // Actual logged start/end/closest sphere, rounded to the four logged decimals.
 const float records[][10]{
  {-4.4954f,-2.1412f,-9.3946f,-4.2787f,-1.4912f,-9.5192f,-4.3414f,-2.7789f,-9.1924f,.2f},
  {-4.4632f,-2.1412f,-8.9835f,-4.5361f,-1.4912f,-8.7443f,-4.6828f,-2.7758f,-9.0436f,.225f},
  {-4.3062f,-2.1412f,-9.1462f,-4.3560f,-1.4912f,-8.9012f,-4.3405f,-2.7687f,-9.1927f,.2f}};
 for(unsigned record=0;record<3;++record){
  Setup(true);W(hero+0xd4,shape);W(entity+0x144,0x04000000u);W(bone+0x14c,uint8_t(1));W(bone+0x14d,uint8_t(1));
  const auto& a=records[record];
  for(unsigned i=0;i<3;++i){
   W(shape+0x28+i*4,a[i]);W(shape+0x34+i*4,a[i+3]);
   W(bone+0x4c+i*4,a[i+6]);W(bone+0x104+i*4,a[i+6]);W(vertex+i*4,a[i+6]);
   W(0x21030+i*4,i==1?-1.8912f:a[i]);
  }
  W(shape+0x40,.5f);W(vertex+0x24,a[9]);
  NativePass();CHECK(R(array+0xc)==1);
  AddFloor(a[6],a[7],a[8],a[9]);SolveWithFloor();
  const float dx=F(bone+0x4c)-a[6],dy=F(bone+0x50)-a[7],dz=F(bone+0x54)-a[8];
  const float lateral=std::hypot(dx,dz);
  std::printf("RECORDED %u: native first-cap+floor delta=(%.7f,%.7f,%.7f) lateral=%.7f resting=%u\n",record,dx,dy,dz,lateral,guest[bone+0x14c]);
  CHECK(std::isfinite(lateral)&&std::isfinite(dy));
  if(record>0)CHECK(lateral>0.0005f); // shallow first sample is inside native 2cm slop
  CHECK(dy>-.06f&&dy<.06f);
 }
}
X86Context LowerContext(){
 auto ctx=HookContext();ctx.eax=0;ctx.ebx=bone;ctx.esi=bone+0x108;ctx.ebp=vertex;ctx.edi=shape;
 W(ctx.esp+0x7c,0x2e25ccu);W(ctx.esp+0xcc,0x156fc1u);W(ctx.esp+0xd0,shape);
 W(ctx.esp+0x44,Position{0,-.5f,0});W(ctx.esp+0x50,Position{0,.5f,0});
 W(ctx.esp+0x6c,Position{0,-.5f,0});W(ctx.esp+0x5c,.5f);W(ctx.esp+0x80,.08f);
 return ctx;
}
void CheckLower(X86Context& ctx,bool expected){
 const auto original=ctx;const auto memory=guest;
 CHECK(MinorityHeroLowerCap(ctx,guest.data())==expected);
 CHECK(std::memcmp(&original,&ctx,sizeof(ctx))==0&&guest==memory);
}
void AuthoredSetup(){
 Setup(true);W(hero+0xb4,0x50000u);W(0x50000,0x28d7a0u);W(0x50004,hero);
 W(0x50008,uint8_t(1));W(0x50030,uint8_t(1));W(0x5000c,0x50100u);W(0x50010,0x50200u);
 W(0x50100,0x51000u);W(0x50104,0x51600u);W(0x50200,0x52000u);W(0x50204,0x52600u);
 for(unsigned i=0;i<7;++i){
  const uint32_t node=0x51000+i*0x100,bounds=0x52000+i*0x100,limb=0x60000+i*0x1000,cap=0x70000+i*0x100;
  W(node,i==6?0x50100u:node+0x100);W(node+4,i?node-0x100:0x50100u);W(node+8,limb);W(node+12,cap);
  W(bounds,i==6?0x50200u:bounds+0x100);W(bounds+4,i?bounds-0x100:0x50200u);W(bounds+8,.22f);
  W(limb+0x54,limb+0x400);W(limb+0xc,limb+0x500);W(limb+0x508,hero);W(limb+0x64,uint8_t(1));
  W(cap,0x28d758u);W(cap+4,limb);W(cap+8,uint8_t(1));W(cap+0x40,.2f);
  W(cap+0x28,Position{20.1f,.2f,0});W(cap+0x34,Position{20.12f,.2f,0});W(bounds+0x18,Position{20.11f,.2f,0});
 }
 W(shape+0x28,Position{0,1,0});W(shape+0x34,Position{0,1.7f,0});W(shape+0x40,.15f);
 W(bone+0x4c,Position{0,.225f,0});W(bone+0x104,Position{0,.225f,0});W(vertex,Position{0,.225f,0});W(vertex+0x24,.225f);
 W(bone+0x14c,uint8_t(1));W(bone+0x14d,uint8_t(1));
}
void AuthoredMotion(){
 for(bool option:{false,true}){
  AuthoredSetup();enabled=option;
  for(unsigned frame=0;frame<36;++frame){
   const float x=-.5f+frame*.025f;
   W(0x70028,Position{x+.1f,.225f,0});W(0x70034,Position{x+.12f,.225f,0});W(0x52018,Position{x+.11f,.225f,0});
   W(array+12,0u);const Position p{F(bone+0x4c),F(bone+0x50),F(bone+0x54)};W(vertex,p);W(bone+0x104,p);
   NativePass();const auto count=R(array+12);CHECK(count<=1);
   if(count){CHECK(R(contacts+0x44)==hero);AddFloor(p.x,p.y,p.z,.225f);SolveWithFloor();}
  }
  const float displacement=F(bone+0x4c);
  if(option)CHECK(displacement>.7f);else CHECK(displacement==0);
  std::printf("AUTHORED moving native foot, option=%u: body lateral displacement=%.6f over36frames; root capsule stayed clear\n",option?1:0,displacement);
 }
 AuthoredSetup();auto ctx=HookContext();const auto original=ctx;
 MinorityHeroRagdoll(ctx,guest.data());CHECK(std::memcmp(&ctx,&original,sizeof(ctx))==0);
 for(auto [p,v]:std::vector<std::pair<uint32_t,uint32_t>>{{0x35004,0x40000u},{0x70004,hero},{0x51000,0x51000u},
  {0x50000,0u},{0x50004,entity},{0x60508,entity},{hero+0x80,0u}}){
  AuthoredSetup();W(0x70028,Position{-.2f,.225f,0});W(0x70034,Position{-.18f,.225f,0});W(0x52018,Position{-.19f,.225f,0});W(p,v);
  NativePass();CHECK(R(array+12)==0);
 }
 AuthoredSetup();auto direct=C(0);direct.ebx=0x2e25cc;direct.edi=shape;
 W(direct.esp+0x7c,direct.ebx);W(direct.esp+0xcc,0xfffffff0u);W(direct.esp+0xd0,shape);
 const auto before=guest;const auto cpu=direct;MinorityAuthoredCapsule(direct,guest.data());CHECK(guest==before&&std::memcmp(&cpu,&direct,sizeof(cpu))==0);
 std::puts("PASS: authored movement through actual generator/solver; off, carry, malformed ownership/list and out-of-scope adapter unchanged");
 AuthoredSetup();{
  const uint32_t node=0x51700,bounds=0x52700,limb=0x68000,mesh=0x71000;
  W(0x51600,node);W(0x50104,node);W(node,0x50100u);W(node+4,0x51600u);W(node+8,limb);W(node+12,mesh);
  W(0x52600,bounds);W(0x50204,bounds);W(bounds,0x50200u);W(bounds+4,0x52600u);
  W(limb+0x54,limb+0x400);W(limb+0xc,limb+0x500);W(limb+0x508,hero);W(limb+0xd0,mesh);W(mesh,0x28df68u);
  std::array<AuthoredCapsule,32> shapes{};unsigned count=0;auto call=HookContext();
  CHECK(AuthoredShapes(call,guest.data(),hero,shapes,count)&&count==7);
  W(0x60144,0x100u);CHECK(AuthoredShapes(call,guest.data(),hero,shapes,count)&&count==6);
  W(0x60144,0u);W(mesh,0x28d758u);W(mesh+4,limb);W(mesh+0x28,Position{20.1f,.2f,0});W(mesh+0x34,Position{20.12f,.2f,0});W(mesh+0x40,.2f);
  W(bounds+8,.22f);W(bounds+0x18,Position{20.11f,.2f,0});CHECK(AuthoredShapes(call,guest.data(),hero,shapes,count)&&count==8);
 }
 Setup();{
  W(bone+0x1c,0.0f);W(bone+0x20,1.0f);W(bone+0x2c,-1.0f);W(bone+0x30,0.0f);
  W(bone+0x4c,Position{3,4,5});W(vertex+0x18,Position{.1f,.2f,.3f});W(vertex,Position{100,100,100});
  Position point{};const auto memory=guest;CHECK(CurrentBonePoint(guest.data(),bone,vertex+0x18,point));CHECK(guest==memory);
  auto call=C(0);W(call.esp+4,0x80000u);W(call.esp+8,bone+0x1c);W(call.esp+12,vertex+0x18);sub_00027190(call,guest.data());
  CHECK(std::memcmp(&point,guest.data()+0x80000,sizeof(point))==0);CHECK(point.x==2.8f&&point.y==4.1f&&point.z==5.3f);
 }
 std::puts("PASS: appended mesh/capsule and disabled-limb selection; solved-matrix query matches actual27190 and ignores stale world vertices without guest writes");
}
void ArmedContactTests(){
 for(bool robot:{false,true})for(uint32_t tag:{0x5347554eu,0x50435246u,0x4d414348u,0x534d464cu,0x474c4348u,0x534b474cu}){
  Setup();ArmedContactSetup(hero,entity,tag,robot);
  NativePass();CHECK(R(array+0xc)==1);CHECK(Resolve()>.7f);
  CHECK(R(contact_other_body+0x30)==(robot?1u:8u));
 }
 for(auto [address,value]:std::vector<std::pair<uint32_t,uint32_t>>{
  {contact_hero_body+0x30,0x12u},{contact_hero_body+0x30,0x13u},{contact_weapon_component+0x18,0u},
  {contact_weapon_component+4,entity},{contact_weapon_component,0u},{contact_weapon_props+8,0x42424154u},
  {contact_weapon_props+8,0x424f5431u},{contact_weapon+0x134,0xa01au},{0x340bc,5u},{0x35118,0u}}){
  Setup();ArmedContactSetup(hero,entity);W(address,value);NativePass();CHECK(R(array+0xc)==0);
 }
 Setup();ArmedContactSetup(hero,entity);enabled=false;NativePass();CHECK(R(array+0xc)==0);
 Setup();ArmedContactSetup(hero,entity);auto ctx=HookContext();const auto cpu=ctx;
 MinorityHeroRagdoll(ctx,guest.data());CHECK(std::memcmp(&cpu,&ctx,sizeof(ctx))==0);CHECK(R(array+0xc)==1);
 // Settled lower-cap contacts use the same gun ownership gate.
 Setup(true);ArmedContactSetup(hero,entity);auto low=LowerContext();CheckLower(low,true);
 W(contact_hero_body+0x30,0x12u);CheckLower(low,false);
 std::puts("PASS: six registered guns push human-state8 and BOT1-state1 via actual native contact/solver; carry/held-target/stale/foreign/non-gun/off exclusions; full CPU preserved");
}
int main(int argc,char** argv){
 if(argc>1){
  if(std::strcmp(argv[1],"armed")==0){ArmedContactTests();return 0;}
  if(std::strcmp(argv[1],"authored")==0){AuthoredMotion();return 0;}
  if(std::strcmp(argv[1],"live-resting")==0){RecordedGeometry();return 0;}
  Setup(true);
  const bool synthetic=std::strcmp(argv[1],"synthetic-limb")==0;
  const float y=synthetic?0.2f:-0.7f;
  W(bone+0x4c,0.2f);W(bone+0x50,y);W(bone+0x104,0.2f);W(bone+0x108,y);
  W(vertex,0.2f);W(vertex+4,y);W(bone+0x14c,uint8_t(1));
  if(synthetic){
   W(hero+0xb8,0x38000u);W(0x38534,0x39000u);
   W(hero+0xc,0x36000u);W(0x3600c,0x37000u);W(0x3705c,3u);
   W(0x37054,0x3a000u);W(0x37064,uint8_t(1));W(0x3a000,1.0f);W(0x3a034,1.2f);
  }
  NativePass();CHECK(R(array+0xc)==(synthetic?0:1));
  if(!synthetic){const float after=Resolve();CHECK(after>.2f);std::printf("PASS lower-cap body x=.2 -> %.6f through native response\n",after);}
  else std::puts("PASS synthetic-limb branch remains original; no unsupported geometry change");
  return 0;
 }
 Setup();NativePass();CHECK(R(array+0xc)==1);Resolve();
 std::printf("original response: missing-cache body x=0.600 -> %.6f\n",F(bone+0x4c));
 CHECK(F(bone+0x4c)>0.7f&&std::isfinite(F(bone+0x4c)));
 Setup(true);NativePass();CHECK(R(array+0xc)==1);CHECK(Resolve()>0.7f); // never duplicate cached contact
 Setup();enabled=false;NativePass();CHECK(R(array+0xc)==0&&F(bone+0x4c)==0.6f);
 Setup(true);enabled=false;NativePass();CHECK(R(array+0xc)==1&&Resolve()>0.7f); // original off path remains
 for(auto [p,v]:std::vector<std::pair<uint32_t,uint32_t>>{{entity+0x144,0x08000000u},{hero+0x144,0x10u},
    {component+0x534,0u},{component+4,hero},{0x340ac,3u},{0x340b4,2u},{ragdoll,0u},{ragdoll+0x20,hero}}){
  Setup();W(p,v);NativePass();CHECK(R(array+0xc)==0);
 }
 Setup();W(hero+0x80,0u);NativePass();CHECK(R(array+0xc)==0);
 Setup();W(0x35004,0x40000u);NativePass();CHECK(R(array+0xc)==0);
 W(0x35004,0u);NativePass();CHECK(R(array+0xc)==1&&Resolve()>0.7f); // original release restores fallback
 Setup(true);W(0x35004,0x40000u);NativePass();CHECK(R(array+0xc)==1); // carry leaves original cached contact intact
 Setup();W(entity+0x144,0x10u);NativePass();CHECK(R(array+0xc)==1); // source candidate-only flag is irrelevant
 Setup();W(entity+0x144,0x04000000u);NativePass();CHECK(R(array+0xc)==1&&Resolve()>0.7f); // dead and living
 Setup();W(bone+0x14c,uint8_t(1));W(bone+0x14d,uint8_t(1));NativePass();CHECK(R(array+0xc)==1&&Resolve()>0.7f);
 Setup();W(hero+0xd4,shape);NativePass();CHECK(R(array+0xc)==1&&Resolve()>0.7f);
 Setup();W(0x21030,100.0f);NativePass();CHECK(R(array+0xc)==0); // distant hero is rejected before generator
 Setup();W(array+12,8u);NativePass();CHECK(R(array+0xc)==8); // supplemental contact cannot overrun a full pool
 Setup();{
  auto ctx=HookContext();const auto original=ctx;std::array<uint8_t,256> caller{};
  std::memcpy(caller.data(),guest.data()+ctx.esp,caller.size());
  const auto owner_flags=R(entity+0x80),hero_flags=R(hero+0x80);
  MinorityHeroRagdoll(ctx,guest.data());CHECK(R(array+0xc)==1);
  CHECK(std::memcmp(&original,&ctx,sizeof(ctx))==0);
  CHECK(std::memcmp(caller.data(),guest.data()+ctx.esp,caller.size())==0);
  CHECK(R(entity+0x80)==owner_flags&&R(hero+0x80)==hero_flags);
 }
 Setup();{
  enabled=false;auto ctx=HookContext();const auto original=ctx;const auto memory=guest;
  MinorityHeroRagdoll(ctx,guest.data());CHECK(guest==memory&&std::memcmp(&original,&ctx,sizeof(ctx))==0);
 }
 for(auto [p,v]:std::vector<std::pair<uint32_t,uint32_t>>{{shape+4,entity},{shape,0x1234u},{hero+0xd0,0u},
  {cache+0x10,nearby+3},{cache+0x10,nearby+4097},{ragdoll+0x30,257u},
  {array+12,9u},{array+8,8193u},{hero+0x13c,0u},{0x300000+12,0u}}){
  Setup();auto ctx=HookContext();W(p,v);const auto original=ctx;const auto memory=guest;
  MinorityHeroRagdoll(ctx,guest.data());if(R(array+12)!=(p==array+12?v:0u))std::fprintf(stderr,"rejected-case p=%x value=%x count=%u\n",p,v,R(array+12));CHECK(R(array+12)==(p==array+12?v:0u));
  CHECK(std::memcmp(&original,&ctx,sizeof(ctx))==0);
  if(p!=shape+4&&p!=shape&&p!=hero+0xd0)CHECK(guest==memory);
 }
 std::puts("PASS: actual native nearby-cache pass, production fallback, capsule contacts and solver displacement; cached no-duplicate, original off parity, living/dead/resting, character capsule, collision and ownership gates");
 std::puts("PASS: full hook CPU/caller-stack preservation, no persistent flag mutation, disabled complete guest-memory parity, invalid ranges/callers and full native contact pool");
 Setup();{auto ctx=LowerContext();CheckLower(ctx,true);enabled=false;CheckLower(ctx,false);}
 for(auto [p,v]:std::vector<std::pair<uint32_t,uint32_t>>{{0x35004,0x40000u},{hero+0x80,0u},{shape+4,entity},
  {component+0x534,0u},{0x340ac,3u},{ragdoll+0x20,hero},{entity+0x144,0x08000000u},
  {array+12,8u},{array+8,8193u},{array+4,0xfffffff0u},{0x3000cc,0u}}){
  Setup();auto ctx=LowerContext();W(p,v);CheckLower(ctx,false);
 }
 Setup();{auto ctx=LowerContext();ctx.eax=1;CheckLower(ctx,false);ctx.eax=2;CheckLower(ctx,false);}
 Setup();{auto ctx=LowerContext();W(ctx.esp+0x50,Position{0,-.5f,0});CheckLower(ctx,false);}
 Setup();{auto ctx=LowerContext();W(ctx.esp+0x80,10.0f);CheckLower(ctx,false);}
 Setup();{auto ctx=LowerContext();W(ctx.esp+0x6c,Position{1,-.5f,0});CheckLower(ctx,false);}
 Setup();{auto ctx=LowerContext();W(hero+0xb8,0x38000u);W(0x38534,0x39000u);CheckLower(ctx,false);}
 Setup();{auto ctx=LowerContext();W(ctx.esp+0x44,Position{3e38f,0,0});W(ctx.esp+0x50,Position{-3e38f,0,0});W(ctx.esp+0x6c,Position{3e38f,0,0});CheckLower(ctx,false);}
 for(bool option:{false,true}){
  Setup(true);enabled=option;W(bone+0x4c,.2f);W(bone+0x50,.7f);W(vertex,.2f);W(vertex+4,.7f);
  NativePass();CHECK(R(array+0xc)==1&&std::isfinite(Resolve())); // ordinary far end remains native
  Setup(true);enabled=option;W(bone+0x4c,0.0f);W(bone+0x50,-.5f);W(vertex,0.0f);W(vertex+4,-.5f);
  NativePass();CHECK(R(array+0xc)==1&&std::isfinite(Resolve())); // native zero-distance normal remains finite
 }
 Setup(true);W(shape+0x38,-.5f);W(vertex+4,-.7f);NativePass();CHECK(R(array+0xc)==0); // degenerate segment stays rejected
 Setup(true);enabled=false;W(vertex+4,-.7f);NativePass();CHECK(R(array+0xc)==0); // true native off-path class0
 Setup(true);W(0x35004,0x40000u);W(vertex+4,-.7f);NativePass();CHECK(R(array+0xc)==0);
 W(0x35004,0u);NativePass();CHECK(R(array+0xc)==1); // release allows the same cached native cap
 std::puts("PASS: lower-cap hook leaves complete CPU and guest snapshot unchanged; off/carry/full-pool/owner/degenerate/ordinary classifications reject");
}
