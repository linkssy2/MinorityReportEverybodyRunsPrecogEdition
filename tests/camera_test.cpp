#define Owner CameraFixtureOwner
#include "../src/game/camera.cpp"
#undef Owner
#include "../src/game/shoulder_lock.cpp"
#define Read FovRead
#define Field FovField
#include "../src/game/fov.cpp"
#undef Field
#undef Read
#include "cpu/x86_ops.h"
#include <array>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <thread>
#include <vector>

#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "line %d: %s\n", __LINE__, #x); std::exit(90); } } while (0)
std::vector<uint8_t> guest(0x400000);
thread_local uint32_t denied_page = UINT32_MAX;
thread_local unsigned page_checks = 0;
thread_local pc::ShoulderLook sample{};
thread_local bool input_available = true;
thread_local unsigned input_snapshots = 0;
std::atomic<bool> enabled = true;
std::atomic<unsigned> log_rows = 0;
unsigned reticle_rows = 0;
float fov_scale = 1.f;
namespace mem {
bool IsCommitted(uint32_t address) {
    ++page_checks;
    return address >= 0x1000 && address < 0x400000 && address != denied_page;
}
}
namespace pc {
bool ShoulderCameraEnabled() { return enabled.load(); }
bool ShoulderLookSnapshot(ShoulderLook& value) { ++input_snapshots; value = sample; return input_available; }
bool LockOnSnapshot(uint64_t&, uint64_t&) { CHECK(false); return false; }
void FirearmReticle(uint64_t serial, uint64_t epoch) { CHECK(serial == sample.serial && epoch == sample.epoch); ++reticle_rows; }
float GameplayFovScale() { return fov_scale; }
}
namespace logx { void Write(Level, const char*, ...) { ++log_rows; } }
bool MinorityShoulderLockVisible(X86Context&, uint8_t*, uint32_t, uint32_t) { CHECK(false); return false; }
void x86_icall(X86Context&, uint8_t*, uint32_t) { CHECK(false); }
template<class T> void W(uint32_t address, T value) { std::memcpy(guest.data() + address, &value, sizeof(value)); }
template<class T> T R(uint32_t address) { T value; std::memcpy(&value, guest.data() + address, sizeof(value)); return value; }
bool Near(float a, float b, float epsilon = .00001f) { return std::abs(a - b) < epsilon; }
bool Near(Vec3 a, Vec3 b) { return Near(a.x,b.x) && Near(a.y,b.y) && Near(a.z,b.z); }

#include "../analysis/camera_native_fixture.inc"
X86_FUNC(sub_0001D730) { CHECK(false); }
X86_FUNC(sub_000AED20) { CHECK(false); }
X86_FUNC(sub_000B01F0) { CHECK(false); }

void Setup() {
    std::fill(guest.begin(), guest.end(), 0); denied_page = UINT32_MAX; page_checks = 0;
    enabled = true; restore = {}; orbit = {}; shoulder_selected_offset=kShoulder; sample = {1}; input_available = true; input_snapshots = 0;
    reticle_rows = 0; fov_scale = 1.f;
    W(0x2df858, 0x1000u); W(0x1000, 3u); W(0x1010, 0x2000u);
    W(0x2000, 0x2896e4u); W(0x200c, 3u);
    W(0x800c, 0x3000u); W(0x3000, 0x286f10u); W(0x2dbd1c, 0x3000u);
    W(0x2dbc08, 0x4000u); W(0x4050, 0x3000u); W(0x4040, 0x5000u);
    W(0x2dafe8, 0x5000u); W(0x5114, 0x3000u); W(0x5110, 0x6000u);
    W(0x6134, 0x12345678u); W(0x3174, 0x12345678u);
    W(0x3330, 6u); W(0x3338, 4u);
    W(0x3054, 0x3014u); W(0x3014, 1.f); W(0x3028, 1.f); W(0x3040, 0.f); W(0x3050, 1.f);
    W(0x3034, Vec3{0,0,1}); W(0x3044, Vec3{0,1.5f,-5});
    W(0x8010, Vec3{0,2,-5}); W(0x3214, Vec3{0,1.5f,0});
    W(0x80bc, 0.f); W(0x80b8, 1.5f); W(0x80b4, 0.f); W(0x8050, .3f); W(0x811c, 1.f/60);
}
X86Context Context() {
    X86Context ctx; std::memset(&ctx, 0x5a, sizeof(ctx)); ctx.esp = 0x8000; ctx.edi = 0;
    return ctx;
}
void Preserved(X86Context& ctx, void (*hook)(X86Context&, uint8_t*)) {
    std::array<uint8_t, sizeof(ctx)> before{}; std::memcpy(before.data(), &ctx, sizeof(ctx));
    hook(ctx, guest.data());
    CHECK(std::memcmp(before.data(), &ctx, sizeof(ctx)) == 0);
}
void PublishStage(X86Context& ctx) {
    ctx.ecx = 0x3000; ctx.esp -= 4; W(ctx.esp, 0x8010u);
    Preserved(ctx, MinorityShoulderPublish); ctx.esp += 4;
}
void Unchanged() {
    auto ctx = Context(); const auto before = guest;
    Preserved(ctx, MinorityShoulderPosition); Preserved(ctx, MinorityShoulderLook);
    Preserved(ctx, MinorityShoulderLookDone); CHECK(guest == before);
}
void Position() {
    auto ctx = Context(); const auto before = guest;
    Preserved(ctx, MinorityShoulderPosition);
    const auto after = R<Vec3>(0x8010);
    CHECK(Near(after, Vec3{.55f,2.25f,-2.6f}));
    auto expected = before; std::memcpy(expected.data() + 0x8010, &after, sizeof(after));
    const float center = R<float>(0x80b8), height = R<float>(0x8050);
    CHECK(Near(center,2.25f)&&Near(height,1.05f));
    std::memcpy(expected.data() + 0x80b8, &center, sizeof(center));
    std::memcpy(expected.data() + 0x8050, &height, sizeof(height));
    CHECK(guest == expected);
    const auto once = guest;
    for (int i = 0; i < 1000; ++i) Preserved(ctx, MinorityShoulderPosition);
    CHECK(guest == once);
}
void Publisher() {
    Setup();auto ctx=Context();Preserved(ctx,MinorityShoulderPosition);
    ctx.ecx=0x3000;ctx.esp-=4;W(ctx.esp,0x8010u);
    auto expected=guest;const Vec3 candidate=R<Vec3>(0x8010);
    for(int i=0;i<4;++i)std::memcpy(expected.data()+0x33f4+i*12,&candidate,sizeof(candidate));
    Preserved(ctx,MinorityShoulderPublish);CHECK(guest==expected && orbit.published);
    for(int exclusion=0;exclusion<6;++exclusion) {
        Setup();ctx=Context();MinorityShoulderPosition(ctx,guest.data());ctx.ecx=0x3000;ctx.esp-=4;W(ctx.esp,0x8010u);
        if(exclusion==0)enabled=false;
        if(exclusion==1)ctx.ecx=0x4000;
        if(exclusion==2)ctx.esp-=4;
        if(exclusion==3)W(ctx.esp,0x8020u);
        if(exclusion==4)W(0x3174,0u);
        if(exclusion==5)W(0x8010,std::numeric_limits<float>::quiet_NaN());
        const auto before=guest;Preserved(ctx,MinorityShoulderPublish);CHECK(guest==before && !orbit.published);
    }
}
void Look() {
    auto ctx = Context(); Preserved(ctx, MinorityShoulderPosition); PublishStage(ctx); const auto before = guest;
    ctx.edi = 0x7500; W(0x33b8, Vec3{20,30,40});
    const auto targeted = guest;
    Preserved(ctx, MinorityShoulderLook);
    CHECK(Near(R<Vec3>(0x3214), Vec3{0,1.5f,-2.4f}));
    auto expected = targeted; const Vec3 framed = R<Vec3>(0x3214);
    std::memcpy(expected.data() + 0x3214, &framed, sizeof(framed)); CHECK(guest == expected);
    Preserved(ctx, MinorityShoulderLook); CHECK(guest == expected);
    enabled = false; Preserved(ctx, MinorityShoulderLookDone); CHECK(guest == targeted);
    enabled = true;
    for (int i = 0; i < 1000; ++i) {
        Preserved(ctx, MinorityShoulderPosition); PublishStage(ctx);
        Preserved(ctx, MinorityShoulderLook); Preserved(ctx, MinorityShoulderLookDone);
    }
    CHECK(guest == targeted);
    Preserved(ctx, MinorityShoulderPosition); PublishStage(ctx); Preserved(ctx, MinorityShoulderLook); ctx.esp += 0x100;
    Preserved(ctx, MinorityShoulderLookDone); CHECK(restore.base != nullptr);
    ctx.esp -= 0x100; Preserved(ctx, MinorityShoulderLookDone); CHECK(restore.base == nullptr);
}
void Input() {
    Setup(); auto ctx = Context(); sample.mouse_yaw = .5f; sample.mouse_pitch = .25f;
    float x = 0, z = 0; const auto before = guest;
    CHECK(MinorityShoulderHeading(guest.data(), 0x6000, x, z)); CHECK(guest == before);
    CHECK(Near(x, std::sin(.5f)) && Near(z, std::cos(.5f)));
    for (int i=0;i<100;++i) {
        CHECK(MinorityShoulderHeading(guest.data(), 0x6000, x, z));
        Preserved(ctx, MinorityShoulderPosition);
        CHECK(Near(orbit.yaw,.5f) && Near(orbit.pitch,.25f));
    }
    W(0x3034, Vec3{-1,0,0}); W(0x3214, Vec3{100,100,100}); ctx.edi = 0x7500;
    Preserved(ctx, MinorityShoulderPosition); CHECK(Near(orbit.yaw,.5f)); // actor/target/rendered-view changes do not drive owned yaw
    ++sample.serial; sample.mouse_yaw = -.8f; sample.mouse_pitch = 3.f;
    Preserved(ctx, MinorityShoulderPosition); CHECK(Near(orbit.yaw,-.3f) && Near(orbit.pitch,kPitchLimit));
    ++sample.serial; sample.mouse_yaw = 0; sample.mouse_pitch = -3.f;
    Preserved(ctx, MinorityShoulderPosition); CHECK(Near(orbit.pitch,-kPitchLimit));
    input_available = false; sample.mouse_yaw = 2; sample.stick_x = 1;
    Preserved(ctx, MinorityShoulderPosition); CHECK(Near(orbit.yaw,-.3f));
    input_available = true; sample = {20,1}; W(0x3034,Vec3{1,0,0});
    Preserved(ctx, MinorityShoulderPosition); CHECK(Near(orbit.yaw,1.57079632679f)); // camera handoff reseeds
    sample.serial += 5; W(0x3034, Vec3{-1,0,0});
    Preserved(ctx, MinorityShoulderPosition); CHECK(Near(orbit.yaw,-1.57079632679f)); // absent chase updates reseed after scripted ownership
    CHECK(!MinorityShoulderHeading(guest.data(),0x6500,x,z));
    float results[2]{};
    for (int rate : {30,60}) {
        Setup(); ctx=Context(); sample.stick_x=.5f; sample.stick_y=.1f; W(0x811c,1.f/rate);
        for(int frame=0;frame<rate;++frame) { ++sample.serial; Preserved(ctx,MinorityShoulderPosition); }
        results[rate==60]=orbit.yaw; CHECK(Near(orbit.pitch,.2f));
    }
    CHECK(Near(results[0],1.4f) && Near(results[0],results[1]));
    // Fast mouse turns are displacement-based and do not saturate to a stick rate.
    Setup(); sample.mouse_yaw=2.f; Preserved(ctx,MinorityShoulderPosition); CHECK(Near(orbit.yaw,2.f));
}
void NativeLook() {
    Setup(); LoadNativeConstants();
    for (int i=0;i<4;++i) W(0x33f4+i*12,Vec3{0,1.5f,-5});
    const Vec3 original=R<Vec3>(0x3214);
    for (int frame=0;frame<120;++frame) {
        X86Context ctx{}; ctx.esp=0x8000; ctx.fcw=0x37f;
        ++sample.serial; sample.mouse_yaw=.01f; sample.mouse_pitch=(frame<60?.002f:-.002f);
        sample.left_shoulder=frame>=15 && frame<70;
        ctx.edi=frame%2?0x7500:0; W(0x33b8,Vec3{float(frame),float(-frame),1});
        MinorityShoulderPosition(ctx,guest.data());
        const Vec3 desired=Direction();
        // Controlled collision response: original publication must retain this correction.
        Vec3 candidate=R<Vec3>(0x8010);
        if(frame>=60) { candidate.x*=.2f; candidate.z*=.2f; W(0x8010,candidate); }
        ctx.ecx=0x3000; ctx.esp-=4; W(ctx.esp,0x8010u);
        Preserved(ctx,MinorityShoulderPublish);
        ctx.esp-=4; W(ctx.esp,0x438b3u);
        sub_0003FD30(ctx,guest.data()); CHECK(ctx.esp==0x8000 && ctx.top==0);
        const Vec3 position=R<Vec3>(0x3044);
        CHECK(Near(position,candidate));
        if(frame>=64) CHECK(std::hypot(position.x,position.z)<.7f);
        MinorityShoulderLook(ctx,guest.data());
        ctx.ecx=0x3000; ctx.esp-=4; W(ctx.esp,0x3214u); ctx.esp-=4; W(ctx.esp,0x438c3u);
        sub_0003DE00(ctx,guest.data()); CHECK(ctx.esp==0x8000 && ctx.top==0);
        MinorityShoulderLookDone(ctx,guest.data());
        CHECK(Near(R<Vec3>(0x3034),desired)); CHECK(Near(R<Vec3>(0x3044),position));
        CHECK(std::memcmp(guest.data()+0x3214,&original,sizeof(original))==0);
        CHECK(R<uint32_t>(0x2df818)==0);
    }
    X86Context ctx{};ctx.esp=0x8000;
    MinorityShoulderPosition(ctx,guest.data());PublishStage(ctx);
    MinorityShoulderLook(ctx,guest.data());CHECK(!Near(R<Vec3>(0x3214),original)); // omitted restore fails
    MinorityShoulderLookDone(ctx,guest.data());
    MinorityShoulderPosition(ctx,guest.data()); const auto before=guest;
    MinorityShoulderLook(ctx,guest.data());CHECK(guest==before); // omitted publisher cannot publish a stale view
}
void ShoulderSwap() {
    // Both steady sides mirror the lateral offset without changing aim.
    for(bool left:{false,true}) {
        Setup();sample.left_shoulder=left;auto ctx=Context();Preserved(ctx,MinorityShoulderPosition);
        CHECK(Near(R<Vec3>(0x8010),Vec3{left?-.55f:.55f,2.25f,-2.6f}));
        CHECK(Near(orbit.yaw,0)&&Near(orbit.pitch,0));
    }
    for(int rate:{30,60}) {
        Setup();auto ctx=Context();Preserved(ctx,MinorityShoulderPosition);
        W(0x811c,1.f/rate);sample.left_shoulder=true;
        float previous=kShoulder;
        for(int i=1;i<=rate/5;++i) {
            ++sample.serial;float x=0,z=0;const float unchanged=orbit.shoulder;
            for(int repeat=0;repeat<8;++repeat)CHECK(MinorityShoulderHeading(guest.data(),0x6000,x,z));
            CHECK(Near(orbit.shoulder,unchanged)&&Near(x,0)&&Near(z,1));
            Preserved(ctx,MinorityShoulderPosition);
            CHECK(orbit.shoulder<=previous&&orbit.shoulder>=-kShoulder);
            CHECK(Near(R<Vec3>(0x8010),Vec3{orbit.shoulder,2.25f,-2.6f}));
            if(i==rate/10)CHECK(Near(orbit.shoulder,0));
            previous=orbit.shoulder;
        }
        CHECK(Near(orbit.shoulder,-kShoulder));
    }
    Setup();auto ctx=Context();Preserved(ctx,MinorityShoulderPosition);sample.left_shoulder=true;
    for(float dt:{.01f,.04f,.025f,.025f,.1f}) {W(0x811c,dt);++sample.serial;Preserved(ctx,MinorityShoulderPosition);}
    CHECK(Near(orbit.shoulder,-kShoulder));
    // Reversing midway starts at the current interpolated position, without a jump.
    Setup();ctx=Context();Preserved(ctx,MinorityShoulderPosition);sample.left_shoulder=true;
    W(0x811c,.05f);++sample.serial;Preserved(ctx,MinorityShoulderPosition);
    const float middle=orbit.shoulder;sample.left_shoulder=false;++sample.serial;
    float x=0,z=0;CHECK(MinorityShoulderHeading(guest.data(),0x6000,x,z));CHECK(Near(orbit.shoulder,middle));
    for(int i=0;i<4;++i){Preserved(ctx,MinorityShoulderPosition);CHECK(orbit.shoulder>=middle&&orbit.shoulder<=kShoulder);}
    CHECK(Near(orbit.shoulder,kShoulder));
    // Input loss holds the chosen side; fresh epochs and menu/camera reentry seed it.
    sample.left_shoulder=true;++sample.serial;Preserved(ctx,MinorityShoulderPosition);
    input_available=false;sample.left_shoulder=false;Preserved(ctx,MinorityShoulderPosition);CHECK(orbit.shoulder_target==-kShoulder);
    W(0x200c,1u);Unchanged();W(0x200c,3u);Preserved(ctx,MinorityShoulderPosition);CHECK(Near(orbit.shoulder,-kShoulder));
    input_available=true;sample.left_shoulder=true;++sample.serial;++sample.epoch;
    Preserved(ctx,MinorityShoulderPosition);CHECK(Near(orbit.shoulder,-kShoulder));
    enabled=false;Unchanged();enabled=true;Preserved(ctx,MinorityShoulderPosition);CHECK(Near(orbit.shoulder,-kShoulder));
    W(0x2dafe8,0x7000u);W(0x4040,0x7000u);W(0x7110,0x6000u);W(0x7114,0x3000u);
    Preserved(ctx,MinorityShoulderPosition);CHECK(Near(orbit.shoulder,-kShoulder));
}
void ViewSnapshot() {
    Setup();sample.mouse_yaw=.7f;sample.mouse_pitch=.3f;
    float px=0,py=0,pz=0,dx=0,dy=0,dz=0,x=0,z=0;
    CHECK(MinorityShoulderView(guest.data(),0x6000,px,py,pz,dx,dy,dz));
    CHECK(Near(Vec3{px,py,pz},R<Vec3>(0x3044)));
    CHECK(Near(Vec3{dx,dy,dz},Vec3{std::sin(.7f)*std::cos(.3f),std::sin(.3f),std::cos(.7f)*std::cos(.3f)}));
    CHECK(MinorityShoulderHeading(guest.data(),0x6000,x,z));CHECK(Near(x,std::sin(.7f)));
    CHECK(!MinorityShoulderView(guest.data(),0x6500,px,py,pz,dx,dy,dz));
    CHECK(MinorityShoulderHeading(guest.data(),0x6000,x,z));CHECK(Near(x,std::sin(.7f)));
    W(0x3338,8u);CHECK(!MinorityShoulderView(guest.data(),0x6000,px,py,pz,dx,dy,dz));
}
void GameplayOwner() {
    for(int exclusion=0;exclusion<7;++exclusion) {
        Setup();uint32_t hero=0x6000;
        orbit.yaw=.9f;orbit.pitch=-.2f;orbit.serial=17;orbit.epoch=8;orbit.positioned=true;
        shoulder_selected_offset=-kShoulder;sample={18,8,.5f,.3f};
        if(exclusion==1)hero=0x6500;
        if(exclusion==2)hero=0;
        if(exclusion==3)enabled=false;
        if(exclusion==4)W(0x200c,5u);
        if(exclusion==5)W(0x3338,8u);
        if(exclusion==6)W(0x2dbe84,.1f);
        const auto before=guest;
        std::array<uint8_t,sizeof(orbit)> saved_orbit{};std::memcpy(saved_orbit.data(),&orbit,sizeof(orbit));
        CHECK(MinorityShoulderGameplayOwner(guest.data(),hero)==(exclusion==0));
        CHECK(guest==before && !std::memcmp(saved_orbit.data(),&orbit,sizeof(orbit)));
        CHECK(input_snapshots==0 && shoulder_selected_offset==-kShoulder);
    }
    std::puts("PASS: read-only shoulder gameplay owner accepts local hero, rejects NPC/cinematic/off, preserves orbit/guest and never samples mouse input");
}
void GrabHeadingOwner() {
    for (bool camera_first : {false, true}) {
        Setup();
        constexpr uint32_t hero = 0x6000, controller = 0xc000, body = 0xd000, registry = 0xa000, handle = 0x12345678;
        const uint32_t slot = ((handle >> 3) & 0x3ff) * 8;
        W(0x2db9f8, registry); W(registry + 0xa0 + slot, hero); W(registry + 0xa4 + slot, handle >> 13);
        W(hero + 0x13c, controller); W(hero + 0x130, body); W(hero + 0x54, hero + 0x14);
        shoulder_lock::owner = {guest.data(), 0x5000, hero, controller, handle, 0x2008, 7, 19, true, true};
        const auto lock_before = shoulder_lock::owner;
        sample.epoch = 7; sample.mouse_yaw = .5f; sample.mouse_pitch = .25f;
        auto ctx = Context();
        if (camera_first) Preserved(ctx, MinorityShoulderPosition);
        for (int publication = 0; publication < 2; ++publication) {
            float x = 0, z = 0;
            for (int repeat = 0; repeat < 16; ++repeat) {
                const auto before = guest;
                shoulder_lock::Owner current{};
                CHECK(shoulder_lock::OwnerFields(guest.data(), hero, controller, current, x, z));
                CHECK(Near(orbit.yaw, .5f + publication * .2f) && Near(orbit.pitch, .25f + publication * .1f));
                CHECK(Near(x, std::sin(orbit.yaw)) && Near(z, std::cos(orbit.yaw)));
                CHECK(guest == before && !std::memcmp(&lock_before, &shoulder_lock::owner, sizeof(lock_before)));
                CHECK(MinorityShoulderHeading(guest.data(), hero, x, z));
            }
            Preserved(ctx, MinorityShoulderPosition);
            CHECK(Near(orbit.yaw, .5f + publication * .2f) && Near(orbit.pitch, .25f + publication * .1f));
            CHECK(!std::memcmp(&lock_before, &shoulder_lock::owner, sizeof(lock_before)));
            ++sample.serial; sample.mouse_yaw = .2f; sample.mouse_pitch = .1f;
        }
    }
    shoulder_lock::owner = {};
    std::puts("PASS: actual grab OwnerFields and camera Prepare consume each mouse serial once in either call order; repeated queries preserve lock press/target/acquire and guest state");
}
void ArmedAim() {
    for (float dt : {1.f/30, 1.f/60}) {
        Setup(); W(0x613c, 0x6500u); W(0x6504, 0x40000u); W(0x811c, dt);
        sample.aim_held = true;
        auto ctx = Context();
        float previous = 1.f;
        for (unsigned frame = 0; frame < unsigned(std::round(1.f/dt)); ++frame) {
            ++sample.serial;
            Preserved(ctx, MinorityShoulderPosition);
            CHECK(MinorityShoulderAimScale(guest.data(), 0x3000) == 1.f); // Not yet wall-tested.
            const auto position = R<Vec3>(0x8010);
            CHECK(position.z >= -kRadius && position.z <= -kAimRadius);
            PublishStage(ctx);
            const float aim = MinorityShoulderAimScale(guest.data(), 0x3000);
            CHECK(aim <= previous && aim >= .65f); previous = aim;
            X86Context lens = ctx; lens.esp = 0x9000; W(0x9010, 0x3000u);
            W(0x33f0, 1.2f); W(0x4030, 1.2f);
            Preserved(lens, MinorityGameplayFov);
            CHECK(Near(R<float>(0x4030), float(2*std::atan(std::tan(.6)*aim))));
            Preserved(ctx, MinorityShoulderLook); Preserved(ctx, MinorityShoulderLookDone);
        }
        CHECK(Near(orbit.aim,1) && Near(previous,.65f));
        CHECK(reticle_rows == unsigned(std::round(1.f/dt))); // No firing/aim-command hook needed.
        W(0x6134,0x12345679u); W(0x3174,0x12345679u);
        CHECK(MinorityShoulderAimScale(guest.data(),0x3000)==1.f);
        W(0x6134,0x12345678u); W(0x3174,0x12345678u);
        for (float width : {.8f, 1.f, 1.25f}) {
            fov_scale=width; X86Context lens=ctx; lens.esp=0x9000;
            W(0x9010,0x3000u); W(0x33f0,1.2f); W(0x4030,1.2f);
            Preserved(lens,MinorityGameplayFov);
            CHECK(Near(R<float>(0x4030),float(2*std::atan(std::tan(.6)*width*.65))));
            const auto once=guest; Preserved(lens,MinorityGameplayFov); CHECK(guest==once);
            CHECK(R<float>(0x33f0)==1.2f);
        }
        fov_scale=1.f;
        sample.mouse_yaw = .4f; sample.mouse_pitch = .2f; ++sample.serial;
        const float yaw = orbit.yaw, pitch = orbit.pitch;
        float x=0,z=0;
        CHECK(MinorityShoulderHeading(guest.data(),0x6000,x,z));
        CHECK(Near(orbit.yaw-yaw,.4f*.65f) && Near(orbit.pitch-pitch,.2f*.65f));
        CHECK(MinorityShoulderHeading(guest.data(),0x6000,x,z));
        CHECK(Near(orbit.yaw-yaw,.4f*.65f)); // Repeated readers do not consume twice.
        sample.mouse_yaw = sample.mouse_pitch = 0; sample.aim_held = false;
        for (unsigned frame=0; frame<unsigned(std::round(1.f/dt)); ++frame) {
            ++sample.serial; Preserved(ctx,MinorityShoulderPosition); PublishStage(ctx);
        }
        CHECK(orbit.aim == 0 && MinorityShoulderAimScale(guest.data(),0x3000) == 1);
        sample.aim_held = true; W(0x6504,0u);
        const unsigned count = reticle_rows;
        ++sample.serial; Preserved(ctx,MinorityShoulderPosition); PublishStage(ctx);
        CHECK(orbit.aim == 0 && reticle_rows == count); // Unarmed RMB stays block.
        W(0x6504,0x40000u); ++sample.serial; Preserved(ctx,MinorityShoulderPosition); PublishStage(ctx);
        CHECK(orbit.aim > 0);
        input_available = false; Preserved(ctx,MinorityShoulderPosition); PublishStage(ctx);
        CHECK(MinorityShoulderAimScale(guest.data(),0x3000) == 1);
        input_available = true; ++sample.epoch; sample.aim_held = false;
        Preserved(ctx,MinorityShoulderPosition); PublishStage(ctx);
        CHECK(orbit.aim == 0);
        CHECK(MinorityShoulderAimScale(guest.data(),0x7000) == 1);
        enabled = false; CHECK(MinorityShoulderAimScale(guest.data(),0x3000) == 1);
    }
    std::puts("PASS armed idle reticle, 30/60 Hz aim zoom and return, actual FOV composition, mouse scaling/once-only consumption, native collision publication and unarmed/focus/owner gates");
}
#include "camera_height_cases.inc"
void ObstructionRecovery() {
    float result30=0;
    for(bool sweep:{false,true})for(int hz:{30,60,120}) {
        Setup();LoadNativeConstants();height_fixture::omission=0;
        auto frame=[&](bool wall) {
            ++sample.serial;
            W(0x80bc,R<float>(0x80bc)+.001f); // Recovery while the hero is moving.
            W(0x811c,1.f/hz);W(0x80b8,.3f);W(0x8050,.3f);
            W(0x8030,sweep?0.f:1.f);W(0x8034,sweep?1.f:0.f);
            height_fixture::geometry=wall?height_fixture::Geometry::Wall:height_fixture::Geometry::Clear;
            X86Context ctx{};ctx.esp=0x8000;ctx.fcw=0x37f;
            NativeHeightCollision(ctx,guest.data());
            const auto corrected=R<Vec3>(0x8010);
            PublishStage(ctx);
            CHECK(Near(R<Vec3>(0x8010),corrected)); // No interpolation after wall test.
            for(int i=0;i<4;++i)CHECK(Near(R<Vec3>(0x33f4+i*12),corrected));
            if(wall)CHECK(corrected.z>=-1.00001f);
            return orbit.collision_distance;
        };
        frame(false);const float blocked=frame(true);
        CHECK(blocked<1.2f);
        const float tight=frame(false);CHECK(orbit.close_camera && tight<.9f);
        W(0x80bc,R<float>(0x80bc)+1.f); // Leave the corner to release the close-camera safeguard.
        float previous=tight;
        for(int i=0;i<hz/2;++i) {
            const float current=frame(false);
            CHECK(current>=previous && current-previous<.27f);
            previous=current;
        }
        if(hz==30)result30=previous;else CHECK(Near(previous,result30,.0001f));
        CHECK(previous>2.4f && previous<2.67f);
        // Alternating edge contacts cannot repeatedly pop out to full distance.
        for(int i=0;i<20;++i){const float close=frame(true);CHECK(frame(false)-close<.23f);}
        // Turn follows current yaw immediately, even while distance recovers.
        sample.mouse_yaw=1.f;frame(false);sample.mouse_yaw=0;
        auto p=R<Vec3>(0x8010);p.x-=R<float>(0x80bc);
        const Vec3 expected{-.0f-std::sin(1.f)*2.6f+std::cos(1.f)*.55f,0,
            -std::cos(1.f)*2.6f-std::sin(1.f)*.55f};
        CHECK(std::abs(p.x*expected.z-p.z*expected.x)<.0001f);
        ++sample.epoch;frame(false);CHECK(Near(orbit.collision_distance,std::hypot(2.6f,.55f)));
    }
    std::puts("PASS obstruction recovery: both original collision-call routes, immediate wall correction, gradual release, 30/60/120 Hz parity, repeated edge contacts, immediate turns and epoch reset; controlled geometry.");
}
void CornerTransition() {
    for(unsigned fallback=0;fallback<6;++fallback) {
        Setup();LoadNativeConstants();auto ctx=Context();
        Preserved(ctx,MinorityShoulderPosition);
        const Vec3 corrected{.2f,1.9f,-.4f};W(0x8010,corrected);
        if(fallback==1)enabled=false;
        if(fallback==2)orbit.positioned=false;
        if(fallback==3)W(0x3338,8u);
        if(fallback==4)orbit.stack+=4;
        if(fallback==5)W(0x3174,0u);
        ctx.eax=2;const auto sp=ctx.esp;
        NativeCollisionTransition(ctx,guest.data());
        CHECK(ctx.esp==sp && Near(R<Vec3>(0x8010),corrected));
        CHECK(R<uint32_t>(0x322c)==(fallback?2u:0u));
        if(!fallback) {
            PublishStage(ctx);CHECK(orbit.published);
            Preserved(ctx,MinorityShoulderLook);CHECK(restore.base==guest.data());
            Preserved(ctx,MinorityShoulderLookDone);
        }
    }
    // Repeated corner results retain yaw/pitch and do not hand control back.
    Setup();LoadNativeConstants();auto ctx=Context();
    for(int i=0;i<120;++i){
        ++sample.serial;Preserved(ctx,MinorityShoulderPosition);
        ctx.eax=i%2?2:0;NativeCollisionTransition(ctx,guest.data());
        CHECK(R<uint32_t>(0x322c)==0);
        PublishStage(ctx);CHECK(orbit.published);
        Preserved(ctx,MinorityShoulderLook);CHECK(restore.base==guest.data());
        Preserved(ctx,MinorityShoulderLookDone);
        CHECK(Near(orbit.yaw,0)&&Near(orbit.pitch,0));
    }
    std::puts("PASS native corner transition: result2 retains active shoulder ownership and corrected position; standard/mode/identity/stack/unpositioned fallbacks run original one-second transition; repeated corner contacts preserve view direction.");
}
void IdleCollisionStability() {
    for(bool sweep:{false,true})for(bool left:{false,true})for(unsigned release=0;release<6;++release) {
        Setup();LoadNativeConstants();height_fixture::omission=0;
        sample.left_shoulder=left;
        height_fixture::geometry=height_fixture::Geometry::Wall;
        auto frame=[&] {
            ++sample.serial;W(0x80b8,.3f);W(0x8050,.3f);
            W(0x8030,sweep?0.f:1.f);W(0x8034,sweep?1.f:0.f);
            X86Context ctx{};ctx.esp=0x8000;ctx.fcw=0x37f;
            NativeHeightCollision(ctx,guest.data());PublishStage(ctx);
            return R<Vec3>(0x8010);
        };
        frame();const auto blocked=frame();CHECK(orbit.close_camera && orbit.body_opacity<.7f);
        auto lookctx=Context();Preserved(lookctx,MinorityShoulderLook);Preserved(lookctx,MinorityShoulderLookDone);
        CHECK(MinorityShoulderBodyOpacity(guest.data(),0x6000)<.7f);
        CHECK(MinorityShoulderBodyOpacity(guest.data(),0x7000)==1.f);
        enabled=false;CHECK(MinorityShoulderBodyOpacity(guest.data(),0x6000)==1.f);enabled=true;
        for(int i=0;i<600;++i)CHECK(Near(frame(),blocked));
        CHECK(orbit.close_camera);
        // A new obstacle must still correct the held camera.
        height_fixture::geometry=height_fixture::Geometry::Ceiling;
        CHECK(frame().y<=.60001f);
        height_fixture::geometry=height_fixture::Geometry::Clear;
        if(release<4) {
            const auto address=release<2?0x80bc:0x80b4;
            W(address,R<float>(address)+(release%2?-1.f:1.f));
        } else if(release==4)sample.mouse_yaw=.6f;
        else sample.mouse_pitch=.4f;
        frame();sample.mouse_yaw=0;sample.mouse_pitch=0;
        CHECK(!orbit.collision_holding);
        for(int i=0;i<180;++i)frame();
        CHECK(Near(orbit.collision_distance,std::hypot(2.6f,.55f),.001f));
        CHECK(!orbit.close_camera && orbit.body_opacity==1.f);
        Preserved(lookctx,MinorityShoulderLook);Preserved(lookctx,MinorityShoulderLookDone);
        CHECK(MinorityShoulderBodyOpacity(guest.data(),0x6000)==1.f);
    }
    std::puts("PASS idle corner: 600 stable frames on both native routes and shoulders; new obstacles correct; four movement directions, yaw and pitch release; full distance and player opacity recover.");
}
unsigned corner_resets=0;
X86_FUNC(sub_000416B0) {++corner_resets;ctx.esp+=4;}
void LateCornerReset() {
    for(unsigned fallback=0;fallback<7;++fallback)for(bool probe:{false,true}) {
        Setup();LoadNativeConstants();corner_resets=0;auto ctx=Context();
        Preserved(ctx,MinorityShoulderPosition);PublishStage(ctx);
        Preserved(ctx,MinorityShoulderLook);Preserved(ctx,MinorityShoulderLookDone);
        CHECK(orbit.view_completed);
        if(fallback==1)enabled=false;
        if(fallback==2)orbit.view_completed=false;
        if(fallback==3)W(0x3338,8u);
        if(fallback==4)orbit.stack+=4;
        if(fallback==5)W(0x3174,0u);
        if(fallback==6)Preserved(ctx,MinorityShoulderPosition); // No stale prior-frame completion.
        ctx.eax=probe?1:0;const auto before=guest;const auto stack=ctx.esp;
        NativeCornerReset(ctx,guest.data());
        CHECK(ctx.esp==stack && corner_resets==unsigned(probe && fallback));
        if(!probe || !fallback)CHECK(guest==before);
    }
    std::puts("PASS original late corner-reset branch: completed shoulder view skips reset without guest writes; failed/incomplete/disabled/stale/non-owner views retain original reset; probe miss unchanged.");
}
int main() {
    LateCornerReset();
    IdleCollisionStability();
    CornerTransition();
    ObstructionRecovery();
    HeightGeometry();
    ArmedAim();
    GameplayOwner();ViewSnapshot();ShoulderSwap();GrabHeadingOwner();
    Setup(); enabled=false; Unchanged(); CHECK(page_checks==0);
    Setup(); Position(); Publisher(); Setup(); Look(); Input();
    for(auto [address,value]:std::vector<std::pair<uint32_t,uint32_t>>{
        {0x1000,1},{0x1000,5},{0x2000,0},{0x200c,5},{0x200c,1},
        {0x3000,0x286958},{0x2dbd1c,0x7000},{0x4050,0x7000},{0x4040,0x7000},
        {0x5114,0x7000},{0x3174,0},{0x3330,4},{0x3338,0},{0x3338,2},{0x3338,8},
        {0x3338,9},{0x32cc,2},{0x322c,2},{0x322c,3},{0x5110,0},
        {0x2dbc08,UINT32_MAX-0x10},{0x2dafe8,0},{0x800c,0},{0x800c,UINT32_MAX-1}}) {
        Setup();W(address,value);Unchanged();
    }
    Setup();guest[0x2016]=2;Unchanged();
    Setup();W(0x2dbe84,.1f);Unchanged();
    Setup();denied_page=0x3000;Unchanged();
    Setup();W(0x5110,UINT32_MAX-0x100);Unchanged();
    Setup();W(0x300c,0xc000u);W(0xc008,0x6500u);Unchanged();
    Setup();W(0x6134,0u);W(0x3174,0u);Position();
    for(float bad:{std::numeric_limits<float>::infinity(),std::numeric_limits<float>::quiet_NaN()}) {
        for(uint32_t address:{0x8010u,0x80bcu,0x80b8u,0x80b4u,0x8050u,0x3034u,0x811cu}) { Setup();W(address,bad);Unchanged(); }
        Setup();sample.mouse_yaw=bad;Unchanged(); Setup();sample.mouse_pitch=bad;Unchanged();
        Setup();sample.stick_x=bad;Unchanged(); Setup();sample.stick_y=bad;Unchanged();
    }
    for(float dt:{0.f,-.1f,.101f}) {Setup();W(0x811c,dt);Unchanged();}
    Setup();sample.stick_x=1.1f;Unchanged();
    Setup();const auto seed=guest;std::vector<std::thread> workers;
    for(int t=0;t<4;++t)workers.emplace_back([seed]{
        auto local=seed;auto ctx=Context();sample={1,0,.4f,.1f};input_available=true;
        for(int i=0;i<100;++i){
            MinorityShoulderPosition(ctx,local.data());ctx.ecx=0x3000;ctx.esp-=4;
            const uint32_t pointer=0x8010;std::memcpy(local.data()+ctx.esp,&pointer,4);
            MinorityShoulderPublish(ctx,local.data());ctx.esp+=4;
            const auto positioned=local;
            MinorityShoulderLook(ctx,local.data());CHECK(restore.base==local.data());
            MinorityShoulderLookDone(ctx,local.data());CHECK(local==positioned);
        }
    });
    for(auto& worker:workers)worker.join();
    Setup();sample.centered_shoulder=true;auto centerctx=Context();Preserved(centerctx,MinorityShoulderPosition);
    CHECK(orbit.shoulder==0.f && orbit.shoulder_target==0.f);
    sample.centered_shoulder=false;sample.left_shoulder=true;
    for(int i=0;i<30;++i){++sample.serial;Preserved(centerctx,MinorityShoulderPosition);}
    CHECK(std::abs(orbit.shoulder+kShoulder)<.0001f);
    sample.centered_shoulder=true;
    for(int i=0;i<30;++i){++sample.serial;Preserved(centerctx,MinorityShoulderPosition);}
    CHECK(std::abs(orbit.shoulder)<.0001f);
    NativeLook();
    const char* trace=std::getenv("MR_CAMERA_TRACE");
    CHECK(diag::Enabled&&trace&&std::strcmp(trace,"1")==0 ? log_rows>=6 && log_rows<=324 : log_rows==0);
    std::puts("PASS: camera-owned shoulder yaw/pitch, smooth mirrored shoulder swap at30/60 and variable dt, reversal/lifecycle continuity, raw mouse once per publication, controller dt parity, combat continuity, native corrected position/orientation on both sides, source/owner/transition gates, scoped restoration and thread isolation");
}

