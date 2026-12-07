#include "../src/game/nicki_secondary.cpp"
#include <cstdio>
#include <cstdlib>
#include <vector>
#include "../analysis/nicki-recorded-pose.inc"
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"line %d: %s\n",__LINE__,#x);std::exit(1);}}while(0)
using namespace nicki_secondary;
std::vector<uint8_t> memory(0x400000);
namespace mem {bool IsCommitted(uint32_t p){return p>=0x1000&&p<0x400000;}}
namespace pc {bool shoulder=true;bool ShoulderCameraEnabled(){return shoulder;}}
namespace logx {void Write(Level,const char*,...) {}}
template<class T>void W(uint32_t p,T value){CHECK(p+sizeof(value)<=memory.size());std::memcpy(memory.data()+p,&value,sizeof(value));}
constexpr uint32_t hero=0x10000,world=0x8000,body=0x9000,controller=0xa000,db=0xb000;
uint32_t Node(unsigned n){return hero+n*0x200;}
uint32_t Link(unsigned n){return 0x30000+n*0x20;}
void Setup(){memory.assign(memory.size(),0);state={};W(0x2dafe8,world);W(world+0x110,hero);W(hero+0x130,body);W(hero+0x13c,controller);
    W(hero+0x134,0x10000u);W(0x2db9f8,0x40000u);W(0x400a0,hero);W(0x400a4,8u);
    W(body+0xf4,db);W(db+0xc,0x41000u);W(db+0x10,1u);W(db+0x14,0x42000u);W(0x4200c,int16_t(1));W(0x42010,0x43000u);W(0x41000,0x44000u);
    std::strcpy((char*)memory.data()+0x44004,"niki_calm_idle");W(controller+4,0x40000u);
    for(unsigned n=0;n<65;++n){W(Node(n)+0x108,int16_t(n-1));W(Node(n)+0xc,Link(n));Matrix m{};std::memcpy(m.data(),nicki_rig::rest[n],64);W(Node(n)+0x14,m);W(Node(n)+0x64,uint8_t(1));
        const int p=nicki_rig::parents[n];W(Link(n)+8,p<0?0u:Node(p));
        unsigned first=0,next=0;for(unsigned j=n+1;j<65;++j){if(nicki_rig::parents[j]==int(n)&&!first)first=Node(j);if(nicki_rig::parents[j]==p&&!next)next=Node(j);}
        W(Link(n)+0xc,first);W(Link(n)+0x10,next);
    }
}
void Lifecycle(){Setup();auto* b=memory.data();Rig rig{};CHECK(Gather(b,world,rig));const auto original=memory;
    Apply(b,world,1.f/60);CHECK(state.applied);Restore(b);
    for(unsigned n=0;n<65;++n)CHECK(!std::memcmp(b+Node(n)+0x14,original.data()+Node(n)+0x14,64));
    for(unsigned frame=0;frame<300;++frame){Restore(b);Matrix root=rig.local[0];root[12]=std::sin(frame*.04f)*.4f;root=Rotate(root,{0,std::sin(frame*.03f)*.5f,0});W(hero+0x14,root);Apply(b,world,1.f/60);CHECK(state.applied);
        for(unsigned n:changed){Matrix m{};CHECK(Read(b,Node(n)+0x14,m)&&Valid(m));
            if(n>=7&&n<=11)CHECK(Position(m).x==Position(rig.local[n]).x&&Position(m).y==Position(rig.local[n]).y&&Position(m).z==Position(rig.local[n]).z);
            else{const Vec p=Position(m),rest=Position(rig.local[n]);CHECK(Dot(p-rest,p-rest)<.0013f);}}}
    CHECK(Dot(state.springs[0].angle,state.springs[0].angle)>.000001f);CHECK(Dot(state.springs[4].angle,state.springs[4].angle)>.00000001f);
    Matrix chest{};CHECK(Read(b,Node(54)+0x14,chest));CHECK(Dot(Position(chest)-Position(rig.local[54]),Position(chest)-Position(rig.local[54]))>.00000001f);
    Matrix replaced=rig.local[7];replaced[12]+=.01f;W(Node(7)+0x14,replaced);Restore(b);Matrix actual{};CHECK(Read(b,Node(7)+0x14,actual)&&actual==replaced);
    Apply(b,world,1.f/60);W(0x400a4,9u);const auto stale=memory;Restore(b);CHECK(stale==memory&&!state.initialized);
    Setup();W(Node(54)+0x108,int16_t(3));const auto wrong=memory;Apply(b,world,1.f/60);CHECK(wrong==memory&&!state.applied);
    Setup();W(0x44004,uint8_t('X'));const auto other=memory;Apply(b,world,1.f/60);CHECK(other==memory&&!state.applied);
    Setup();const auto invalid=memory;Apply(b,world,.5f);CHECK(invalid==memory&&!state.applied);
    for(uint32_t mode:{0x12u,0x13u}){Setup();W(body+0x30,mode);const auto dead=memory;Apply(b,world,1.f/60);CHECK(dead==memory&&!state.applied);}
    std::puts("PASS rig identity/parents, pose restore, no accumulation, preserved hair joints, bounded soft-tissue endpoints, replacement authority, stale handle/rig/name/dt guards");
}
void Springs(){for(unsigned segment=0;segment<4;++segment)for(unsigned hz:{30u,60u,120u}){
    const float frequency=10.f-segment*1.5f,damping=5.f-segment*.7f,cap=.28f+segment*.05f;
    Spring s{};for(unsigned i=0;i<hz*3;++i){Integrate(s,{3,-4,2},1.f/hz,frequency,damping,cap);CHECK(Dot(s.angle,s.angle)<=cap*cap+.000001f);}
    for(unsigned i=0;i<hz*10;++i)Integrate(s,{},1.f/hz,frequency,damping,cap);CHECK(Dot(s.angle,s.angle)<1e-10f);}
    Setup();auto* b=memory.data();for(int i=0;i<30;++i){Restore(b);Apply(b,world,1.f/60);}Rig r{};CHECK(Gather(b,world,r));
    // Face points toward local -Z (mouth/cheek), crown toward local -X (eyes above mouth).
    CHECK(nicki_rig::rest[15][14]<-.08f&&nicki_rig::rest[8][14]>.10f);
    CHECK(nicki_rig::rest[16][12]<nicki_rig::rest[15][12]);
    const Vec face{-r.world_pose[7][8],-r.world_pose[7][9],-r.world_pose[7][10]};
    const Vec forward{r.world_pose[0][8],r.world_pose[0][9],r.world_pose[0][10]};
    const Vec up{-r.world_pose[7][0],-r.world_pose[7][1],-r.world_pose[7][2]};
    CHECK(Dot(face,forward)>.9999f&&up.y>.9999f);
    auto c=X86Context{};c.ecx=world;c.esp=0x380000;const auto before=c;MinorityNickiPoseBegin(c,b);CHECK(!std::memcmp(&c,&before,sizeof(c)));W(c.esp+0x10,world);W(c.esp+0x24,1.f/60);MinorityNickiPoseEnd(c,b);CHECK(state.applied&&!std::memcmp(&c,&before,sizeof(c)));
    std::puts("PASS bounded springs30/60/120Hz, settling, facial-marker forward/up axes and hook CPU preservation; rendering not covered");
}
void Recorded(){Setup();for(unsigned i=0;i<65;++i){Matrix m{};std::memcpy(m.data(),nicki_recorded_pose[i],64);W(Node(i)+0x14,m);}Rig r{};
    CHECK(Gather(memory.data(),world,r));const auto original=memory;Apply(memory.data(),world,1.f/60);CHECK(state.applied);Restore(memory.data());
    for(unsigned i=0;i<65;++i)CHECK(!std::memcmp(memory.data()+Node(i)+0x14,original.data()+Node(i)+0x14,64));
    std::puts("PASS recorded live Nicki65-node matrices admitted and restored exactly; registry/topology fixture controlled");}
void UnarmedCrouch(){
    for(bool crouch:{false,true}){Setup();W(controller+4,0x2008000u);W(body+0x34,0x9800u);W(0x9808,crouch?0x600eu:0x600au);
        for(unsigned i=0;i<30;++i){Restore(memory.data());Apply(memory.data(),world,1.f/60);}
        CHECK(state.head_weight==(crouch?1.f:0.f));Rig r{};CHECK(Gather(memory.data(),world,r));
        if(crouch){const Vec face{-r.world_pose[7][8],-r.world_pose[7][9],-r.world_pose[7][10]};CHECK(face.z>.9999f);}}
    std::puts("PASS unarmed crouch faces forward; unidentified unarmed clips retain authored head");
}
void UnarmedIdle(){
    for(const char* name:{"niki_calm_idle","niki_alert_h2h_idle","niki_alert_h2h_idle_behavior1","NIKI_ALERT_H2H_IDLE_BEHAVIOR2","niki_h2h_q1"})
    for(bool enabled:{false,true}){Setup();pc::shoulder=enabled;W(controller+4,0x2008000u);W(hero+0xa0,0x45000u);W(0x45000,0x46000u);W(0x46008,hero);W(0x46044,0x47000u);
        std::strcpy((char*)memory.data()+0x47004,name);const bool idle=std::strcmp(name,"niki_h2h_q1")!=0;
        for(unsigned i=0;i<30;++i){Restore(memory.data());Apply(memory.data(),world,1.f/60);}
        CHECK(state.head_weight==float(enabled&&idle));Rig r{};CHECK(Gather(memory.data(),world,r));
        if(enabled&&idle){const Vec face{-r.world_pose[7][8],-r.world_pose[7][9],-r.world_pose[7][10]};CHECK(face.z>.9999f);}
        W(0x46008,hero+4);CHECK(!StandingIdle(memory.data(),hero));
    }
    pc::shoulder=true;
    std::puts("PASS four unarmed idle clips face forward in shoulder mode; attack, wrong owner and disabled shoulder excluded");
}
void ChestResponse(){
    for(unsigned hz:{30u,60u,120u}){Setup();Rig original{};CHECK(Gather(memory.data(),world,original));float peak=0;
        for(unsigned frame=0;frame<hz*8;++frame){Restore(memory.data());Matrix root=original.local[0];root[13]=frame<hz*3?.04f*std::sin(float(frame)*9.f/hz):0.f;W(hero+0x14,root);Apply(memory.data(),world,1.f/hz);CHECK(state.applied);
            for(unsigned bone:{54u,55u}){Matrix m{};CHECK(Read(memory.data(),Node(bone)+0x14,m));const Vec p=Position(m),rest=Position(original.local[bone]);
                const float distance=std::sqrt(Dot(p-rest,p-rest));peak=std::max(peak,distance);CHECK(distance<.03501f);
                if(frame==hz*8-1)CHECK(distance<.0001f);}}
        CHECK(peak>.003f);CHECK(std::sqrt(Dot(state.springs[6].angle,state.springs[6].angle))<.0001f);}
    std::puts("PASS chest endpoints move >3mm in controlled bounce, <=35mm travel and settling at30/60/120Hz; rendered motion unverified");
}
void HipIsolation(){
    Setup();Rig original{};CHECK(Gather(memory.data(),world,original));
    for(Vec offset:{Vec{.014f,0,0},Vec{0,-.014f,0},Vec{0,0,.014f}}){auto r=original;HipOffset(r,offset);
        for(unsigned i=1;i<65;++i)r.world_pose[i]=Multiply(r.local[i],r.world_pose[nicki_rig::parents[i]]);
        CHECK(Dot(Position(r.world_pose[1])-Position(original.world_pose[1]),Position(r.world_pose[1])-Position(original.world_pose[1]))>.0001f);
        for(unsigned i=2;i<65;++i)for(unsigned j=0;j<16;++j)CHECK(std::abs(r.world_pose[i][j]-original.world_pose[i][j])<.000001f);
    }
    for(unsigned hz:{30u,60u,120u}){Setup();float peak=0;
        for(unsigned frame=0;frame<hz*4;++frame){Restore(memory.data());Matrix root=original.local[0];root[13]=.04f*std::sin(float(frame)*9.f/hz);W(hero+0x14,root);Apply(memory.data(),world,1.f/hz);
            const float d=std::sqrt(Dot(state.springs[6].angle,state.springs[6].angle));peak=std::max(peak,d);CHECK(d<=.01401f);}
        CHECK(peak>.003f);
    }
    std::puts("PASS hip skin response <=14mm; all63 descendant world transforms unchanged by isolated hip displacement,30/60/120Hz");
}
void HairCollision(){
    for(float turn:{-2.f,0.f,1.5f})for(float crouch:{0.f,.8f}){
        Rig r{};Matrix identity{};identity[0]=identity[5]=identity[10]=identity[15]=1;
        Matrix basis=Rotate(Rotate(identity,{crouch,0,0}),{0,turn,0});
        r.world_pose[1]=basis;r.world_pose[4]=basis;const Vec top=WorldVector({0,.5f,0},basis);
        r.world_pose[4][12]=top.x;r.world_pose[4][13]=top.y;r.world_pose[4][14]=top.z;
        r.world_pose[7]=basis;r.local[8]=Rotate(identity,{0,0,1.57079632679f});r.local[8][13]=.7f;r.local[8][14]=-.2f;
        r.local[8]=Rotate(r.local[8],{-0.6f,0,0});r.local[9]=identity;r.local[9][12]=-.3f;
        r.world_pose[8]=Multiply(r.local[8],basis);const auto before=r.local[8];CHECK(HairContact(r,8));CHECK(Valid(r.local[8]));
        CHECK(Position(before).x==Position(r.local[8]).x&&Position(before).y==Position(r.local[8]).y&&Position(before).z==Position(r.local[8]).z);
        const Vec pivot=Position(r.world_pose[8]),end=pivot+WorldVector(Position(r.local[9]),r.world_pose[8]);
        CHECK(std::abs(Dot(end-pivot,end-pivot)-.09f)<1e-6f);
        for(unsigned s=1;s<=32;++s){const Vec p=pivot+(end-pivot)*(float(s)/32);const Vec delta=p-Closest(p,Position(r.world_pose[1]),Position(r.world_pose[4]));CHECK(Dot(delta,delta)>.188f*.188f);}
    }
    std::puts("PASS torso contact under standing/crouched rotations; hair joint/segment length preserved, swept samples outside capsule");
}
int main(){Lifecycle();Springs();Recorded();UnarmedCrouch();UnarmedIdle();ChestResponse();HairCollision();HipIsolation();}

