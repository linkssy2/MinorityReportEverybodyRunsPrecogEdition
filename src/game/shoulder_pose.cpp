#include "shoulder_pose.h"
#include "kernel/memory.h"
#include "cpu/x86_context.h"
#include "../../generated/private/unarmed_locomotion_data.h"
#include "../../generated/private/reload_pose_data.h"
#include "../../generated/private/turn_pose_data.h"
#include "../../generated/private/nicki_pose_data.h"
#include "../../generated/private/crouch_pose_data.h"
#include <array>
#include <cstring>

namespace shoulder_pose {
namespace {
struct Variant {uint8_t* base=nullptr;uint32_t address=0;std::array<uint32_t,64> bones{};bool valid=false;};
thread_local std::array<Variant,std::size(shoulder_pose_data::clips)> variants;
thread_local std::array<Variant,std::size(reload_pose_data::clips)> reload_variants;
thread_local std::array<Variant,std::size(turn_pose_data::clips)> turn_variants;
thread_local std::array<Variant,std::size(nicki_pose_data::clips)> nicki_turn_variants;
thread_local std::array<Variant,std::size(crouch_pose_data::clips)> crouch_variants;
template<class T> bool Read(uint8_t* base,uint32_t at,T& value) {
    if(!base||!at||at>UINT32_MAX-(sizeof(T)-1))return false;
    const uint32_t end=at+sizeof(T)-1;
    for(uint32_t p=at&~(mem::kPage-1);;p+=mem::kPage){
        if(!mem::IsCommitted(p))return false;
        if(p==(end&~(mem::kPage-1)))break;
    }
    std::memcpy(&value,base+at,sizeof(value));return true;
}
uint32_t Get(const uint8_t* p,uint32_t offset){uint32_t v;std::memcpy(&v,p+offset,4);return v;}
void Put(uint8_t* p,uint32_t offset,uint32_t value){std::memcpy(p+offset,&value,4);}
// Same pointer fixups as original12F7D0. Bone IDs come from the already-loaded
// matching retail clip, avoiding a second global name-registry owner.
void Relocate(uint8_t* bytes,uint32_t address,uint32_t count,const std::array<uint32_t,64>& ids) {
    bytes[0]='Z';
    for(uint32_t i=0;i<count;++i){
        const uint32_t meta=0x30+i*0x38;
        Put(bytes,meta,ids[i]);Put(bytes,meta+4,0);
        for(uint32_t offset:{0x20u,0x24u})if(const uint32_t child=Get(bytes,meta+offset))Put(bytes,meta+offset,address+0x30+child*0x38);
        const uint32_t track=Get(bytes,meta+0x28);
        if(track){
            Put(bytes,meta+0x28,address+track);
            for(uint32_t offset:{8u,12u,16u})if(const uint32_t channel=Get(bytes,track+offset)){
                Put(bytes,track+offset,address+channel);
                if(!(Get(bytes,track+4)&0x80))Put(bytes,channel+4,address+channel+8);
            }
        }
        for(uint32_t offset:{0x2cu,0x30u})if(const uint32_t events=Get(bytes,meta+offset)){
            Put(bytes,meta+offset,address+events);Put(bytes,events+0xc,address+events+0x10);
        }
    }
}
template<class Data> uint32_t Prepare(uint8_t* base,uint32_t original,const Data& data,Variant& entry,bool partial) {
        uint32_t count=0;float duration=0;uint8_t loaded=0;std::array<uint32_t,64> ids{};
        if(original>UINT32_MAX-0x30-64*0x38||!Read(base,original,loaded)||loaded!='Z'||
           !Read(base,original+0x14,count)||count!=data.bones||count>ids.size()||
           !Read(base,original+0x10,duration)||duration!=data.duration)return 0;
        for(uint32_t n=0;n<count;++n)if(!Read(base,original+0x30+n*0x38,ids[n])||
            ((n||partial)?ids[n]>32767:ids[n]!=UINT32_MAX))return 0;
        // Compare the complete retail clip after the original loader's fixups.
        // shortcut: Nara shares the forward clip with a different rig; its arm pose needs separate visual validation.
        std::array<uint8_t,32768> expected{};
        if(data.original_size>expected.size()||original>UINT32_MAX-data.original_size)return 0;
        const uint32_t last=(original+data.original_size-1)&~(mem::kPage-1);
        for(uint32_t page=original&~(mem::kPage-1);;page+=mem::kPage){
            if(!mem::IsCommitted(page))return 0;
            if(page==last)break;
        }
        std::memcpy(expected.data(),data.original,data.original_size);Relocate(expected.data(),original,count,ids);
        if(std::memcmp(expected.data(),base+original,data.original_size))return 0;
        if(entry.valid&&entry.address&&entry.base==base){
            // Never reuse a prepared rig against different dictionary IDs. The
            // native clip is a coherent fallback; active variants stay immutable.
            return entry.bones==ids?entry.address:0;
        }
        const uint32_t allocation=entry.base==base&&entry.address?entry.address:mem::AllocSystem(data.size);
        if(!allocation)return 0;
        std::memcpy(base+allocation,data.data,data.size);Relocate(base+allocation,allocation,count,ids);
        entry={base,allocation,ids,true};return allocation;
}
}
uint32_t Clip(uint8_t* base,uint32_t original,const char* name,bool armed) {
    for(unsigned i=0;i<variants.size();++i){
        const auto& data=shoulder_pose_data::clips[i];if(data.armed!=armed||std::strcmp(name,data.name))continue;
        return Prepare(base,original,data,variants[i],false);
    }
    return 0;
}
uint32_t ReloadClip(uint8_t* base,uint32_t original,const char* name,unsigned rig) {
    for(unsigned i=0;i<reload_variants.size();++i){
        const auto& data=reload_pose_data::clips[i];if(data.rig!=rig||std::strcmp(name,data.name))continue;
        // These exact retail resources have a named SPINE root, not the empty
        // locomotion root. Complete byte/ID matching still precedes relocation.
        return Prepare(base,original,data,reload_variants[i],true);
    }
    return 0;
}
bool ReloadOwned(uint8_t* base,uint32_t clip){
    if(!clip)return false;
    for(const auto& entry:reload_variants)if(entry.valid&&entry.base==base&&entry.address==clip)return true;
    return false;
}
uint32_t TurnClip(uint8_t* base,uint32_t original,const char* name,int direction){
    for(unsigned i=0;i<nicki_turn_variants.size();++i){
        const auto& data=nicki_pose_data::clips[i];
        if(data.direction!=direction||std::strcmp(name,data.name))continue;
        return Prepare(base,original,data,nicki_turn_variants[i],false);
    }
    for(unsigned i=0;i<turn_variants.size();++i){
        const auto& data=turn_pose_data::clips[i];
        if(data.direction!=direction||std::strcmp(name,data.name))continue;
        return Prepare(base,original,data,turn_variants[i],false);
    }
    return 0;
}
bool TurnOwned(uint8_t* base,uint32_t clip){
    if(!clip)return false;
    for(const auto& entry:nicki_turn_variants)if(entry.valid&&entry.base==base&&entry.address==clip)return true;
    for(const auto& entry:turn_variants)if(entry.valid&&entry.base==base&&entry.address==clip)return true;
    return false;
}
uint32_t CrouchClip(uint8_t* base,uint32_t original,const char* name){
    for(unsigned i=0;i<crouch_variants.size();++i){
        const auto& data=crouch_pose_data::clips[i];if(std::strcmp(name,data.name))continue;
        return Prepare(base,original,data,crouch_variants[i],false);
    }
    return 0;
}
bool CrouchOwned(uint8_t* base,uint32_t clip){
    if(!clip)return false;
    for(const auto& entry:crouch_variants)if(entry.valid&&entry.base==base&&entry.address==clip)return true;
    return false;
}
bool Owned(uint8_t* base,uint32_t clip){
    if(!clip)return false;
    for(const auto& entry:variants)if(entry.valid&&entry.base==base&&entry.address==clip)return true;
    return false;
}
bool Matches(uint8_t* base,uint32_t clip,bool armed){
    if(!clip)return false;
    for(unsigned i=0;i<variants.size();++i){const auto& entry=variants[i];
        if(entry.valid&&entry.base==base&&entry.address==clip)return shoulder_pose_data::clips[i].armed==armed;
    }
    return false;
}
bool Active(uint8_t* base){
    for(const auto& entry:variants)if(entry.valid&&entry.base==base)return true;
    for(const auto& entry:crouch_variants)if(entry.valid&&entry.base==base)return true;
    return false;
}
}
void MinorityShoulderUnarmedWorldEnded(X86Context&,uint8_t* base){
    // A2C40 follows complete game/entity/animation-tree destruction and precedes
    // dictionary unloading. No old sampler can retain these raw buffers now.
    for(auto& entry:shoulder_pose::variants)if(entry.base==base)entry.valid=false;
    for(auto& entry:shoulder_pose::reload_variants)if(entry.base==base)entry.valid=false;
    for(auto& entry:shoulder_pose::turn_variants)if(entry.base==base)entry.valid=false;
    for(auto& entry:shoulder_pose::nicki_turn_variants)if(entry.base==base)entry.valid=false;
    for(auto& entry:shoulder_pose::crouch_variants)if(entry.base==base)entry.valid=false;
}
