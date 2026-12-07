#include "../src/game/weapon_magazine.cpp"
#define MinorityPcReloadX NativePcReloadX
#ifdef RELOAD_BASELINE_BRIDGE
#include "../analysis/reload_input_baseline_bridge.inc"
#else
#include "../src/game/pc_crouch.cpp"
#endif
#undef MinorityPcReloadX
#include <cstdio>
#include <cstdlib>
#include <cstdarg>
#include <string>
#include <vector>
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"line %d: %s\n",__LINE__,#x);std::exit(90);}}while(0)
std::vector<uint8_t> guest(0x400000);uint8_t* base=guest.data();
bool enabled=true,native_hooks=true,pas_available=true,playback_available=true,allocate=true;
bool reload_query_hook=true;
bool private_playback=false,private_clip_failure=false;
unsigned private_clip_calls=0,private_tree_calls=0;
unsigned aim_updates=0;
unsigned empty_cycles=0,empty_removals=0,empty_detaches=0,empty_deletions=0;
int selected_reload_row=-1;
unsigned x_filters=0,updates=0;uint32_t next_allocation=0x30000,denied_page=UINT32_MAX;
bool connected_input=false,connected_available=true;
pc::GameplayActions connected_actions{};
std::vector<std::string> reload_log;
uint32_t last_reload_tag=0;
constexpr const char* reload_names[]={"JB_ARMED_CHARGED_FIRE_DIRECT_CHARGE_PCRIFLE","JB_ARMED_QUICK_STRAFE_B_RELOAD",
    "JB_ARMED_CRH_CHARGED_FIRE_DIRECT_CHARGE_PCRIFLE","JB_ARMED_CRH_STRAFE_CHARGED_FIRE_DIRECT_CHARGE_PCRIFLE","JB_ARMED_RELOAD_SHOTGUN"};
uint32_t hero=0x11000;
constexpr uint32_t input_object=0x5000,world=0x10000,controller=0x12000,body=0x13000,proc=0x14000,
    weapon=0x15000,component=0x16000,wprops=0x17000,action=0x18000,aprops=0x19000,registry=0x20000,
    tree=0x22000,slots=0x23000,target_node=0x24000,effect=0x26000;
namespace mem{bool IsCommitted(uint32_t p){return p>=0x1000&&p<0x400000&&p!=denied_page;}}
namespace pc{bool ShoulderCameraEnabled(){return enabled;}bool WeaponWheelRequested(){return false;}void PublishWeaponWheel(const WheelInventory&) {}}
namespace pc{bool GameplayActionSnapshot(GameplayActions& a){a=connected_actions;return connected_available;}}
namespace logx{void Write(Level,const char* format,...) {
    if(std::strncmp(format,"RELOAD attempt=",15))return;
    char line[2048]{};va_list args;va_start(args,format);std::vsnprintf(line,sizeof(line),format,args);va_end(args);reload_log.emplace_back(line);
}}
bool MinorityShoulderGrabTarget(X86Context&,uint8_t*,uint32_t,uint32_t,uint64_t,uint32_t& target){target=0;return false;}
bool MinorityPcReloadX(uint8_t* b,uint32_t in){CHECK(in==input_object);++x_filters;if(connected_input)return NativePcReloadX(b,in);uint32_t p=0;std::memcpy(&p,base+in,4);return (p&2)!=0;}
template<class T>void W(uint32_t a,T v){std::memcpy(base+a,&v,sizeof(v));}
template<class T>T R(uint32_t a){T v;std::memcpy(&v,base+a,sizeof(v));return v;}
namespace shoulder_pose {
bool ReloadOwned(uint8_t* b,uint32_t clip){return b==base&&private_playback&&!private_clip_failure&&clip>=0x71000&&clip<=0x71800&&(clip-0x71000)%0x200==0;}
uint32_t ReloadClip(uint8_t* b,uint32_t original,const char* name,unsigned rig){
    CHECK(rig<=2);
    ++private_clip_calls;CHECK(b==base);
    if(!private_playback||private_clip_failure)return 0;
    for(unsigned i=0;i<5;++i)if(!std::strcmp(name,reload_names[i])){
        CHECK(original==0x50000+i*0x100);return 0x71000+i*0x200;
    }
    return 0;
}
}
#include "../analysis/weapon_magazine_native_fixture.inc"
X86Context Context(){X86Context c{};c.esp=0x38000;c.fcw=0x27f;W(c.esp,0xfffffff0u);return c;}
X86_FUNC(sub_00029390){ctx.eax=R<uint32_t>(ctx.ecx+0x13c);ctx.esp+=4;}
X86_FUNC(sub_00057A70){++empty_cycles;ctx.esp+=16;}
X86_FUNC(sub_00057CA0){++empty_removals;ctx.esp+=12;}
X86_FUNC(sub_0002AC50){++empty_detaches;CHECK(R<uint32_t>(ctx.esp+8)==0);ctx.esp+=4;}
X86_FUNC(sub_00011360){ctx.eax=ctx.ecx;ctx.esp+=8;}
X86_FUNC(sub_000BB630){++empty_deletions;ctx.esp+=8;}
X86_FUNC(sub_000293B0){ctx.eax=R<uint32_t>(ctx.ecx+0x13c);ctx.esp+=4;}
X86_FUNC(sub_0002A540){ctx.eax=0;ctx.esp+=4;} // Alternate-character facing tail is outside arm-request selection.
X86_FUNC(sub_000977B0){CHECK(false);}
X86_FUNC(sub_00035C20){CHECK(false);}
X86_FUNC(sub_000570E0){ctx.eax=0;ctx.esp+=8;}
X86_FUNC(sub_000B49A0){ctx.eax=allocate?next_allocation:0;if(allocate)next_allocation+=0x40;ctx.esp+=12;}
X86_FUNC(sub_001295E0){ctx.esp+=4;}
X86_FUNC(sub_0012B560){CHECK(ctx.ecx==proc&&R<uint32_t>(ctx.esp+4)==weapon);++aim_updates;ctx.esp+=16;}
X86_FUNC(sub_001F2F37){CHECK(false);}
X86_FUNC(sub_000B04E0){
    const uint32_t a=R<uint32_t>(R<uint32_t>(ctx.esp+4)),b=R<uint32_t>(R<uint32_t>(ctx.esp+8));
    ctx.eax=std::strcmp(reinterpret_cast<const char*>(base+a+4),reinterpret_cast<const char*>(base+b+4))==0;ctx.esp+=4;
}
X86_FUNC(sub_0012FFA0){CHECK(false);}
X86_FUNC(sub_0001EF40){CHECK(R<uint32_t>(ctx.esp+4)==tree);W(tree+4,R<uint32_t>(tree+4)&~0x10u);ctx.esp+=8;}
void ConstructReloadTree(X86Context& ctx,bool reuse){
    ++private_tree_calls;
    const uint32_t clip=R<uint32_t>(ctx.esp+(reuse?12:8));CHECK(R<uint32_t>(ctx.esp+(reuse?4:12))==(reuse?tree:hero)&&R<uint32_t>(ctx.esp+24)==3);
    CHECK(R<uint32_t>(ctx.esp+16)==0x8a01&&R<float>(ctx.esp+20)==0&&R<uint32_t>(ctx.esp+28)==UINT32_MAX);
    W(tree+4,0x10u);W(tree+8,hero);W(tree+0x44,R<uint32_t>(R<uint32_t>(ctx.esp+(reuse?8:4))));
    W(tree+0x48,clip);W(tree+0x50,0.f);W(tree+0x58,R<float>(clip+0x10));W(tree+0x5c,1.f);W(tree+0x60,0u);W(tree+0x64,int16_t(-1));
    ctx.eax=tree;ctx.esp+=32;
}
X86_FUNC(sub_001354D0){ConstructReloadTree(ctx,true);}
X86_FUNC(sub_00135450){ConstructReloadTree(ctx,false);}
X86_FUNC(sub_0012BCD0){last_reload_tag=R<uint32_t>(ctx.esp+32);W(0x2b000,uint16_t(selected_reload_row>=0?selected_reload_row:last_reload_tag==0x5347554e?4:0));ctx.eax=pas_available?0x2b000:0;ctx.esp+=4;}
X86_FUNC(sub_0012BA90){ctx.eax=0;ctx.esp+=4;}
X86_FUNC(sub_00129B30){
    CHECK(R<uint32_t>(ctx.esp+4)==hero&&R<uint32_t>(ctx.esp+24)==3);
    if(playback_available&&private_playback){
        auto call=ctx;call.esp-=0x200;call.ecx=hero;call.esi=0x50000u+R<uint16_t>(0x2b000)*0x100;
        W(call.esp+8,hero);W(call.esp+0x14,0x129bc6u);W(call.esp+0x18,3u);
        W(call.esp+0x1c,call.esp+0xc);W(call.esp+0xc,R<uint32_t>(ctx.esp+20)-4);
        W(call.esp+0x20,0.f);W(call.esp+0x24,0x8a01u);W(call.esp+0x28,UINT32_MAX);
        NativeReloadPlaybackArgs(call,base);CHECK(call.esp==ctx.esp-0x200&&call.top==ctx.top);
        ctx.esp+=4;return;
    }
    if(playback_available){W(slots+12,tree);W(tree+4,0x10u);W(tree+8,hero);W(tree+0x44,R<uint32_t>(ctx.esp+20)-4);
        W(tree+0x48,0x50000u+R<uint16_t>(0x2b000)*0x100);W(tree+0x50,0.f);W(tree+0x58,1.f);W(tree+0x5c,1.f);W(tree+0x60,0u);W(tree+0x64,int16_t(0));}
    ctx.esp+=4;
}
X86_FUNC(sub_0012F620){W(ctx.ecx+0x5c,R<float>(ctx.esp+4));ctx.esp+=8;}
X86_FUNC(sub_0002BE20){const auto s=R<uint32_t>(ctx.esp+4);CHECK(ctx.ecx==hero&&s==3);W(slots+12,0u);ctx.esp+=8;}
X86_FUNC(sub_001F2B58){ctx.eax=uint32_t(X87_ST(0));ctx.top=(ctx.top+1)&7;ctx.esp+=4;}
void x86_icall(X86Context& ctx,uint8_t* b,uint32_t a){
    switch(a){case 0xb49a0:sub_000B49A0(ctx,b);break;case 0x5b630:sub_0005B630(ctx,b);break;
    case 0x106e50:sub_00106E50(ctx,b);break;case 0xe8800:sub_000E8800(ctx,b);break;
    case 0x12c00:ctx.eax=0;ctx.esp+=4;break;
    case 0xffff0001:CHECK(ctx.ecx==tree&&(R<uint32_t>(ctx.esp+4)==4||R<uint32_t>(ctx.esp+4)==8)&&R<uint32_t>(ctx.esp+8)==0);ctx.esp+=12;break; // Controlled existing-tree flag setter.
    default:std::fprintf(stderr,"unexpected native %08X\n",a);CHECK(false);}
}
void SupportData(){
    W(body+0xf4,0x29000u);W(0x2900c,0x29100u);W(0x29010,2u);W(0x29014,0x41000u);
    W(0x41000,0xbu);W(0x41004,2u);W(0x41008,0x41100u);W(0x4100c,uint16_t(5));W(0x41010,0x42000u);W(0x41014,0x41200u);
    W(0x41104,0x40u);W(0x41108,8u);W(0x41114,0x41u);W(0x41118,11u);
    W(0x41200,0x41300u);W(0x41204,0x41500u);W(0x4130c,0x41400u);W(0x41310,1u);W(0x41400,5u);
    W(0x4150c,0x41600u);W(0x41510,2u);W(0x41600,0x50435246u);W(0x41604,0x5347554eu);
    W(0x2e2224,0x44000u);W(0x44004,0x44100u);
    for(unsigned i=0;i<5;++i){
        const auto text=0x40000+i*0x100,row=0x42000+i*0x1c,indices=0x43000+i*0x20,node=0x44100+i*0x40,payload=0x45000+i*0x10;
        W(0x29100+i*4,text);W(text,uint16_t(std::strlen(reload_names[i])));std::memcpy(base+text+4,reload_names[i],std::strlen(reload_names[i])+1);
        W(row,uint16_t(i));W(row+4,indices);W(row+0x18,0x41000u);W(indices,int16_t(0));W(indices+2,int16_t(i==4?1:0));
        W(node+0x10,payload);W(payload,text);W(payload+4,0x50000u+i*0x100);W(0x50000+i*0x100,uint8_t('Z'));W(0x50010+i*0x100,1.f);
    }
    // Actual lexical tree: CHARGED < CRH_CHARGED < CRH_STRAFE < QUICK < RELOAD.
    W(0x4410c,0x44180u);W(0x4418c,0x441c0u);W(0x441cc,0x44140u);W(0x4414c,0x44200u);
    constexpr const char* family[]={"JB_ARMED_QUICK_STRAFE_F_SHOTGUN","JB_ARMED_QUICK_STRAFE_L","JB_ARMED_QUICK_STRAFE_R","JB_ARMED_QUICK_STRAFE_B"};
    W(0x4101c,0u);W(0x41028,int16_t(4));W(0x4102c,0x46000u);
    for(unsigned i=0;i<4;++i){
        const uint32_t text=0x40600+i*0x100,node=0x44300+i*0x40,payload=0x45100+i*0x10;
        W(0x46000+i*0x1c,uint16_t(5+i));W(0x29100+(5+i)*4,text);W(text,uint16_t(std::strlen(family[i])));
        std::memcpy(base+text+4,family[i],std::strlen(family[i])+1);W(node+0x10,payload);W(payload,text);W(payload+4,0x60000u+i*0x100);
        W(0x60000+i*0x100,uint8_t('Z'));W(0x60010+i*0x100,.8f);
    }
    W(0x441cc,0x443c0u);W(0x443cc,0x44140u);W(0x4414c,0x44300u);W(0x4430c,0x44340u);W(0x4434c,0x44380u);W(0x4438c,0x44200u);
    W(0x2b000,uint16_t(4));
}
void Setup(uint32_t hero_address=0x11000){
    hero=hero_address;
    connected_input=false;connected_available=true;connected_actions={};action_edges={};weapon_choice={};reload_input={};pc_pulses={};
    weapon_magazine::reload_trace={};reload_log.clear();
    std::fill(guest.begin(),guest.end(),0);weapon_magazine::magazines={};weapon_magazine::reload={};
    enabled=native_hooks=pas_available=playback_available=allocate=reload_query_hook=true;x_filters=updates=0;next_allocation=0x30000;denied_page=UINT32_MAX;last_reload_tag=0;
    private_playback=private_clip_failure=false;private_clip_calls=private_tree_calls=aim_updates=0;selected_reload_row=-1;
    LoadAmmoConstants();W(0x2dc084,input_object);W(0x2df858,0x6000u);W(0x6000,3u);W(0x6010,0x7000u);W(0x700c,3u);
    W(0x2dafe8,world);W(world+0x110,hero);W(0x2db9f8,registry);W(registry+0xa8,hero);W(registry+0xac,1u);
    W(registry+0xb0,weapon);W(registry+0xb4,1u);W(hero+0x134,0x2008u);W(weapon+0x134,0x2010u);
    W(hero+0x13c,controller);W(hero+0x130,body);W(body+0x140,proc);W(proc+4,hero);W(proc+0x84,0x2010u);W(proc+0x88,1u);
    W(controller+4,0xc0000u);W(controller+0x14,target_node);W(target_node,controller+0x18);W(target_node+8,0x13u);W(target_node+12,0x2010u);
    W(weapon+0x13c,component);W(weapon+0x140,wprops);W(wprops+8,0x5347554eu);
    W(component,0x28c560u);W(component+4,weapon);W(component+0x14,action);W(component+0x18,0x2008u);W(component+0x1c,10);W(component+0x20,10);
    W(action+0x20,aprops);W(aprops+0xe8,1);W(action+0x14,effect+4);W(effect,0x27000u);W(0x27004,0xe8800u);W(effect+8,0.f);
    W(0x2dbc08,0x9000u);W(0x2e0dec,0x28000u);W(0x2e20d0,0x28100u);W(0x2e207c,0x28200u);W(0x28776c,0x12c00u);
    W(body,body+4);W(body+8,body);W(proc+0x100,proc+0x104);W(proc+0x108,proc+0x100);
    W(hero+0xa0,slots);SupportData();
    W(tree,0x74000u);W(0x74000,0xffff0001u);
    for(unsigned i=0;i<5;++i){W(0x71000+i*0x200,uint8_t('Z'));W(0x71010+i*0x200,1.15f);}
    W(input_object+0x20,1u);W(input_object+0x1c,2u);W(0x287774,0x12c00u);
}
void Frame(bool pressed=false,bool held=false){
    W(input_object,pressed?2u:0u);W(input_object+8,held?2u:0u);
    auto c=Context();c.esi=weapon;c.edi=component;c.ebx=proc;W(c.esp+0x14,controller);W(c.esp+0x1c,hero);
    const auto before=c;MinorityWeaponMagazineFrame(c,base);CHECK(!std::memcmp(&before,&c,sizeof(c)));++updates;
}
bool Shot(){
    const int before=R<int>(component+0x1c);W(action+0x1c,3u);W(action+0x18,0.f);
    auto c=Context();c.ecx=action;W(c.esp+4,weapon);W(c.esp+8,1.f/60);sub_000EA220(c,base);CHECK(c.esp==0x3800c);
    return R<int>(component+0x1c)<before;
}
int Loaded(){weapon_magazine::Owner o;CHECK(weapon_magazine::Current(base,weapon,component,o));auto* m=weapon_magazine::Find(o,false);CHECK(m);return m->loaded;}
void Accept(){auto c=Context();c.ecx=0x2a000;W(c.esp+4,hero);W(c.esp+8,body);sub_00128AA0(c,base);CHECK(c.esp==0x3800c);}
void Start(){auto c=Context();W(c.esp+4,proc);W(c.esp+8,0u);sub_0012D650(c,base);CHECK(c.esp==0x3800c);W(proc+0x88,4u);}
int Complete(){auto c=Context();W(c.esp+4,proc);sub_0012D7C0(c,base);CHECK(c.esp==0x38008);return int(c.eax);}
void End(){auto c=Context();W(c.esp+4,proc);W(c.esp+8,0u);sub_00129490(c,base);CHECK(c.esp==0x3800c);W(proc+0x88,1u);}
void Begin(){Frame(true,true);CHECK(weapon_magazine::reload.stage==weapon_magazine::Stage::Queued);Accept();CHECK(weapon_magazine::reload.stage==weapon_magazine::Stage::Accepted);Start();CHECK(weapon_magazine::reload.stage==weapon_magazine::Stage::Playing);}
void Transactions(){
    Setup();Frame();CHECK(Loaded()==5);for(int i=0;i<5;++i)CHECK(Shot());CHECK(Loaded()==0&&R<int>(component+0x1c)==5);CHECK(!Shot());
    auto c=Context();c.esi=weapon;c.edi=component;c.ebp=action;CHECK(MinorityWeaponMagazineUnavailable(c,base));
    Begin();CHECK(!Shot()&&Loaded()==0&&R<int>(component+0x1c)==5);CHECK(Complete()==-1&&Loaded()==0);
    W(tree+0x50,1.f);Complete();CHECK(Loaded()==5&&R<int>(component+0x1c)==5);End();CHECK(Shot()&&Loaded()==4&&R<int>(component+0x1c)==4);
    Setup();Frame();CHECK(Shot());const int total=R<int>(component+0x1c);Begin();End();CHECK(Loaded()==4&&R<int>(component+0x1c)==total);
    for(unsigned rejection=0;rejection<6;++rejection){Setup();Frame();CHECK(Shot());Begin();
        switch(rejection){case 0:W(slots+12,0u);break;case 1:W(tree+0x48,0x2c100u);break;case 2:W(tree+0x60,4u);W(tree+0x64,int16_t(-1));break;
        case 3:enabled=false;break;case 4:W(component+0x18,0x4008u);break;case 5:W(body+0x140,0x14500u);break;}
        W(tree+0x50,1.f);Complete();CHECK(R<int>(component+0x1c)==9);CHECK(weapon_magazine::magazines[0].loaded==4);
    }
    for(unsigned missing=0;missing<3;++missing){Setup();Frame();Shot();if(missing==0)pas_available=false;if(missing==1)playback_available=false;if(missing==2){playback_available=false;W(slots+12,tree);W(tree+4,0x10u);W(tree+8,hero);W(tree+0x44,0x29200u);W(tree+0x48,0x2c000u);W(tree+0x58,1.f);W(tree+0x50,1.f);}
        Frame(true,true);Accept();Start();CHECK(weapon_magazine::reload.stage==weapon_magazine::Stage::None);CHECK(Loaded()==4&&R<int>(component+0x1c)==9);}
    Setup();Frame();Shot();Start();W(tree+0x50,1.f);Complete();CHECK(Loaded()==4&&R<int>(component+0x1c)==9); // Automatic native rechamber never fills.
    Setup();Frame();Frame(true,true);CHECK(weapon_magazine::reload.stage==weapon_magazine::Stage::None);Shot();Frame(false,true);CHECK(weapon_magazine::reload.stage==weapon_magazine::Stage::None);
    Frame();Frame(true,true);CHECK(weapon_magazine::reload.stage==weapon_magazine::Stage::Queued);Frame(false,true);CHECK(weapon_magazine::reload.stage==weapon_magazine::Stage::None);
    Setup();Frame();Shot();allocate=false;Frame(true,true);CHECK(weapon_magazine::reload.stage==weapon_magazine::Stage::None&&Loaded()==4);
    Setup();Frame();Shot();W(input_object+0x10c,16u);Frame(true,true);CHECK(weapon_magazine::reload.stage==weapon_magazine::Stage::None);
    Setup();Frame();for(int i=0;i<5;++i)Shot();W(0x28008,0x20u);CHECK(!Shot());CHECK(R<int>(component+0x1c)==5);W(0x28008,0u);native_hooks=false;CHECK(Shot()); // Omitted-gate negative control.
    std::puts("PASS actual EA220 effect scheduling/E8800/E7A30/E7630 consumption and native command allocation/queue/128AA0 admission/12D650 reload entry/2BE90+10F790 completion/129490 cancellation; conserved total, empty/full/interrupted/missing resources/auto-shotgun/masks/held/allocator cases.");
}
void Capabilities(){
    for(uint32_t tag:{0x50435246u,0x5347554eu,0x4d414348u,0x534d464cu,0x474c4348u,0x534b474cu}){
        Setup();W(wprops+8,tag);Frame();CHECK(Loaded()==5);CHECK(Shot());Begin();
        CHECK(last_reload_tag==(tag==0x5347554e?tag:0x50435246u));
        CHECK(R<uint32_t>(wprops+8)==tag);W(tree+0x50,1.f);Complete();CHECK(Loaded()==5&&R<int>(component+0x1c)==9);
        Setup();W(wprops+8,tag);Start();CHECK(last_reload_tag==tag&&weapon_magazine::reload.stage==weapon_magazine::Stage::None);
    }
    for(unsigned failure=0;failure<8;++failure){
        Setup();W(wprops+8,0x4d414348u);
        switch(failure){case 0:W(0x4100c,uint16_t(3));break;case 1:W(0x41108,7u);break;
        case 2:W(0x50000,uint8_t('R'));break;case 3:W(0x50010,std::numeric_limits<float>::quiet_NaN());break;
        case 4:W(0x44004,0u);break;case 5:W(0x29010,0u);break;case 6:W(wprops+8,0x12345678u);break;
        case 7:W(0x43000,int16_t(-1));break;}
        Frame(true,true);CHECK(!weapon_magazine::magazines[0].initialized&&x_filters==0);
        CHECK(weapon_magazine::reload.stage==weapon_magazine::Stage::None&&Shot()&&R<int>(component+0x1c)==9);
    }
    Setup();Frame();Shot();Frame(true,true);Accept();auto c=Context();c.edi=proc;c.ebx=hero;c.eax=0x5347554e;
    const auto before=c;MinorityWeaponReloadVariant(c,base);auto expected=before;expected.eax=0x5347554e;CHECK(!std::memcmp(&c,&expected,sizeof(c)));
    ++c.edi;const auto invalid=c;MinorityWeaponReloadVariant(c,base);CHECK(!std::memcmp(&c,&invalid,sizeof(c)));
    std::puts("PASS all six gun families: manual-only native reload-body substitution, unchanged actual weapon tag; cached typed PAS/loaded-resource admission and unsupported native fallback.");
}
#include "weapon_magazine_lifetime_cases.inc"
#include "weapon_hud_lifetime_cases.inc"
#include "weapon_reload_playback_cases.inc"
#include "weapon_reload_input_cases.inc"
#include "weapon_empty_cases.inc"
int main(){Transactions();Capabilities();LifetimeCases();HudLifetimeCases();ReloadPlaybackCases();ReloadInputCases();EmptyWeaponCases();std::puts("LIMIT: OS message/focus delivery, allocation, PAS lookup, animation resource creation/attachment, aim IK and HUD string allocation controlled; actual State publication, native input collector/consumption, playback argument/cache/clock and reload lifecycle execute. Asset relocation and authored pose have separate checks. No live acceptance.");}
