#include "../src/game/ledge_contact.cpp"
#include <vector>
#include <cassert>
#include <cstdio>
std::vector<uint8_t> guest(0x400000);
namespace mem {bool IsCommitted(uint32_t p){return p>=0x1000&&p<guest.size();}}
template<class T>void Put(uint32_t p,T v){std::memcpy(guest.data()+p,&v,sizeof(v));}
void Position(uint32_t p,float x,float y,float z){Put(p,x);Put(p+4,y);Put(p+8,z);}
constexpr uint32_t hero=0x10000,body=0x11000,state=0x12000,edge=0x13000,physics=0x14000,world=0x15000,pose=0x16000,stack=0x17000,target=0x18000;
void Setup(){
    contact={};Put(0x2dafe8,world);Put(world+0x110,hero);Put(hero+0x134,1u);
    Put(hero+0x130,body);Put(body+0x30,6u);Put(body+0x4c,state);Put(state,0x28cef8u);
    Put(state+0x28,2u);Put(state+8,edge);Put(state+0x18,edge);Put(edge+0x24,0u);
    Put(edge,-39.8234024f);Put(edge+4,-6.1698632f);Put(edge+8,-43.2695999f);Put(edge+12,-6.1698632f);
    Put(hero+0x54,pose);Put(physics+4,hero);Put(stack,hero);Put(stack+4,target);
}
int main(){
    auto* base=guest.data();X86Context c{};c.ecx=physics;c.esp=stack;c.esi=state;
    for(float fps:{60.f,120.f,144.f,240.f,900.f,5000.f}){
        Setup();const float root=-.6f/fps;
        // Recorded failure: hand placement moves inward; collision pushes
        // outward and introduces a tangential offset larger than high-FPS root.
        Position(pose+0x30,-40.134922f,1.00354f,-6.325908f);
        const auto cpu=c;MinorityLedgeContactBegin(c,base);
        Position(pose+0x30,-40.1328735f,1.00354f,-6.4167638f);MinorityLedgeContactEnd(c,base);
        Position(target,-40.1328735f+root,1.01f,-6.3259f);
        MinorityLedgeContactTarget(c,base);float p[3];Read(base,target,p);
        assert(p[0]==-40.1328735f+root&&p[1]==1.01f&&std::abs(p[2]+6.4167638f)<.000002f);
        assert(std::memcmp(&cpu,&c,sizeof(c))==0);
        Position(target,-40.5f,1.2f,-6.5f);const auto before=guest;
        MinorityLedgeContactTarget(c,base);assert(guest==before); // Moving away remains native.
        for(unsigned guard=0;guard<5;++guard){
            const auto saved=guest;Position(target,-40.5f,1.2f,-6.3f);
            switch(guard){case 0:Put(state+0x28,3u);break;case 1:Put(body+0x30,15u);break;
            case 2:Put(hero+0x134,2u);break;case 3:Put(state+0x18,edge+4);break;case 4:Put(edge+0x24,hero);break;}
            const auto rejected=guest;MinorityLedgeContactTarget(c,base);assert(guest==rejected);guest=saved;
        }
        Put(body+0x30,0u);MinorityLedgeContactBegin(c,base);assert(!contact.resolved);
    }
    // Rotated edge: projection must not depend on a world-axis special case.
    Setup();Put(edge,0.f);Put(edge+4,0.f);Put(edge+8,3.f);Put(edge+12,4.f);
    Position(pose+0x30,-.08f,.5f,.06f);MinorityLedgeContactBegin(c,base);
    Position(pose+0x30,-.16f,.5f,.12f);MinorityLedgeContactEnd(c,base);
    Position(target,.52f,.7f,.86f);MinorityLedgeContactTarget(c,base);
    float rotated[3];Read(base,target,rotated);
    assert(std::abs(rotated[0]-.44f)<.000001f&&rotated[1]==.7f&&std::abs(rotated[2]-.92f)<.000001f);
    std::puts("PASS: contact-clearance projection 60..5000 FPS and rotated edge; tangent/height/CPU preserved; climb, drop, owner, corner and dynamic-edge guards");
}
