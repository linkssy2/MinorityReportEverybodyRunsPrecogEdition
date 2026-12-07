#define HD_TEXTURE_TEST
#include "../tools/prepare_hd_textures.cpp"
#include <cassert>
int main() {
    // BC2 explicit alpha must not take BC1's transparent-color mode.
    Bytes block(16,0);for(unsigned i=0;i<8;++i)block[i]=uint8_t((i*2)|((i*2+1)<<4));
    block[10]=255;block[11]=255;for(unsigned i=12;i<16;++i)block[i]=255;
    auto raw=Decode(14,4,4,block);
    for(unsigned i=0;i<16;++i){assert(raw[i*4+3]==i*17);assert(raw[i*4]>0);}
    bool rejected=false;try{Decode(14,4,4,std::span(block).first(15));}catch(...){rejected=true;}assert(rejected);
    Bytes solid(4*4*4);for(unsigned i=0;i<16;++i){solid[i*4]=23;solid[i*4+1]=101;solid[i*4+2]=205;solid[i*4+3]=255;}
    auto enlarged=menu_hd::Upscale4x(4,4,solid);auto half=Half(16,16,enlarged);
    for(unsigned i=0;i<64;++i)for(unsigned c=0;c<4;++c)assert(half[i*4+c]==solid[c]);
    Bytes transparent{255,0,0,0, 0,0,255,255, 255,0,0,0, 0,0,255,255};
    auto pixel=Half(2,2,transparent);assert(pixel[0]==0&&pixel[2]==255&&pixel[3]==128);
    auto material=HalfChannels(2,2,transparent);assert(material==Bytes({128,0,128,128}));
    Bytes masked(16);for(unsigned i=0;i<4;++i){masked[i*4]=100;masked[i*4+1]=160;masked[i*4+2]=200;masked[i*4+3]=0;}
    auto preserved=UpscaleChannels(2,2,masked);
    for(unsigned i=0;i<64;++i)for(unsigned c=0;c<4;++c)assert(preserved[i*4+c]==masked[c]);
    assert(HalfChannels(2,2,masked)==Bytes({100,160,200,0}));
    assert(Size(12,1,1)==8&&Size(14,1,1)==16&&Size(5,2,4)==16);
    Bytes r565{0,248};auto red=Decode(5,1,1,r565);assert(red==Bytes({0,0,255,255}));
    std::puts("PASS BC2 alpha/color, input bounds, flat-color fidelity, transparent-edge filtering and R565");
}
