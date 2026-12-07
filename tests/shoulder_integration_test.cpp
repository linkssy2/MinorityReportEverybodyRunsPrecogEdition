#include "../src/game/camera.cpp"
#define MR_SHOULDER_INTEGRATION
#include "shoulder_movement_test.cpp"

pc::ShoulderLook look_sample{};
bool look_available = true;
namespace pc { bool ShoulderLookSnapshot(ShoulderLook& value) { value=look_sample; return look_available; } void FirearmReticle(uint64_t, uint64_t) {} }
namespace logx { void Write(Level, const char*, ...) {} }
X86_FUNC(sub_000AED20) { CHECK(false); }
X86_FUNC(sub_000B01F0) { CHECK(false); }

void SetupConnected() {
    Setup(); LoadNativeConstants(); orbit={}; restore={}; look_sample={1}; look_available=true;
    W(0x2df858,0x1000u);W(0x1000,3u);W(0x1010,0x2000u);W(0x2000,0x2896e4u);W(0x200c,3u);
    W(0x4040,0x5000u);W(0x5114,camera);W(hero+0x134,0x12345678u);W(camera+0x174,0x12345678u);
    W(camera+0x330,6u);W(camera+0x338,4u);W(camera+0x44,Vec3{.55f,1.5f,-2.6f});
    for(int i=0;i<4;++i)W(camera+0x3f4+i*12,Vec3{.55f,1.5f,-2.6f});
    W(0x7130,0xf000u);W(0xf034,0xf200u);W(0xf200,0x28cc8cu);
    W(0x7054,0x7014u);W(0x713c,0xf400u);
}
void Camera(float dt, bool collided=false) {
    auto c=Context();W(stack+0xc,camera);W(stack+0x10,Vec3{0,1.5f,-5});
    W(stack+0xbc,0.f);W(stack+0xb8,1.5f);W(stack+0xb4,0.f);W(stack+0x11c,dt);
    c.edi=0x7500;W(camera+0x3b8,Vec3{2,3,4});
    MinorityShoulderPosition(c,guest.data());CHECK(orbit.positioned);
    if(collided){Vec3 p=R<Vec3>(stack+0x10);p.x*=.2f;p.z*=.2f;W(stack+0x10,p);}
    const Vec3 target=R<Vec3>(camera+0x214),desired=Direction();
    const Vec3 candidate=R<Vec3>(stack+0x10);
    c.ecx=camera;Push(c,stack+0x10);MinorityShoulderPublish(c,guest.data());Push(c,0x438b3);sub_0003FD30(c,guest.data());
    CHECK(c.esp==stack && c.top==0);const auto corrected=R<Vec3>(camera+0x44);
    CHECK(Near(corrected.x,candidate.x)&&Near(corrected.y,candidate.y)&&Near(corrected.z,candidate.z));
    MinorityShoulderLook(c,guest.data());c.ecx=camera;Push(c,camera+0x214);Push(c,0x438c3);
    sub_0003DE00(c,guest.data());MinorityShoulderLookDone(c,guest.data());
    CHECK(c.esp==stack && c.top==0);
    const auto forward=R<Vec3>(camera+0x34);CHECK(Near(forward.x,desired.x)&&Near(forward.y,desired.y)&&Near(forward.z,desired.z));
    CHECK(std::memcmp(guest.data()+camera+0x44,&corrected,sizeof(corrected))==0);
    CHECK(std::memcmp(guest.data()+camera+0x214,&target,sizeof(target))==0);
}
int main() {
    for(int rate:{30,60}) {
        SetupConnected(); const float dt=1.f/rate;
        for(int frame=0;frame<rate*4;++frame) {
            ++look_sample.serial;look_sample.mouse_yaw=.6f/rate;look_sample.mouse_pitch=.02f/rate;
            look_sample.left_shoulder=((frame/rate)&1)!=0;
            const float expected=float(frame+1)*.6f/rate;
            auto move=Input(0,-127);
            CHECK(Near(move.x,std::sin(expected))&&Near(move.z,std::cos(expected)));
            for(int npc=0;npc<16;++npc) {
                auto c=Context();c.ebp=0x7000;c.esi=0xf200;W(stack+0x30,0xf000u);W(stack+0x34,dt);
                const auto before=guest;
                MinorityShoulderLocomotionFacing(c,guest.data());
                CHECK(guest==before && orbit.hero==hero && Near(orbit.yaw,expected));
            }
            W(0xd100,move);Directions(dt);Animation(dt);Turn(dt);
            const auto facing=R<MoveVector>(hero+0x34);
            CHECK(Near(facing.x,std::sin(expected),.001f)&&Near(facing.z,std::cos(expected),.001f));
            Camera(dt,frame>=rate*2);
            CHECK(Near(orbit.yaw,expected)); // same mouse sample was not applied again by camera
            float x=0,z=0;CHECK(MinorityShoulderHeading(guest.data(),hero,x,z));CHECK(Near(x,move.x)&&Near(z,move.z));
        }
        CHECK(std::hypot(R<Vec3>(camera+0x44).x,R<Vec3>(camera+0x44).z)<.7f);
    }
    // Held Run must survive camera motion faster than the actor can turn and every key direction.
    for(int rate:{30,60}) {
        SetupConnected(); W(state+8,0x2000u); look_sample.run_held=true;
        const float dt=1.f/rate;
        constexpr std::array<std::array<float,2>,8> keys={{{0,-127},{127,0},{0,127},{-127,0},
            {127,-127},{-127,127},{127,127},{-127,-127}}};
        for(int frame=0;frame<rate*4;++frame) {
            ++look_sample.serial; look_sample.mouse_yaw=12.f/rate;
            look_sample.left_shoulder=((frame/7)&1)!=0;
            const auto key=keys[(frame/5)%keys.size()];
            const auto move=Input(key[0],key[1]); W(0xd100,move);
            const auto before=R<MoveVector>(hero+0x34);
            Directions(dt); CHECK(forward_run.run);
            const auto requested=R<MoveVector>(state+0x3c);
            const float length=std::hypot(move.x,move.z);
            CHECK(Near(requested.x,move.x/length)&&Near(requested.z,move.z/length));
            Animation(dt); Turn(dt);
            const auto after=R<MoveVector>(hero+0x34);
            const float turn=std::abs(std::atan2(before.z*after.x-before.x*after.z,
                                               before.x*after.x+before.z*after.z));
            CHECK(turn<=7*dt+.001f); Camera(dt);
        }
        look_sample.run_held=false; ++look_sample.serial; look_sample.mouse_yaw=0;
        W(0xd100,Input(0,-127)); Directions(dt); CHECK(!forward_run.run);
        std::printf("PASS: camera-steered Run at%dHz remains active across shoulder swaps, fast orbit/all eight key directions; release restores combat movement\n",rate);
    }
    SetupConnected();look_sample.mouse_yaw=1.5f;
    auto backward=Input(0,127);W(0xd100,backward);Directions();Animation();Turn();
    CHECK(Near(std::atan2(R<MoveVector>(hero+0x34).x,R<MoveVector>(hero+0x34).z),7.f/60));
    Camera(1.f/60);CHECK(Near(orbit.yaw,1.5f)); // body catch-up never drags camera
    SetupConnected();look_sample.mouse_yaw=3.14159265359f;
    Camera(1.f/60);CHECK(Near(R<Vec3>(camera+0x44).z,2.6f)); // 180-degree orbit never averages through the hero
    ++look_sample.serial;look_sample.mouse_yaw=-3.14159265359f;
    Camera(1.f/60,true);CHECK(Near(R<Vec3>(camera+0x44).z,-.52f)); // native wall correction wins immediately
    SetupConnected();look_sample.mouse_yaw=3.14159265359f;
    auto omitted=Context();W(stack+0xc,camera);W(stack+0x10,Vec3{0,1.5f,-5});
    W(stack+0xbc,0.f);W(stack+0xb8,1.5f);W(stack+0xb4,0.f);W(stack+0x11c,1.f/60);
    MinorityShoulderPosition(omitted,guest.data());omitted.ecx=camera;
    Push(omitted,stack+0x10);Push(omitted,0x438b3);sub_0003FD30(omitted,guest.data());
    CHECK(Near(R<Vec3>(camera+0x44).z,-1.3f)); // omitted publication hook exposes opposite-side orbit lag
    CHECK(!orbit.published);
    ++look_sample.epoch;++look_sample.serial;look_sample.mouse_yaw=0;
    W(camera+0x34,Vec3{-1,0,0});auto forward=Input(0,-127);
    CHECK(Near(forward.x,-1)&&Near(forward.z,0)); // focus/menu re-entry seeds current rendered view
    enabled=false;CHECK(!MinorityShoulderHeading(guest.data(),hero,heading_x,heading_z));
    enabled=true;++look_sample.serial;W(camera+0x34,Vec3{1,0,0});forward=Input(0,-127);
    CHECK(Near(forward.x,1)&&Near(forward.z,0));
    std::puts("PASS: actual combined camera and movement hooks with native input transform, directions, animation-angle query, actor quaternion turn, camera smoothing/look-at; raw yaw consumed once, movement/view agree at30/60, bounded body catch-up, collision position retained, targeting continuity and epoch/toggle re-entry.");
    std::puts("LIMIT: world wall query and animation asset resolver remain controlled boundaries; physical input and visible feel need live acceptance.");
}
