#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include "cpu/x86_ops.h"
#include "../src/game/combat_lifecycle.cpp"
#define CHECK(x) do { if(!(x)){std::fprintf(stderr,"line %d: %s\n",__LINE__,#x);std::exit(90);} } while(0)
constexpr uint32_t size=0x400000, stack=0x30000, state=0x10000, body=0x12000, component=0x14000, list=0x16000, record=0x18000, actor=0x1a000;
uint8_t* guest=nullptr;
bool native_hook=true;
unsigned queries=0,setters=0,continuations=0;
uint32_t query_result=0, fault_code=0;
uintptr_t fault_address=0;
bool fault_write=false;
template<class T>void W(uint32_t a,T v){CHECK(a>=0x1000&&a+sizeof(v)<=size);std::memcpy(guest+a,&v,sizeof(v));}
template<class T>T R(uint32_t a){CHECK(a>=0x1000&&a+sizeof(T)<=size);T v;std::memcpy(&v,guest+a,sizeof(v));return v;}
#include "../analysis/combat_optional_component_native_fixture.inc"
X86_FUNC(sub_0012DE80){++queries;CHECK(ctx.ecx==list&&R<uint32_t>(ctx.esp+4)==3);NativeQuery(ctx,base);query_result=ctx.eax;}
X86_FUNC(sub_001295A0){++setters;NativeSetter(ctx,base);}
X86_FUNC(sub_0002BE90){++continuations;CHECK(ctx.ecx==actor&&R<uint32_t>(ctx.esp+4)==0);ctx.esp+=8;}
int Filter(EXCEPTION_POINTERS* e){fault_code=e->ExceptionRecord->ExceptionCode;fault_address=e->ExceptionRecord->ExceptionInformation[1];fault_write=e->ExceptionRecord->ExceptionInformation[0]==1;return EXCEPTION_EXECUTE_HANDLER;}
bool TryTail(X86Context* c){__try{NativeMeleeTail(*c,guest);return true;}__except(Filter(GetExceptionInformation())){return false;}}
X86Context Setup(uint32_t flags,bool has_component,bool has_record){
    std::memset(guest+0x1000,0xa5,size-0x1000);queries=setters=continuations=0;query_result=fault_code=0;fault_address=0;fault_write=false;
    W(stack+0x10,state);W(stack+0x24,list);W(stack+0xbc,actor);W(stack+0xc0,body);W(state+8,flags);W(body+0x140,has_component?component:0u);
    W(list+0xc,has_record?1u:0u);W(list,has_record?record+4:list+4);W(list+4,0u);
    W(record+4,list+4);W(record+0xc,0u);W(record+0x10,3u);
    X86Context c{};c.eax=0xabcd1234;c.ecx=0x5678;c.edx=0xfade;c.ebx=2;c.esp=stack;c.ebp=state;c.esi=0x13579;c.edi=0x20;c.cf=c.zf=c.of=1;c.sf=c.pf=0;c.df=0;
    c.fcw=0x27f;c.top=3;c.st[3]=17.25;c.mm[2]=0x123456789abcdef0ull;c.xmm[1].q[0]=0x1122334455667788ull;return c;
}
int main(int argc,char** argv){
    SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);
    guest=static_cast<uint8_t*>(VirtualAlloc(nullptr,size,MEM_RESERVE,PAGE_NOACCESS));CHECK(guest);CHECK(VirtualAlloc(guest+0x1000,size-0x1000,MEM_COMMIT,PAGE_READWRITE)==guest+0x1000);
    if(argc>1&&std::strcmp(argv[1],"--omit-hook")==0){auto c=Setup(0x2000,false,true);native_hook=false;CHECK(!TryTail(&c));CHECK(fault_code==EXCEPTION_ACCESS_VIOLATION&&fault_write&&fault_address==reinterpret_cast<uintptr_t>(guest)+0x94);CHECK(queries==1&&query_result==record&&setters==1&&!continuations&&c.esp==stack-24);std::puts("PASS original missing-component path reproduces exact write guest00000094 after native query");return 0;}
    unsigned cases=0;
    for(uint32_t flags:{0u,0x2000u,0x10002000u,0x90002000u})for(bool has_component:{false,true})for(bool has_record:{false,true}){
        auto c=Setup(flags,has_component,has_record);const auto initial=c;const std::vector<uint8_t> before(guest+0x1000,guest+size);native_hook=true;
        CHECK(TryTail(&c));CHECK(!fault_code&&c.esp==stack&&continuations==1);CHECK(queries==unsigned((flags&0x2000)!=0));CHECK(setters==unsigned((flags&0x2000)&&has_component));CHECK(query_result==((flags&0x2000)&&has_record?record:0u));
        CHECK(c.ebx==initial.ebx&&c.ebp==initial.ebp&&c.edi==initial.edi&&c.top==initial.top&&std::memcmp(c.st,initial.st,sizeof(c.st))==0&&std::memcmp(c.mm,initial.mm,sizeof(c.mm))==0&&std::memcmp(c.xmm,initial.xmm,sizeof(c.xmm))==0);
        if((flags&0x2000)&&has_component){CHECK(R<uint8_t>(component+0x94)==((flags>>28)&1));CHECK(!R<uint8_t>(component+0x95)&&!R<uint8_t>(component+0x96));CHECK(!R<uint32_t>(component+0x98)&&!R<uint32_t>(component+0x9c));CHECK(R<uint8_t>(component+0x93)==0xa5&&R<uint8_t>(component+0x97)==0xa5&&R<uint8_t>(component+0xa0)==0xa5);}
        if(has_component||!(flags&0x2000)){
            const auto corrected=c;const std::vector<uint8_t> corrected_memory(guest+0x1000,guest+size);c=Setup(flags,has_component,has_record);native_hook=false;CHECK(TryTail(&c));CHECK(std::memcmp(&c,&corrected,sizeof(c))==0);CHECK(std::memcmp(guest+0x1000,corrected_memory.data(),size-0x1000)==0);
        }else{
            for(uint32_t a=0x1000;a<size;++a)if(a<stack-24||a>=stack)CHECK(guest[a]==before[a-0x1000]);
        }
        ++cases;
    }
    auto c=Setup(0x2000,true,true);const std::vector<uint8_t> before(guest+0x1000,guest+size);c.esi=0;auto snapshot=c;CHECK(MinorityMeleeMissingProcedural(c,guest));CHECK(std::memcmp(&c,&snapshot,sizeof(c))==0);c.esi=component;snapshot=c;CHECK(!MinorityMeleeMissingProcedural(c,guest));CHECK(std::memcmp(&c,&snapshot,sizeof(c))==0&&std::memcmp(guest+0x1000,before.data(),size-0x1000)==0);
    CHECK(VirtualFree(guest,0,MEM_RELEASE));std::printf("PASS %u original melee-tail cases: native query preserved, null component skipped, nonnull/flag-off exact CPU+memory parity, guarded stack/page0 and actual setter bytes\n",cases);
}
