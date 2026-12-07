#include "cpu/x86_context.h"
#include "cpu/x86_ops.h"
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include "../sdk/runtime/xdk/crt_math.cpp"

#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "line %d: %s\n", __LINE__, #x); std::exit(90); } } while (0)
std::vector<uint8_t> guest(0x400000);
struct Vec3 { float x, y, z; };
template<class T> void W(uint32_t a, T v) { std::memcpy(guest.data()+a, &v, sizeof(v)); }
template<class T> T R(uint32_t a) { T v; std::memcpy(&v, guest.data()+a, sizeof(v)); return v; }
bool Near(float a, float b, float epsilon=0.00002f) { return std::abs(a-b)<epsilon; }
#include "../analysis/camera_turn_native_fixture.inc"
X86_FUNC(sub_0001D730) { CHECK(false); } // Parented actors are excluded by the host guard.

constexpr uint32_t actor=0x6000, matrix=actor+0x14, direction=0x7000, axis=0x7100, rotation=0x7200;
constexpr Vec3 position{12.5f, 2.75f, -34.25f};
unsigned flag_pattern=0;
X86Context Context() {
    X86Context c{}; c.esp=0x10000; c.fcw=0x27f;
    c.cf=flag_pattern&1; c.pf=(flag_pattern>>1)&1; c.zf=(flag_pattern>>2)&1;
    c.sf=(flag_pattern>>3)&1; c.of=(flag_pattern>>4)&1;
    return c;
}
void Setup() {
    std::fill(guest.begin(),guest.end(),0); LoadNativeConstants();
    W(actor+0x54,matrix); W(actor+0x140,0x8000u); W(0x803c,1.0f);
    W(matrix,1.0f); W(matrix+0x14,1.0f); W(matrix+0x28,1.0f); W(matrix+0x3c,1.0f);
    W(matrix+0x30,position); W(axis,Vec3{0,1,0});
}
void Push(X86Context& c, uint32_t value) { c.esp-=4; W(c.esp,value); }
void PushFloat(X86Context& c,float v) { uint32_t bits; std::memcpy(&bits,&v,4); Push(c,bits); }
Vec3 NativeYaw(float angle) {
    auto c=Context(); c.ecx=rotation;
    PushFloat(c,angle); Push(c,axis); Push(c,0x42dcfu);
    sub_001D5500(c,guest.data());
    CHECK(c.esp==0x10000 && c.top==0);
    // Original camera multiplies a row vector by this matrix. A forward +Z vector
    // therefore reads the third row; preserve the native yaw sign.
    return R<Vec3>(rotation+0x20);
}
void Turn(Vec3 desired,float dt,float speed) {
    W(direction,desired); auto c=Context(); c.ecx=0xdeadbeefu;
    c.ebx=0x12345678; c.esi=0x23456789; c.edi=0x34567890; c.ebp=0x45678901;
    PushFloat(c,speed); PushFloat(c,dt); Push(c,direction); Push(c,actor); Push(c,0x110388u);
    sub_001076B0(c,guest.data());
    CHECK(c.esp==0x10000 && c.top==0);
    CHECK(c.ebx==0x12345678 && c.esi==0x23456789 && c.edi==0x34567890 && c.ebp==0x45678901);
    const auto p=R<Vec3>(matrix+0x30); CHECK(std::memcmp(&p,&position,sizeof(p))==0);
    CHECK(R<uint32_t>(0x2df818)==0);
    const auto f=R<Vec3>(matrix+0x20), up=R<Vec3>(matrix+0x10), right=R<Vec3>(matrix);
    CHECK(Near(f.x*f.x+f.y*f.y+f.z*f.z,1));
    CHECK(Near(up.x,0)&&Near(up.y,1)&&Near(up.z,0));
    CHECK(Near(f.x*right.x+f.z*right.z,0));
}
int main() {
    for (flag_pattern=0; flag_pattern<32; ++flag_pattern)
    for (float yaw : {-1.0f,-0.1f,-0.01f,0.01f,0.1f,1.0f}) {
        Setup(); const auto desired=NativeYaw(yaw);
        CHECK(Near(desired.x,std::sin(yaw)) && Near(desired.z,std::cos(yaw)));
        Turn(desired,1.0f/60,std::abs(yaw)*60);
        const auto actual=R<Vec3>(matrix+0x20);
        CHECK(Near(actual.x,desired.x)&&Near(actual.z,desired.z));
    }
    // Native speed is a quaternion half-angle rate: speed1 × dt.1 turns by .2 radians.
    Setup(); Turn(Vec3{1,0,0},.1f,1);
    auto f=R<Vec3>(matrix+0x20); CHECK(Near(f.x,std::sin(.2f))&&Near(f.z,std::cos(.2f)));
    Setup(); Turn(Vec3{1,0,0},.1f,-1); f=R<Vec3>(matrix+0x20);
    CHECK(Near(f.x,std::sin(.2f))&&Near(f.z,std::cos(.2f)));
    // A zero time step and zero direction retain orientation. No movement is required.
    Setup(); Turn(Vec3{1,0,0},0,1); f=R<Vec3>(matrix+0x20); CHECK(Near(f.x,0)&&Near(f.z,1));
    Setup(); Turn(Vec3{0,0,0},.1f,1); f=R<Vec3>(matrix+0x20); CHECK(Near(f.x,0)&&Near(f.z,1));
    // Repeated positive and negative steering wraps cleanly and preserves the actor origin.
    Setup(); float total=0;
    for (int i=0;i<720;++i) {
        const float yaw=i<360?.02f:-.02f; total+=yaw;
        Turn(Vec3{std::sin(total),0,std::cos(total)},1.0f/60,std::abs(yaw)*60);
        f=R<Vec3>(matrix+0x20); CHECK(Near(f.x,std::sin(total),.0001f)&&Near(f.z,std::cos(total),.0001f));
    }
    std::puts("PASS: actual native actor turn + production CRT binding, all32 incoming-flag combinations, camera yaw sign, stationary left/right, full/rate-limited/default turns, upright orientation, position/nonvolatile registers/stack/FPU balance and repeated steering. Production eligibility is covered separately.");
}
