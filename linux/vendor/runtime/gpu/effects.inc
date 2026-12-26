// Uses the normal command stream and segment fences. No per-draw GPU waits.
bool VulkanBackend::PrepareEffects() {
    if (fxLayout_) return fxPipes_[7]!=VK_NULL_HANDLE;
    VkDescriptorSetLayoutBinding bindings[13]{};
    unsigned n=0;
    auto binding=[&](unsigned slot,VkDescriptorType type,VkSampler* sampler=nullptr){
        bindings[n++]={slot,type,1,VK_SHADER_STAGE_COMPUTE_BIT,sampler};
    };
    binding(0,VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER);
    for(unsigned i=1;i<=3;++i) binding(i,VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE);
    for(unsigned i=6;i<=9;++i) binding(i,VK_DESCRIPTOR_TYPE_STORAGE_IMAGE);
    for(int i=0;i<5;++i) {
        VkSamplerCreateInfo s{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
        s.minFilter=s.magFilter=i==2?VK_FILTER_LINEAR:VK_FILTER_NEAREST;
        s.mipmapMode=i==2?VK_SAMPLER_MIPMAP_MODE_LINEAR:VK_SAMPLER_MIPMAP_MODE_NEAREST;
        s.addressModeU=s.addressModeV=s.addressModeW=i==1?VK_SAMPLER_ADDRESS_MODE_MIRRORED_REPEAT:
            i==4?VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER:VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        s.maxLod=VK_LOD_CLAMP_NONE;
        if(vkCreateSampler(device_,&s,nullptr,&fxSamplers_[i])) return false;
        binding(11+i,VK_DESCRIPTOR_TYPE_SAMPLER,&fxSamplers_[i]);
    }
    VkDescriptorSetLayoutCreateInfo d{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
    d.bindingCount=n; d.pBindings=bindings;
    if(vkCreateDescriptorSetLayout(device_,&d,nullptr,&fxSet_)) return false;
    VkPushConstantRange range{VK_SHADER_STAGE_COMPUTE_BIT,0,8};
    VkPipelineLayoutCreateInfo layout{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    layout.setLayoutCount=1; layout.pSetLayouts=&fxSet_;
    layout.pushConstantRangeCount=1; layout.pPushConstantRanges=&range;
    if(vkCreatePipelineLayout(device_,&layout,nullptr,&fxLayout_)) return false;
    auto make=[&](unsigned i,const auto& code,const char* entry) {
        VkShaderModuleCreateInfo m{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
        m.codeSize=sizeof(code); m.pCode=code;
        VkComputePipelineCreateInfo p{VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO};
        p.layout=fxLayout_;
        p.stage.sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        p.stage.stage=VK_SHADER_STAGE_COMPUTE_BIT; p.stage.pName=entry;
        if(vkCreateShaderModule(device_,&m,nullptr,&p.stage.module)) return false;
        auto status=vkCreateComputePipelines(device_,pipelineCache_,1,&p,nullptr,&fxPipes_[i]);
        vkDestroyShaderModule(device_,p.stage.module,nullptr);
        return status==VK_SUCCESS;
    };
    return make(0,effect0,entry0) &&
           make(1,effect1,entry1) &&
           make(2,effect2,entry2) &&
           make(3,effect3,entry3) &&
           make(4,effect4,entry4) &&
           make(5,effect5,entry5) &&
           make(6,effect6,entry6) &&
           make(7,effect7,entry7);
}

void VulkanBackend::ReleaseEffects() {
    for(auto view:fxViews_) vkDestroyImageView(device_,view,nullptr);
    for(auto img:{&crop_,&depths_,&normals_,&obscurance_,&blurred_,&visibility_,&result_,&before_}) DestroyImage(*img);
    for(auto p:fxPipes_) vkDestroyPipeline(device_,p,nullptr);
    vkDestroyPipelineLayout(device_,fxLayout_,nullptr);
    vkDestroyDescriptorSetLayout(device_,fxSet_,nullptr);
    for(auto s:fxSamplers_) vkDestroySampler(device_,s,nullptr);
}

bool VulkanBackend::EffectImages(unsigned w,unsigned h,bool ao) {
    if(!PrepareEffects() || w<16 || h<16) return false;
    if(result_.w!=w || result_.h!=h || !result_.Valid() || (ao && fxViews_.size()!=16)) {
        EnsureRecording();
        for(auto v:fxViews_) Cur().garbage.push_back([this,v]{vkDestroyImageView(device_,v,nullptr);});
        fxViews_.clear();
        for(auto img:{&crop_,&depths_,&normals_,&obscurance_,&blurred_,&visibility_,&result_,&before_}) {
            DeferDestroyImage(*img); *img={};
        }
        selectedImage_={};
        constexpr auto usage=VK_IMAGE_USAGE_STORAGE_BIT|VK_IMAGE_USAGE_SAMPLED_BIT;
        result_=CreateImage(w,h,VK_FORMAT_R8G8B8A8_UNORM,usage,VK_IMAGE_ASPECT_COLOR_BIT);
        if(!result_.Valid()) return false;
        if(ao) {
            auto array=[&](VkFormat fmt,unsigned levels=1) {
                return CreateImage((w+1)/2,(h+1)/2,fmt,usage,VK_IMAGE_ASPECT_COLOR_BIT,4,VK_IMAGE_TYPE_2D,levels);
            };
            crop_=CreateImage(w,h,VK_FORMAT_R32_SFLOAT,usage,VK_IMAGE_ASPECT_COLOR_BIT);
            visibility_=CreateImage(w,h,VK_FORMAT_R32_SFLOAT,usage,VK_IMAGE_ASPECT_COLOR_BIT);
            depths_=array(VK_FORMAT_R32_SFLOAT,4);
            normals_=array(VK_FORMAT_R32G32B32A32_SFLOAT);
            obscurance_=array(VK_FORMAT_R32G32_SFLOAT);
            blurred_=array(VK_FORMAT_R32G32_SFLOAT);
            if(!crop_.Valid() || !visibility_.Valid()) return false;
            for(auto img:{&depths_,&depths_,&obscurance_,&blurred_}) {
                if(!img->Valid() || !normals_.Valid()) return false;
                for(unsigned i=0;i<4;++i) {
                    VkImageViewCreateInfo v{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
                    v.image=img->image; v.format=img->format; v.viewType=VK_IMAGE_VIEW_TYPE_2D_ARRAY;
                    v.subresourceRange=fxViews_.size()<4 ? VkImageSubresourceRange{VK_IMAGE_ASPECT_COLOR_BIT,i,1,0,4} :
                        VkImageSubresourceRange{VK_IMAGE_ASPECT_COLOR_BIT,0,img==&depths_?4u:1u,i,1};
                    VkImageView view;
                    if(vkCreateImageView(device_,&v,nullptr,&view)) return false;
                    fxViews_.push_back(view);
                }
            }
        }
    }
    if(!ao && !before_.Valid()) before_=CreateImage(w,h,kBgra,VK_IMAGE_USAGE_TRANSFER_DST_BIT|VK_IMAGE_USAGE_SAMPLED_BIT,VK_IMAGE_ASPECT_COLOR_BIT);
    return ao || before_.Valid();
}

bool VulkanBackend::Dispatch(unsigned i,unsigned x,unsigned y,const FFX_CACAO_Constants& constants,
        std::initializer_list<VkImageView> inputs,std::initializer_list<VkImageView> outputs) {
    EnsureSetRoom();
    auto a=UploadAlloc(sizeof(constants),256);
    if(!a.cpu) return false;
    std::memcpy(a.cpu,&constants,sizeof(constants));
    VkDescriptorSetAllocateInfo info{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
    info.descriptorPool=Cur().pool; info.descriptorSetCount=1; info.pSetLayouts=&fxSet_;
    VkDescriptorSet set;
    if(vkAllocateDescriptorSets(device_,&info,&set)) return false;
    ++Cur().sets;
    VkDescriptorBufferInfo buf{a.buffer,a.off,sizeof(constants)};
    VkDescriptorImageInfo images[8]{};
    VkWriteDescriptorSet writes[8]{};
    unsigned n=0;
    auto write=[&](unsigned slot,VkDescriptorType type,VkImageView view) {
        auto& d=writes[n]; d.sType=VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        d.dstSet=set; d.dstBinding=slot; d.descriptorType=type; d.descriptorCount=1;
        if(!slot) d.pBufferInfo=&buf;
        else {
            images[n]={VK_NULL_HANDLE,view,slot<6?VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL:VK_IMAGE_LAYOUT_GENERAL};
            d.pImageInfo=&images[n];
        }
        ++n;
    };
    write(0,VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,{});
    unsigned slot=1;
    for(auto v:inputs) write(slot++,VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,v);
    slot=6;
    for(auto v:outputs) write(slot++,VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,v);
    vkUpdateDescriptorSets(device_,n,writes,0,nullptr);
    int params[]={ReversedDepth()?1:0,std::clamp(int(result_.h/540),1,4)};
    vkCmdPushConstants(Cmd(),fxLayout_,VK_SHADER_STAGE_COMPUTE_BIT,0,8,params);
    vkCmdBindPipeline(Cmd(),VK_PIPELINE_BIND_POINT_COMPUTE,fxPipes_[i]);
    vkCmdBindDescriptorSets(Cmd(),VK_PIPELINE_BIND_POINT_COMPUTE,fxLayout_,0,1,&set,0,nullptr);
    vkCmdDispatch(Cmd(),x,y,1);
    return true;
}

void VulkanBackend::Apply(Effect effect,const float* value) {
    if(effect==Highlight && value[3]>0) { selecting_=true; return; }
    if(effect!=Ambient) {
        selecting_=false;
        if(!selectedImage_) return;
        auto selected=selectedImage_; selectedImage_={};
        if(!boundRt_ || selected!=boundRt_->res.image) return;
    } else if(!boundDs_ || !boundRt_ || !boundDs_->res.srvView || !app::Get().ambient_occlusion ||
              value[0]<=0 || value[5]<=0 || std::abs(value[11]-1)>1e-5f || !(value[14]<0 && value[10]>=1)) return;
    auto& target=*boundRt_;
    const unsigned w=target.w,h=target.h,x=(w+7)/8,y=(h+7)/8;
    if(effect==Ambient && (boundDs_->w!=w || boundDs_->h!=h)) return;
    FlushPass();
    if(!EffectImages(w,h,effect==Ambient)) return;
    auto read=[&](ImageRes& r){Transition(r,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);};
    auto write=[&](ImageRes& r){Transition(r,VK_IMAGE_LAYOUT_GENERAL);};
    auto& color=Resolved(target);
    read(color);
    FFX_CACAO_Constants c{};
    if(effect==Ambient) {
        auto& z=Resolved(*boundDs_);
        read(z);
        FFX_CACAO_Settings settings=FFX_CACAO_DEFAULT_SETTINGS;
        settings.qualityLevel=FFX_CACAO_QUALITY_HIGH;
        settings.generateNormals=FFX_CACAO_TRUE;
        settings.radius=1.2f;
        FFX_CACAO_BufferSizeInfo sizes{};
        FFX_CACAO_UpdateBufferSizeInfo(w,h,FFX_CACAO_FALSE,&sizes);
        FFX_CACAO_Matrix4x4 matrix{};
        std::memcpy(&matrix,value,sizeof(matrix));
        FFX_CACAO_UpdateConstants(&c,&settings,&sizes,&matrix,nullptr);
        auto hw=sizes.ssaoBufferWidth,hh=sizes.ssaoBufferHeight;
        auto u=(hw+7)/8,v=(hh+7)/8;
        write(crop_);
        if(!Dispatch(5,x,y,c,{z.srvView},{crop_.view})) return;
        read(crop_);
        write(depths_); write(normals_);
        auto& a=fxViews_;
        if(!Dispatch(0,u,v,c,{crop_.view},{a[0],a[1],a[2],a[3]}) ||
           !Dispatch(1,u,v,c,{crop_.view},{normals_.view})) return;
        read(depths_); read(normals_); write(obscurance_);
        for(unsigned p=0;p<4;p++) {
            auto slice=c;
            FFX_CACAO_UpdatePerPassConstants(&slice,&settings,&sizes,p);
            if(!Dispatch(2,u,v,slice,{a[4+p],normals_.view},{a[8+p]})) return;
        }
        read(obscurance_); write(blurred_);
        for(unsigned p=0;p<4;p++)
            if(!Dispatch(3,(hw+59)/60,(hh+43)/44,c,{a[8+p]},{a[12+p]})) return;
        read(blurred_); write(visibility_);
        if(!Dispatch(4,x,y,c,{blurred_.view},{visibility_.view})) return;
        read(visibility_); write(result_);
        if(!Dispatch(6,x,y,c,{color.view,visibility_.view,crop_.view},{result_.view})) return;
    } else {
        read(before_); write(result_);
        if(!Dispatch(7,x,y,c,{color.view,before_.view},{result_.view})) return;
    }
    const float uv[]={0,0,1,1};
    BlitInto(target,result_,uv,false,true,1,1.f,false);
}

bool VulkanBackend::PrepareShaders(const char* directory) {
    if(!PrepareEffects()) return false;
    if(!EnsureBlitPipeline(kBgra,false,false,false,1,false) ||
       !EnsureBlitPipeline(kBgra,true,false,false,1,false)) return false;
    unsigned count=0;
    for(const auto& file:std::filesystem::directory_iterator(directory)) {
        const auto name=file.path().filename().string();
        if(file.path().extension()!=".hlsl" || !(name.starts_with("vs_") || name.starts_with("ps_"))) continue;
        if(!file.is_regular_file() || file.file_size()>1048576 || ++count>4096) return false;
        std::ifstream stream(file.path(),std::ios::binary);
        std::string source((std::istreambuf_iterator<char>(stream)),{});
        uint64_t hash;
        if(source.empty() || !CompileModule(source,"main",name.starts_with("ps_"),hash)) return false;
    }
    // Only accept complete native recipes for the modules we just compiled.
    static_assert(sizeof(PsoKey)==264);
    std::ifstream recipes(std::filesystem::path(directory)/"draw-states.bin",std::ios::binary);
    PsoKey k{};
    unsigned prepared=0;
    while(recipes.read(reinterpret_cast<char*>(&k),sizeof k)) {
        if(++prepared>4096 || k.samples!=1 || k.motion || k.topo>2 ||
           k.has_rt>1 || k.has_ds>1 || k.rtfmt!=(k.has_rt?uint32_t(kBgra):0u) || k.regs>65535) return false;
        for(unsigned r=0;r<16;++r)
            if((k.regs & (1u<<r)) && ((k.elements[r]>>8)&255)>=16) return false;
        auto vs=modules_.find(k.vs),ps=modules_.find(k.ps);
        if(vs==modules_.end() || ps==modules_.end() || !EnsurePipeline(k,vs->second,ps->second)) return false;
    }
    if(!prepared || !recipes.eof() || recipes.gcount()) return false;
    SavePipelineCache();
    std::printf("Prepared %u game shader variants, %u draw pipelines and native effects\n",count,prepared);
    return count && std::filesystem::is_regular_file(pipelineCacheFile_);
}
