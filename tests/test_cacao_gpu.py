"""Offscreen execution of the actual optional CACAO D3D12 component.

No game, window, live input, application backend shell or copied AO algorithm.
"""
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
SDK = ROOT / "sdk/runtime"


class CacaoGpuTests(unittest.TestCase):
    def test_actual_compute_crop_composite_and_fenced_lifetime(self):
        compiler = shutil.which("clang++")
        if not compiler:
            self.skipTest("clang++ required")
        with tempfile.TemporaryDirectory(prefix="xbexbe-gtao-", dir=ROOT / "out") as temporary:
            folder = Path(temporary)
            cpp, exe = folder / "test.cpp", folder / "test.exe"
            cpp.write_text(DRIVER, encoding="utf-8")
            r = subprocess.run([compiler, "-std=c++20", "-O1", "-fuse-ld=lld", "-I", str(SDK), str(cpp),
                                str(SDK / "gpu/cacao.cpp"), "-o", str(exe), "-ld3d12", "-ldxgi", "-ld3dcompiler"],
                               capture_output=True, text=True, timeout=90)
            self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
            r = subprocess.run([str(exe)], capture_output=True, text=True, timeout=120)
            self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
            self.assertIn("CACAO GPU passed", r.stdout)
            print(r.stdout.strip())


DRIVER = r'''
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <d3d12.h>
#include <d3d12sdklayers.h>
#include <dxgi1_6.h>
#include <d3dcompiler.h>
#include <wrl/client.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>
#include "gpu/cacao.h"
using Microsoft::WRL::ComPtr;
#define CHECK(x) do {if(!(x)){fprintf(stderr,"line %d: %s\n",__LINE__,#x);exit(90);}} while(0)
constexpr UINT W=139,H=73;
constexpr DXGI_FORMAT F=DXGI_FORMAT_R8G8B8A8_UNORM;
struct Fixture {
    ComPtr<ID3D12Device> device;
    ComPtr<ID3D12CommandQueue> queue;
    ComPtr<ID3D12CommandAllocator> allocator;
    ComPtr<ID3D12GraphicsCommandList> list;
    ComPtr<ID3D12Fence> fence;
    ComPtr<ID3D12DescriptorHeap> rtvs;
    ComPtr<ID3D12InfoQueue> messages;
    std::vector<ComPtr<ID3DBlob>> compiled;
    std::vector<ComPtr<ID3D12Resource>> uploads;
    UINT64 serial=0;
    HANDLE event=CreateEvent(nullptr,FALSE,FALSE,nullptr);
    explicit Fixture(IDXGIAdapter* adapter) {
        CHECK(SUCCEEDED(D3D12CreateDevice(adapter,D3D_FEATURE_LEVEL_11_0,IID_PPV_ARGS(&device))));
        D3D12_COMMAND_QUEUE_DESC q{};
        CHECK(SUCCEEDED(device->CreateCommandQueue(&q,IID_PPV_ARGS(&queue))));
        CHECK(SUCCEEDED(device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT,IID_PPV_ARGS(&allocator))));
        CHECK(SUCCEEDED(device->CreateCommandList(0,D3D12_COMMAND_LIST_TYPE_DIRECT,allocator.Get(),nullptr,IID_PPV_ARGS(&list))));
        CHECK(SUCCEEDED(device->CreateFence(0,D3D12_FENCE_FLAG_NONE,IID_PPV_ARGS(&fence))));
        D3D12_DESCRIPTOR_HEAP_DESC hd{}; hd.Type=D3D12_DESCRIPTOR_HEAP_TYPE_RTV;hd.NumDescriptors=1;
        CHECK(SUCCEEDED(device->CreateDescriptorHeap(&hd,IID_PPV_ARGS(&rtvs))));
        device.As(&messages);
    }
    ~Fixture(){CloseHandle(event);}
    ComPtr<ID3D12Resource> texture(DXGI_FORMAT format,D3D12_RESOURCE_FLAGS flags,UINT samples=1) {
        D3D12_HEAP_PROPERTIES hp{};hp.Type=D3D12_HEAP_TYPE_DEFAULT;
        D3D12_RESOURCE_DESC rd{};rd.Dimension=D3D12_RESOURCE_DIMENSION_TEXTURE2D;
        rd.Width=W;rd.Height=H;rd.DepthOrArraySize=1;rd.MipLevels=1;rd.Format=format;
        rd.SampleDesc.Count=samples;rd.Flags=flags;
        ComPtr<ID3D12Resource> r;
        CHECK(SUCCEEDED(device->CreateCommittedResource(&hp,D3D12_HEAP_FLAG_NONE,&rd,D3D12_RESOURCE_STATE_COMMON,nullptr,IID_PPV_ARGS(&r))));
        return r;
    }
    ComPtr<ID3D12Resource> buffer(UINT64 size,D3D12_HEAP_TYPE type) {
        D3D12_HEAP_PROPERTIES hp{};hp.Type=type;
        D3D12_RESOURCE_DESC rd{};rd.Dimension=D3D12_RESOURCE_DIMENSION_BUFFER;
        rd.Width=size;rd.Height=1;rd.DepthOrArraySize=1;rd.MipLevels=1;rd.SampleDesc.Count=1;
        rd.Layout=D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
        ComPtr<ID3D12Resource> r;
        CHECK(SUCCEEDED(device->CreateCommittedResource(&hp,D3D12_HEAP_FLAG_NONE,&rd,
            type==D3D12_HEAP_TYPE_UPLOAD?D3D12_RESOURCE_STATE_GENERIC_READ:D3D12_RESOURCE_STATE_COPY_DEST,nullptr,IID_PPV_ARGS(&r))));
        return r;
    }
    void transition(ID3D12Resource* r,D3D12_RESOURCE_STATES a,D3D12_RESOURCE_STATES b) {
        if(a==b)return;
        D3D12_RESOURCE_BARRIER barrier{};barrier.Type=D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
        barrier.Transition={r,D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,a,b};list->ResourceBarrier(1,&barrier);
    }
    void upload(ID3D12Resource* dst,const std::vector<float>& data) {
        auto rd=dst->GetDesc(); D3D12_PLACED_SUBRESOURCE_FOOTPRINT fp{};UINT64 size,rowBytes;
        device->GetCopyableFootprints(&rd,0,1,0,&fp,nullptr,&rowBytes,&size);
        auto buf=buffer(size,D3D12_HEAP_TYPE_UPLOAD);void* mapped=nullptr;D3D12_RANGE none{0,0};
        CHECK(SUCCEEDED(buf->Map(0,&none,&mapped)));
        CHECK(rowBytes/W==4 || rowBytes/W==8);
        std::memset(mapped,0,size);
        for(UINT y=0;y<H;y++)for(UINT x=0;x<W;x++)
            std::memcpy((char*)mapped+fp.Offset+y*fp.Footprint.RowPitch+x*(rowBytes/W),data.data()+y*W+x,4);
        buf->Unmap(0,nullptr);
        transition(dst,D3D12_RESOURCE_STATE_COMMON,D3D12_RESOURCE_STATE_COPY_DEST);
        D3D12_TEXTURE_COPY_LOCATION from{},to{};from.pResource=buf.Get();from.Type=D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;from.PlacedFootprint=fp;
        to.pResource=dst;to.Type=D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
        list->CopyTextureRegion(&to,0,0,0,&from,nullptr);
        transition(dst,D3D12_RESOURCE_STATE_COPY_DEST,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
        uploads.push_back(buf);
    }
    void submit() {
        CHECK(SUCCEEDED(list->Close()));ID3D12CommandList* lists[]={list.Get()};queue->ExecuteCommandLists(1,lists);
        CHECK(SUCCEEDED(queue->Signal(fence.Get(),++serial)));
        CHECK(SUCCEEDED(fence->SetEventOnCompletion(serial,event)));CHECK(WaitForSingleObject(event,30000)==WAIT_OBJECT_0);
        CHECK(SUCCEEDED(device->GetDeviceRemovedReason()));uploads.clear();
        CHECK(SUCCEEDED(allocator->Reset()));CHECK(SUCCEEDED(list->Reset(allocator.Get(),nullptr)));
    }
    ID3DBlob* compile(const std::string& source,const char* entry,const char* profile) {
        ComPtr<ID3DBlob> code,errors;
        HRESULT hr=D3DCompile(source.data(),source.size(),nullptr,nullptr,nullptr,entry,profile,
            D3DCOMPILE_ENABLE_STRICTNESS|D3DCOMPILE_OPTIMIZATION_LEVEL3,0,&code,&errors);
        if(FAILED(hr)&&errors)fprintf(stderr,"%s %s: %s\n",entry,profile,(const char*)errors->GetBufferPointer());
        CHECK(SUCCEEDED(hr));compiled.push_back(code);return code.Get();
    }
    std::vector<unsigned char> read(ID3D12Resource* color,UINT samples) {
        ComPtr<ID3D12Resource> resolved;
        if(samples>1){
            resolved=texture(F,D3D12_RESOURCE_FLAG_NONE);
            transition(color,D3D12_RESOURCE_STATE_RENDER_TARGET,D3D12_RESOURCE_STATE_RESOLVE_SOURCE);
            transition(resolved.Get(),D3D12_RESOURCE_STATE_COMMON,D3D12_RESOURCE_STATE_RESOLVE_DEST);
            list->ResolveSubresource(resolved.Get(),0,color,0,F);
            transition(resolved.Get(),D3D12_RESOURCE_STATE_RESOLVE_DEST,D3D12_RESOURCE_STATE_COPY_SOURCE);
            color=resolved.Get();
        }else transition(color,D3D12_RESOURCE_STATE_RENDER_TARGET,D3D12_RESOURCE_STATE_COPY_SOURCE);
        auto rd=color->GetDesc();D3D12_PLACED_SUBRESOURCE_FOOTPRINT fp{};UINT64 size;
        device->GetCopyableFootprints(&rd,0,1,0,&fp,nullptr,nullptr,&size);
        auto out=buffer(size,D3D12_HEAP_TYPE_READBACK);
        D3D12_TEXTURE_COPY_LOCATION from{},to{};from.pResource=color;from.Type=D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
        to.pResource=out.Get();to.Type=D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;to.PlacedFootprint=fp;
        list->CopyTextureRegion(&to,0,0,0,&from,nullptr);submit();
        void* mapped=nullptr;CHECK(SUCCEEDED(out->Map(0,nullptr,&mapped)));
        std::vector<unsigned char> result(W*H*4);
        for(UINT y=0;y<H;y++)std::memcpy(result.data()+y*W*4,(char*)mapped+fp.Offset+y*fp.Footprint.RowPitch,W*4);
        D3D12_RANGE none{0,0};out->Unmap(0,&none);return result;
    }
    void noErrors() {
        if(!messages)return;
        for(UINT64 i=0;i<messages->GetNumStoredMessages();i++){
            SIZE_T size=0;messages->GetMessage(i,nullptr,&size);std::vector<char> storage(size);
            auto* m=(D3D12_MESSAGE*)storage.data();messages->GetMessage(i,m,&size);
            if(m->Severity<=D3D12_MESSAGE_SEVERITY_ERROR){fprintf(stderr,"D3D12: %s\n",m->pDescription);CHECK(false);}
        }
        messages->ClearStoredMessages();
    }
};

std::array<float,16> projection() {
    const float clipNear=.1f,clipFar=100;
    return {1.1f,0,0,0,0,1.2f,0,0,0,0,clipFar/(clipFar-clipNear),1,0,0,-clipNear*clipFar/(clipFar-clipNear),0};
}
float ndc(float z){auto p=projection();return p[10]+p[14]/z;}

std::vector<unsigned char> run(Fixture& f,gpu::Cacao& gtao,const D3D12_RECT& rect,
                               bool corner,float outside,UINT samples,bool reset=false,bool enabled=true,bool d24=false,bool reversed=false,bool d32s8=false) {
    auto depth=f.texture(d32s8?DXGI_FORMAT_R32G8X24_TYPELESS:d24?DXGI_FORMAT_R24G8_TYPELESS:DXGI_FORMAT_R32_FLOAT,
                         (d24||d32s8)?D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL:D3D12_RESOURCE_FLAG_NONE);
    auto color=f.texture(F,D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET,samples);
    std::vector<float> data(W*H,ndc(outside));
    for(LONG y=rect.top;y<rect.bottom;y++)for(LONG x=rect.left;x<rect.right;x++)
        data[y*W+x]=ndc(corner&&x<(rect.left+rect.right)/2?2.5f:3.f);
    // Preserve clear sky exactly in a strip inside the tested viewport.
    if(corner)for(LONG x=rect.left;x<rect.right;x++)data[rect.top*W+x]=1.f;
    if(reversed)for(float& value:data)value=1.f-value;
    if(d24)for(float& value:data){UINT packed=UINT(std::round(value*16777215.f));std::memcpy(&value,&packed,4);}
    f.upload(depth.Get(),data);
    auto rtv=f.rtvs->GetCPUDescriptorHandleForHeapStart();f.device->CreateRenderTargetView(color.Get(),nullptr,rtv);
    f.transition(color.Get(),D3D12_RESOURCE_STATE_COMMON,D3D12_RESOURCE_STATE_RENDER_TARGET);
    const float clear[]={.8f,.6f,.4f,.37f};f.list->ClearRenderTargetView(rtv,clear,0,nullptr);
    gpu::Cacao::Input input;input.depth=depth.Get();input.depth_format=d32s8?DXGI_FORMAT_R32_FLOAT_X8X24_TYPELESS:d24?DXGI_FORMAT_R24_UNORM_X8_TYPELESS:DXGI_FORMAT_R32_FLOAT;
    input.color=color.Get();input.color_view=rtv;input.color_format=F;input.viewport=rect;input.projection=projection();
    input.reversed_depth=reversed;
    auto compile=[&](const std::string& s,const char* e,const char* p){return f.compile(s,e,p);};
    auto invalid=input;invalid.viewport.left=-1;
    CHECK(!gtao.Execute(f.device.Get(),f.list.Get(),invalid,compile).applied);
    invalid=input;invalid.projection[15]=1;
    CHECK(!gtao.Execute(f.device.Get(),f.list.Get(),invalid,compile).applied);
    invalid=input;invalid.projection[8]=.02f;invalid.projection[12]=-.02f;
    CHECK(!gtao.Execute(f.device.Get(),f.list.Get(),invalid,compile).applied);
    invalid=input;invalid.projection[11]=2;
    CHECK(!gtao.Execute(f.device.Get(),f.list.Get(),invalid,compile).applied);
    invalid=input;invalid.projection[5]=-1;
    CHECK(!gtao.Execute(f.device.Get(),f.list.Get(),invalid,compile).applied);
    auto result=enabled?gtao.Execute(f.device.Get(),f.list.Get(),input,compile):gpu::Cacao::Result{};
    CHECK(result.applied==enabled);CHECK(bool(result.lifetime)==enabled);
    if(reset)gtao.Reset(); // outstanding token alone must retain all submitted resources
    auto pixels=f.read(color.Get(),samples); // fence completes before result is destroyed
    f.noErrors();return pixels;
}

void simultaneous(Fixture& f,gpu::Cacao& gtao) {
    const D3D12_RECT left{3,3,68,70},right{71,3,136,70};
    const auto expectedLeft=run(f,gtao,left,true,.3f,1);
    const auto expectedRight=run(f,gtao,right,false,.3f,1);
    auto depth=f.texture(DXGI_FORMAT_R32_FLOAT,D3D12_RESOURCE_FLAG_NONE);
    auto color=f.texture(F,D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET);
    std::vector<float> data(W*H,ndc(.3f));
    for(LONG y=left.top;y<left.bottom;y++)for(LONG x=left.left;x<left.right;x++)
        data[y*W+x]=y==left.top?1.f:ndc(x<(left.left+left.right)/2?2.5f:3.f);
    for(LONG y=right.top;y<right.bottom;y++)for(LONG x=right.left;x<right.right;x++)data[y*W+x]=ndc(3.f);
    f.upload(depth.Get(),data);
    const auto rtv=f.rtvs->GetCPUDescriptorHandleForHeapStart();f.device->CreateRenderTargetView(color.Get(),nullptr,rtv);
    f.transition(color.Get(),D3D12_RESOURCE_STATE_COMMON,D3D12_RESOURCE_STATE_RENDER_TARGET);
    const float clear[]={.8f,.6f,.4f,.37f};f.list->ClearRenderTargetView(rtv,clear,0,nullptr);
    gpu::Cacao::Input in;in.depth=depth.Get();in.depth_format=DXGI_FORMAT_R32_FLOAT;in.color=color.Get();
    in.color_view=rtv;in.color_format=F;in.projection=projection();in.viewport=left;
    auto compile=[&](const std::string& s,const char* e,const char* p){return f.compile(s,e,p);};
    auto first=gtao.Execute(f.device.Get(),f.list.Get(),in,compile);in.viewport=right;
    auto second=gtao.Execute(f.device.Get(),f.list.Get(),in,compile);
    CHECK(first.applied&&second.applied&&first.lifetime!=second.lifetime);
    gtao.Reset(); // both deferred heaps/resources must survive until this fence
    const auto combined=f.read(color.Get(),1);
    for(UINT y=0;y<H;y++)for(UINT x=0;x<W;x++){
        const UINT i=(y*W+x)*4;
        const auto& expected=x<UINT(right.left)?expectedLeft:expectedRight;
        CHECK(std::memcmp(combined.data()+i,expected.data()+i,4)==0);
    }
    f.noErrors();
}

void verify(Fixture& f,const char* name) {
    gpu::Cacao gtao;
    // Odd dimensions/origin: the mip chain and denoise must never read the
    // adjacent player's different depth or alter gutter/HUD pixels outside it.
    const D3D12_RECT rect{71,3,136,70};
    auto off=run(f,gtao,rect,true,.3f,1,false,false);
    CHECK(f.compiled.empty());
    unsigned preparedCalls=0;
    auto prepareCompile=[&](const std::string& s,const char* e,const char* p){++preparedCalls;return f.compile(s,e,p);};
    CHECK(!gtao.Prepare(nullptr,F,{1,0},prepareCompile));
    CHECK(!gtao.Prepare(f.device.Get(),DXGI_FORMAT_UNKNOWN,{1,0},prepareCompile));
    CHECK(gtao.Prepare(f.device.Get(),F,{1,0},prepareCompile));
    CHECK(preparedCalls==gpu::Cacao::ShaderSources().size());
    CHECK(gtao.Prepare(f.device.Get(),F,{1,0},prepareCompile));
    CHECK(preparedCalls==gpu::Cacao::ShaderSources().size()); // preparation is idempotent; Execute reuses its pipelines
    auto plane=run(f,gtao,rect,false,.3f,1);
    CHECK(f.compiled.size()==gpu::Cacao::ShaderSources().size());
    auto corner=run(f,gtao,rect,true,.3f,1);
    auto seam=run(f,gtao,rect,true,50.f,1,true);
    CHECK(corner==seam); // no frame jitter and no cross-viewport depth influence
    int changed=0, darkened=0, planeMin=255,planeCenterMin=255,cornerMin=255,contrast=0;
    for(UINT y=0;y<H;y++)for(UINT x=0;x<W;x++){
        UINT i=(y*W+x)*4;
        CHECK(corner[i+3]==off[i+3]); // alpha bit-exact throughout
        bool inside=x>=UINT(rect.left)&&x<UINT(rect.right)&&y>=UINT(rect.top)&&y<UINT(rect.bottom);
        if(!inside||y==UINT(rect.top)){CHECK(std::memcmp(corner.data()+i,off.data()+i,4)==0);continue;}
        planeMin=std::min(planeMin,int(plane[i]));cornerMin=std::min(cornerMin,int(corner[i]));
        if(x>UINT(rect.left+24)&&x<UINT(rect.right-24)&&y>UINT(rect.top+24)&&y<UINT(rect.bottom-24))
            planeCenterMin=std::min(planeCenterMin,int(plane[i]));
        CHECK(corner[i]<=off[i]&&corner[i+1]<=off[i+1]&&corner[i+2]<=off[i+2]);
        if(corner[i]+5<off[i])changed++;
        if(corner[i]+5<plane[i])darkened++;
        contrast=std::max(contrast,int(plane[i])-int(corner[i]));
    }
    printf("Plane range %d..204, center min %d; corner min %d; stronger occlusion pixels %d, maximum contrast %d\n",planeMin,planeCenterMin,cornerMin,darkened,contrast);
    CHECK(changed>10&&darkened>10);
    CHECK(planeCenterMin>=201); // unbiased front-facing center
    // Same grazing-angle visibility bound as the former 45% composite:
    // 204 - (204 - 188) / .45, rounded up for the full-visibility output.
    CHECK(planeMin>=169);
    CHECK(contrast>=15); // full visibility retains the real depth-step contact shadow
    // Composite into original multisampled color without resolving it first.
    D3D12_FEATURE_DATA_MULTISAMPLE_QUALITY_LEVELS support{F,4,D3D12_MULTISAMPLE_QUALITY_LEVELS_FLAG_NONE,0};
    CHECK(SUCCEEDED(f.device->CheckFeatureSupport(D3D12_FEATURE_MULTISAMPLE_QUALITY_LEVELS,&support,sizeof(support))));
    if(support.NumQualityLevels){auto ms=run(f,gtao,rect,true,.3f,4);CHECK(ms==corner);}
    auto d24=run(f,gtao,rect,true,.3f,1,false,true,true);
    for(size_t i=0;i<d24.size();i++)CHECK(std::abs(int(d24[i])-int(corner[i]))<=1);
    // Actual production depth/stencil format, including reversed host depth.
    auto d32s8=run(f,gtao,rect,true,.3f,1,false,true,false,true,true);
    for(size_t i=0;i<d32s8.size();i++)CHECK(std::abs(int(d32s8[i])-int(corner[i]))<=1);
    for(bool packed:{false,true}){
        auto reverse=run(f,gtao,rect,true,.3f,1,false,true,packed,true);
        for(size_t i=0;i<reverse.size();i++)CHECK(std::abs(int(reverse[i])-int(corner[i]))<=1);
    }
    // Horizontal layout/resize uses its own independently cropped allocation.
    const D3D12_RECT horizontal{3,38,137,70};
    auto a=run(f,gtao,horizontal,true,.3f,1),b=run(f,gtao,horizontal,true,50.f,1);
    CHECK(a==b);
    simultaneous(f,gtao);
    printf("%s: eight production shaders, %d AO pixels, odd crops/seams, sky/alpha, MSAA and fenced Reset passed\n",name,changed);
}
int main(){
    ComPtr<ID3D12Debug> debug;
    if(SUCCEEDED(D3D12GetDebugInterface(IID_PPV_ARGS(&debug))))debug->EnableDebugLayer();
    printf("D3D12 debug layer: %s\n",debug?"enabled":"not installed");
    ComPtr<IDXGIFactory4> factory;CHECK(SUCCEEDED(CreateDXGIFactory1(IID_PPV_ARGS(&factory))));
    ComPtr<IDXGIAdapter1> hardware;
    for(UINT i=0;factory->EnumAdapters1(i,&hardware)!=DXGI_ERROR_NOT_FOUND;i++){
        DXGI_ADAPTER_DESC1 d{};hardware->GetDesc1(&d);
        if(!(d.Flags&DXGI_ADAPTER_FLAG_SOFTWARE)&&SUCCEEDED(D3D12CreateDevice(hardware.Get(),D3D_FEATURE_LEVEL_11_0,__uuidof(ID3D12Device),nullptr)))break;
        hardware.Reset();
    }
    if(hardware){Fixture f(hardware.Get());verify(f,"Hardware");}
    ComPtr<IDXGIAdapter> warp;CHECK(SUCCEEDED(factory->EnumWarpAdapter(IID_PPV_ARGS(&warp))));
    {Fixture f(warp.Get());verify(f,"WARP");}
    puts("CACAO GPU passed (debug layer checked when installed)");
}
'''

if __name__ == "__main__":
    unittest.main()

