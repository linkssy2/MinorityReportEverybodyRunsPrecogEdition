// Native4335E..434FB constructs both solver calls; geometry is an explicit
// controlled boundary, not a claim about the title's BSP/sphere implementation.
namespace height_fixture {
enum class Geometry { Clear, LowWall, Ceiling, Wall };
Geometry geometry{};
unsigned omission=0, first_calls=0, side_calls=0, sweep_calls=0;
Vec3 anchor{}, candidate{}, current{}, previous{}, old_camera{};
float radius=0;
Vec3 Solve(Vec3 value, Vec3 center) {
    if(geometry==Geometry::LowWall && std::min(value.y,center.y)<.5f) value.z=std::max(value.z,-.5f);
    if(geometry==Geometry::Ceiling) value.y=std::min(value.y,.6f);
    if(geometry==Geometry::Wall) value.z=std::max(value.z,-1.f);
    return value;
}
}
void HeightPosition(X86Context& ctx,uint8_t* base) {
    using namespace height_fixture;
    const float height=R<float>(ctx.esp+0x50),center=R<float>(ctx.esp+0xb8);
    if(omission==3)return;
    Preserved(ctx,MinorityShoulderPosition);
    if(omission==1)W(ctx.esp+0x50,height);
    if(omission==2)W(ctx.esp+0xb8,center);
}
X86_FUNC(sub_0004AE80) {
    using namespace height_fixture;
    ++first_calls;CHECK(ctx.ecx==0x34c8&&R<uint32_t>(ctx.esp)==0x433c8);
    anchor=R<Vec3>(ctx.esp+4);radius=R<float>(ctx.esp+16);
    CHECK(R<uint32_t>(ctx.esp+20)==0x8090);W(0x8090,anchor);ctx.esp+=24;
}
X86_FUNC(sub_0004AFD0) {
    using namespace height_fixture;
    ++side_calls;CHECK(ctx.ecx==0x34c8&&R<uint32_t>(ctx.esp)==0x43462);
    candidate=R<Vec3>(ctx.esp+4);current=R<Vec3>(ctx.esp+16);
    CHECK(R<float>(ctx.esp+28)==radius&&R<uint32_t>(ctx.esp+32)==0x8010);
    CHECK((R<uint32_t>(ctx.esp+36)&0xff)==1); // Native positive lateral branch.
    W(0x8010,Solve(candidate,current));ctx.eax=0;ctx.esp+=40;
}
X86_FUNC(sub_0004B020) {
    using namespace height_fixture;
    ++sweep_calls;CHECK(ctx.ecx==0x34c8&&R<uint32_t>(ctx.esp)==0x434fb);
    old_camera=R<Vec3>(ctx.esp+4);previous=R<Vec3>(ctx.esp+16);
    candidate=R<Vec3>(ctx.esp+28);current=R<Vec3>(ctx.esp+40);
    CHECK(R<float>(ctx.esp+52)==radius&&R<uint32_t>(ctx.esp+56)==0x8010);
    W(0x8010,Solve(candidate,current));ctx.eax=0;ctx.esp+=60;
}
void HeightGeometry() {
    using namespace height_fixture;
    unsigned cases=0;
    for(bool armed:{false,true})for(bool sweep:{false,true})for(auto scene:{Geometry::Clear,Geometry::LowWall,Geometry::Ceiling,Geometry::Wall}) {
        Setup();LoadNativeConstants();omission=0;geometry=scene;first_calls=side_calls=sweep_calls=0;
        W(0x613c,0x6500u);W(0x6504,armed?0x40000u:0u);
        W(0x80b8,.3f);W(0x8050,.3f);W(0x8010,Vec3{0,.3f,-2.6f});
        const Vec3 previous_hero{2,3,4},prior_camera{5,6,7},smoothed_hero{8,9,10};
        W(0x3368,previous_hero);W(0x33f4,prior_camera);W(0x3424,0u);
        W(0x809c,smoothed_hero.x);W(0x8058,smoothed_hero.y);W(0x803c,smoothed_hero.z);
        W(0x8030,sweep?0.f:1.f);W(0x8034,sweep?1.f:0.f);
        X86Context ctx{};ctx.esp=0x8000;ctx.fcw=0x37f;
        NativeHeightCollision(ctx,guest.data());
        CHECK(ctx.esp==0x8000&&ctx.top==0&&first_calls==1&&side_calls==!sweep&&sweep_calls==sweep);
        CHECK(Near(anchor,Vec3{0,1.05f,0})&&Near(current,anchor));
        CHECK(Near(candidate,Vec3{.55f,1.05f,-2.6f}));
        CHECK(Near(R<float>(0x8050),1.05f)&&Near(R<float>(0x80b8),1.05f));
        CHECK(Near(R<Vec3>(0x3368),previous_hero)); // Height never contaminates retained actor history.
        if(sweep)CHECK(Near(previous,Vec3{2,4.05f,4})&&Near(old_camera,prior_camera));
        const Vec3 corrected=R<Vec3>(0x8010);
        if(scene==Geometry::LowWall)CHECK(Near(corrected.z,-2.6f));
        if(scene==Geometry::Ceiling)CHECK(Near(corrected.y,.6f));
        if(scene==Geometry::Wall)CHECK(Near(corrected.z,-1.f));
        PublishStage(ctx);ctx.ecx=0x3000;ctx.esp-=4;W(ctx.esp,0x8010u);ctx.esp-=4;W(ctx.esp,0x438b3u);
        sub_0003FD30(ctx,guest.data());CHECK(ctx.esp==0x8000&&ctx.top==0);
        CHECK(Near(R<Vec3>(0x3044),corrected)); // No post-collision re-raise.
        NativeHeightHistory(ctx,guest.data());CHECK(Near(R<Vec3>(0x3368),smoothed_hero));
        ++cases;
    }
    // Omission witnesses isolate each anchor. Candidate-only raising leaves a
    // low current sweep; omitting native height leaves previous sweep too low.
    for(unsigned missing:{1u,2u,3u}) {
        Setup();LoadNativeConstants();omission=missing;geometry=Geometry::LowWall;
        W(0x80b8,.3f);W(0x8010,Vec3{0,.3f,-2.6f});W(0x3368,Vec3{0,2,0});
        X86Context ctx{};ctx.esp=0x8000;ctx.fcw=0x37f;NativeHeightCollision(ctx,guest.data());
        if(missing==1)CHECK(Near(previous.y,2.3f)&&!Near(previous.y,3.05f));
        else CHECK(Near(R<Vec3>(0x8010).z,-.5f));
    }
    omission=0;
    for(unsigned fallback=0;fallback<3;++fallback) {
        Setup();LoadNativeConstants();geometry=Geometry::Clear;W(0x80b8,.3f);W(0x8010,Vec3{0,.3f,-2.6f});
        if(fallback==0)enabled=false;
        if(fallback==1)W(0x3338,8u);
        if(fallback==2)W(0x200c,5u);
        X86Context ctx{};ctx.esp=0x8000;ctx.fcw=0x37f;NativeHeightCollision(ctx,guest.data());
        CHECK(!orbit.positioned&&Near(anchor.y,.3f)&&Near(candidate.y,.3f)&&Near(R<float>(0x8050),.3f));
    }
    std::printf("PASS camera height: %u armed/unarmed original solver-call cases, distinct current/previous anchors, native prior-camera/history, controlled low wall/ceiling/wall corrections and native publication; 3 omission witnesses and 3 native fallbacks\n",cases);
    std::puts("LIMIT: collision-call argument setup and publication are native; collision geometry leaves are controlled, not a complete native world collision test.");
}
