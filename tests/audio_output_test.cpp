#include "audio/audio.h"
#include <cassert>
#include <limits>
#include <cstdio>
int main(){
    for(auto mask:{0u,3u,0x3fu,0x60fu,0x63fu,0xffu}){
        assert(audio::DeviceChannels(mask,0)==2);
        assert(audio::DeviceChannels(mask,1)==(mask<4?2:6));
        assert(audio::DeviceChannels(mask,2)==(mask==0x63f?8:mask<4?2:6));
    }
    for(unsigned ch:{2u,6u,8u})for(unsigned bin=0;bin<6;++bin){
        float b[32]{},out[10];std::fill_n(out,10,99.f);b[bin]=.5f;audio::RouteFrame(b,out,ch);
        assert(out[ch]==99.f);
        if(ch==6)for(unsigned i=0;i<6;++i)assert(out[i]==b[i]);
        if(ch==2){assert(out[0]==b[0]+.707f*(b[2]+b[4]));assert(out[1]==b[1]+.707f*(b[2]+b[5]));}
        if(ch==8){for(unsigned i=0;i<4;++i)assert(out[i]==b[i]);assert(out[4]==out[6]&&out[5]==out[7]);assert(std::abs(out[4]*out[4]+out[6]*out[6]-b[4]*b[4])<1e-6f);}
    }
    float b[32]{},o[8];b[0]=9;b[1]=std::numeric_limits<float>::quiet_NaN();audio::RouteFrame(b,o,6);assert(o[0]==1&&o[1]==0);
    std::puts("PASS: speaker masks, native 5.1 isolation, unchanged stereo fold, 7.1 rear energy, finite output and buffer bounds");
}
