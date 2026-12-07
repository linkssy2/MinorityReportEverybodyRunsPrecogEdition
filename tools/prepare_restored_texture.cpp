// Pack reviewed restored artwork with the original alpha and a consistent mip chain.
#define HD_TEXTURE_TEST
#include "prepare_hd_textures.cpp"
int main(int argc,char** argv) {
    try {
        if(argc!=4 && !(argc==5 && (std::string(argv[4])=="--art-alpha"||std::string(argv[4])=="--material")))return 2;
        const bool material=argc==5&&std::string(argv[4])=="--material";
        std::ifstream base(argv[1],std::ios::binary),pixels(argv[2],std::ios::binary);
        Bytes original((std::istreambuf_iterator<char>(base)),{}),raw((std::istreambuf_iterator<char>(pixels)),{});
        if(original.size()<128||std::memcmp(original.data(),"DDS ",4))throw std::runtime_error("Invalid fallback DDS");
        uint32_t header[32];std::memcpy(header,original.data(),128);
        const uint32_t w=header[4],h=header[3];
        if(!w||!h||w>16384||h>16384||header[22]!=32||header[23]!=0xff0000||header[26]!=0xff000000||
           raw.size()!=size_t(w)*h*4||original.size()<128+raw.size())throw std::runtime_error("Restoration dimensions/format mismatch");
        if(argc==4||material)for(size_t i=3;i<raw.size();i+=4)raw[i]=original[128+i];
        std::vector<Bytes> mips;mips.push_back(std::move(raw));uint32_t mw=w,mh=h;
        while(mw>1||mh>1){mips.push_back(material?HalfChannels(mw,mh,mips.back()):Half(mw,mh,mips.back()));mw=std::max(1u,mw/2);mh=std::max(1u,mh/2);}
        header[7]=uint32_t(mips.size());
        header[2]|=0x20000; // DDSD_MIPMAPCOUNT: menu baselines originally contain only one level.
        header[27]|=0x401008; // Texture, complex surface and mipmap caps.
        std::ofstream output(argv[3],std::ios::binary);output.write(reinterpret_cast<char*>(header),128);
        for(const auto& mip:mips)output.write(reinterpret_cast<const char*>(mip.data()),mip.size());
        if(!output)throw std::runtime_error("Restored DDS write failed");
        std::printf("Packed restored %ux%u artwork, %u mips, %s alpha retained\n",w,h,header[7],argc==4||material?"original":"artwork");
    } catch(const std::exception& e){std::fprintf(stderr,"%s\n",e.what());return 1;}
}
