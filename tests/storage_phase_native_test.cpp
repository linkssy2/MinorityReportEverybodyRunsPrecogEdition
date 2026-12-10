#include "cpu/x86_ops.h"
#include <vector>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#define CHECK(x) do { if(!(x)){std::fprintf(stderr,"line %d: %s\n",__LINE__,#x);std::exit(90);} } while(0)
std::vector<uint8_t> guest(0x400000);
template<class T>void W(uint32_t a,T v){std::memcpy(guest.data()+a,&v,sizeof(v));}
uint32_t R(uint32_t a){uint32_t v;std::memcpy(&v,guest.data()+a,4);return v;}
[[noreturn]]void Unexpected(uint32_t a){std::fprintf(stderr,"unexpected call %08X\n",a);std::exit(90);}
#include "../analysis/storage_phase_native.inc"
int main(){
    constexpr uint32_t storage=0x10000,stack=0x30000,devices=0x20000;
    W(storage+0x4150,7u); W(storage+0x4140,0u); W(0x2ef920,devices); W(devices+0x84,1u);
    // Cached enumeration takes no I/O call and returns pending despite phase 2 being ready.
    X86Context c{};c.ecx=storage;c.esp=stack;W(stack,0xfffffff0u);W(stack+4,0u);W(stack+8,UINT32_MAX);
    sub_001C91B0(c,guest.data());CHECK(c.eax==2&&R(storage+0x4154)==2&&c.esp==stack+12);
    // Next original phase produces the slot-list result with no I/O or dialog.
    c.ecx=storage;c.esp=stack;sub_001C91B0(c,guest.data());
    CHECK(c.eax==14&&R(storage+0x4150)==UINT32_MAX&&c.esp==stack+12);
    W(storage+0x4150,7u); W(storage+0x4154,2u); W(storage+0x411d,uint8_t(1));
    c.ecx=storage;c.esp=stack;sub_001C91B0(c,guest.data());
    CHECK(c.eax==13&&R(storage+0x4150)==UINT32_MAX&&c.esp==stack+12);
    // Execute the unchanged original eight-slot predicate, not a mock of it.
    W(stack+4,0u); c.ecx=storage; c.esp=stack;
    sub_001C6B80(c,guest.data()); CHECK((c.eax&255)==0 && c.esp==stack+8);
    for(uint32_t i=0;i<8;++i) {
        W(storage+0x20+i*0x81c,uint8_t(1)); c.ecx=storage; c.esp=stack;
        sub_001C6B80(c,guest.data()); CHECK((c.eax&255)==1 && c.esp==stack+8);
        W(storage+0x20+i*0x81c,uint8_t(0));
    }
    std::puts("PASS: original cached phase returns Pending, immediate next phase completes without I/O or dialog");
}
