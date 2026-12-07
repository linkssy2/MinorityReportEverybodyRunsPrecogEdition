#include "cpu/x86_ops.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"line %d: %s\n",__LINE__,#x);std::exit(1);}}while(0)
void x86_trap(X86Context&,uint32_t,const char*){std::abort();}
void x86_icall(X86Context&,uint8_t*,uint32_t){std::abort();}
#include "../analysis/native_cheats_fixture.inc"
int main(){
 std::vector<uint8_t> m(0x400000);auto put=[&](uint32_t a,uint32_t v){std::memcpy(m.data()+a,&v,4);};
 auto get=[&](uint32_t a){uint32_t v;std::memcpy(&v,m.data()+a,4);return v;};
 std::memcpy(m.data()+0xb646c,jumps,sizeof(jumps));std::memcpy(m.data()+0x2aceb8,types,sizeof(types));
 auto call=[&](unsigned id){X86Context c{};c.ecx=0x10000;c.esp=0x30000;put(c.esp,0xfffffff0);put(c.esp+4,id);sub_000B6060(c,m.data());CHECK(c.esp==0x30008);return c.eax;};
 CHECK(call(5)==0 && get(0x10008)==32);CHECK(call(5)==1 && get(0x10008)==0);
 for(unsigned id:{7u,8u,9u,10u,11u,12u,13u,14u,15u,16u,23u,25u,26u,28u,30u}){call(id);CHECK(get(0x10008)&(1u<<id));}
 put(0x2dbc08,0x11000);put(0x1106c,1);const auto flags=get(0x10008);CHECK(call(5)==4&&get(0x10008)==flags);
 std::puts("PASS actual native cheat dispatcher: infinite-ammo enable/disable, all fifteen unlock bits, blocked-state no-op and RET4 stack contract");
}
