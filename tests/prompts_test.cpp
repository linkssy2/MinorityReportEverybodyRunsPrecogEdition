#include "../src/game/prompts.cpp"
#include "cpu/x86_ops.h"
#include <cstdio>
#include <cstdlib>
#include <vector>
#include <limits>
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"line%d: %s\n",__LINE__,#x);std::exit(90);}}while(0)
std::vector<uint8_t> guest(0x40000);
constexpr uint32_t ui=0x5000,pool=0x8000,widget=0xa000,dialog=0xb000,stack=0x30000;
bool native_hooks=true,owned=true,replace=true;unsigned calls=0,draws=0;uint32_t queued=0;
template<class T> void W(uint32_t a,T v){CHECK(a+sizeof(v)<=guest.size());std::memcpy(guest.data()+a,&v,sizeof(v));}
namespace mem{bool IsCommitted(uint32_t a){return a>=0x1000&&a<0x40000;}}
bool MinorityMenuPresentationOwner(uint8_t* b,uint32_t& owner){CHECK(b==guest.data());owner=owned?ui:0;return owned;}
namespace pc{bool QueueInputPrompt(uint32_t action,float x,float y,float w,float h,uint8_t alpha){
 CHECK(x==.2f&&y==.3f&&w==.05f&&h==.07f&&alpha==175);++calls;queued=action;return replace;
}
bool FormatInstruction(std::string_view,uint32_t,std::string&,uint32_t,uint32_t){return false;}
}
void x86_icall(X86Context&,uint8_t*,uint32_t){CHECK(false);}
#include "../analysis/prompts_native_fixture.inc"
X86_FUNC(sub_001E22A0){++draws;ctx.esp+=4;}
X86_FUNC(sub_001E2240){ctx.esp+=4;}
X86_FUNC(sub_001E2260){ctx.esp+=4;}
X86_FUNC(sub_001E23F0){ctx.esp+=4;}
X86_FUNC(sub_001E22B0){ctx.esp+=4;}
void Setup(){guest.assign(guest.size(),0);native_hooks=owned=replace=true;calls=draws=queued=0;W(ui+0xae8,pool);
 for(unsigned code=0;code<4;++code)for(unsigned i=0;i<100;++i)W(pool+code*0x320+i*8+4,uint8_t(1));
}
X86Context Context(uint32_t caller=0x1b4aaf){X86Context c{};c.esp=stack;c.ecx=pool;c.esi=ui;c.ebx=0xc000;c.eax=0xdead;c.edx=0xbeef;c.top=3;c.st[3]=12.25;c.cf=c.of=1;
 W(stack,caller);W(stack+4,.2f);W(stack+8,.3f);W(stack+12,.05f);W(stack+16,.07f);W(stack+20,.5f);W(stack+24,3u);W(stack+28,175u);W(stack+0x60,2u);W(0xc002,char('Q'));return c;
}
void Inline(X86Context& c){c=Context(0x1cdea9);c.esi=widget;c.edi=1;c.eax=0xd000;
 W(widget,0x28f940u);W(widget+4,uint8_t(1));W(widget+0x3c,pool);W(widget+0x40,0xd100u);W(widget+0x44,0xd108u);W(0xd104,0xd000u);W(0xd000,3u);
}
void Dialog(X86Context& c){c=Context();c.ecx=widget;
 W(widget,0x28f8c8u);W(widget+4,uint8_t(1));W(widget+8,.05f);W(widget+12,.07f);W(widget+16,.2f);W(widget+20,.3f);W(widget+0xa3,uint8_t(175));W(widget+0x8c,0x1234u);
 W(ui+0x4fc,dialog);W(dialog,0x28f988u);W(dialog+4,uint8_t(1));W(dialog+0x2c,0xd100u);W(dialog+0x30,0xd104u);W(0xd100,0xd000u);W(0xd000,widget);
 W(pool+3*0x320,0xd200u);W(0xd200,0x28f8c8u);W(0xd28c,0x1234u);
}
void CheckHelper(X86Context c,bool expected,bool image=false){const auto before=guest;const auto cpu=c;
 CHECK((image?MinorityPcDialogIcon(c,guest.data()):MinorityInputPrompt(c,guest.data()))==expected);
 CHECK(guest==before&&!std::memcmp(&c,&cpu,sizeof(c)));
}
int main(){
 for(char key:{'Q','G','S'})for(uint32_t code:{0u,1u}){Setup();auto c=Context();W(0xc002,key);W(stack+24,code);CheckHelper(c,true);CHECK(calls==1&&queued==(key=='Q'?15u:key=='G'?9u:22u));}
 for(uint32_t code=0;code<4;++code){Setup();X86Context c;Inline(c);W(stack+24,code);W(0xd000,code);CheckHelper(c,true);CHECK(queued==11-code);}
 for(unsigned why=0;why<13;++why){Setup();X86Context c;Inline(c);switch(why){case 0:owned=false;break;case 1:replace=false;break;case 2:W(stack,0x1c0c8eu);break;case 3:W(stack+24,4u);break;case 4:++c.ecx;break;case 5:W(widget,0u);break;case 6:W(widget+4,uint8_t(0));break;case 7:W(widget+0x3c,pool+4);break;case 8:W(widget+0x44,0xd103u);break;case 9:c.edi=2;break;case 10:++c.eax;break;case 11:W(0xd000,2u);break;case 12:W(stack+28,256u);break;}CheckHelper(c,false);}
 for(unsigned why=0;why<8;++why){Setup();X86Context c;Dialog(c);switch(why){case 1:owned=false;break;case 2:W(dialog+4,uint8_t(0));break;case 3:W(0xd00c,uint8_t(1));break;case 4:W(widget+0x90,1u);break;case 5:W(widget+0x8c,0x1235u);break;case 6:W(0xd000,widget+4);break;case 7:replace=false;break;}CheckHelper(c,why==0,true);}
 Setup();auto c=Context();const auto before=guest;const auto cpu=c;sub_001CDB50(c,guest.data());auto expected=cpu;expected.esp+=32;CHECK(guest==before&&!std::memcmp(&c,&expected,sizeof(c))&&calls==1);
 Setup();c=Context();replace=false;const auto initial=guest;auto original=c;native_hooks=false;sub_001CDB50(original,guest.data());const auto native_guest=guest;guest=initial;native_hooks=true;sub_001CDB50(c,guest.data());CHECK(guest==native_guest&&!std::memcmp(&c,&original,sizeof(c)));
 Setup();Dialog(c);const auto image_guest=guest;const auto image_cpu=c;sub_001CD5F0(c,guest.data());expected=image_cpu;expected.esp+=4;CHECK(guest==image_guest&&!std::memcmp(&c,&expected,sizeof(c))&&draws==0&&calls==1);
 std::puts("PASS semantic combo Q/S/G all presets, inline menu glyphs, active-dialog texture/UV membership, CPU/guest preservation, original RET/stack and native controller fallback");
}
