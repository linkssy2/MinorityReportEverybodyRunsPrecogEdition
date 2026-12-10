#include "../common/pc_controls.h"
#include "core/log.h"
#include "cpu/x86_ops.h"
#include "kernel/memory.h"

#include <atomic>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstring>

namespace {
constexpr uint32_t kPropSystem = 0x2e2878;
constexpr uint32_t kPropCapacity = 1024;
constexpr uint32_t kContactCapacity = 8192;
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

bool World(uint8_t* base, uint32_t& hero) {
    uint32_t manager = 0, outer = 0, flow = 0, vtable = 0, state = 0;
    uint32_t world = 0, game = 0, game_world = 0;
    return Read(base, 0x2df858, manager) && Read(base, manager, outer) && outer == 3 &&
           Field(base, manager, 0x10, flow) && Read(base, flow, vtable) && vtable == 0x2896e4 &&
           Field(base, flow, 0xc, state) && state == 3 &&
           Read(base, 0x2dafe8, world) && Read(base, 0x2dbc08, game) &&
           Field(base, game, 0x40, game_world) && game_world == world &&
           Field(base, world, 0x110, hero) && hero;
}

bool Registered(uint8_t* base, uint32_t entity, uint32_t& handle) {
    uint32_t manager = 0, generation = 0, actual = 0;
    if (!Field(base, entity, 0x134, handle) || !Read(base, 0x2db9f8, manager)) return false;
    const uint32_t slot = ((handle >> 3) & 0x3ff) * 8;
    return Field(base, manager, 0xa4 + slot, generation) && generation == (handle >> 13) &&
           Field(base, manager, 0xa0 + slot, actual) && actual == entity;
}

bool HeroContactController(uint8_t* base, uint32_t hero) {
    uint32_t controller=0,flags=0;
    if (!Field(base,hero,0x13c,controller)||!Field(base,controller,4,flags)) return false;
    if (!(flags&0x40000)) return true;
    // Native56B50 also sets this bit for guns; a registered equipped firearm
    // must not disable the same player/body contact used while unarmed.
    uint32_t body=0,state=0,weapon=0,handle=0,component=0,vt=0,owner=0,hero_handle=0,props=0,tag=0;
    if (!Field(base,hero,0x130,body)||!Field(base,body,0x30,state)||state==0x12||state==0x13||
        !Field(base,controller,0x118,weapon)||!Registered(base,weapon,handle)||
        !Field(base,weapon,0x13c,component)||!Read(base,component,vt)||vt!=0x28c560||
        !Field(base,component,4,owner)||owner!=weapon||!Field(base,hero,0x134,hero_handle)||
        !Field(base,component,0x18,owner)||owner!=hero_handle||
        !Field(base,weapon,0x140,props)||!Field(base,props,8,tag)) return false;
    switch (tag) {
        case 0x5347554e: case 0x50435246: case 0x4d414348:
        case 0x534d464c: case 0x474c4348: case 0x534b474c: return true;
        default: return false;
    }
}

bool Tracing() {
    static const bool enabled = [] {
        const char* value = diag::Environment("MR_PHYSICS_TRACE");
        return value && std::strcmp(value, "1") == 0;
    }();
    return enabled;
}
void Trace(const char* event, uint32_t entity, uint32_t other, std::atomic<unsigned>& rows) {
    if (Tracing() && rows.load(std::memory_order_relaxed) < 4 &&
        rows.fetch_add(1, std::memory_order_relaxed) < 4)
        LOGR("PHYSICS event=%s entity=%08X other=%08X samples=first4", event, entity, other);
}

bool Constructor(uint8_t* base, const X86Context& ctx) {
    uint32_t owner = 0, ret = 0;
    return Field(base, ctx.esp, 8, owner) && owner == kPropSystem &&
           Field(base, ctx.esp, 12, ret) && ret == 0x20292a;
}
bool Range(uint32_t begin, uint32_t bytes) {
    if (!begin || !bytes || begin > UINT32_MAX - (bytes - 1)) return false;
    const uint32_t last = (begin + bytes - 1) & ~(mem::kPage - 1);
    for (uint32_t page = begin & ~(mem::kPage - 1);; page += mem::kPage) {
        if (!mem::IsCommitted(page)) return false;
        if (page == last) return true;
    }
}

uint32_t Invoke(const X86Context& source, uint8_t* base, uint32_t function,
                uint32_t receiver, std::initializer_list<uint32_t> args = {}) {
    // Only the exact native calls below use this bounded scratch frame.
    const uint32_t bytes = 4u * (1u + static_cast<uint32_t>(args.size()));
    if (args.size() > 2 || source.esp < bytes || !Range(source.esp - bytes, bytes)) return 0;
    std::array<uint8_t, 12> saved{};
    std::memcpy(saved.data(), base + source.esp - bytes, bytes);
    X86Context call;
    std::memcpy(&call, &source, sizeof(call));
    call.ecx = receiver;
    call.esp -= bytes;
    const uint32_t marker = 0xfffffff0u;
    std::memcpy(base + call.esp, &marker, 4);
    uint32_t offset = 4;
    for (const auto arg : args) { std::memcpy(base + call.esp + offset, &arg, 4); offset += 4; }
    x86_icall(call, base, function);
    std::memcpy(base + source.esp - bytes, saved.data(), bytes);
    return call.eax;
}
struct Position { float x, y, z; };
bool Finite(const Position& p) { return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z); }
float Distance2(const Position& a, const Position& b) {
    const float x = a.x-b.x, y = a.y-b.y, z = a.z-b.z;
    return x*x+y*y+z*z;
}
bool CurrentBonePoint(uint8_t* base,uint32_t bone,uint32_t local_address,Position& world) {
    std::array<float,16> matrix{};Position local{};
    if (!Field(base,bone,0x1c,matrix)||!Read(base,local_address,local)||!Finite(local)) return false;
    for (unsigned i:{0u,1u,2u,4u,5u,6u,8u,9u,10u,12u,13u,14u})
        if (!std::isfinite(matrix[i])) return false;
    // Original27190/149220 convention. Cached vertex/bound positions predate
    // the positional solver, so query the solved matrix without clearing contacts.
    const float x=static_cast<float>((double(matrix[8])*local.z+double(matrix[4])*local.y)+double(matrix[0])*local.x);
    const float y=static_cast<float>((double(matrix[9])*local.z+double(matrix[1])*local.x)+double(matrix[5])*local.y);
    world={static_cast<float>(double(x)+matrix[12]),static_cast<float>(double(y)+matrix[13]),
           static_cast<float>(((double(matrix[10])*local.z+double(matrix[2])*local.x)+double(matrix[6])*local.y)+matrix[14])};
    return Finite(world);
}
bool Capsule(uint8_t* base, uint32_t shape, uint32_t owner, uint32_t& vtable) {
    uint32_t actual = 0;
    return Read(base, shape, vtable) && (vtable == 0x28d758 || vtable == 0x285ab8) &&
           Field(base, shape, 4, actual) && actual == owner && Range(shape, 0x60);
}
struct AuthoredCapsule {
    uint32_t limb=0, shape=0, bounds=0;
    Position start{}, end{}, center{};
    float radius=0, bound=0;
};
struct AuthoredPass {
    uint32_t hero=0, root_shape=0, processor=0;
    const AuthoredCapsule* capsule=nullptr;
};
thread_local AuthoredPass authored_pass;
struct MovementPass {
    uint32_t hero=0, other=0, frame=0, hero_shape=0, body_shape=0;
};
thread_local MovementPass movement_pass;
bool MovementScope(const X86Context& ctx,uint8_t* base) {
    uint32_t ret=0;
    return movement_pass.hero&&ctx.esp==movement_pass.frame&&ctx.ebx==movement_pass.hero&&
        Field(base,ctx.esp,0x50,ret)&&ret==0xfffffff0u;
}
bool MovementLateScope(const X86Context& ctx,uint8_t* base) {
    // The original argument slots become distance/mobility/mass scratch before
    // these callbacks. The saved actor and geometry registers remain live.
    return MovementScope(ctx,base)&&ctx.ebp==movement_pass.other&&
        ctx.esi==movement_pass.hero_shape+0x28&&ctx.edi==movement_pass.body_shape+0x28;
}

bool MoveHeroAgainstSphere(const X86Context& source,uint8_t* base,uint32_t hero,uint32_t other,
                          const AuthoredCapsule& capsule,const Position& center,float radius) {
    constexpr uint32_t bytes=12+2*0x50;
    uint32_t transform=0;Position before{},after{};
    if (source.esp<bytes+0x50||!Range(source.esp-bytes-0x50,bytes+0x50)||
        !Field(base,hero,0x54,transform)||!Field(base,transform,0x30,before)||!Finite(before)) return false;
    std::array<uint8_t,bytes> saved{};
    std::memcpy(saved.data(),base+source.esp-bytes,bytes);
    X86Context call;std::memcpy(&call,&source,sizeof(call));call.esp-=bytes;
    const uint32_t marker=0xfffffff0u,hero_shape=call.esp+12,body_shape=hero_shape+0x50;
    std::memset(base+call.esp,0,bytes);
    std::memcpy(base+call.esp,&marker,4);std::memcpy(base+call.esp+4,&hero,4);std::memcpy(base+call.esp+8,&other,4);
    std::memcpy(base+hero_shape+0x28,&capsule.start,sizeof(Position));
    std::memcpy(base+hero_shape+0x34,&capsule.end,sizeof(Position));
    std::memcpy(base+hero_shape+0x40,&capsule.radius,4);
    std::memcpy(base+body_shape+0x28,&center,sizeof(Position));
    std::memcpy(base+body_shape+0x34,&center,sizeof(Position));
    std::memcpy(base+body_shape+0x40,&radius,4);
    const auto previous=movement_pass;
    movement_pass={hero,other,call.esp-0x50,hero_shape,body_shape};
    x86_icall(call,base,0x1dca0);
    movement_pass=previous;
    std::memcpy(base+source.esp-bytes,saved.data(),bytes);
    return (call.eax&0xff)!=0&&Field(base,hero,0x54,transform)&&
        Field(base,transform,0x30,after)&&Finite(after)&&std::memcmp(&before,&after,sizeof(before))!=0;
}

bool HeroLimb(uint8_t* base,uint32_t limb,uint32_t hero) {
    for (unsigned depth=0;depth<32;++depth) {
        uint32_t transform=0,link=0,parent=0;
        if (!Range(limb,0x68)||!Field(base,limb,0x54,transform)||!Range(transform,0x40)) return false;
        if (limb==hero) return true;
        if (!Field(base,limb,0xc,link)||!Range(link,0x14)||!Field(base,link,8,parent)||!parent||parent==limb) return false;
        limb=parent;
    }
    return false;
}

bool AuthoredShapes(const X86Context& ctx,uint8_t* base,uint32_t hero,
                    std::array<AuthoredCapsule,32>& shapes,unsigned& count) {
    count=0;
    uint32_t compound=0,vt=0,owner=0,head=0,bounds=0,node=0,bound=0;
    if (!Field(base,hero,0xb4,compound)||!Read(base,compound,vt)||vt!=0x28d7a0||
        !Range(compound,0x34)||!Field(base,compound,4,owner)||owner!=hero||
        !Field(base,compound,0xc,head)||!Field(base,compound,0x10,bounds)||
        !Read(base,head,node)||!Read(base,bounds,bound)) return false;
    uint32_t previous=head,previous_bound=bounds;
    unsigned nodes=0;
    while (node!=head) {
        AuthoredCapsule shape{};
        uint32_t back=0,bound_back=0,next=0,next_bound=0,limb_flags=0;
        if (++nodes>32||bound==bounds||!Range(node,0x10)||!Range(bound,0x24)||
            !Field(base,node,4,back)||back!=previous||!Field(base,bound,4,bound_back)||bound_back!=previous_bound||
            !Field(base,node,8,shape.limb)||!Field(base,node,0xc,shape.shape)||
            !HeroLimb(base,shape.limb,hero)||!Read(base,shape.shape,vt)||
            !Field(base,shape.limb,0x144,limb_flags)||
            !Read(base,node,next)||!Read(base,bound,next_bound)) return false;
        if (vt==0x28d758) {
            if (!Range(shape.shape,0x50)||!Field(base,shape.shape,4,owner)||owner!=shape.limb) return false;
            for (unsigned i=0;i<count;++i) if (shapes[i].shape==shape.shape) return false;
            // Original compound narrowphase 154697 excludes this disabled limb.
            if (!(limb_flags&0x100)) {shape.bounds=bound;shapes[count++]=shape;}
        } else if (vt==0x28df68) {
            uint32_t limb_shape=0;
            // Native mesh instances may share their shape; refresh assigns owner.
            if (!Range(shape.shape,0x44)||!Field(base,shape.limb,0xd0,limb_shape)||limb_shape!=shape.shape) return false;
        } else {
            return false;
        }
        previous=node;previous_bound=bound;node=next;bound=next_bound;
    }
    uint32_t back=0,bound_back=0;
    if (node!=head||bound!=bounds||!Field(base,head,4,back)||back!=previous||
        !Field(base,bounds,4,bound_back)||bound_back!=previous_bound) return false;
    // Native validity bytes make this a no-op after the first refresh in an update.
    Invoke(ctx,base,0x1552f0,compound);
    for (unsigned i=0;i<count;++i) {
        auto& shape=shapes[i];
        if (!Field(base,shape.shape,0x28,shape.start)||!Field(base,shape.shape,0x34,shape.end)||
            !Field(base,shape.shape,0x40,shape.radius)||!Field(base,shape.bounds,0x18,shape.center)||
            !Field(base,shape.bounds,8,shape.bound)||!Finite(shape.start)||!Finite(shape.end)||
            !Finite(shape.center)||!std::isfinite(shape.radius)||shape.radius<=0||shape.radius>10) return false;
        if (!std::isfinite(shape.bound)||shape.bound<=0||shape.bound>10) return false;
    }
    return true;
}

unsigned SupplyAuthored(const X86Context& ctx,uint8_t* base,uint32_t hero,uint32_t root_shape,
                       uint32_t constraints,uint32_t capacity,const Position& origin,float search_radius) {
    uint32_t component=0,system=0;
    if (!Field(base,hero,0xb8,component)||(component&&(!Field(base,component,0x534,system)||system))) return 0;
    std::array<AuthoredCapsule,32> shapes{};
    unsigned shape_count=0;
    if (!AuthoredShapes(ctx,base,hero,shapes,shape_count)) return 0;
    unsigned visited=0;
    for (unsigned i=0;i<shape_count;++i) {
        const auto& shape=shapes[i];
        const float extent=shape.bound+search_radius;
        if (Distance2(shape.center,origin)>extent*extent) continue;
        uint32_t count=0;
        if (!Field(base,constraints,0xc,count)||count>=capacity) break;
        const auto saved=authored_pass;
        authored_pass={hero,root_shape,ctx.esi,&shape};
        Invoke(ctx,base,0x156910,ctx.esi,{root_shape});
        authored_pass=saved;
        ++visited;
        if (Tracing()) {
            static std::atomic<unsigned> rows{0};
            if (rows.load(std::memory_order_relaxed)<14&&rows.fetch_add(1,std::memory_order_relaxed)<14)
                LOGR("PHYSICS authored_capsule hero=%08X limb=%08X shape=%08X start=(%.4f,%.4f,%.4f) end=(%.4f,%.4f,%.4f) radius=%.4f samples=first14",
                     hero,shape.limb,shape.shape,shape.start.x,shape.start.y,shape.start.z,shape.end.x,shape.end.y,shape.end.z,shape.radius);
        }
    }
    return visited;
}
struct ResponseSample {
    uint32_t system = 0, entity = 0, handle = 0, bone = 0, flags = 0, before = 0, after = 0;
    uint32_t col_vtable = 0, char_vtable = 0;
    bool cached = false, supplied = false, hero_contact = false;
    uint8_t resting = 0;
    Position position{};
};
thread_local ResponseSample response_sample;
bool SampleDue() {
    if (!Tracing()) return false;
    static std::atomic<unsigned> count{0};
    if (count.load(std::memory_order_relaxed) >= 128) return false;
    thread_local auto last = std::chrono::steady_clock::time_point{};
    const auto now = std::chrono::steady_clock::now();
    if (now-last < std::chrono::milliseconds(500)) return false;
    last = now;
    return count.fetch_add(1, std::memory_order_relaxed) < 128;
}
void TracePath(unsigned stage, const char* reason, uint32_t entity, uint32_t hero,
               uint32_t flags=0, uint32_t col_vtable=0, uint32_t char_vtable=0, bool cached=false) {
    if (!Tracing()) return;
    static std::array<std::atomic<unsigned>, 8> rows{};
    if (rows[stage].load(std::memory_order_relaxed)>=4 || rows[stage].fetch_add(1,std::memory_order_relaxed)>=4) return;
    LOGR("PHYSICS hero_path stage=%s entity=%08X hero=%08X flags=%08X col_vt=%08X char_vt=%08X cached=%u samples=first4_per_stage",
         reason,entity,hero,flags,col_vtable,char_vtable,cached?1:0);
}
}  // namespace

void MinorityRagdollHeroShape(X86Context& ctx,uint8_t* base) {
    uint32_t hero=0,other=0;
    if (MovementScope(ctx,base)&&Field(base,ctx.esp,0x54,hero)&&hero==movement_pass.hero&&
        Field(base,ctx.esp,0x58,other)&&other==movement_pass.other) ctx.eax=movement_pass.hero_shape;
}
void MinorityRagdollBodyShape(X86Context& ctx,uint8_t* base) {
    if (MovementScope(ctx,base)&&ctx.ebp==movement_pass.other&&ctx.esi==movement_pass.hero_shape) ctx.eax=movement_pass.body_shape;
}
void MinorityRagdollImmovable(X86Context& ctx,uint8_t* base) {
    if (MovementLateScope(ctx,base)) ctx.eax&=0xffffff00u;
}
bool MinorityRagdollCollisionEvent(X86Context& ctx,uint8_t* base) {
    return MovementLateScope(ctx,base);
}

void MinorityHeroBodyBlock(X86Context& ctx,uint8_t* base) {
    if (!pc::PersistentPhysicsEnabled()) return;
    uint32_t hero=0,world=0,caller_world=0,handle=0,flags=0,component=0,system=0;
    uint32_t first=0,last=0,hero_shape=0,hero_char=0,vt=0,link=0,parent=0,physical=0;
    if (!World(base,hero)||!Read(base,0x2dafe8,world)||!Field(base,ctx.esp,0x14,caller_world)||caller_world!=world||
        !Registered(base,hero,handle)||!Field(base,hero,0x144,flags)||(flags&0x08000010)||
        !HeroContactController(base,hero)||
        !Field(base,hero,0xb8,component)||(component&&(!Field(base,component,0x534,system)||system))||
        !Field(base,hero,0xc,link)||(link&&(!Field(base,link,8,parent)||parent))||
        !Field(base,hero,0xd0,hero_shape)||!Capsule(base,hero_shape,hero,vt)||
        !Field(base,hero,0xd4,hero_char)||(hero_char&&!Capsule(base,hero_char,hero,vt))||
        !Field(base,hero,0x68,physical)||!Range(physical,0xa0)||
        !(Invoke(ctx,base,0x28ef0,hero)&0xff)||
        !Read(base,0x2e25c0,first)||!Read(base,0x2e25c4,last)||last<first||(last-first)%4||
        last-first>1024*4||(last!=first&&!Range(first,last-first))) return;
    std::array<AuthoredCapsule,32> shapes{};unsigned shape_count=0;
    if (!AuthoredShapes(ctx,base,hero,shapes,shape_count)||!shape_count) return;
    unsigned corrections=0;
    for (uint32_t entry=first;entry<last&&corrections<20;entry+=4) {
        uint32_t entity=0,owner=0,reverse=0,bones=0,count=0,col=0,char_col=0,other_physical=0;
        uint8_t active=0;
        if (!Read(base,entry,system)||!Read(base,system,active)||active!=1||
            !Field(base,system,0x20,entity)||entity==hero||!Registered(base,entity,handle)||
            !Field(base,entity,0xb8,component)||!Field(base,component,4,owner)||owner!=entity||
            !Field(base,component,0x534,reverse)||reverse!=system||
            !Field(base,entity,0x144,flags)||(flags&0x08000000)||
            !Field(base,entity,0x80,flags)||(flags&2)||
            !Field(base,system,0x24,vt)||vt!=0x28d65c||!Field(base,system,0x28,bones)||
            !Field(base,system,0x30,count)||!count||count>256||!Range(bones,count*0x154)||
            !HeroLimb(base,entity,entity)||!Field(base,entity,0xc,link)||(link&&(!Field(base,link,8,parent)||parent))||
            !Field(base,entity,0xd0,col)||!Capsule(base,col,entity,vt)||
            !Field(base,entity,0x68,other_physical)||(other_physical&&!Range(other_physical,0x10))||
            !Field(base,entity,0xd4,char_col)||(char_col&&!Capsule(base,char_col,entity,vt))) continue;
        Position source_origin{};
        if (!Field(base,bones,0x4c,source_origin)||!Finite(source_origin)) continue;
        bool near=false;
        for (unsigned s=0;s<shape_count;++s) {
            const float reach=shapes[s].bound+1.3f; // Native14AFA0 ragdoll search radius.
            near|=Distance2(shapes[s].center,source_origin)<=reach*reach;
        }
        if (!near||!(Invoke(ctx,base,0x2ad40,0,{entity,hero})&0xff)) continue;
        unsigned vertices=0;
        for (uint32_t index=0;index<count&&corrections<20;++index) {
            const uint32_t bone=bones+index*0x154;
            Position center{};float radius=0;uint32_t begin=0,end=0;
            if (!CurrentBonePoint(base,bone,bone+0x11c,center)||!Field(base,bone,0x128,radius)||
                !std::isfinite(radius)||radius<0||radius>10||
                !Field(base,bone,0xf8,begin)||!Field(base,bone,0xfc,end)||end<begin||(end-begin)%0x2c||
                (end-begin)/0x2c>4096||(end!=begin&&!Range(begin,end-begin))) break;
            for (unsigned s=0;s<shape_count&&corrections<20;++s) {
                if (Distance2(shapes[s].center,center)>(shapes[s].bound+radius)*(shapes[s].bound+radius)) continue;
                for (uint32_t vertex=begin;vertex<end&&corrections<20;vertex+=0x2c) {
                    Position point{};float vertex_radius=0;
                    if (++vertices>8192||!CurrentBonePoint(base,bone,vertex+0x18,point)||!Field(base,vertex,0x24,vertex_radius)||
                        !Finite(point)||!std::isfinite(vertex_radius)||vertex_radius<0||vertex_radius>10) return;
                    const float reach=shapes[s].bound+vertex_radius;
                    if (Distance2(shapes[s].center,point)>reach*reach) continue;
                    const uint32_t selected_shape=shapes[s].shape;
                    uint32_t transform=0;Position before{},after{};
                    const bool trace=Tracing()&&Field(base,hero,0x54,transform)&&Field(base,transform,0x30,before);
                    if (!MoveHeroAgainstSphere(ctx,base,hero,entity,shapes[s],point,vertex_radius)) continue;
                    ++corrections;
                    // Keep the original world mesh correction and invalidate the
                    // native compound after the original transform setter moved it.
                    Invoke(ctx,base,0x1ea40,0,{hero});
                    Invoke(ctx,base,0x155c10,hero+0xac,{0});
                    if (!AuthoredShapes(ctx,base,hero,shapes,shape_count)) return;
                    if (trace&&s<shape_count&&shapes[s].shape==selected_shape&&Field(base,hero,0x54,transform)&&Field(base,transform,0x30,after)) {
                        static std::atomic<unsigned> rows{0};
                        if (rows.load(std::memory_order_relaxed)<32&&rows.fetch_add(1,std::memory_order_relaxed)<32) {
                            const auto& cap=shapes[s];
                            const Position axis{cap.end.x-cap.start.x,cap.end.y-cap.start.y,cap.end.z-cap.start.z};
                            const float length2=Distance2(cap.start,cap.end);
                            const float dot=(point.x-cap.start.x)*axis.x+(point.y-cap.start.y)*axis.y+(point.z-cap.start.z)*axis.z;
                            const float t=length2>0?std::fmin(1.0f,std::fmax(0.0f,dot/length2)):0.0f;
                            const Position closest{cap.start.x+t*axis.x,cap.start.y+t*axis.y,cap.start.z+t*axis.z};
                            LOGR("PHYSICS hero_body_block hero=%08X entity=%08X bone=%08X displacement=(%.5f,%.5f,%.5f) remaining_gap=%.5f samples=first32",
                                 hero,entity,bone,after.x-before.x,after.y-before.y,after.z-before.z,
                                 std::sqrt(Distance2(closest,point))-cap.radius-vertex_radius);
                        }
                    }
                }
            }
        }
    }
}

void MinorityAuthoredCapsule(X86Context& ctx,uint8_t* base) {
    if (!authored_pass.capsule||!pc::PersistentPhysicsEnabled()) return;
    uint32_t processor=0,shape=0,ret=0,owner=0;
    if (ctx.ebx!=authored_pass.processor||ctx.edi!=authored_pass.root_shape||
        !Field(base,ctx.esp,0x7c,processor)||processor!=ctx.ebx||
        !Field(base,ctx.esp,0xd0,shape)||shape!=ctx.edi||
        !Field(base,ctx.esp,0xcc,ret)||ret!=0xfffffff0u||
        !Field(base,shape,4,owner)||owner!=authored_pass.hero||!Range(ctx.esp+0x34,0x2c)) return;
    const auto& geometry=*authored_pass.capsule;
    std::memcpy(base+ctx.esp+0x34,&geometry.center,sizeof(Position));
    std::memcpy(base+ctx.esp+0x40,&geometry.bound,sizeof(float));
    std::memcpy(base+ctx.esp+0x44,&geometry.start,sizeof(Position));
    std::memcpy(base+ctx.esp+0x50,&geometry.end,sizeof(Position));
    std::memcpy(base+ctx.esp+0x5c,&geometry.radius,sizeof(float));
}

void MinorityHeroRagdoll(X86Context& ctx, uint8_t* base) {
    if (!pc::PersistentPhysicsEnabled()) return;
    response_sample = {};
    uint32_t hero=0, entity=0, system=0, owner=0, handle=0, hero_handle=0, ret=0;
    uint32_t component=0, linked=0, component_owner=0, flags=0, hero_flags=0;
    uint32_t bones=0, bone_count=0, bone_vtable=0, constraints=0, count=0, capacity=0, rows=0;
    uint8_t active=0;
    if (ctx.esi != 0x2e25cc || !Field(base, ctx.esp, 12, ret) || ret != 0x14b045 ||
        !World(base, hero) || !Registered(base, hero, hero_handle) ||
        !Read(base, ctx.esi, system) || !Field(base, ctx.esi, 0x14, entity) || entity == hero ||
        !Registered(base, entity, handle) || !Field(base, system, 0x20, owner) || owner != entity ||
        !Read(base, system, active) || active != 1 ||
        !Field(base, entity, 0xb8, component) || !Field(base, component, 4, component_owner) || component_owner != entity ||
        !Field(base, component, 0x534, linked) || linked != system ||
        !Field(base, entity, 0x144, flags) || (flags & 0x08000000) ||
        !Field(base, hero, 0x144, hero_flags) ||
        !Field(base, system, 0x24, bone_vtable) || bone_vtable != 0x28d65c ||
        !Field(base, system, 0x28, bones) || !Field(base, system, 0x30, bone_count) || !bone_count || bone_count > 256 ||
        !Range(bones, bone_count*0x154) || !Field(base, system, 0x84, constraints) ||
        !Field(base, constraints, 0xc, count) || !Field(base, constraints, 8, capacity) || count > capacity ||
        capacity > kContactCapacity || !Field(base, constraints, 4, rows) || !Range(rows, capacity*0x9c)) return;
    TracePath(0,"active_owner",entity,hero,flags);
    uint32_t cache=0, begin=0, end=0;
    if (!Field(base, entity, 0xbc, cache) || !Field(base, cache, 0xc, begin) ||
        !Field(base, cache, 0x10, end) || end < begin || (end-begin)%4 || end-begin > 1024*4 ||
        (end != begin && !Range(begin, end-begin))) return;
    bool cached = false;
    for (uint32_t p=begin; p<end; p+=4) { uint32_t item=0; if (!Read(base,p,item)) return; cached |= item==hero; }
    if (!HeroContactController(base,hero)) {TracePath(7,"hero_equipment",entity,hero,flags,0,0,cached);return;}
    uint32_t col_shape=0, char_shape=0, col_vtable=0, char_vtable=0;
    const bool shapes = Field(base, hero, 0xd0, col_shape) && Field(base, hero, 0xd4, char_shape);
    const bool col_valid=shapes && Capsule(base,col_shape,hero,col_vtable);
    const bool char_valid=shapes && (!char_shape || Capsule(base,char_shape,hero,char_vtable));
    if (!col_valid || !char_valid) {TracePath(1,"capsule_rejected",entity,hero,flags,col_vtable,char_vtable,cached);return;}
    // The hero's native capsule switches still apply. The source actor's normal
    // collider is deliberately disabled by 13B850 when its bone solver takes over.
    if ((hero_flags&0x08000010) || !(Invoke(ctx,base,0x28ef0,hero)&0xff)) {TracePath(2,"hero_disabled",entity,hero,flags,col_vtable,char_vtable,cached);return;}
    if (!(Invoke(ctx,base,0x2ad40,0,{entity,hero})&0xff)) {TracePath(3,"pair_rejected",entity,hero,flags,col_vtable,char_vtable,cached);return;}
    const uint32_t shape = Invoke(ctx,base,char_shape ? 0x29d60 : 0x29db0,hero);
    if (shape != (char_shape ? char_shape : col_shape)) return;
    Position start{}, finish{}, center{}, origin{};
    uint32_t transform=0;
    float radius=0, search_radius=0;
    if (!Field(base,shape,0x28,start) || !Field(base,shape,0x34,finish) || !Field(base,shape,0x40,radius) ||
        !Field(base,hero,0x54,transform) || !Field(base,transform,0x30,center) ||
        !Field(base,ctx.esi,4,origin) || !Field(base,ctx.esi,0x10,search_radius) ||
        !Finite(start) || !Finite(finish) || !Finite(center) || !Finite(origin) ||
        !std::isfinite(radius) || radius<=0 || radius>10 ||
        !std::isfinite(search_radius) || search_radius<=0 || search_radius>10) return;
    const float extent=std::sqrt(Distance2(start,finish))+radius+search_radius;
    if (!std::isfinite(extent) || Distance2(center,origin)>extent*extent) {TracePath(4,"distant",entity,hero,flags,col_vtable,char_vtable,cached);return;}
    TracePath(5,"near",entity,hero,flags,col_vtable,char_vtable,cached);
    const bool supplied=!cached && count<capacity;
    if (supplied) Invoke(ctx,base,0x156910,ctx.esi,{shape});
    else if (!cached) TracePath(6,"contacts_full",entity,hero,flags,col_vtable,char_vtable,cached);
    SupplyAuthored(ctx,base,hero,shape,constraints,capacity,origin,search_radius);
    if (!SampleDue()) return;
    uint32_t after=0, chosen=bones;
    bool hero_contact=false;
    if (!Field(base,constraints,0xc,after) || after>capacity) return;
    for (uint32_t i=0;i<after;++i) {
        uint32_t other=0,body=0;
        if (!Field(base,rows+i*0x9c,0x44,other) || !Read(base,rows+i*0x9c,body)) return;
        if (other==hero && body>=bones && (body-bones)%0x154==0 && (body-bones)/0x154<bone_count) {chosen=body;hero_contact=true;break;}
    }
    ResponseSample sample{system,entity,handle,chosen,flags,count,after,col_vtable,char_vtable,cached,supplied,hero_contact};
    if (!Field(base,chosen,0x4c,sample.position) || !Field(base,chosen,0x14c,sample.resting)) return;
    response_sample=sample;
}

void MinorityPhysicsResponse(X86Context& ctx, uint8_t* base) {
    if (!pc::PersistentPhysicsEnabled() || !Tracing() || !response_sample.system) return;
    const auto sample=response_sample;
    response_sample={};
    Position after{},velocity{};
    uint32_t handle=0;
    uint8_t resting=0;
    if (ctx.esi!=sample.system || !Registered(base,sample.entity,handle) || handle!=sample.handle ||
        !Field(base,sample.bone,0x4c,after) || !Field(base,sample.bone,0x5c,velocity) ||
        !Field(base,sample.bone,0x14c,resting)) return;
    LOGR("PHYSICS response entity=%08X handle=%08X dead=%u cached_hero=%u supplied=%u matched_hero_contact=%u col_vt=%08X char_vt=%08X constraints=%u->%u resting=%u->%u displacement=%.6f velocity=(%.4f,%.4f,%.4f) samples=max128",
         sample.entity,sample.handle,(sample.flags&0x04000000)?1:0,sample.cached?1:0,sample.supplied?1:0,sample.hero_contact?1:0,
         sample.col_vtable,sample.char_vtable,sample.before,sample.after,sample.resting,resting,
         std::sqrt(Distance2(sample.position,after)),velocity.x,velocity.y,velocity.z);
}

bool MinorityHeroLowerCap(X86Context& ctx, uint8_t* base) {
    if (!pc::PersistentPhysicsEnabled() || ctx.eax!=0) return false;
    uint32_t hero=0,shape=0,vtable=0,processor=0,system=0,entity=0,owner=0,handle=0,hero_handle=0,ret=0;
    uint32_t component=0,component_owner=0,linked=0,flags=0,hero_flags=0;
    uint32_t hero_component=0,hero_system=0,bones=0,bone_count=0,bone_vtable=0,begin=0,end=0;
    uint32_t constraints=0,count=0,capacity=0,row_buffer=0;
    uint8_t active=0;
    if (!World(base,hero) || !Registered(base,hero,hero_handle) ||
        !Field(base,ctx.esp,0xd0,shape) || shape!=ctx.edi || !Capsule(base,shape,hero,vtable) ||
        !Field(base,ctx.esp,0x7c,processor) || processor!=0x2e25cc ||
        !Field(base,ctx.esp,0xcc,ret) || (ret!=0x156fc1 && ret!=0xfffffff0u) ||
        !Read(base,processor,system) || !Field(base,processor,0x14,entity) || entity==hero ||
        !Registered(base,entity,handle) || !Field(base,system,0x20,owner) || owner!=entity ||
        !Read(base,system,active) || active!=1 ||
        !Field(base,entity,0xb8,component) || !Field(base,component,4,component_owner) || component_owner!=entity ||
        !Field(base,component,0x534,linked) || linked!=system ||
        !Field(base,entity,0x144,flags) || (flags&0x08000000) ||
        !Field(base,hero,0x144,hero_flags) || (hero_flags&0x08000010) ||
        !Field(base,hero,0x80,hero_flags) || !(hero_flags&2) ||
        !HeroContactController(base,hero) ||
        !Field(base,hero,0xb8,hero_component) ||
        (hero_component && (!Field(base,hero_component,0x534,hero_system) || hero_system)) ||
        !Field(base,system,0x24,bone_vtable) || bone_vtable!=0x28d65c ||
        !Field(base,system,0x28,bones) || !Field(base,system,0x30,bone_count) || !bone_count || bone_count>256 ||
        !Field(base,system,0x84,constraints) || !Field(base,constraints,0xc,count) ||
        !Field(base,constraints,8,capacity) || count>=capacity || capacity>kContactCapacity ||
        !Field(base,constraints,4,row_buffer) || !row_buffer || count>(UINT32_MAX-row_buffer)/0x9c || !Range(row_buffer+count*0x9c,0x9c) ||
        ctx.ebx<bones || (ctx.ebx-bones)%0x154 || (ctx.ebx-bones)/0x154>=bone_count ||
        !Range(ctx.ebx,0x154) || !Range(ctx.ebp,0x2c) ||
        ctx.ebx>UINT32_MAX-0x108 || ctx.esi!=ctx.ebx+0x108 ||
        !Field(base,ctx.ebx,0xf8,begin) || !Field(base,ctx.ebx,0xfc,end) || end<begin || (end-begin)%0x2c ||
        ctx.ebp<begin || ctx.ebp>=end || (ctx.ebp-begin)%0x2c) return false;
    Position start{},finish{},closest{};
    float distance2=0,radius=0,vertex_radius=0;
    if (!Field(base,ctx.esp,0x44,start) || !Field(base,ctx.esp,0x50,finish) ||
        !Field(base,ctx.esp,0x6c,closest) || !Finite(start) || !Finite(finish) || !Finite(closest) ||
        !std::isfinite(Distance2(start,finish)) || Distance2(start,finish)<0.0001f || std::memcmp(&start,&closest,sizeof(start))!=0 ||
        !Field(base,ctx.esp,0x80,distance2) || !std::isfinite(distance2) || distance2<0 ||
        !Field(base,ctx.esp,0x5c,radius) || !std::isfinite(radius) || radius<=0 || radius>10 ||
        !Field(base,ctx.ebp,0x24,vertex_radius) || !std::isfinite(vertex_radius) || vertex_radius<0 || vertex_radius>10 ||
        distance2>(radius+vertex_radius)*(radius+vertex_radius)) return false;
    // 143660 has already produced a valid first-endpoint closest point/distance.
    // Reuse the native radius/normal/append path; do not alter geometry or state.
    static std::atomic<unsigned> rows{0};
    Trace("hero_lower_cap",entity,hero,rows);
    return true;
}

void MinorityPhysicsGeometry(X86Context& ctx, uint8_t* base) {
    if (!pc::PersistentPhysicsEnabled() || !Tracing()) return;
    static std::atomic<unsigned> rows{0};
    if (rows.load(std::memory_order_relaxed)>=256) return;
    thread_local auto last=std::chrono::steady_clock::time_point{};
    const auto now=std::chrono::steady_clock::now();
    if (now-last<std::chrono::seconds(1)) return;
    uint32_t hero=0,shape=0,shape_owner=0,processor=0,system=0,entity=0,owner=0,handle=0;
    uint32_t component=0,component_owner=0,linked=0,bones=0,bone_count=0,flags=0;
    if (!World(base,hero) || !Field(base,ctx.esp,0xd0,shape) || !Field(base,shape,4,shape_owner) || shape_owner!=hero ||
        !Field(base,ctx.esp,0x7c,processor) || processor!=0x2e25cc || !Read(base,processor,system) ||
        !Field(base,processor,0x14,entity) || !Registered(base,entity,handle) ||
        !Field(base,system,0x20,owner) || owner!=entity || !Field(base,entity,0xb8,component) ||
        !Field(base,component,4,component_owner) || component_owner!=entity ||
        !Field(base,component,0x534,linked) || linked!=system || !Field(base,entity,0x144,flags) ||
        !Field(base,system,0x28,bones) || !Field(base,system,0x30,bone_count) || !bone_count || bone_count>256 ||
        !Range(bones,bone_count*0x154)) return;
    Position start{},finish{},center{},origin{};
    float radius=0,bound=0,search_radius=0;
    if (!Field(base,ctx.esp,0x44,start) || !Field(base,ctx.esp,0x50,finish) ||
        !Field(base,ctx.esp,0x34,center) || !Field(base,ctx.esp,0x5c,radius) ||
        !Field(base,ctx.esp,0x40,bound) || !Field(base,processor,4,origin) || !Field(base,processor,0x10,search_radius) ||
        !Finite(start) || !Finite(finish) || !Finite(center) || !Finite(origin) ||
        !std::isfinite(radius) || !std::isfinite(bound) || !std::isfinite(search_radius) || radius<=0 || bound<=0) return;
    const bool system_cull=Distance2(center,origin)>(bound+search_radius)*(bound+search_radius);
    if (system_cull) return; // Record the physically near case, not unrelated bodies across the level.
    const Position delta{finish.x-start.x,finish.y-start.y,finish.z-start.z};
    const float length2=Distance2(start,finish);
    std::array<unsigned,3> overlaps{};
    uint32_t vertices=0,culled_bones=0,closest_bone=0,closest_class=0;
    float closest_gap=1000000.0f,closest_radius=0;
    Position closest_point{};
    uint8_t resting=0;
    last=now; // Malformed vertex data must not retry the expensive scan every frame.
    for (uint32_t index=0;index<bone_count;++index) {
        const uint32_t bone=bones+index*0x154;
        Position body_center{};
        float body_radius=0;
        uint32_t begin=0,end=0;
        if (!Field(base,bone,0x104,body_center) || !Field(base,bone,0x128,body_radius) ||
            !Finite(body_center) || !std::isfinite(body_radius) || body_radius<0 ||
            !Field(base,bone,0xf8,begin) || !Field(base,bone,0xfc,end) || end<begin || (end-begin)%0x2c ||
            (end-begin)/0x2c>4096 || (end!=begin&&!Range(begin,end-begin))) return;
        if (Distance2(center,body_center)>(bound+body_radius)*(bound+body_radius)) {++culled_bones;continue;}
        for (uint32_t p=begin;p<end;p+=0x2c) {
            Position point{};float vertex_radius=0;
            if (++vertices>8192 || !Read(base,p,point) || !Field(base,p,0x24,vertex_radius) ||
                !Finite(point) || !std::isfinite(vertex_radius) || vertex_radius<0) return;
            const float dot=(point.x-start.x)*delta.x+(point.y-start.y)*delta.y+(point.z-start.z)*delta.z;
            const uint32_t kind=dot<0 || length2<0.0001f ? 0u : dot>length2 ? 2u : 1u;
            const float t=kind==0 ? 0.0f : kind==2 ? 1.0f : dot/length2;
            const Position closest{start.x+t*delta.x,start.y+t*delta.y,start.z+t*delta.z};
            const float gap=std::sqrt(Distance2(point,closest))-radius-vertex_radius;
            if (gap<=0) ++overlaps[kind];
            if (gap<closest_gap) {
                closest_gap=gap;closest_bone=index;closest_class=kind;closest_point=point;closest_radius=vertex_radius;
                if (!Field(base,bone,0x14c,resting)) return;
            }
        }
    }
    uint32_t hero_component=0,hero_system=0;
    if (!Field(base,hero,0xb8,hero_component) || (hero_component&&!Field(base,hero_component,0x534,hero_system))) return;
    last=now;
    if (rows.fetch_add(1,std::memory_order_relaxed)>=256) return;
    LOGR("PHYSICS geometry entity=%08X handle=%08X dead=%u shape=%08X hero_system=%08X synthetic=%u start=(%.4f,%.4f,%.4f) end=(%.4f,%.4f,%.4f) radius=%.4f center=(%.4f,%.4f,%.4f) bound=%.4f bones=%u culled=%u vertices=%u overlaps_start=%u interior=%u endcap=%u closest_gap=%.5f closest_class=%u bone=%u vertex=(%.4f,%.4f,%.4f) vertex_radius=%.4f resting=%u samples=max256",
         entity,handle,(flags&0x04000000)?1:0,shape,hero_system,hero_system?1:0,start.x,start.y,start.z,finish.x,finish.y,finish.z,radius,
         center.x,center.y,center.z,bound,bone_count,culled_bones,vertices,overlaps[0],overlaps[1],overlaps[2],closest_gap,closest_class,
         closest_bone,closest_point.x,closest_point.y,closest_point.z,closest_radius,resting);
}

void MinorityPhysicsPool(X86Context& ctx, uint8_t* base) {
    // Reserve once, even with persistence off: live toggles cannot relocate bodies.
    if (!Constructor(base, ctx)) return;
    uint32_t vtable = 0, argument = 0, expected = 0, capacity = 0, expected_vtable = 0;
    switch (ctx.ecx) {
        case kPropSystem: expected = 60; capacity = kPropCapacity; expected_vtable = 0x28d65c; break;
        case kPropSystem + 0x10: expected = 60; capacity = kPropCapacity; expected_vtable = 0x28d858; break;
        case kPropSystem + 0x20: expected = 500; capacity = kContactCapacity; expected_vtable = 0x28d718; break;
        case kPropSystem + 0x30: expected = 500; capacity = kContactCapacity; expected_vtable = 0x28d724; break;
        default: return;
    }
    if (!Read(base, ctx.ecx, vtable) || vtable != expected_vtable ||
        ((ctx.ecx - kPropSystem) & 0x10 ? ctx.eax : ctx.edx) != expected_vtable ||
        !Read(base, ctx.esp, argument) || argument != expected) return;
    std::memcpy(base + ctx.esp, &capacity, sizeof(capacity));
}

void MinorityPhysicsEvents(X86Context& ctx, uint8_t* base) {
    uint32_t bytes = 0, capacity = 0;
    if (!Constructor(base, ctx) || !Read(base, ctx.esp, bytes) || bytes != 50 * 36 ||
        !Read(base, 0x2b5e1c, capacity) || capacity != 50) return;
    bytes = kContactCapacity * 36;
    std::memcpy(base + ctx.esp, &bytes, sizeof(bytes));
    std::memcpy(base + 0x2b5e1c, &kContactCapacity, sizeof(kContactCapacity));
}

void MinorityPhysicsPoolsReady(X86Context& ctx, uint8_t* base) {
    if (ctx.ecx != kPropSystem || !Constructor(base, ctx)) return;
    constexpr uint32_t strides[] = {0x154, 0x5c, 0x9c, 0xa4};
    uint32_t total_bytes = 4; // Native body array stores its element count before the buffer.
    bool valid = true;
    for (uint32_t index = 0; index < 4; ++index) {
        uint32_t capacity = 0, begin = 0;
        const uint32_t expected = index < 2 ? kPropCapacity : kContactCapacity;
        valid &= Field(base, kPropSystem, index * 16 + 8, capacity) && capacity == expected &&
                 Field(base, kPropSystem, index * 16 + 4, begin) && Range(begin, expected * strides[index]);
        total_bytes += expected * strides[index];
    }
    uint32_t events = 0, capacity = 0;
    valid &= Read(base, 0x2b5e18, events) && Read(base, 0x2b5e1c, capacity) &&
             capacity == kContactCapacity && Range(events, kContactCapacity * 36);
    total_bytes += kContactCapacity * 36;
    if (!valid) {
        LOGE("PHYSICS startup pool allocation/contract failed before native body linking");
        std::abort();
    }
    LOGR("PHYSICS pools props=%u constraints_each=%u events=%u bytes=%u extra_bytes=3171000",
         kPropCapacity, kContactCapacity, kContactCapacity, total_bytes);
}

bool MinorityPhysicsEventFull(X86Context& ctx, uint8_t* base) {
    uint32_t capacity = 0, count = 0;
    // This boundary is reached only for a new pair. Existing-pair impulse updates
    // have already branched away, and must remain available even at capacity.
    if (!Read(base, 0x2b5e1c, capacity) || !Read(base, 0x2b5e20, count) ||
        count != ctx.edi || count < capacity) return false;
    static std::atomic<unsigned> rows{0};
    if (diag::Enabled && rows.fetch_add(1, std::memory_order_relaxed) < 4)
        LOGR("PHYSICS event capacity reached count=%u capacity=%u; new pair notification skipped", count, capacity);
    return true;
}

bool MinorityWindowDeathfall(X86Context& ctx, uint8_t* base) {
    // Native per-occupant box triggers kill first, then request immediate deletion.
    // Retain the fall through the original off-screen/distance cleanup request.
    uint32_t actor=0,source=0,ret=0,event=0,hero=0,handle=0,actor_handle=0;
    uint32_t manager=0,actual=0,generation=0,vt=0,type=0,flags=0,backref=0;
    uint32_t body=0,body_state=0,entity_flags=0,component=0,system=0,owner=0;
    float health=0;
    bool eligible=false;
    const bool enabled=pc::PersistentPhysicsEnabled();
    if (!enabled&&!Tracing()) return false;
    if (Field(base,ctx.esp,0x10,actor)&&Field(base,ctx.esp,0x88,source)&&
        Field(base,ctx.esp,0x80,ret)&&ret==0x62379&&
        Field(base,ctx.esp,0x84,event)&&event==0x300&&
        World(base,hero)&&ctx.esi!=hero&&Registered(base,ctx.esi,handle)&&
        Field(base,ctx.esi,0x138,actor_handle)&&Read(base,0x2dc80c,manager)) {
        const uint32_t actor_slot=(actor_handle>>3)&0x3ff;
        uint32_t source_handle=0,source_flags=0;
        if (actor_slot<512&&Field(base,manager,0x40+actor_slot*8,actual)&&actual==actor&&
            Field(base,manager,0x44+actor_slot*8,generation)&&generation==(actor_handle>>13)&&
            Read(base,actor,vt)&&vt==0x2880b8&&Field(base,actor,0x18,type)&&type==17&&
            Field(base,actor,0x38,backref)&&backref==handle&&
            Field(base,actor,0x3c,flags)&&(flags&1)&&
            Field(base,ctx.esi,0x154,health)&&std::isfinite(health)&&health<=0&&
            Read(base,source,vt)&&vt==0x287d2c&&Field(base,source,0x18,type)&&type==2&&
            Field(base,source,0x38,source_flags)&&(source_flags&0x40)&&
            Field(base,source,0x10,source_handle)) {
            const uint32_t source_slot=(source_handle>>3)&0x3ff;
            eligible=source_slot<512&&Field(base,manager,0x40+source_slot*8,actual)&&actual==source&&
                Field(base,manager,0x44+source_slot*8,generation)&&generation==(source_handle>>13)&&
                Field(base,ctx.esi,0x130,body)&&Field(base,body,0x30,body_state)&&
                Field(base,ctx.esi,0x144,entity_flags)&&
                ((entity_flags&0x44000000)||body_state==0x13||body_state==8)&&
                Field(base,ctx.esi,0xb8,component)&&Field(base,component,4,owner)&&owner==ctx.esi&&
                Field(base,component,0x534,system)&&Field(base,system,0x20,owner)&&owner==ctx.esi;
        }
    }
    static std::atomic<unsigned> rows{0};
    if (Tracing()&&rows.load(std::memory_order_relaxed)<128&&
        rows.fetch_add(1,std::memory_order_relaxed)<128)
        LOGR("PHYSICS event=window_deathfall entity=%08X handle=%08X actor=%08X source=%08X "
             "health=%.3f actor_flags=%08X body=%08X state=%u entity_flags=%08X system=%08X "
             "persistent=%u eligible=%u path=%s samples=first128",ctx.esi,handle,actor,source,
             health,flags,body,body_state,entity_flags,system,unsigned(enabled),unsigned(eligible),
             enabled&&eligible?"native_deferred":"native_immediate");
    return enabled&&eligible;
}

namespace robot_ragdoll {
struct Scope { uint8_t* base = nullptr; uint32_t component = 0; };
thread_local Scope activation;
bool Bone(uint8_t* base, uint32_t entity, uint32_t bone, uint32_t key) {
    uint32_t actual = 0, matrix = 0; std::array<float, 16> pose{};
    if (!Field(base, bone, 0x5c, actual) || actual != key ||
        !Field(base, bone, 0x54, matrix) || !Read(base, matrix, pose)) return false;
    for (float v : pose) if (!std::isfinite(v)) return false;
    for (unsigned depth = 0; bone && depth < 64; ++depth) {
        if (bone == entity) return true;
        uint32_t link = 0;
        if (!Field(base, bone, 0xc, link) || !Field(base, link, 8, bone)) return false;
    }
    return false;
}
}

// Native corpse_mgr::add epilogue119BA: the robot's authored death animation,
// death event and AI shutdown have completed. Keep their original state.
void MinorityRobotCorpsePhysics(X86Context& ctx, uint8_t* base) {
    if (!pc::PersistentPhysicsEnabled() || robot_ragdoll::activation.base) return;
    uint32_t hero = 0, handle = 0, caller = 0, manager = 0, stack_manager = 0, kind = 0, current = 0;
    uint32_t flags = 0, body = 0, state = 0, body_flags = 0, props = 0, tag = 0;
    uint32_t component = 0, owner = 0, system = 0, knockdown = 0;
    float health = 0, sample_dt = 0;
    if (!World(base, hero) || ctx.esi == hero ||
        !Field(base, ctx.esp, 8, caller) || caller != 0xbc183 ||
        !Read(base, 0x2dae7c, manager) || !Field(base, ctx.esp, 4, stack_manager) || stack_manager != manager ||
        !Read(base, manager, kind) || kind != 1 || !Registered(base, ctx.esi, handle) ||
        !Field(base, ctx.esp, 0xc, current) || current != handle ||
        !Field(base, ctx.esi, 0x140, props) || !Field(base, props, 8, tag) || tag != 0x424f5431 ||
        !Field(base, props, 0x28, kind) || kind != 2 ||
        !Field(base, ctx.esi, 0x154, health) || !std::isfinite(health) || health > 0 ||
        !Field(base, ctx.esi, 0x144, flags) || !(flags & 0x04000000) || (flags & 0x08000010) ||
        !Field(base, ctx.esi, 0x130, body) || !Field(base, body, 0x30, state) || state != 1 ||
        !Field(base, body, 0x54, knockdown) || knockdown ||
        !Field(base, body, 0x130, body_flags) || !(body_flags & 0x20) ||
        !Field(base, ctx.esi, 0xb8, component) || !Field(base, component, 4, owner) || owner != ctx.esi ||
        !Field(base, component, 0x534, system) || system ||
        !Field(base, component, 0x530, sample_dt) || !std::isfinite(sample_dt) || sample_dt <= 0) return;
    constexpr uint32_t keys[] = {3, 1, 0xd, 0xe, 6, 7, 0x10, 0x11, 9, 0xa};
    for (unsigned i = 0; i < std::size(keys); ++i) {
        uint32_t bone = 0;
        if (!Field(base, component, 0x508 + i * 4, bone) || !robot_ragdoll::Bone(base, ctx.esi, bone, keys[i])) return;
        // Native13AFD0 derives initial body velocity from these two animation
        // samples and divides by530. Do not start from an absent sample history.
        for (uint32_t offset : {0x8u, 0x288u}) {
            std::array<float, 16> pose{};
            if (!Field(base, component, offset + i * 0x40, pose)) return;
            for (float v : pose) if (!std::isfinite(v)) return;
        }
    }
    // 13C990 alone uses0x28DC guest-stack bytes. Check the fixed frame and
    // headroom before invoking it; a rejected stack is not an allocation attempt.
    if (ctx.esp < 0x4000 || !Range(ctx.esp - 0x4000, 0x4000)) return;
    robot_ragdoll::activation = {base, component};
    Invoke(ctx, base, 0x141580, component, {1});
    robot_ragdoll::activation = {};
    static std::atomic<unsigned> rows{0};
    if (diag::Enabled && rows.fetch_add(1, std::memory_order_relaxed) < 16) {
        Field(base, component, 0x534, system);
        LOGR("PHYSICS event=robot_corpse entity=%08X handle=%08X component=%08X system=%08X path=%s samples=first16",
             ctx.esi, handle, component, system, system ? "native_ragdoll" : "allocation_failed");
    }
}

// Original141580 assumes success even on its explicit allocation-null branch.
// Only this activation may take the existing clean epilogue on that branch.
bool MinorityRobotPhysicsAllocationFailed(X86Context& ctx, uint8_t* base) {
    return base && robot_ragdoll::activation.base == base &&
           robot_ragdoll::activation.component == ctx.edi && ctx.eax == 0;
}

void MinorityPersistentCorpseGroupMember(X86Context& ctx, uint8_t* base) {
    if (!base || !ctx.eax || !pc::PersistentPhysicsEnabled()) return;
    uint32_t hero=0, handle=0, listed=0, flags=0, body=0, body_flags=0;
    if (!World(base,hero) || ctx.eax==hero || !Registered(base,ctx.eax,handle) ||
        !Field(base,ctx.edi,8,listed) || listed!=handle ||
        !Field(base,ctx.eax,0x144,flags) || !(flags&0x04000000) ||
        !Field(base,ctx.eax,0x130,body) || !Field(base,body,0x130,body_flags) ||
        !(body_flags&0x20)) return;
    // D8DA9 follows the original handle lookup in the group's member recount.
    // Its missing-member branch removes only the group-list node, not the entity.
    // Let native code maintain the count and emit OnAllMembersDead normally.
    static std::atomic<unsigned> rows{0};
    Trace("corpse_group_removed",ctx.eax,handle,rows);
    ctx.eax=0;
}

bool MinorityKeepCorpse(X86Context& ctx, uint8_t* base) {
    if (!pc::PersistentPhysicsEnabled()) return false;
    uint32_t hero = 0, element = 0, flags = 0, handle = 0, recorded_handle = 0;
    uint32_t manager = 0, manager_kind = 0, caller_manager = 0, ret = 0, entity_flags = 0;
    uint32_t body = 0, body_flags = 0;
    if (!World(base, hero) || ctx.esi == hero ||
        !Field(base, ctx.esp, 0x14, ret) || ret != 0x11b97 ||
        !Read(base, 0x2dae7c, manager) || !Field(base, ctx.esp, 0x28, caller_manager) ||
        manager != caller_manager || !Read(base, manager, manager_kind) || manager_kind != 1 ||
        !Field(base, ctx.esp, 0xc, element) ||
        !Field(base, element, 0x10, flags) || (flags & 0xe) ||
        !Field(base, element, 8, recorded_handle) || !Registered(base, ctx.esi, handle) ||
        handle != recorded_handle || !Field(base, ctx.esi, 0x144, entity_flags) ||
        !(entity_flags & 0x04000000) || (entity_flags & 0x08000000) ||
        !Field(base, ctx.esi, 0x130, body) || !Field(base, body, 0x130, body_flags) ||
        !(body_flags & 0x20)) return false;
    // Skip only the settled-corpse freeze/fade transition; reactions still update.
    static std::atomic<unsigned> rows{0};
    Trace("keep_corpse", ctx.esi, handle, rows);
    return true;
}

bool MinorityKeepProp(X86Context& ctx, uint8_t* base) {
    if (!pc::PersistentPhysicsEnabled()) return false;
    uint32_t hero = 0, vtable = 0, entity = 0, controller = 0, handle = 0, flags = 0, ret = 0;
    float remaining = 0;
    if (!World(base, hero) || !Read(base, ctx.edi, vtable) || vtable != 0x287830 ||
        !Field(base, ctx.esp, 8, ret) || ret != 0x5cc18 ||
        !Field(base, ctx.edi, 0x44, entity) || entity == hero ||
        !Field(base, entity, 0x13c, controller) || controller != ctx.edi ||
        !Registered(base, entity, handle) || !Field(base, ctx.edi, 0x64, flags) || !(flags & 2) ||
        !Field(base, ctx.edi, 0x60, remaining) || !std::isfinite(remaining) || remaining <= 0) return false;
    // Keep the pending fade request so disabling the option resumes native cleanup.
    static std::atomic<unsigned> rows{0};
    Trace("keep_prop", entity, handle, rows);
    return true;
}

void MinorityPhysicsContact(X86Context& ctx, uint8_t* base) {
    if (!pc::PersistentPhysicsEnabled() || !Tracing()) return;
    uint32_t hero = 0, processor = 0, shape = 0, other = 0, entity = 0, flags = 0, handle = 0;
    uint32_t system = 0, owner = 0, constraints = 0, count = 0, capacity = 0, begin = 0, ret = 0;
    if (!Field(base, ctx.esp, 4, ret) || ret != 0x156dc6 || !World(base, hero) ||
        !Field(base, ctx.esp, 0xa8, processor) || processor != 0x2e25cc ||
        !Field(base, ctx.esp, 0xfc, shape) || !Field(base, shape, 4, other) || other != hero ||
        !Field(base, processor, 0x14, entity) || entity == hero || !Registered(base, entity, handle) ||
        !Field(base, entity, 0x144, flags) || (flags & 0x08000000) ||
        !Read(base, processor, system) || !Field(base, system, 0x20, owner) || owner != entity ||
        !Field(base, system, 0x84, constraints) || constraints != ctx.ecx ||
        !Field(base, constraints, 0xc, count) || !Field(base, constraints, 8, capacity) ||
        count >= capacity || capacity > kContactCapacity || ctx.edx != count + 1 ||
        !Field(base, constraints, 4, begin) || count > (UINT32_MAX - begin) / 0x9c ||
        ctx.eax != begin + count * 0x9c) return;
    // Native append passed its capacity check and is committing a hero capsule contact.
    static std::atomic<unsigned> rows{0};
    Trace("hero_capsule_contact", entity, hero, rows);
}
