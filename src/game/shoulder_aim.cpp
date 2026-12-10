// Shoulder mode intentionally aims firearms along the view ray; original mode keeps native auto-aim.
#include "../common/pc_controls.h"
#include "shoulder_lock.h"
#include "core/log.h"
#include "cpu/x86_context.h"
#include "cpu/x86_ops.h"
#include "kernel/memory.h"

#include <array>
#include <atomic>
#include <cmath>
#include <cstdlib>
#include <cstring>

bool MinorityShoulderView(uint8_t*, uint32_t, float&, float&, float&, float&, float&, float&);

namespace {
struct Vec3 { float x, y, z; };
template<class T> bool Read(uint8_t* base, uint32_t address, T& value) {
    if (!address || address > UINT32_MAX - (sizeof(T) - 1)) return false;
    const uint32_t end = address + sizeof(T) - 1;
    for (uint32_t page = address & ~(mem::kPage - 1);;) {
        if (!mem::IsCommitted(page)) return false;
        if (page == (end & ~(mem::kPage - 1))) break;
        page += mem::kPage;
    }
    std::memcpy(&value, base + address, sizeof(value));
    return true;
}
template<class T> bool Field(uint8_t* base, uint32_t object, uint32_t offset, T& value) {
    return object && object <= UINT32_MAX - offset && Read(base, object + offset, value);
}
template<class T> void Write(uint8_t* base, uint32_t address, const T& value) {
    std::memcpy(base + address, &value, sizeof(value));
}
bool Finite(Vec3 v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }
bool Trace(unsigned kind) {
    static const bool enabled = [] { const char* value = diag::Environment("MR_CAMERA_TRACE"); return value && !std::strcmp(value,"1"); }();
    static std::array<std::atomic<unsigned>,5> rows{};
    if (!enabled) return false;
    const unsigned n = rows[kind].fetch_add(1, std::memory_order_relaxed);
    return n < 3 || (n < 7200 && n % 120 == 0);
}
bool View(uint8_t* base, uint32_t hero, uint32_t controller, Vec3& position, Vec3& direction) {
    uint32_t actual = 0, link = 0, parent = 0, flags = 0, body = 0, action = 0;
    pc::ShoulderLook input{};
    return pc::ShoulderCameraEnabled() && pc::ShoulderLookSnapshot(input) &&
        Field(base, hero, 0x13c, actual) && actual == controller &&
        Field(base, controller, 4, flags) &&
        Field(base, hero, 0xc, link) && (!link || (Field(base, link, 8, parent) && !parent)) &&
        Field(base, hero, 0x130, body) && Field(base, body, 0xf8, action) &&
        (!action || (Field(base, action, 0xc, flags) && !(flags & 8))) &&
        MinorityShoulderView(base, hero, position.x, position.y, position.z,
                            direction.x, direction.y, direction.z) && Finite(position) && Finite(direction);
}
struct RayScope { uint8_t* base = nullptr; uint32_t hero = 0, low = 0, high = 0; };
thread_local RayScope ray;
struct RayCache {
    uint8_t* base = nullptr;
    uint32_t hero = 0, world = 0, handle = 0, weapon = 0;
    uint64_t serial = 0, epoch = 0;
    Vec3 position{}, direction{}, player{}, point{}, pose{};
};
thread_local RayCache cache;

bool ForwardOrigin(const X86Context& ctx,uint8_t* base,uint32_t hero,Vec3 position,Vec3 direction,Vec3& origin,Vec3& minimum,Vec3& player,uint32_t& equipped) {
    uint32_t body=0,proc=0,owner=0,handle=0,registry=0,weapon=0,generation=0,component=0,table=0,props=0,matrix=0;
    Vec3 translation{},forward{};float offset=0;
    if(!Field(base,hero,0x130,body)||!Field(base,body,0x140,proc)||!Field(base,proc,4,owner)||owner!=hero||
       !Field(base,proc,0x84,equipped)||!equipped||!Read(base,0x2db9f8,registry)||
       !Field(base,registry,0xa0+((equipped>>3)&0x3ff)*8,weapon)||!Field(base,registry,0xa4+((equipped>>3)&0x3ff)*8,generation)||generation!=(equipped>>13)||
       !Field(base,weapon,0x134,owner)||owner!=equipped||!Field(base,weapon,0x13c,component)||!Read(base,component,table)||table!=0x28c560||
       !Field(base,component,4,owner)||owner!=weapon||!Field(base,component,0x18,owner)||!Field(base,hero,0x134,handle)||owner!=handle||
       !Field(base,weapon,0x140,props)||!Field(base,props,0xe4,offset)||!std::isfinite(offset))return false;
    auto call=ctx;call.ecx=weapon;call.esp=ctx.esp-0x100;Write(base,call.esp,0xfffffff0u);
    x86_icall(call,base,0x35c20); // Same transform refresh used immediately before native projectile emission.
    if(call.esp!=ctx.esp-0xfc||!Field(base,weapon,0x54,matrix)||!Field(base,matrix,0x30,translation)||!Field(base,matrix,0x20,forward)||
       !Field(base,hero,0x54,matrix)||!Field(base,matrix,0x30,player)||!Finite(translation)||!Finite(forward)||!Finite(player))return false;
    // Native15F80/AE820 launches from weaponMatrix*(0,0,properties.E4).
    const Vec3 muzzle{translation.x+forward.x*offset,translation.y+forward.y*offset,translation.z+forward.z*offset};
    const float horizontal=direction.x*direction.x+direction.z*direction.z;
    if(!Finite(muzzle)||!std::isfinite(horizontal)||horizontal<.01f)return false;
    const float player_depth=((player.x-position.x)*direction.x+(player.z-position.z)*direction.z)/horizontal;
    const float muzzle_depth=(muzzle.x-position.x)*direction.x+(muzzle.y-position.y)*direction.y+(muzzle.z-position.z)*direction.z;
    const float depth=std::fmax(0.f,std::fmax(player_depth,muzzle_depth+.001f));
    const float pose_depth=std::fmax(depth,muzzle_depth+1.f);
    if(!std::isfinite(depth)||!std::isfinite(pose_depth)||pose_depth>=500.f)return false;
    origin={position.x+direction.x*depth,position.y+direction.y*depth,position.z+direction.z*depth};
    minimum={position.x+direction.x*pose_depth,position.y+direction.y*pose_depth,position.z+direction.z*pose_depth};
    return Finite(origin);
}

bool AimPoint(const X86Context& ctx, uint8_t* base, uint32_t hero, Vec3 position, Vec3 direction, Vec3& point,bool precise=false) {
    std::array<uint8_t, 0x2000> scratch{};
    uint32_t world = 0, geometry = 0, handle = 0,bsp=0,root=0,equipped=0;Vec3 origin{},minimum{},player{};
    pc::ShoulderLook input{};
    if (ray.base || ctx.esp < scratch.size() || !Read(base, ctx.esp - uint32_t(scratch.size()), scratch) ||
        !Read(base, 0x2dafe8, world) ||
        !Field(base, world, 0x10c, geometry) || !Field(base,geometry,0x34,bsp)||!Field(base,bsp,0x10,root)||!root||!Field(base, hero, 0x134, handle) ||
        !pc::ShoulderLookSnapshot(input)) return false;
    if(!ForwardOrigin(ctx,base,hero,position,direction,origin,minimum,player,equipped)){
        Write(base,ctx.esp-uint32_t(scratch.size()),scratch);return false;
    }
    if (cache.base == base && cache.hero == hero && cache.world == world && cache.handle == handle &&
        cache.weapon==equipped&&cache.serial == input.serial && cache.epoch == input.epoch &&
        !std::memcmp(&cache.position, &position, sizeof(position)) &&
        !std::memcmp(&cache.direction, &direction, sizeof(direction))&&
        !std::memcmp(&cache.player,&player,sizeof(player))) {
        point = precise?cache.point:cache.pose;
        if (Trace(0)) LOGR("CAMERA event=shoulder_gun_ray hero=%08X query=reused point=%.4f,%.4f,%.4f",hero,point.x,point.y,point.z);
        Write(base,ctx.esp-uint32_t(scratch.size()),scratch);
        return true;
    }
    const uint32_t top = ctx.esp - 0x80, start = ctx.esp - 0x40, end = start + 12;
    const uint32_t hit = end + 12, normal = hit + 12;
    point = {position.x + direction.x * 500, position.y + direction.y * 500, position.z + direction.z * 500};
    Write(base, start, origin); Write(base, end, point); Write(base, hit, point); Write(base, normal, Vec3{});
    auto call = ctx;
    call.ecx = geometry; call.esp = top - 8; Write(base, call.esp, 0xfffffff0u);Write(base,call.esp+4,start);
    x86_icall(call, base, 0x1855a0); // Native point-to-region lookup: the shortened ray can start past a doorway.
    uint32_t region=0;
    if(call.esp!=top||!Read(base,call.eax,region)||!region){Write(base,ctx.esp-uint32_t(scratch.size()),scratch);return false;}
    call = ctx; call.esp = top - 36;
    const std::array<uint32_t, 9> args{0xfffffff0u, start, end, region, 3, hit, normal, 0, 0};
    Write(base, call.esp, args);
    ray = {base, hero, ctx.esp - uint32_t(scratch.size()), top};
    x86_icall(call, base, 0x147b30); // Native world + collidable-entity nearest ray; only our hero is excluded.
    ray = {};
    Vec3 result{};
    const bool valid = Read(base, (call.eax & 0xff) ? hit : end, result) && Finite(result);
    if (valid) {
        point = result;
        const float separation=(result.x-minimum.x)*direction.x+(result.y-minimum.y)*direction.y+(result.z-minimum.z)*direction.z;
        const Vec3 pose=separation<0?minimum:result;
        // One view publication owns one convergence result; pose changes cannot feed back into it.
        cache = {base, hero, world, handle, equipped, input.serial, input.epoch, position, direction, player, point,pose};
        if(!precise)point=pose;
        if (Trace(0)) LOGR("CAMERA event=shoulder_gun_ray hero=%08X query=cast point=%.4f,%.4f,%.4f distance=%.4f",hero,point.x,point.y,point.z,
            std::sqrt((point.x-position.x)*(point.x-position.x)+(point.y-position.y)*(point.y-position.y)+(point.z-position.z)*(point.z-position.z)));
    }
    Write(base, ctx.esp - uint32_t(scratch.size()), scratch);
    return valid;
}
} // namespace

bool MinorityShoulderAimExcludeHero(X86Context& ctx, uint8_t* base) {
    if (ray.base != base || ctx.esp < ray.low || ctx.esp >= ray.high) return false;
    uint32_t entity = ctx.esi;
    for (unsigned depth = 0; depth < 8; ++depth) {
        if (entity == ray.hero) return true;
        uint32_t link = 0, parent = 0;
        if (!Field(base, entity, 0xc, link) || !link || !Field(base, link, 8, parent) || !parent || parent == entity) return false;
        entity = parent;
    }
    return false;
}

void MinorityShoulderGunDirection(X86Context& ctx, uint8_t* base) {
    uint32_t hero = 0, controller = 0, vtable = 0, type = 0;
    Vec3 position{}, direction{}, previous{};
    if (!Field(base, ctx.esp, 0x38, hero) || !Field(base, ctx.esp, 8, controller) ||
        !Read(base, ctx.esi, vtable) || vtable != 0x287738 ||
        !Field(base, ctx.esi, 0xc, type) || type != 0x21 || !Field(base, ctx.esi, 0x10, previous) ||
        !View(base, hero, controller, position, direction)) return;
    Write(base, ctx.esi + 0x10, direction);
    if (Trace(1)) LOGR("CAMERA event=shoulder_gun_direction hero=%08X direction=%.5f,%.5f,%.5f",hero,direction.x,direction.y,direction.z);
}

void MinorityShoulderGunPoint(X86Context& ctx, uint8_t* base) {
    uint32_t hero = 0, controller = 0;
    Vec3 position{}, direction{}, previous{}, point{};
    if (!Field(base, ctx.esp, 0x40, hero) || !Field(base, ctx.esp, 0x10, controller) ||
        !Field(base, ctx.esp, 0x18, previous) || !View(base, hero, controller, position, direction) ||
        !AimPoint(ctx, base, hero, position, direction, point)) return;
    Write(base, ctx.esp + 0x18, point);
    pc::ShoulderLook input{};
    uint32_t locked = 0;
    if (!MinorityShoulderLockTarget(base, hero, locked) && pc::ShoulderLookSnapshot(input))
        pc::FirearmReticle(input.serial, input.epoch);
    if (Trace(2)) LOGR("CAMERA event=shoulder_gun_point hero=%08X mode=untargeted point=%.4f,%.4f,%.4f",hero,point.x,point.y,point.z);
}

void MinorityShoulderGunTarget(X86Context& ctx, uint8_t* base) {
    uint32_t hero = 0, controller = 0, pointer = 0, locked = 0, target = 0;
    Vec3 position{}, direction{}, previous{}, point{};
    if (!Field(base, ctx.esp, 0x58, hero) || !Field(base, ctx.esp, 0x10, controller) ||
        !Read(base, ctx.esp, pointer) || pointer != ctx.esp + 0x18 || !Read(base, pointer, previous) ||
        !View(base, hero, controller, position, direction)) return;
    // Only the explicitly selected, still-valid native target may retain native tracking.
    // Every other targeted command follows exactly the same visible ray as free aim.
    if (MinorityShoulderLockTarget(base, hero, locked) && Field(base, ctx.edi, 0x134, target) && target == locked) return;
    if (!AimPoint(ctx, base, hero, position, direction, point)) return;
    Write(base, pointer, point);
    pc::ShoulderLook input{};
    if (!MinorityShoulderLockTarget(base, hero, locked) && pc::ShoulderLookSnapshot(input))
        pc::FirearmReticle(input.serial, input.epoch);
    if (Trace(3)) LOGR("CAMERA event=shoulder_gun_point hero=%08X mode=targeted point=%.4f,%.4f,%.4f",hero,point.x,point.y,point.z);
}

void MinorityShoulderGunFacing(X86Context& ctx, uint8_t* base) {
    // The native type-A/priority-2 lookup has succeeded. Its type-4 direction-presence
    // test otherwise suppresses targeted aiming turns, despite our independent facing request.
    if (ctx.eax) return;
    uint32_t controller = 0, body = 0, index = 0, state = 0, vtable = 0, matrix = 0;
    Vec3 position{}, direction{};
    if (!Field(base, ctx.ebp, 0x130, body) || body != ctx.edi ||
        !Field(base, body, 0x30, index) || index != 0 || !Field(base, body, 0x34, state) || state != ctx.esi ||
        !Read(base, state, vtable) || vtable != 0x28cc8c ||
        !Field(base, ctx.ebp, 0x54, matrix) || matrix != ctx.ebp + 0x14 ||
        !Field(base, ctx.ebp, 0x13c, controller) || !View(base, ctx.ebp, controller, position, direction)) return;
    ctx.eax = 1; // Immediately tested as a boolean at 11033E; never dereferenced.
    if (Trace(4)) LOGR("CAMERA event=shoulder_gun_facing hero=%08X native_turn=enabled",ctx.ebp);
}

void MinorityShoulderProjectileAim(X86Context& ctx,uint8_t* base) {
    uint32_t hero=0,weapon=0,controller=0,locked=0,handle=0,registry=0,registered=0;
    std::array<float,16> matrix{};Vec3 position{},direction{},target{};
    if(!Field(base,ctx.esp,0xd0,hero)||!Field(base,ctx.esp,0xcc,weapon)||weapon!=ctx.edi||
       !Field(base,hero,0x13c,controller)||!Field(base,weapon,0x134,handle)||!Read(base,0x2db9f8,registry)||
       !Field(base,registry,0xa0+((handle>>3)&0x3ff)*8,registered)||registered!=weapon||
       !Field(base,ctx.esp,0x44,matrix)||!View(base,hero,controller,position,direction)||
       MinorityShoulderLockTarget(base,hero,locked)||!AimPoint(ctx,base,hero,position,direction,target,true)||cache.weapon!=handle)return;
    for(float value:matrix)if(!std::isfinite(value))return;
    const Vec3 muzzle{matrix[12],matrix[13],matrix[14]};
    Vec3 forward{target.x-muzzle.x,target.y-muzzle.y,target.z-muzzle.z};
    if(forward.x*direction.x+forward.y*direction.y+forward.z*direction.z<=.001f)forward=direction;
    auto length=[](Vec3 a){return std::sqrt(a.x*a.x+a.y*a.y+a.z*a.z);};
    const float distance=length(forward);
    const float scales[]={length({matrix[0],matrix[1],matrix[2]}),length({matrix[4],matrix[5],matrix[6]}),length({matrix[8],matrix[9],matrix[10]})};
    if(!std::isfinite(distance)||distance<.0001f)return;
    for(float scale:scales)if(!std::isfinite(scale)||scale<.0001f)return;
    forward={forward.x/distance,forward.y/distance,forward.z/distance};
    Vec3 right{matrix[5]*forward.z-matrix[6]*forward.y,matrix[6]*forward.x-matrix[4]*forward.z,matrix[4]*forward.y-matrix[5]*forward.x};
    const float width=length(right);if(!std::isfinite(width)||width<.0001f)return;
    right={right.x/width,right.y/width,right.z/width};
    const Vec3 up{forward.y*right.z-forward.z*right.y,forward.z*right.x-forward.x*right.z,forward.x*right.y-forward.y*right.x};
    matrix[0]=right.x*scales[0];matrix[1]=right.y*scales[0];matrix[2]=right.z*scales[0];
    matrix[4]=up.x*scales[1];matrix[5]=up.y*scales[1];matrix[6]=up.z*scales[1];
    matrix[8]=forward.x*scales[2];matrix[9]=forward.y*scales[2];matrix[10]=forward.z*scales[2];
    // Only the factory's local basis changes: native muzzle, speed, spread and collision stay authoritative.
    Write(base,ctx.esp+0x44,matrix);
}
