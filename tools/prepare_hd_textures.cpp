// Private four-times pack: reuse the menu filter and retain original authored mipmaps.
#include "../src/common/hd_menu_filter.h"
#include "../generated/private/menu_hash.h"
#include <filesystem>
#include <fstream>
#include <cstdio>
#include <stdexcept>

using Bytes=std::vector<uint8_t>;
static size_t Size(uint32_t f,uint32_t w,uint32_t h) {
    if(f==12||f==14||f==15)return size_t((w+3)/4)*((h+3)/4)*(f==12?8:16);
    if(f==5||f==6)return size_t(w)*h*(f==5?2:4);
    throw std::runtime_error("Unsupported native format");
}
static Bytes Decode(uint32_t f,uint32_t w,uint32_t h,std::span<const uint8_t> data) {
    Bytes raw;
    if(data.size()!=Size(f,w,h))throw std::runtime_error("Truncated native mip");
    if(f==5||f==6) {
        raw.resize(size_t(w)*h*4);uint32_t mx,my,mz;SwizzleMasks(w,h,1,mx,my,mz);
        for(uint32_t y=0;y<h;++y)for(uint32_t x=0;x<w;++x) {
            const auto* p=data.data()+(Deposit(x,mx)|Deposit(y,my))*(f==5?2:4);
            auto* out=raw.data()+(size_t(y)*w+x)*4;
            if(f==6)std::memcpy(out,p,4);
            else {auto color=menu_hd::detail::Bgr565(menu_hd::detail::U16(p));std::copy(color.begin(),color.end(),out);out[3]=255;}
        }
    } else if(!menu_hd::DecodeNative(w,h,f,data,{},raw))throw std::runtime_error("Native decode failed");
    return raw;
}
static Bytes Half(uint32_t w,uint32_t h,const Bytes& data) {
    uint32_t nw=std::max(1u,w/2),nh=std::max(1u,h/2);Bytes out(size_t(nw)*nh*4);
    for(uint32_t y=0;y<nh;++y)for(uint32_t x=0;x<nw;++x) {
        unsigned alpha=0,color[3]{};
        for(unsigned dy=0;dy<2;++dy)for(unsigned dx=0;dx<2;++dx) {
            const auto* p=data.data()+(size_t(std::min(h-1,y*2+dy))*w+std::min(w-1,x*2+dx))*4;
            alpha+=p[3];for(unsigned c=0;c<3;++c)color[c]+=unsigned(p[c])*p[3];
        }
        auto* p=out.data()+(size_t(y)*nw+x)*4;p[3]=uint8_t((alpha+2)/4);
        for(unsigned c=0;c<3;++c)p[c]=alpha?uint8_t((color[c]+alpha/2)/alpha):0;
    }
    return out;
}
// Gameplay alpha can be a material mask: never erase RGB merely because alpha is zero.
static Bytes HalfChannels(uint32_t w,uint32_t h,const Bytes& data) {
    const uint32_t nw=std::max(1u,w/2),nh=std::max(1u,h/2);Bytes out(size_t(nw)*nh*4);
    for(uint32_t y=0;y<nh;++y)for(uint32_t x=0;x<nw;++x)for(unsigned c=0;c<4;++c){
        unsigned sum=0;
        for(unsigned dy=0;dy<2;++dy)for(unsigned dx=0;dx<2;++dx)
            sum+=data[(size_t(std::min(h-1,y*2+dy))*w+std::min(w-1,x*2+dx))*4+c];
        out[(size_t(y)*nw+x)*4+c]=uint8_t((sum+2)/4);
    }
    return out;
}
static Bytes UpscaleChannels(uint32_t w,uint32_t h,const Bytes& data) {
    auto alpha=menu_hd::Upscale4x(w,h,data);auto opaque=data;
    for(size_t i=3;i<opaque.size();i+=4)opaque[i]=255;
    auto color=menu_hd::Upscale4x(w,h,opaque);
    if(alpha.empty()||color.size()!=alpha.size())throw std::runtime_error("Upscale failed");
    for(size_t i=3;i<color.size();i+=4)color[i]=alpha[i];
    return color;
}
static void Convert(const std::filesystem::path& input,const std::filesystem::path& output) {
    std::ifstream stream(input,std::ios::binary);Bytes data((std::istreambuf_iterator<char>(stream)),{});
    if(data.size()<128)throw std::runtime_error("Short texture container");
    auto u=[&](size_t at){return menu_hd::detail::U32(data.data()+at);};
    uint32_t f,w,h,levels,header;
    if(!std::memcmp(data.data(),"XPR0",4)) {
        const auto word=u(24);f=(word>>8)&255;w=1u<<((word>>20)&15);h=1u<<((word>>24)&15);levels=(word>>16)&15;header=u(8);
        if(u(4)!=data.size()||header<32||header>data.size()||(word&4)||(word>>28))throw std::runtime_error("Invalid or non-2D XPR");
    } else if(!std::memcmp(data.data(),"DDS ",4)) {
        if(u(4)!=124||u(76)!=32||u(84)!=0x31545844||u(112))throw std::runtime_error("Unsupported DDS");
        f=12;w=u(16);h=u(12);levels=std::max(1u,u(28));header=128;
    } else throw std::runtime_error("Unknown container");
    if(!w||!h||w>4096||h>4096||(w&(w-1))||(h&(h-1))||!levels||levels>std::bit_width(std::max(w,h)))throw std::runtime_error("Invalid dimensions/mips");
    const size_t bytes=Size(f,w,h);
    if(bytes>data.size()-header)throw std::runtime_error("Truncated level zero");
    const uint32_t shape[]{f,w,h};const auto key=Hash(data.data()+header,bytes,Hash(shape,sizeof(shape),1469598103934665603ull));
    std::vector<Bytes> mips;size_t offset=header;uint32_t mw=w,mh=h;
    for(uint32_t level=0;level<levels;++level) {
        size_t size=Size(f,mw,mh);if(size>data.size()-offset)throw std::runtime_error("Truncated mip chain");
        mips.push_back(Decode(f,mw,mh,std::span(data).subspan(offset,size)));offset+=size;mw=std::max(1u,mw/2);mh=std::max(1u,mh/2);
    }
    mw=std::max(1u,w>>(levels-1));mh=std::max(1u,h>>(levels-1));
    while(mw>1||mh>1){mips.push_back(HalfChannels(mw,mh,mips.back()));mw=std::max(1u,mw/2);mh=std::max(1u,mh/2);}
    auto high=UpscaleChannels(w,h,mips.front());
    mips.insert(mips.begin(),HalfChannels(w*4,h*4,high));
    mips.insert(mips.begin(),std::move(high));
    uint32_t dds[32]{};dds[0]=0x20534444;dds[1]=124;dds[2]=0x2100f;dds[3]=h*4;dds[4]=w*4;dds[5]=w*16;dds[7]=uint32_t(mips.size());
    dds[19]=32;dds[20]=0x41;dds[22]=32;dds[23]=0xff0000;dds[24]=0xff00;dds[25]=0xff;dds[26]=0xff000000;dds[27]=0x401008;
    char name[100];std::snprintf(name,sizeof(name),"%ux%u_%016llx_%u.dds",w,h,(unsigned long long)key,f);
    std::filesystem::create_directories(output);const auto path=output/name;
    std::ofstream dest(path,std::ios::binary);dest.write(reinterpret_cast<const char*>(dds),sizeof(dds));
    for(const auto& mip:mips)dest.write(reinterpret_cast<const char*>(mip.data()),mip.size());
    if(!dest)throw std::runtime_error("DDS write failed");
    std::printf("%s\n",name);
}
#ifndef HD_TEXTURE_TEST
int main(int argc,char** argv) {
    try {if(argc!=3)return 2;Convert(argv[1],argv[2]);return 0;}
    catch(const std::exception& error){std::fprintf(stderr,"%s: %s\n",argc>1?argv[1]:"texture",error.what());return 1;}
}
#endif
