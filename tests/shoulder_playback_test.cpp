#include "cpu/x86_context.h"
void ShoulderPlayAnimation(X86Context&,uint8_t*);
void ShoulderSetPlaybackPhase(X86Context&,uint8_t*);
#define MR_SHOULDER_PLAYBACK_TEST
#define MR_SHOULDER_ANIMATION_NO_MAIN
#include "shoulder_animation_test.cpp"
#include "../analysis/shoulder_playback_native_fixture.inc"

struct Playback {uint32_t actor,slot,start,flags,loops;std::string name;};
std::vector<Playback> played;
bool load_playback=true;
unsigned phase_writes=0;
float last_phase=0;
X86_FUNC(sub_000B0BE0){W(ctx.ecx,R<uint32_t>(ctx.esp+4));ctx.eax=ctx.ecx;ctx.esp+=8;}
X86_FUNC(sub_000B0890){ctx.esp+=4;}
#ifdef MR_SHOULDER_ARMED_POSE_TEST
X86_FUNC(sub_0002CBA0){ShoulderLoadPose(ctx,base);}
#else
X86_FUNC(sub_0002CBA0){
    auto name=R<uint32_t>(R<uint32_t>(ctx.esp+8));
    played.push_back({ctx.ecx,R<uint32_t>(ctx.esp+4),R<uint32_t>(ctx.esp+12),
        R<uint32_t>(ctx.esp+16),R<uint32_t>(ctx.esp+20),reinterpret_cast<char*>(base+name)});
    if(load_playback){
        W(hero+0xa0,0x180000u);W(0x180000,0x170000u);W(0x170044,name-4);W(0x170048,0x190000u);
        W(0x170000,0x1b0000u);W(0x1b000c,0xdead0002u);W(0x170050,0.f);
        W(0x170058,std::strstr(reinterpret_cast<char*>(base+name),"F_SHOTGUN")?5.f/6:2.f/3);
    }
    ctx.eax=load_playback?0x170000:0;ctx.esp+=24;
}
#endif
X86_FUNC(sub_00029060){CHECK(false);}
X86_FUNC(sub_0002BDA0){CHECK(false);}
X86_FUNC(sub_0002CD20){CHECK(false);}
X86_FUNC(sub_001050B0){CHECK(false);}
X86_FUNC(sub_001171F0){CHECK(false);}
X86_FUNC(sub_00139470){CHECK(false);}
X86_FUNC(sub_00109DB0){CHECK(false);}
X86_FUNC(sub_001F2F37){CHECK(false);}
void ShoulderSetPlaybackPhase(X86Context& ctx,uint8_t*){
    CHECK(ctx.ecx==0x170000);last_phase=R<float>(ctx.esp+4);W(ctx.ecx+0x50,last_phase);++phase_writes;ctx.esp+=8;
}
void ShoulderPlayAnimation(X86Context& ctx,uint8_t* base){OriginalPlayLocomotion(ctx,base);selected_row=R<uint32_t>(body+0xf8);}

void PreparePlayback(PasFamily& family){
    Prepare(family);run_held=true;load_playback=true;played.clear();phase_writes=0;W(body+0xf8,0u);
    W(body+0x100,0xffffffffu);W(body+0x104,0xffffffffu);W(body+0x10c,0xffffffffu);
    W(0x13000c,0x140000u);W(0x13001c,0x1a0000u);
    for(unsigned i=0;i<family.count;++i){
        const uint32_t address=0x150000+i*128;CHECK(std::strlen(family.names[i])<124);
        W(0x140000+i*4,address);std::strcpy(reinterpret_cast<char*>(guest.data()+address+4),family.names[i]);
    }
}
void Compare(const Playback& a,const Playback& b){
    CHECK(a.actor==b.actor&&a.slot==b.slot&&a.start==b.start&&a.flags==b.flags&&a.loops==b.loops&&a.name==b.name);
}
#ifndef MR_SHOULDER_PLAYBACK_NO_MAIN
int main(){
    auto& family=families[13];CHECK(!std::strcmp(family.name,"precrime.gz"));
    PreparePlayback(family);enabled=false;W(0xd100,MoveVector{0,0,1});Directions();Animation();
    CHECK(played.size()==1);const auto original=played[0];CHECK(original.name=="JB_CALM_RUN");
    PreparePlayback(family);W(0xd100,MoveVector{0,0,1});Directions();Animation();
    CHECK(played.size()==1);Compare(original,played[0]);CHECK(R<uint32_t>(body+0x100)==R<uint16_t>(selected_row));
    CHECK(forward_run.tree==0x170000 && forward_run.clip==0x190000 && forward_run.row==selected_row);
    // The same original forward request survives all headings without waiting for actor alignment.
    for(unsigned key=0;key<8;++key){
        PreparePlayback(family);const float angle=key*.78539816339f;
        W(0xd100,MoveVector{std::sin(angle),0,std::cos(angle)});Directions();Animation();
        CHECK(played.size()==1);Compare(original,played[0]);CHECK(forward_run.tree==0x170000);
    }
    // Native playback failure may leave an old slot alive: never redirect that old animation.
    PreparePlayback(family);load_playback=false;
    W(hero+0xa0,0x180000u);W(0x180000,0x170000u);W(0x170044,0x160000u);W(0x170048,0x190000u);
    W(0x170000,0x1b0000u);W(0x1b000c,0xdead0002u);W(0x170058,2.f/3);
    std::strcpy(reinterpret_cast<char*>(guest.data()+0x160004),"JB_ARMED_QUICK_STRAFE_B");
    W(0xd100,MoveVector{0,0,-1});Directions();Animation();
    CHECK(played.size()==1);Compare(original,played[0]);CHECK(!forward_run.tree && !forward_run.clip);
    // Original phase getters and 110390 preserve the stride fraction across the one needed
    // side-to-forward requery; unchanged angle never calls playback again. Transition maps are empty.
    PreparePlayback(family);run_held=false;heading_x=1;heading_z=0;W(0xd100,MoveVector{1,0,0});
    Directions();Animation();Turn();CommitLocomotionFrame();CHECK(played.size()==1);
    CHECK(played[0].name=="JB_ARMED_QUICK_STRAFE_R");W(0x170050,.25f);const float fraction=.25f/R<float>(0x170058);
    phase_writes=0;
    for(unsigned i=0;i<60;++i){Directions();Animation();Turn();CommitLocomotionFrame();}
    CHECK(played.size()==2);CHECK(played[1].name=="JB_ARMED_QUICK_STRAFE_F_SHOTGUN");
    CHECK(phase_writes==1);CHECK(Near(last_phase,fraction*(5.f/6)));
    CHECK(Near(R<float>(0x170050)/R<float>(0x170058),fraction));
    std::printf("native cached strafe catch-up: two playback requests, one phase restore %.6f (fraction %.6f)\n",last_phase,fraction);
    // Wrong adaptation negative control: forcing the prior all-direction selection loads the
    // slower authored forward clip through exactly the same original playback implementation.
    PreparePlayback(family);W(0xd100,MoveVector{0,0,1});Directions();forward_run.run=false;Animation();
    CHECK(played.size()==1);CHECK(played[0].name=="JB_ARMED_QUICK_STRAFE_F_SHOTGUN");
    CHECK(played[0].slot==original.slot&&played[0].start==original.start&&played[0].flags==original.flags&&played[0].loops==original.loops);
    std::printf("original and corrected native playback identical: %s slot=%u start=%08X flags=%08X loops=%08X\n",
        original.name.c_str(),original.slot,original.start,original.flags,original.loops);
    std::puts("PASS: actual 110390 ->108B60 ->108530 ->106F30 ->105B30 ->107560 reaches identical original2CBA0 clip/start/flags/loop arguments; prior-adaptation negative control loads slower forwardstrafe.");
    std::puts("LIMIT: asset loading/string allocation and rendering are controlled boundaries; authored root track and original clock are validated separately.");
}
#endif
