// Private shell art preparation. Filtering/contour reconstruction reused from Darkwatch.
#include "../src/common/hd_menu_font.h"
#include "../src/common/clean_menu_font.h"
#include "../generated/private/menu_skin_data.h"
#include "../generated/private/menu_hash.h"
#include <filesystem>
#include <fstream>
#include <cstdio>
#include <cstring>
#include <stdexcept>
int main(int argc,char** argv) {
    if(argc!=4)return 2;
    std::ifstream input(argv[1],std::ios::binary);
    std::vector<uint8_t> xpr((std::istreambuf_iterator<char>(input)),{});
    if(xpr.size()<28 || std::memcmp(xpr.data(),"XPR0",4))return 3;
    const auto header=menu_hd::detail::U32(xpr.data()+8),word=menu_hd::detail::U32(xpr.data()+24);
    const uint32_t f=(word>>8)&255,w=1u<<((word>>20)&15),h=1u<<((word>>24)&15);
    const size_t bytes = size_t(w)*h*(f==6?4:1)/(f==12?2:1);
    if((f!=6 && f!=12 && f!=15) || header>xpr.size() || bytes>xpr.size()-header)return 4;
    const uint32_t shape[]{f,w,h};
    const auto key=Hash(xpr.data()+header,bytes,Hash(shape,sizeof(shape),1469598103934665603ull));
    std::vector<uint8_t> raw;
    if(f==6) {
        raw.resize(bytes);uint32_t mx,my,mz;SwizzleMasks(w,h,1,mx,my,mz);
        for(uint32_t y=0;y<h;++y)for(uint32_t x=0;x<w;++x)
            std::memcpy(raw.data()+(size_t(y)*w+x)*4,xpr.data()+header+(Deposit(x,mx)|Deposit(y,my))*4,4);
    } else if(!menu_hd::DecodeNative(w,h,f,std::span(xpr).subspan(header,bytes),{},raw))return 5;
    auto high=menu_hd::Upscale4x(w,h,raw);
    if(high.empty())return 6;
    const bool font=std::strcmp(argv[3],"font")==0;
    uint32_t scale=4;
    if(font) {
        if(w!=256||h!=256)return 7;
        high=menu_clean::Pixels();
        scale=menu_clean::scale;
    } else if (std::strcmp(argv[3],"art4")!=0) {
        // Two-times art bounds memory; font contours retain four-times coverage.
        std::vector<uint8_t> half(size_t(w)*h*16);
        for(uint32_t y=0;y<h*2;++y)for(uint32_t x=0;x<w*2;++x) {
            float alpha=0; float color[3]{};
            for(unsigned dy=0;dy<2;++dy)for(unsigned dx=0;dx<2;++dx) {
                const auto* p=high.data()+(size_t(y*2+dy)*w*4+x*2+dx)*4;
                alpha+=p[3];for(unsigned c=0;c<3;++c)color[c]+=float(p[c])*p[3];
            }
            auto* p=half.data()+(size_t(y)*w*2+x)*4;
            p[3]=menu_hd::detail::Byte(alpha*.25f);
            for(unsigned c=0;c<3;++c)p[c]=alpha?menu_hd::detail::Byte(color[c]/alpha):0;
        }
        high.swap(half);scale=2;
    }
    uint32_t dds[32]{};dds[0]=0x20534444;dds[1]=124;dds[2]=0x100F;dds[3]=h*scale;dds[4]=w*scale;dds[5]=w*scale*4;
    dds[19]=32;dds[20]=0x41;dds[22]=32;dds[23]=0xff0000;dds[24]=0xff00;dds[25]=0xff;dds[26]=0xff000000;dds[27]=0x1000;
    char name[100];std::snprintf(name,sizeof(name),"%ux%u_%016llx_%u.dds",w,h,(unsigned long long)key,f);
    std::filesystem::create_directories(argv[2]);
    std::ofstream output(std::filesystem::path(argv[2])/name,std::ios::binary);
    output.write(reinterpret_cast<const char*>(dds),sizeof(dds));output.write(reinterpret_cast<const char*>(high.data()),high.size());
    if(!output)return 8;
    std::printf("%s -> %s (%ux%u)\n",argv[1],name,w*scale,h*scale);
}
