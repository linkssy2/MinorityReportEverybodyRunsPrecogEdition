#include "cpu/x86_ops.h"
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#define CHECK(x) do { if(!(x)){std::fprintf(stderr,"line %d: %s\n",__LINE__,#x);std::exit(90);} }while(0)
std::vector<uint8_t> guest(0x1000000,0);
template<class T> void W(uint32_t p,T v){std::memcpy(guest.data()+p,&v,sizeof(v));}
uint32_t R(uint32_t p){uint32_t v;std::memcpy(&v,guest.data()+p,4);return v;}
float F(uint32_t p){float v;std::memcpy(&v,guest.data()+p,4);return v;}
bool Near(float a,float b){return std::abs(a-b)<0.00002f;}
struct Record {const char* name;std::array<float,7> shape;};
// AUTHORED_RECORDS
// GENERATED_DECLARATIONS
constexpr uint32_t hero=0x10000,registry=0x20000,head=0x21000;
uint32_t bump=0x500000;
std::vector<Record> records;
std::vector<std::string> resolved;
uint32_t Limb(unsigned i){return 0x30000+i*0x400;}
uint32_t Alloc(uint32_t n){const auto p=bump;bump=(bump+n+15)&~15u;CHECK(bump<0x600000);return p;}
X86_FUNC(sub_001F2F37){ctx.eax=Alloc(R(ctx.esp+4));ctx.esp+=4;}
X86_FUNC(sub_00012F30){ctx.eax=Alloc(R(ctx.esp+4));ctx.esp+=4;}
X86_FUNC(sub_000B0810){W(ctx.ecx,R(R(ctx.esp+4)));ctx.eax=ctx.ecx;ctx.esp+=8;}
X86_FUNC(sub_000B0890){ctx.esp+=4;}
X86_FUNC(sub_001553D0){CHECK(ctx.ecx==0x22000);ctx.eax=registry;ctx.esp+=8;}
X86_FUNC(sub_0002C6D0){
 CHECK(ctx.ecx==hero);const char* n=reinterpret_cast<const char*>(base+R(ctx.esp+4));
 resolved.emplace_back(n);ctx.eax=0;
 for(unsigned i=0;i<records.size();++i)if(records[i].name==resolved.back()){ctx.eax=Limb(i);break;}
 CHECK(ctx.eax!=0);ctx.esp+=8;
}
void x86_icall(X86Context& ctx,uint8_t* base,uint32_t target){
 switch(target){
 case 0x16f80:sub_00016F80(ctx,base);return;
 case 0x17fee0:sub_0017FEE0(ctx,base);return;
 case 0x180bf0:sub_00180BF0(ctx,base);return;
 case 0x100:ctx.eax=2;ctx.esp+=4;return;
 default:std::fprintf(stderr,"unexpected virtual %x\n",target);CHECK(false);
 }
}
X86Context C(uint32_t receiver){X86Context c{};c.esp=0x300000;c.ecx=receiver;W(c.esp,0xfffffff0u);return c;}
void Identity(uint32_t p){for(unsigned i=0;i<16;++i)W(p+i*4,(i%5==0)?1.0f:0.0f);}
void Setup(const std::vector<Record>& family){
 std::fill(guest.begin(),guest.end(),0);bump=0x500000;records=family;resolved.clear();
 // ORIGINAL_CONSTANTS
 W(0x2e2798,0x22000u);W(registry,head);W(head,0x24000u);W(head+4,0x24000u+(records.size()-1)*0x100);
 W(hero+0x54,hero+0x14);W(hero+0xc,0x23000u);W(hero+0x64,uint8_t(1));W(0x2300c,Limb(0));
 Identity(hero+0x14);W(hero+0x44,10.0f);W(hero+0x48,-1.9f);W(hero+0x4c,-4.0f);
 for(unsigned i=0;i<records.size();++i){
  const auto node=0x24000+i*0x100,block=node+0x40,limb=Limb(i),tree=limb+0x180;
  W(node,i+1<records.size()?node+0x100:head);W(node+4,i?node-0x100:head);W(node+8,block);
  std::memcpy(guest.data()+block+4,records[i].name,std::strlen(records[i].name)+1);
  for(unsigned j=0;j<7;++j)W(node+0xc+j*4,records[i].shape[j]);
  W(limb+0x54,limb+0x200);W(limb+0xc,tree);W(tree+8,hero);W(tree+0x10,i+1<records.size()?Limb(i+1):0u);
  Identity(limb+0x14);W(limb+0x44,float(i)*0.25f);W(limb+0x48,i>=5?-0.9f:float(i)*0.1f);
  W(limb+0x4c,float(i)*0.03f);
  if(i==6){W(limb+0x14,0.0f);W(limb+0x18,1.0f);W(limb+0x24,-1.0f);W(limb+0x28,0.0f);}
 }
 W(0x28d758+0x34,0x16f80u);W(0x28d758+8,0x17fee0u);
 auto c=C(hero+0xac);W(c.esp+4,hero);W(c.esp+8,0x26000u);sub_00155CE0(c,guest.data());CHECK(c.esp==0x30000c);
 CHECK(resolved.size()==records.size());for(unsigned i=0;i<records.size();++i)CHECK(resolved[i]==records[i].name);
}
std::vector<uint32_t> Shapes(){
 const auto compound=R(hero+0xb4),sentinel=R(compound+0xc);std::vector<uint32_t> shapes;
 CHECK(R(compound)==0x28d7a0&&R(compound+4)==hero);
 for(auto p=R(sentinel);p!=sentinel;p=R(p)){
  const auto i=shapes.size();const auto shape=R(p+0xc);CHECK(i<records.size());CHECK(R(p+8)==Limb(i));
  CHECK(R(shape)==0x28d758&&R(shape+4)==Limb(i));
  for(unsigned j=0;j<7;++j)CHECK(Near(F(shape+0xc+j*4),records[i].shape[j]));
  shapes.push_back(shape);
 }
 CHECK(shapes.size()==records.size());return shapes;
}
void Update(){auto c=C(R(hero+0xb4));sub_001552F0(c,guest.data());CHECK(c.esp==0x300004);}
std::array<float,3> Expected(unsigned index,unsigned endpoint){
 const auto& v=records[index].shape;const unsigned j=endpoint*3;
 const float x=index==6?-v[j+1]:v[j],y=index==6?v[j]:v[j+1];
 return {10.0f+index*.25f+x,-1.9f+(index>=5?-.9f:index*.1f)+y,-4.0f+index*.03f+v[j+2]};
}
void Family(const std::vector<Record>& family,const char* name){
 Setup(family);auto shapes=Shapes();Update();
 const auto bounds_head=R(R(hero+0xb4)+0x10);auto bound_node=R(bounds_head);
 for(unsigned i=0;i<shapes.size();++i){
  CHECK(R(shapes[i]+4)==Limb(i));CHECK(guest[shapes[i]+8]==1);CHECK(Near(F(shapes[i]+0x40),records[i].shape[6]));
  for(unsigned e=0;e<2;++e){auto wanted=Expected(i,e);for(unsigned j=0;j<3;++j)CHECK(Near(F(shapes[i]+0x28+e*12+j*4),wanted[j]));}
  const auto a=Expected(i,0),b=Expected(i,1);float length2=0;
  for(unsigned j=0;j<3;++j){const float d=a[j]-b[j];length2+=d*d;CHECK(Near(F(bound_node+0x18+j*4),(a[j]+b[j])*.5f));}
  CHECK(Near(F(bound_node+8),std::sqrt(length2)+records[i].shape[6]));
  bound_node=R(bound_node);
 }
 CHECK(bound_node==bounds_head);
 const float before=F(shapes[5]+0x28);W(Limb(5)+0x44,F(Limb(5)+0x44)+.4f);
 Update();CHECK(F(shapes[5]+0x28)==before); // Native cache requires original invalidation.
 auto invalidate=C(hero+0xac);W(invalidate.esp+4,1.0f/60);sub_00155C10(invalidate,guest.data());
 CHECK(guest[R(hero+0xb4)+8]==0&&guest[R(hero+0xb4)+0x30]==0);
 auto dirty=C(hero);sub_00035BE0(dirty,guest.data());Update();CHECK(Near(F(shapes[5]+0x28),before+.4f));
 CHECK(R(shapes[5]+4)==Limb(5));
 std::printf("PASS: %s seven original constructor/list/name bindings, native parent/world endpoints, companion midpoint/bounds, radii, stale/invalidation refresh, ownership\n",name);
}
int main(){
 Family(hero_family,"hero feet");Family(benm_family,"Moseley/Nikki calves");Family(nara_family,"Nara calves");
 Setup(hero_family);auto shapes=Shapes();W(shapes[0],0x27000u);W(0x27034,0x100u);W(shapes[0]+0x28,123.0f);
 Update();CHECK(F(shapes[0]+0x28)==123.0f);CHECK(R(shapes[0]+4)==Limb(0));
 for(unsigned i=1;i<shapes.size();++i)CHECK(Near(F(shapes[i]+0x28),Expected(i,0)[0]));
 std::puts("PASS: native unsupported shape type skips capsule update without corrupting other entries");
 Setup(hero_family);shapes=Shapes();const auto limb=Limb(7),mesh=0x28000u,record=0x29000u;
 W(limb+0xc,limb+0x180);W(limb+0x188,hero);W(limb+0x54,limb+0x200);Identity(limb+0x14);
 W(limb+0x44,8.0f);W(limb+0x48,-.5f);W(limb+0xd0,mesh);
 W(mesh,0x28df68u);W(mesh+4,0xdeadu);W(mesh+0xc,0x1234u);W(0x28df68+0x34,0x180bf0u);
 W(record,.5f);W(record+4,.2f);W(record+8,.3f);W(record+12,.4f);
 auto append=C(R(hero+0xb4));W(append.esp+4,mesh);W(append.esp+8,record);W(append.esp+12,limb);
 sub_00155660(append,guest.data());CHECK(append.esp==0x300010);Update();
 CHECK(R(mesh+4)==limb&&R(mesh+0xc)==0x1234); // Cached meshes have their owner assigned by native refresh.
 const auto mesh_node=R(R(R(hero+0xb4)+0xc)),mesh_bound=R(R(R(hero+0xb4)+0x10));
 CHECK(R(mesh_node+8)==limb&&R(mesh_node+0xc)==mesh);
 CHECK(Near(F(mesh_bound+0x18),18.2f)&&Near(F(mesh_bound+0x1c),-2.1f)&&Near(F(mesh_bound+0x20),-3.6f));
 for(unsigned i=0;i<shapes.size();++i)CHECK(Near(F(shapes[i]+0x28),Expected(i,0)[0]));
 std::puts("PASS: original appended mesh entry and bounds refresh alongside seven body capsules; native shared-mesh owner reassignment");
}
