#include "../src/game/prompts.cpp"
#include <cstdio>
#include <cstdlib>
#include <vector>
#include <map>
#include <fstream>
#include <chrono>
#include <stdexcept>
#define CHECK(x) do { if (!(x)) { std::fprintf(stderr,"line%d: %s\n",__LINE__,#x);std::exit(90); } } while(0)
std::vector<uint8_t> guest(0x1000000), initial;
constexpr uint32_t widget=0x500000, source=0x501000, stack=0x700000;
bool native_hooks=true, accept=true, fail_allocation=false;
std::string replacement="Space: jump. Ctrl: crouch. Try both now.";
std::map<uint32_t,size_t> live, reusable;
uint32_t heap=0x800000, frame=0xc00000; unsigned allocations=0, native_draws=0;
std::vector<uint32_t> draw_nodes;
template<class T> T R(uint32_t a){CHECK(a+sizeof(T)<=guest.size());T v;std::memcpy(&v,guest.data()+a,sizeof(v));return v;}
template<class T> void W(uint32_t a,T v){CHECK(a+sizeof(T)<=guest.size());std::memcpy(guest.data()+a,&v,sizeof(v));}
namespace mem { bool IsCommitted(uint32_t a){return a>=0x1000&&a<guest.size();} }
bool MinorityMenuPresentationOwner(uint8_t*,uint32_t&){return false;}
namespace pc {
bool QueueInputPrompt(uint32_t,float,float,float,float,uint8_t){return false;}
bool FormatInstruction(std::string_view text,uint32_t strong,std::string& out,uint32_t draw,uint32_t fire){CHECK(text=="Known instruction"&&strong==10&&draw==7&&fire==3);if(!accept)return false;out=replacement;return true;}
}
#include "../analysis/tutorial_native_fixture.inc"
uint32_t Allocate(size_t n){
 if(fail_allocation)throw std::bad_alloc();CHECK(n&&n<0x10000);++allocations;
 for(auto it=reusable.begin();it!=reusable.end();++it)if(it->second==n){auto a=it->first;reusable.erase(it);live[a]=n;std::memset(guest.data()+a,0,n);return a;}
 const auto a=heap;heap+=uint32_t((n+15)&~15);CHECK(heap<0xb00000);live[a]=n;std::memset(guest.data()+a,0,n);return a;
}
void Free(uint32_t a){if(!a)return;auto it=live.find(a);CHECK(it!=live.end());reusable[a]=it->second;live.erase(it);}
X86_FUNC(sub_001F2F37){ctx.eax=Allocate(R<uint32_t>(ctx.esp+4));ctx.esp+=4;}
X86_FUNC(sub_001F2BCD){Free(R<uint32_t>(ctx.esp+4));ctx.esp+=4;}
X86_FUNC(sub_001F2BDB){Free(R<uint32_t>(ctx.esp+4));ctx.esp+=4;}
X86_FUNC(sub_00012F30){const auto n=R<uint32_t>(ctx.esp+4);const uint32_t bin=0x2daeac+((n+7)/8)*4;
 if(n<=128&&R<uint32_t>(bin)){ctx.eax=R<uint32_t>(bin);W(bin,R<uint32_t>(ctx.eax));std::memset(base+ctx.eax,0,n);}else ctx.eax=Allocate(n<=128?(n+7)&~7:n);ctx.esp+=4;}
X86_FUNC(sub_001F3246){const auto c=R<uint32_t>(ctx.esp+4);ctx.eax=c>='a'&&c<='z'?c-32:c;ctx.esp+=4;}
X86_FUNC(sub_001F3D9D){const auto dst=R<uint32_t>(ctx.esp+4),fmt=R<uint32_t>(ctx.esp+8);ctx.eax=std::snprintf(reinterpret_cast<char*>(base+dst),128,reinterpret_cast<char*>(base+fmt),R<double>(ctx.esp+12));ctx.esp+=4;}
X86_FUNC(sub_001F4176){const auto dst=R<uint32_t>(ctx.esp+4),src=R<uint32_t>(ctx.esp+8);CHECK(!std::strchr(reinterpret_cast<char*>(base+src),'%'));std::strcpy(reinterpret_cast<char*>(base+dst),reinterpret_cast<char*>(base+src));ctx.eax=uint32_t(std::strlen(reinterpret_cast<char*>(base+dst)));ctx.esp+=4;}
X86_FUNC(sub_001F43A0){const auto src=R<uint32_t>(ctx.esp+4);const char* found=std::strchr(reinterpret_cast<char*>(base+src),R<uint32_t>(ctx.esp+8));ctx.eax=found?uint32_t(reinterpret_cast<const uint8_t*>(found)-base):0;ctx.esp+=4;}
X86_FUNC(sub_001EB190){const auto text=R<uint32_t>(ctx.esp+16);W(R<uint32_t>(ctx.esp+8),int(std::strlen(reinterpret_cast<char*>(base+text)))*12);W(R<uint32_t>(ctx.esp+12),24);ctx.esp+=4;}
X86_FUNC(sub_001E0FD0){const auto n=R<uint32_t>(ctx.esp+4);frame=(frame+15)&~15;ctx.eax=frame;frame+=n;CHECK(frame<guest.size());ctx.esp+=4;}
X86_FUNC(sub_001E1190){CHECK(R<uint32_t>(ctx.esp+4)==3&&R<uint32_t>(ctx.esp+8)==0x1ea8b0);draw_nodes.push_back(R<uint32_t>(ctx.esp+12));ctx.esp+=4;}
X86_FUNC(sub_001CDB50){CHECK(false);}
void x86_icall(X86Context& ctx,uint8_t* base,uint32_t a){switch(a){
 case 0xb0be0:sub_000B0BE0(ctx,base);break;
 case 0x1cec30:sub_001CEC30(ctx,base);break;
 case 0x1cdd30:++native_draws;sub_001CDD30(ctx,base);break;
 case 0x1cea40:sub_001CEA40(ctx,base);break;
 default:std::fprintf(stderr,"unexpected icall %X\n",a);CHECK(false);
}}
X86Context Setup(){guest=initial;live.clear();reusable.clear();heap=0x800000;frame=0xc00000;allocations=native_draws=0;draw_nodes.clear();accept=true;fail_allocation=false;native_hooks=true;
 std::memset(guest.data()+0x2daeac,0,17*4);W(0x2ac678,uint16_t(0));W(0x2ac67a,uint16_t(1));
 W(widget,0x28f940u);W(widget+4,uint8_t(1));W(widget+0x1c,0x502000u);W(widget+0x20,source);
 W(widget+0x30,1.f);W(widget+0x34,0xafeeeeeeu);W(widget+0x38,4u);W(widget+0x50,1.f);
 W(widget+0x4c,-1.f);W(widget+0x54,.8f);W(widget+0x58,-1.f);W(widget+0x68,.1f);W(widget+0x6c,.2f);
 W(widget+0x70,uint8_t(1));W(widget+0x71,uint8_t(1));W(widget+0x5c,.002f);W(widget+0x60,.002f);W(widget+0x64,.1f);
 W(0x502020,1.f);W(0x502024,1.f);W(source,int16_t(17));W(source+2,int16_t(1));std::memcpy(guest.data()+source+4,"Known instruction",18);
 W(0x2dc084,0x503000u);W(0x503020,1u);W(0x503028,7u);W(0x503018,3u);
 X86Context c{};c.esp=stack;c.ecx=widget;c.eax=0x11223344;c.ebx=0x87654321;c.edx=0xaabbccdd;c.top=3;c.st[3]=12.5;c.cf=c.of=1;
 W(stack,0x12345678u);return c;
}
std::vector<std::string> Drawn(){std::vector<std::string> result;for(auto node:draw_nodes){const auto text=R<uint32_t>(node+12);CHECK(text>=0xc00000);result.emplace_back(reinterpret_cast<char*>(guest.data()+text));}return result;}
int main(){std::ifstream in("analysis/tutorial_native_image.bin",std::ios::binary);CHECK(in.good());in.read(reinterpret_cast<char*>(guest.data()),0x400000);CHECK(in.gcount()==0x400000);initial=guest;
 auto c=Setup();const auto cpu=c;const auto before=guest;CHECK(MinorityPcTutorial(c,guest.data()));
 CHECK(!std::memcmp(&c,&cpu,sizeof(c))&&!std::memcmp(guest.data()+widget,before.data()+widget,0x3000));
 CHECK(!std::memcmp(guest.data()+stack-8192,before.data()+stack-8192,8192));CHECK(native_draws==1&&!draw_nodes.empty());
 const auto drawn=Drawn();for(auto& line:drawn)CHECK(!line.empty()&&line.find("Known instruction")==std::string::npos);
 // Every remaining native heap allocation must be reachable in the engine's
 // reusable vector bins; strings and line records are completely released.
 std::map<uint32_t,bool> pooled;for(unsigned i=1;i<=16;++i)for(auto p=R<uint32_t>(0x2daeac+4*i);p;p=R<uint32_t>(p)){CHECK(live.contains(p)&&!pooled.contains(p));pooled[p]=true;}
 CHECK(live.size()==pooled.size());
 const auto stable_heap=heap;const auto stable_live=live.size();const auto start=std::chrono::steady_clock::now();
 for(unsigned i=0;i<1000;++i){frame=0xc00000;draw_nodes.clear();CHECK(MinorityPcTutorial(c,guest.data()));CHECK(live.size()==stable_live);}
 const double us=std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-start).count()/1000;
 CHECK(heap==stable_heap);std::printf("native layout/draw/free: %.2f us/frame CPU fixture, stable heap %zu pooled blocks, %u calls\n",us,stable_live,allocations);
 // Actual original renderer shortcut keeps the same bare RET and does not
 // expose the temporary clone. Native frame nodes still own their copied text.
 frame=0xc00000;draw_nodes.clear();sub_001CDD30(c,guest.data());auto expected=cpu;expected.esp+=4;CHECK(!std::memcmp(&c,&expected,sizeof(c)));CHECK(Drawn()==drawn);
 c=Setup();accept=false;const auto unchanged=guest;CHECK(!MinorityPcTutorial(c,guest.data()));CHECK(guest==unchanged&&allocations==0);
 c=Setup();fail_allocation=true;const auto failed=guest;try{MinorityPcTutorial(c,guest.data());CHECK(false);}catch(const std::bad_alloc&){}CHECK(guest==failed&&live.empty());fail_allocation=false;CHECK(MinorityPcTutorial(c,guest.data()));
 c=Setup();W(widget+4,uint8_t(0));CHECK(!MinorityPcTutorial(c,guest.data()));W(widget+4,uint8_t(1));W(source,int16_t(1024));CHECK(!MinorityPcTutorial(c,guest.data()));
 std::puts("PASS original native text layout/draw/destruction, frame text lifetime, CPU/x87/scratch/widget preservation, repeated allocation balance, failed-allocation restoration and native fallback. Font metrics/allocator/render submission are explicit fixture boundaries.");
}
