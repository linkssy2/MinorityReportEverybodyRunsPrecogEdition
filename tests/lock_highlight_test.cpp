#include "../src/game/shoulder_lock.cpp"
#include "../src/game/lock_highlight.cpp"
#include "../src/game/camera_fade.cpp"
#include <cstdio>
#include <cstdarg>
#include <limits>
#include <string>
#include <vector>
#define CHECK(...) do {if(!(__VA_ARGS__)){std::fprintf(stderr,"line %d: %s\n",__LINE__,#__VA_ARGS__);std::exit(90);}} while(0)
std::vector<uint8_t> guest(0x400000);
constexpr uint32_t hero=0x5000,target=0x6000,other=0x7000,world=0x8000,controller=0x9000;
constexpr uint32_t registry=0x30000,frame=0x18000,model=0x40000,render=0x50000,mesh=0x51000,material=0x52000;
uint32_t denied=UINT32_MAX,allocation=0x60000,submission=0,active_packet=0;
bool enabled=true,available=true,heading_valid=true,native_hooks=true;
float body_opacity=1.f;
float MinorityShoulderBodyOpacity(uint8_t*,uint32_t actor){return actor==hero?body_opacity:1.f;}
uint64_t press=0,epoch=4;
unsigned swaps=0,logs=0;
std::vector<std::string> frame_logs;
std::array<float,4> draw_accent{};
struct Sample {uint32_t packet;std::array<float,4> accent;};
std::vector<Sample> samples;
struct Finish {uint32_t render;size_t draws;};
std::vector<Finish> finishes;
template<class T>void W(uint32_t a,T v){std::memcpy(guest.data()+a,&v,sizeof(v));}
template<class T>T R(uint32_t a){T v;std::memcpy(&v,guest.data()+a,sizeof(v));return v;}
namespace mem {bool IsCommitted(uint32_t a){return a>=0x1000&&a<0x400000&&a!=denied;}}
namespace pc {bool ShoulderCameraEnabled(){return enabled;}bool LockOnSnapshot(uint64_t& p,uint64_t& e){p=press;e=epoch;return available;}}
namespace logx {void Write(Level,const char* text,...) {
 if(std::strstr(text,"submission=")&&std::strstr(text,"callback="))++logs;
 if(std::strstr(text,"event=manual_lock_outline_frame")) {
  char line[1024];va_list args;va_start(args,text);std::vsnprintf(line,sizeof(line),text,args);va_end(args);frame_logs.emplace_back(line);
 }
}}
namespace d3d {
std::array<float,4> SwapDrawAccent(const std::array<float,4>& v){++swaps;auto old=draw_accent;draw_accent=v;return old;}
void FinishDrawOutline(){CHECK(draw_accent==std::array<float,4>{});finishes.push_back({R<uint32_t>(0x2d98ac),samples.size()});}
}
bool MinorityShoulderHeading(uint8_t*,uint32_t h,float& x,float& z){x=0;z=1;return heading_valid&&h==hero;}
bool MinorityShoulderLockVisible(X86Context&,uint8_t*,uint32_t,uint32_t){return true;}
void Dispatch();
void MinorityAmbientOcclusionWorldPass(X86Context&,uint8_t*) {} // Separate GPU feature boundary.
#include "../analysis/lock_highlight_native_fixture.inc"
void Identity(uint32_t a){for(unsigned i=0;i<16;++i)W(a+4*i,i%5==0?1.f:0.f);}
X86_FUNC(sub_0002D810){ctx.eax=0;ctx.esp+=4;}
X86_FUNC(sub_00035C20){ctx.esp+=4;}
X86_FUNC(sub_00035CD0){ctx.esp+=4;}
X86_FUNC(sub_0004E2F0){CHECK(false);}
X86_FUNC(sub_0004F450){Identity(ctx.ecx);ctx.eax=ctx.ecx;ctx.esp+=8;}
X86_FUNC(sub_00193060){ctx.eax=0;ctx.esp+=8;}
X86_FUNC(sub_001C9FD0){ctx.esp+=8;}
X86_FUNC(sub_001E0A24){const auto out=R<uint32_t>(ctx.esp+4),in=R<uint32_t>(ctx.esp+8);W(out,R<std::array<float,4>>(in));ctx.esp+=16;}
X86_FUNC(sub_001E0A6A){Identity(R<uint32_t>(ctx.esp+4));ctx.esp+=16;}
X86_FUNC(sub_001E0B68){ctx.esp+=12;}
X86_FUNC(sub_001E0FD0){const auto size=R<uint32_t>(ctx.esp+4);ctx.eax=allocation;allocation+=(size+15)&~15u;if(size==0x110)submission=ctx.eax;ctx.esp+=4;}
X86_FUNC(sub_001E1060){W(0x2d98ac,render);W(render+0x1f4,0u);W(render+0x1f8,0u);W(render+0x1fc,0u);W(render+0x200,0u);ctx.esp+=4;}
X86_FUNC(sub_001E8950){ctx.eax=0x58000;ctx.esp+=4;}
X86_FUNC(sub_001E88C0){ctx.eax=0;ctx.esp+=4;}
X86_FUNC(sub_001EF5D0){CHECK(false);}
// Rendering leaves keep original calling conventions; actual queue iteration,
// original primary/additive routing and original indexed draw setup execute.
X86_FUNC(sub_001E58F0){ctx.esp+=4;}
X86_FUNC(sub_001E6050){ctx.esp+=4;}
X86_FUNC(sub_001E66D0){ctx.esp+=4;}
X86_FUNC(sub_001E6E90){ctx.esp+=4;}
X86_FUNC(sub_00206410){ctx.esp+=4;}
X86_FUNC(sub_00207A10){ctx.esp+=8;}
X86_FUNC(sub_00207F80){ctx.esp+=12;}
X86_FUNC(sub_002083A0){ctx.esp+=4;}
X86_FUNC(sub_00208400){ctx.esp+=4;}
X86_FUNC(sub_00208590){ctx.esp+=8;}
X86_FUNC(sub_002085D0){ctx.esp+=16;}
X86_FUNC(sub_00208700){ctx.esp+=12;}
X86_FUNC(sub_002098C0){ctx.esp+=12;}
X86_FUNC(sub_00213960){ctx.esp+=8;}
X86_FUNC(sub_0020A280){samples.push_back({active_packet,draw_accent});ctx.esp+=16;}
void x86_icall(X86Context& ctx,uint8_t* base,uint32_t address){
 if(address==0x1e7110){const auto previous=active_packet;active_packet=R<uint32_t>(ctx.esp+4);sub_001E7110(ctx,base);active_packet=previous;return;}
 switch(address){
 case 0x100001:ctx.eax=1;break;
 case 0x100002:ctx.eax=model;break;
 case 0x100003:ctx.eax=0x54000;break;
 case 0x100004:ctx.eax=0;break;
 case 0x100005:samples.push_back({R<uint32_t>(ctx.esp+4),draw_accent});break;
 case 0x100006:CHECK(finishes.size()==1&&finishes[0].render==render&&finishes[0].draws==2);
  CHECK(draw_accent==std::array<float,4>{});samples.push_back({R<uint32_t>(ctx.esp+4),draw_accent});break;
 default:CHECK(false);
 }ctx.esp+=4;
}
X86Context Context(){X86Context c{};c.esp=frame;c.fcw=0x27f;return c;}
void Register(uint32_t e,unsigned slot){W(e+0x134,0x2000u+slot*8);W(registry+0xa0+slot*8,e);W(registry+0xa4+slot*8,1u);}
void Reset(){auto c=Context();sub_001EB9F0(c,guest.data());CHECK(c.esp==frame+4);}
void Setup(bool skeletal=false,unsigned meshes=1){
 std::fill(guest.begin(),guest.end(),0);enabled=available=heading_valid=native_hooks=true;denied=UINT32_MAX;
 allocation=0x60000;submission=active_packet=0;samples.clear();finishes.clear();press=0;epoch=4;shoulder_lock::owner={};LoadHighlightConstants();
 W(0x2dafe8,world);W(world+0x110,hero);W(0x2db9f8,registry);Register(hero,1);Register(target,2);Register(other,3);
 for(auto e:{hero,target,other}){W(e+0x54,e+0x14);Identity(e+0x14);W(e+0x130,e+0x500);W(e+0x144,0x800000u);W(e+0x154,100.f);
 W(e,0x287238u);W(e+0x178,1u);W(e+0x17c,2u);W(e+0x11c,0xffffffffu);W(e+0x120,std::array<float,3>{1,1,1});}
 W(hero+0x13c,controller);W(target+0x4c,2.f);W(other+0x4c,3.f);
 W(0x287238+0x8c,0x100001u);W(0x287238+0xfc,0x100002u);W(0x287238+0x188,0x100003u);W(0x287238+0x240,0x100004u);W(0x287238+0xa4,0x100004u);
 if(skeletal){W(target+0x6c,0x53000u);W(0x53008,0x53100u);W(0x5300c,0x53200u);W(model+0x4c,0x53300u);}
 W(model+0x40,1.f);W(model+0x54,meshes);W(model+0x58,mesh);
 for(unsigned i=0;i<meshes;++i){const auto m=mesh+i*0x54;W(m,0x56000u);W(m+8,3u);W(m+0xc,material);W(m+0x3c,0x1e7110u);W(m+0x44,uint16_t(4));}
 W(0x56014,0x56100u);W(0x2f6ed4,0x60000u);Reset();
 auto c=Context();c.esi=hero;c.ebp=controller;MinorityShoulderLockFrame(c,guest.data());++press;MinorityShoulderLockFrame(c,guest.data());
 MinorityShoulderLockCommit(guest.data(),hero,R<uint32_t>(target+0x134));CHECK(shoulder_lock::owner.target==R<uint32_t>(target+0x134));
}
uint32_t Draw(uint32_t actor=target,float alpha=1){auto c=Context();c.ecx=actor;W(frame+4,1.f);W(frame+8,3u);W(frame+12,alpha);
 sub_0004ED40(c,guest.data());CHECK(c.esp==frame+16&&c.top==0);CHECK(submission);return submission;}
void Dispatch(){auto c=Context();c.eax=R<uint32_t>(0x2d98ac);const auto prior=finishes.size();for(unsigned i=0;i<4;++i)W(frame+4*i,0u);sub_001E58AB(c,guest.data());CHECK(c.esp==frame+0x50);CHECK(lock_highlight::depth==0&&!lock_highlight::overflow);
 CHECK(finishes.size()==prior+unsigned(native_hooks));if(native_hooks)CHECK(finishes.back().render==R<uint32_t>(0x2d98ac)&&finishes.back().draws==samples.size());}
bool IsAccent(const Sample& s){return s.accent==lock_highlight::accent;}
bool Near(float a,float b){return std::abs(a-b)<.00001f;}
void NativeDraw(){
 for(bool skeletal:{false,true})for(uint32_t packed:{0xffffffffu,0x804080c0u,0xff404040u,0xff000000u})for(float alpha:{1.f,.35f}){
  Setup(skeletal,3);W(target+0x11c,packed);W(mesh+0x54+0x3c,0x100005u);Draw(target,alpha);
  const auto original=R<std::array<float,4>>(submission+0xd4);const auto flags=R<uint32_t>(submission+0xc4);
  if(flags&1){CHECK(Near(original[0],float((packed>>16)&255)/255));CHECK(Near(original[1],float((packed>>8)&255)/255));CHECK(Near(original[2],float(packed&255)/255));CHECK(Near(original[3],float(packed>>24)/255*alpha));}
  CHECK(lock_highlight::model_count==1);CHECK(bool(flags&2)==skeletal);Dispatch();CHECK(samples.size()==3);
  for(auto& sample:samples){CHECK(IsAccent(sample));CHECK(bool(R<uint32_t>(sample.packet+8)&1)==(float(packed>>24)/255*alpha!=1.f));}CHECK(draw_accent==std::array<float,4>{});
  CHECK(R<uint32_t>(target+0x11c)==packed&&R<std::array<float,3>>(target+0x120)==(std::array<float,3>{1,1,1}));
  const auto accented_guest=guest;
  Setup(skeletal,3);W(target+0x11c,packed);W(mesh+0x54+0x3c,0x100005u);
  native_hooks=false;Draw(target,alpha);Dispatch();CHECK(samples.size()==3);
  for(auto& sample:samples)CHECK(!IsAccent(sample));
  CHECK(guest==accented_guest);
 }
 Setup(true);W(model,0x1000000u);W(0x54004,0x54100u);W(0x54168,std::array<float,4>{.25f,.25f,.25f,1});W(target+0x120,std::array<float,3>{.9f,1.1f,1.2f});Draw();
 CHECK(R<std::array<float,4>>(submission+0xd4)==(std::array<float,4>{.25f,.25f,.25f,1}));CHECK((R<uint32_t>(submission+0xc4)&0x40)&&R<std::array<float,3>>(submission+0xe4)==(std::array<float,3>{.9f,1.1f,1.2f}));Dispatch();CHECK(IsAccent(samples[0]));
}
void QueueIsolation(){
 Setup();const auto first=Draw();const auto normal=Draw(other);Draw(target,.4f);Dispatch();CHECK(samples.size()==3);
 unsigned selected=0;for(auto& sample:samples){const auto s=R<uint32_t>(sample.packet);CHECK(IsAccent(sample)==(s!=normal));selected+=IsAccent(sample);}CHECK(selected==2&&first!=normal);
 // Native light passes redraw the same owned geometry; a depth-writing replay
 // must preserve its selected coverage instead of replacing it with zero.
 Setup();Draw();const auto node=R<uint32_t>(render+0x1f4),packet=R<uint32_t>(node+0x14);W(packet+0xc,0x55000u);W(0x55016,uint8_t(1));W(0x2f7140,0x57000u);Dispatch();
 CHECK(samples.size()==2&&samples[0].packet==samples[1].packet&&IsAccent(samples[0])&&IsAccent(samples[1]));
 // New arena and an unselected model at the identical address cannot inherit.
 Setup();const auto old=Draw();Reset();allocation=old;Draw(other);Dispatch();CHECK(samples.size()==1&&!IsAccent(samples[0]));
 // Every recorded model, including alpha meshes, is bounded at 64.
 Setup();for(unsigned i=0;i<65;++i)Draw();CHECK(lock_highlight::model_count==64);Dispatch();CHECK(samples.size()==65);
 unsigned n=0;for(auto& s:samples)n+=IsAccent(s);CHECK(n==64);
}
void FreshScope(){
 for(unsigned test=0;test<13;++test){Setup();Draw();switch(test){
 case 0:enabled=false;break;case 1:available=false;break;case 2:heading_valid=false;break;case 3:++epoch;break;
 case 4:shoulder_lock::owner.target=0;break;case 5:W(target+0x154,0.f);break;case 6:W(target+0x144,0x8800000u);break;
 case 7:W(registry+0xa4+16,2u);break;case 8:W(world+0x110,other);break;case 9:W(hero+0x54,hero+0x18);break;
 case 10:W(target+0x500+0x30,46u);break;case 11:W(submission+0xc0,model+4);break;
 case 12:denied=target&~0xfffu;break;
 }Dispatch();CHECK(samples.size()==1&&!IsAccent(samples[0])&&draw_accent==std::array<float,4>{});}
 for(uint32_t state:{32u,38u,45u}){Setup();W(target+0x500+0x30,state);Draw();Dispatch();CHECK(IsAccent(samples[0]));}
}
void NativeContextOrder(){
 Setup();Draw();Draw(target,.4f); // Both opaque and transparent scene queues.
 constexpr uint32_t parent=0x59000,hud=0x5a000,hud_node=0x5b000;
 W(parent+0x108,render);W(render+0x104,hud);W(hud+0x1f4,hud_node);
 W(hud_node+0x10,0x100006u);W(hud_node+0x14,0x5b100u);
 auto c=Context();c.esp=frame+0x3000;W(c.esp+4,parent);
 sub_001EEED0(c,guest.data());CHECK(c.esp==frame+0x3004);
 CHECK(finishes.size()==3&&finishes[0].render==render&&finishes[1].render==hud&&finishes[2].render==parent);
 CHECK(finishes[0].draws==2&&finishes[1].draws==3&&finishes[2].draws==3);
 CHECK(IsAccent(samples[0])&&IsAccent(samples[1])&&!IsAccent(samples[2]));
}
X86Context TagContext(uint32_t caller=0x4ef9c){auto c=Context();c.ebp=frame+0x200;c.esp=(c.ebp&~15u)-0x150;c.ebx=0x62000;W(c.ebp+4,caller);W(c.ebp+8,model);W(c.esp+4,target);W(c.ebx+0xc0,model);return c;}
void DirectPreservation(){
 for(uint32_t caller:{0x4ef9cu,0x4f13cu,0x4e7d9u,0x1e0000u}){Setup();auto c=TagContext(caller);auto before=guest;auto cpu=c;MinorityShoulderHighlightTag(c,guest.data());CHECK(guest==before&&!std::memcmp(&cpu,&c,sizeof(c)));CHECK(lock_highlight::model_count==unsigned(caller==0x4ef9c||caller==0x4f13c));}
 Setup();Draw();auto c=Context();c.esi=R<uint32_t>(render+0x1f4);W(c.esp,R<uint32_t>(c.esi+0x14));const auto before=guest;const auto cpu=c;
 const std::array<float,4> outer{.2f,.3f,.4f,.1f};draw_accent=outer;MinorityShoulderHighlightBegin(c,guest.data());CHECK(draw_accent==lock_highlight::accent);
 // Nested scopes and overflow fail closed, then restore the exact previous value.
 for(unsigned i=0;i<35;++i)MinorityShoulderHighlightBegin(c,guest.data());CHECK(draw_accent==std::array<float,4>{});
 for(unsigned i=0;i<35;++i)MinorityShoulderHighlightEnd(c,guest.data());CHECK(draw_accent==lock_highlight::accent);
 MinorityShoulderHighlightEnd(c,guest.data());CHECK(draw_accent==outer&&guest==before&&!std::memcmp(&cpu,&c,sizeof(c)));
 // Wrong callback argument cannot borrow another model's selection.
 W(c.esp,0x1111u);MinorityShoulderHighlightBegin(c,guest.data());CHECK(draw_accent==std::array<float,4>{});MinorityShoulderHighlightEnd(c,guest.data());CHECK(draw_accent==outer);
 // Reset also clears active scopes and restores no accent before address reuse.
 MinorityShoulderHighlightReset(c,guest.data());CHECK(!lock_highlight::model_count&&!lock_highlight::depth&&draw_accent==std::array<float,4>{});
}
void TraceFrames(){
 if(!lock_highlight::TraceEnabled()){CHECK(frame_logs.empty());return;}
 Setup();lock_highlight::trace_frame={};lock_highlight::trace_frame_number=1;lock_highlight::trace_last_presence=0;lock_highlight::trace_frame_rows=0;frame_logs.clear();
 // Sustained coverage remains observable after the first 96 per-mesh rows.
 W(0x2f79c8,1u);
 for(unsigned i=0;i<121;++i){allocation=0x60000;Draw();Dispatch();Reset();}
 CHECK(frame_logs.size()==5&&frame_logs.back().find("frame=120 ")!=std::string::npos);
 CHECK(frame_logs.back().find("tags=1 meshes=1 scenes=1")!=std::string::npos);
 CHECK(frame_logs.back().find("primary=1 zwrite=1 no_zwrite=0")!=std::string::npos);
 Draw();heading_valid=false;Dispatch();Reset();CHECK(frame_logs.back().find("mesh_reject=1")!=std::string::npos);
 heading_valid=true;Draw();Dispatch();Reset();CHECK(frame_logs.back().find("tags=1 meshes=1")!=std::string::npos);
 // Native cache values are diagnostics only; changing them does not change tagging.
 W(0x2f79c8,0u);W(0x2d9978,2u);Draw(target,.35f);Dispatch();Reset();
 CHECK(frame_logs.back().find("zwrite=0 no_zwrite=1 mode2=1")!=std::string::npos);
 const auto rows=frame_logs.size();lock_highlight::trace_frame_rows=512;
 W(0x2f79c8,1u);Draw();Dispatch();Reset();CHECK(frame_logs.size()==rows);
}
void BodyFade(){
 for(bool skeletal:{false,true})for(float alpha:{1.f,.5f}) {
  Setup(skeletal);body_opacity=.4f;
  // Use the fixture's fully constructed actor as the nominated hero.
  W(world+0x110,target);
  auto c=Context();c.ecx=hero;W(frame+12,alpha);
  const auto cpu=c;MinorityShoulderFadeBegin(c,guest.data());
  CHECK(std::memcmp(&cpu,&c,sizeof(c))==0 && Near(R<float>(frame+12),alpha*.4f));
  // Execute the real actor submission with the temporarily faded argument.
  c.ecx=target;W(frame+4,1.f);W(frame+8,3u);sub_0004ED40(c,guest.data());
  CHECK(Near(R<std::array<float,4>>(submission+0xd4)[3],alpha*.4f));
  CHECK(Near(R<float>(frame+12),alpha) && camera_fade::depth==0);
  Dispatch();CHECK(samples.size()==1 && (R<uint32_t>(samples[0].packet+8)&1));
  CHECK(R<uint32_t>(target+0x11c)==0xffffffffu);
  Setup();Draw(target,alpha);CHECK(camera_fade::depth==0); // NPC unchanged.
  if(R<uint32_t>(submission+0xc4)&1)CHECK(Near(R<std::array<float,4>>(submission+0xd4)[3],alpha));
  else CHECK(alpha==1.f);
 }
 body_opacity=1;
 std::puts("PASS native player fade: alpha multiplication reaches translucent mesh packet; actor color and caller alpha restored; NPC opacity unchanged.");
}
int main(){BodyFade();NativeDraw();QueueIsolation();FreshScope();NativeContextOrder();DirectPreservation();TraceFrames();if(std::getenv("MR_CAMERA_TRACE"))CHECK(logs>0&&logs<=96);std::puts("PASS: actual original actor/submission/opaque+transparent queue dispatch, all mesh ownership, primary/additive routing, native scene-finish before next HUD context, immutable native color/alpha/scale, fresh mode/lock/epoch/registry checks, reset/reuse/capacity/nesting and CPU/guest preservation; bounded sparse frame diagnostics continue through sustained combat");}
