#define MR_SHOULDER_ARMED_POSE_TEST
#define MR_SHOULDER_ANIMATION_NO_MAIN
#include "shoulder_animation_test.cpp"
uint32_t armed_pose_weapon=0x140000;
int main(){for(unsigned mode=0;mode<6;++mode)for(auto& family:families){if(std::strcmp(family.name,"nikki.gz"))continue;Prepare(family);
W(state+0x8,0xe01au);
W(state+0xc,0xe01au);
W(state+0x10,0x1u);
W(state+0x14,0xbe999befu);
W(state+0x18,0xbf18e1c8u);
W(state+0x1c,0xbf3e6e79u);
W(state+0x20,0x0u);
W(state+0x24,0x75625f00u);
W(state+0x28,0x1u);
W(state+0x2c,0xbe999befu);
W(state+0x30,0xbf18e1c8u);
W(state+0x34,0xbf3e6e79u);
W(state+0x38,0x80000000u);
W(state+0x3c,0xbebf8278u);
W(state+0x40,0x0u);
W(state+0x44,0xbf6d6adau);
W(state+0x48,0x80000000u);
W(state+0x4c,0x0u);
W(state+0x50,0x416d9962u);
W(state+0x54,0x41200000u);
W(state+0x58,0x0u);
W(state+0x5c,0x0u);
W(state+0x60,0x0u);
W(state+0x64,0x0u);
W(state+0x68,0x1u);
W(state+0x6c,0x0u);
W(body+0x130,0x108018u);
W(body+0x138,0x0u);
W(0xc404,0x21f0060u);
W(hero+0xa0,0x150000u);W(0x150000,0x150100u);W(0x150108,hero);W(0x150144,0x150600u);std::strcpy((char*)guest.data()+0x150604,"sist_h2h_strafe_forward");
W(0x150148,0x150200u);W(0x150210,1.399999976158142f);W(0x150214,64u);W(0x150258,0x150300u);W(0x150304,1u);W(0x150308,0x150400u);W(0x150400,2u);W(0x150404,0x150500u);W(0x150510,1.399999976158142f);W(0x15051c,1.5f);
W(body+0xf8,0u);if(mode==1)enabled=false;
if(mode==2)W(0xc404,0u);
if(mode==3)W(0x150214,59u);
if(mode==4)W(0x150108,hero+4);
if(mode==5)std::strcpy((char*)guest.data()+0x150604,"unrelated_attack");
Animation();CHECK(R<unsigned>(state+0x28)==1);CHECK(R<float>(state+0x4c)==0);
if(mode==0)CHECK(std::strcmp(SelectedName(family),"niki_alert_h2h_idle")==0);else CHECK(!selected_row);
for(unsigned i=0;i<R<unsigned>(last_animation_query);++i){auto item=R<unsigned>(last_animation_query+4+4*i);if(R<unsigned>(item+4)==0x55)CHECK(R<unsigned>(item+0x10)==1);}
CHECK(!animation_query.base);printf("PASS armed stop case %u: %s; query/state restored\n",mode,SelectedName(family));}}
