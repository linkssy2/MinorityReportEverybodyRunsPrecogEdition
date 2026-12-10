"""Real offscreen D3D12 test of the production MSAA resource/read/copy helpers.

No game, window, input or swap chain. The compiler and GPU are real; only the
application shell, guest pointer lookup and frame allocator boundary are local.
"""
from pathlib import Path
import os
import shutil
import subprocess
import tempfile
import unittest

from test_io_apc import function

ROOT = Path(__file__).resolve().parents[1]
SDK = ROOT / "sdk/runtime"


class MsaaGpuTests(unittest.TestCase):
    def test_real_device_color_depth_resolve_feedback_copy_and_readback(self):
        compiler = shutil.which("clang++")
        if not compiler:
            self.skipTest("clang++ required")
        source = (SDK / "gpu/d3d12.cpp").read_text(encoding="utf-8")
        hlsl = "\n".join(source[source.index(f"const char* {name} ="):source.index('\n)";', source.index(f"const char* {name} =")) + 5]
                         for name in ("kBlitHlsl", "kDepthHlsl", "kDepthMsHlsl", "kClearHlsl"))
        structs = "\n".join(source[source.index(f"struct {name} {{"):source.index("\n};", source.index(f"struct {name} {{")) + 4]
                            for name in ("BlitOptions", "ShrinkOptions", "PsoKey", "DrawBinds"))
        helpers = "\n".join(function(source, n) for n in (
            "D3D12_RESOURCE_DESC BufferDesc(", "D3D12_RESOURCE_DESC Texture2DDesc(",
            "D3D12_BLEND Blend(", "D3D12_BLEND_OP BlendOp(", "D3D12_COMPARISON_FUNC Cmp(",
            "D3D12_COMPARISON_FUNC ReversedCmp(", "D3D12_STENCIL_OP StencilOp(", "D3D12_PRIMITIVE_TOPOLOGY_TYPE TopologyType(", "void FillDepthStencilDesc("))
        rects = source[source.index("constexpr uint32_t kGuestRectBytes"):source.index("// one Blit per rect")]
        methods = "\n".join(function(source, n) for n in (
            "ID3D12PipelineState* D3D12Backend::EnsureClearPipeline(", "void D3D12Backend::ClearChannels(",
            "uint32_t D3D12Backend::SelectSamples(", "uint32_t D3D12Backend::SamplesForView(",
            "bool D3D12Backend::CreateTargetResource(", "bool D3D12Backend::CreateTargetView(",
            "void D3D12Backend::ReleaseTarget(", "void D3D12Backend::Transition(",
            "void D3D12Backend::SetFullViewport(", "void D3D12Backend::SetBlitTarget(",
            "D3D12_GRAPHICS_PIPELINE_STATE_DESC D3D12Backend::FullScreenPipelineDesc(",
            "ID3D12PipelineState* D3D12Backend::EnsurePassPipeline(",
            "ID3D12PipelineState* D3D12Backend::EnsureBlitPipeline(",
            "ID3D12PipelineState* D3D12Backend::EnsureDepthCopyPipeline(",
            "uint32_t D3D12Backend::EnsureBlitSamplers(", "void D3D12Backend::DrawFullScreen(",
            "void D3D12Backend::Blit(ID3D12Resource* src, DXGI_FORMAT fmt, const float uvrect[4], const BlitOptions&",
            "D3D12Backend::TargetRead D3D12Backend::ReadTarget(",
            "ID3D12Resource* D3D12Backend::Feedback(", "void D3D12Backend::DrawDepthCopy(",
            "void D3D12Backend::CopyByDraw(", "void D3D12Backend::CopyByRegion(",
            "D3D12Backend::CopySource D3D12Backend::PrepareCopySource(",
            "ComPtr<ID3D12Resource> D3D12Backend::Shrink(", "bool D3D12Backend::ReadBack(",
            "bool D3D12Backend::CreateRootSignature(", "void D3D12Backend::FillPipelineDesc(",
            "bool D3D12Backend::EnsureQueries(", "uint32_t D3D12Backend::BeginCountedDraw(",
            "void D3D12Backend::EndCountedDraw(", "void D3D12Backend::DeliverReports(",
            "void D3D12Backend::ApplySettings(", "float D3D12Backend::SamplesPerPixel(", "void D3D12Backend::Pass("))
        methods = methods.replace("D3D12Backend::", "")
        methods = methods.replace("uint32_t samples) {", "uint32_t samples = 1) {")
        methods = methods.replace("std::optional<uint32_t> sampler_slot) {", "std::optional<uint32_t> sampler_slot = {}) {")
        selection = function(source, "uint32_t D3D12Backend::SelectSamples(").replace("D3D12Backend::", "")
        depth_constants = source[source.index("constexpr DXGI_FORMAT kDepthTypeless"):source.index("const char* kDepthHlsl")]
        fixture = PREAMBLE + depth_constants + hlsl + structs + helpers + rects + BACKEND + methods + "\n};\n" + FALLBACK + selection + "\n};\n" + DRIVER
        with tempfile.TemporaryDirectory(prefix="xbexbe-msaa-gpu-", dir=ROOT / "analysis") as temporary:
            folder = Path(temporary)
            cpp, exe = folder / "test.cpp", folder / "test.exe"
            cpp.write_text(fixture, encoding="utf-8")
            (ROOT / "analysis/msaa-gpu-fixture.cpp").write_text(fixture, encoding="utf-8")
            r = subprocess.run([compiler, "-std=c++20", "-O1", "-fuse-ld=lld", "-I", str(SDK), str(cpp), str(SDK / "gpu/cacao.cpp"),
                                "-o", str(exe), "-ld3d12", "-ldxgi", "-ld3dcompiler"],
                               capture_output=True, text=True, timeout=90)
            self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
            r = subprocess.run([str(exe)], capture_output=True, text=True, timeout=90)
            self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
            self.assertIn("MSAA GPU passed", r.stdout)
            print(r.stdout.strip())
            # Wrong forward-depth resolve must lose coverage along the triangle's MSAA edges.
            wrong = fixture.replace("float d = 0;", "float d = 1;").replace("d = max(d, img.Load", "d = min(d, img.Load")
            self.assertNotEqual(wrong, fixture)
            cpp.write_text(wrong, encoding="utf-8")
            r = subprocess.run([compiler, "-std=c++20", "-O1", "-fuse-ld=lld", "-I", str(SDK), str(cpp), str(SDK / "gpu/cacao.cpp"),
                                "-o", str(exe), "-ld3d12", "-ldxgi", "-ld3dcompiler"], capture_output=True, text=True, timeout=90)
            self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
            r = subprocess.run([str(exe)], capture_output=True, text=True, timeout=90)
            self.assertEqual(r.returncode, 90, r.stdout + r.stderr)
            self.assertIn("pixels[i]>0?fabs(f-.3f)<.0001f:f==0", r.stderr)
            print("PASS: forward-depth negative control rejected by partial-coverage depth witness.")


PREAMBLE = r'''
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <d3d12.h>
#include <d3d12sdklayers.h>
#include <dxgi1_6.h>
#include <d3dcompiler.h>
#include <wrl/client.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <deque>
#include <optional>
#include <unordered_map>
#include <vector>
#include "gpu/ext.h"
#include "gpu/cacao.h"
#include "app/app.h"
using Microsoft::WRL::ComPtr;
using namespace gpu;
#define CHECK(x) do { if(!(x)){fprintf(stderr,"line %d: %s\n",__LINE__,#x);exit(90);} }while(0)
#define LOGI(...) ((void)0)
#define LOGE(...) ((void)0)
#define LOG_FIRST(...) ((void)0)
constexpr DXGI_FORMAT kBgra=DXGI_FORMAT_B8G8R8A8_UNORM;
constexpr uint32_t kSamplerCount=2048,kQueries=8192,kNoQuery=~0u;
constexpr uint64_t kBlitSamplerKey=0xB117,kDepthCopyKey=~0ull;
constexpr uint32_t kBlendDestColor=0x306,kFillWireframe=0x1B01;
struct { unsigned shrinks=0,settings_changes=0; } g_perf;
static std::atomic<uint32_t> g_msaa_samples{1};
static app::Settings settings;
app::Settings& app::Get(){return settings;}
float app::RenderScale(uint32_t){return 1;}
namespace texturedumper {bool Update(){return false;}}
namespace diag {bool Perf(){return false;}}
uint64_t gpu::Hash(const void* p,size_t n,uint64_t h){
 for(size_t i=0;i<n;++i)h=(h^((const unsigned char*)p)[i])*1099511628211ull;return h;
}
HRESULT CreateMeasuredPipeline(ID3D12Device* d,const D3D12_GRAPHICS_PIPELINE_STATE_DESC& p,ComPtr<ID3D12PipelineState>& o){
 HRESULT h=d->CreateGraphicsPipelineState(&p,IID_PPV_ARGS(&o));if(FAILED(h))fprintf(stderr,"PSO %08X\n",unsigned(h));return h;
}
static uint32_t guest[32];
namespace kernel { void W32(uint32_t p,uint32_t v){CHECK(p<sizeof(guest)&&!(p&3));guest[p/4]=v;} uint32_t R32(uint32_t p){CHECK(p<sizeof(guest)&&!(p&3));return guest[p/4];} }
uint32_t UploadPitch(uint32_t n){return (n+255)&~255u;}
'''

BACKEND = r'''
class D3D12Backend {
public:
 ComPtr<ID3D12Device> dev_; ComPtr<ID3D12GraphicsCommandList> cl_;
 ComPtr<ID3D12CommandQueue> queue_;ComPtr<ID3D12CommandAllocator> allocator_;ComPtr<ID3D12Fence> fence_;
 ComPtr<ID3D12DescriptorHeap> rtv_heap_,dsv_heap_,srv_heap_,smp_heap_;
 ComPtr<ID3D12RootSignature> root_;ComPtr<ID3D12Resource> lut_;
 ComPtr<ID3D12InfoQueue> errors_;ComPtr<ID3D12Resource> upload_;uint8_t* mapped=nullptr;uint64_t used=0,signal=0;
 uint32_t rtv_inc_=0,dsv_inc_=0,srv_inc_=0,smp_inc_=0,smp_used_=0,srv_used_=0;
 uint32_t msaa_samples_=1,msaa_requested_=1,pass_samples_=1,guest_w_=64,guest_h_=64;float scale_=1,scale_x_=1;
 struct ExtensionBoundary {bool Settings(){return false;} template<class C>void Reset(C&){} void MakeTarget(const Surface&,bool,uint32_t,uint32_t,float&,DXGI_FORMAT&){} };
 ExtensionBoundary* ext_=nullptr;Target* bound_rt_=nullptr;Target* bound_ds_=nullptr;
 DrawBinds binds_;
 Cacao cacao_; bool cacao_active_=false;
 void ReleasePackTextures(){}
 void DiscardDrawOutline(const Target* = nullptr,const char* = nullptr,uint32_t = 0){} // no selected geometry in this resource-only fixture
 void ClearCopiedDrawOutline(const Target&,const D3D12_RECT&){} // no selected geometry in this resource-only fixture
 struct Query{uint32_t index;float samples_per_pixel;};
 struct Report{uint32_t va;std::vector<Query> queries;uint64_t fence;};
 ComPtr<ID3D12QueryHeap> query_heap_;ComPtr<ID3D12Resource> query_rb_;
 const uint64_t* query_counts_=nullptr;uint32_t query_next_=0;std::vector<Query> counted_;
 std::deque<Report> reports_;uint64_t presents_=47;
 FILE* cap_=nullptr;uint32_t cap_i_=0;
 std::vector<uint32_t> free_rtv_,free_dsv_;
 std::unordered_map<uint64_t,Target> targets_;
 std::unordered_map<uint64_t,ComPtr<ID3D12PipelineState>> blit_psos_;
 std::unordered_map<uint64_t,ComPtr<ID3DBlob>> blobs_;
 std::unordered_map<uint64_t,uint32_t> samplers_;
 struct Frame{std::vector<ComPtr<ID3D12Resource>> garbage;} frame;
 Frame& CurrentFrame(){return frame;}
 struct Alloc{ID3D12Resource* res;uint64_t off;uint8_t* cpu;D3D12_GPU_VIRTUAL_ADDRESS gpu;};
 struct TargetRead{ID3D12Resource* res;D3D12_RESOURCE_STATES* state;DXGI_FORMAT fmt;};
 struct CopyList{uint32_t count,src_rects,dst_points;};
 struct CopySource{ID3D12Resource* res;ComPtr<ID3D12Resource> down;};
 void Resolve(Target&){ }
 D3D12_CPU_DESCRIPTOR_HANDLE Cpu(ID3D12DescriptorHeap* h,uint32_t i,uint32_t inc){auto p=h->GetCPUDescriptorHandleForHeapStart();p.ptr+=size_t(i)*inc;return p;}
 D3D12_GPU_DESCRIPTOR_HANDLE Gpu(ID3D12DescriptorHeap* h,uint32_t i,uint32_t inc){auto p=h->GetGPUDescriptorHandleForHeapStart();p.ptr+=size_t(i)*inc;return p;}
 Alloc Upload(uint64_t size,uint64_t align=256){used=(used+align-1)&~(align-1);CHECK(used+size<1048576);Alloc a{upload_.Get(),used,mapped+used,upload_->GetGPUVirtualAddress()+used};used+=size;return a;}
 uint32_t AllocSrvSlots(uint32_t n){auto i=srv_used_;srv_used_+=n;CHECK(srv_used_<4096);return i;}
 ID3DBlob* Compile(const std::string& src,const char* entry,const char* profile,uint64_t& hash){
  hash=Hash(src.data(),src.size());hash=Hash(entry,strlen(entry),hash);hash=Hash(profile,strlen(profile),hash);
  auto& b=blobs_[hash];if(b)return b.Get();ComPtr<ID3DBlob> err;
  HRESULT hr=D3DCompile(src.data(),src.size(),nullptr,nullptr,nullptr,entry,profile,D3DCOMPILE_OPTIMIZATION_LEVEL1,0,&b,&err);
  if(FAILED(hr))fprintf(stderr,"shader: %s\n",err?(char*)err->GetBufferPointer():"?");CHECK(SUCCEEDED(hr));return b.Get();
 }
 void ResetCommands(){
  ID3D12DescriptorHeap* heaps[]={srv_heap_.Get(),smp_heap_.Get()};cl_->SetDescriptorHeaps(2,heaps);cl_->SetGraphicsRootSignature(root_.Get());
 }
 void CheckErrors(){
  if(!errors_)return;
  for(UINT64 i=0;i<errors_->GetNumStoredMessages();++i){SIZE_T n=0;errors_->GetMessage(i,nullptr,&n);std::vector<char>b(n);auto*m=(D3D12_MESSAGE*)b.data();errors_->GetMessage(i,m,&n);
   if(m->Severity<=D3D12_MESSAGE_SEVERITY_ERROR){fprintf(stderr,"D3D12 %u %s\n",m->ID,m->pDescription);exit(91);}}
  errors_->ClearStoredMessages();
 }
 void Flush(){
  CHECK(SUCCEEDED(cl_->Close()));ID3D12CommandList* lists[]={cl_.Get()};queue_->ExecuteCommandLists(1,lists);
  CHECK(SUCCEEDED(queue_->Signal(fence_.Get(),++signal)));HANDLE ev=CreateEvent(nullptr,FALSE,FALSE,nullptr);
  CHECK(SUCCEEDED(fence_->SetEventOnCompletion(signal,ev)));CHECK(WaitForSingleObject(ev,20000)==WAIT_OBJECT_0);CloseHandle(ev);
  CHECK(SUCCEEDED(dev_->GetDeviceRemovedReason()));CheckErrors();CHECK(SUCCEEDED(allocator_->Reset()));CHECK(SUCCEEDED(cl_->Reset(allocator_.Get(),nullptr)));ResetCommands();
 }
 void Init(bool warp){
  ComPtr<ID3D12Debug> debug;bool validation=SUCCEEDED(D3D12GetDebugInterface(IID_PPV_ARGS(&debug)));if(validation)debug->EnableDebugLayer();
  ComPtr<IDXGIFactory4> factory;CHECK(SUCCEEDED(CreateDXGIFactory1(IID_PPV_ARGS(&factory))));ComPtr<IDXGIAdapter> adapter;
  if(warp)CHECK(SUCCEEDED(factory->EnumWarpAdapter(IID_PPV_ARGS(&adapter))));
  CHECK(SUCCEEDED(D3D12CreateDevice(adapter.Get(),D3D_FEATURE_LEVEL_11_0,IID_PPV_ARGS(&dev_))));dev_.As(&errors_);
  printf("device=%s debug=%u\n",warp?"WARP":"hardware",validation);
  D3D12_COMMAND_QUEUE_DESC q{};CHECK(SUCCEEDED(dev_->CreateCommandQueue(&q,IID_PPV_ARGS(&queue_))));
  CHECK(SUCCEEDED(dev_->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT,IID_PPV_ARGS(&allocator_))));
  CHECK(SUCCEEDED(dev_->CreateCommandList(0,D3D12_COMMAND_LIST_TYPE_DIRECT,allocator_.Get(),nullptr,IID_PPV_ARGS(&cl_))));
  CHECK(SUCCEEDED(dev_->CreateFence(0,D3D12_FENCE_FLAG_NONE,IID_PPV_ARGS(&fence_))));
  auto heap=[&](D3D12_DESCRIPTOR_HEAP_TYPE ty,uint32_t n,bool visible,ComPtr<ID3D12DescriptorHeap>& out,uint32_t&inc){
   D3D12_DESCRIPTOR_HEAP_DESC d{};d.Type=ty;d.NumDescriptors=n;d.Flags=visible?D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE:D3D12_DESCRIPTOR_HEAP_FLAG_NONE;
   CHECK(SUCCEEDED(dev_->CreateDescriptorHeap(&d,IID_PPV_ARGS(&out))));inc=dev_->GetDescriptorHandleIncrementSize(ty);};
  heap(D3D12_DESCRIPTOR_HEAP_TYPE_RTV,128,false,rtv_heap_,rtv_inc_);heap(D3D12_DESCRIPTOR_HEAP_TYPE_DSV,64,false,dsv_heap_,dsv_inc_);
  heap(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV,4096,true,srv_heap_,srv_inc_);heap(D3D12_DESCRIPTOR_HEAP_TYPE_SAMPLER,2048,true,smp_heap_,smp_inc_);
  for(uint32_t i=127;i>0;--i)free_rtv_.push_back(i);for(uint32_t i=63;i>0;--i)free_dsv_.push_back(i);
  CHECK(CreateRootSignature());D3D12_HEAP_PROPERTIES hp{D3D12_HEAP_TYPE_UPLOAD};auto bd=BufferDesc(1048576);
  CHECK(SUCCEEDED(dev_->CreateCommittedResource(&hp,D3D12_HEAP_FLAG_NONE,&bd,D3D12_RESOURCE_STATE_GENERIC_READ,nullptr,IID_PPV_ARGS(&upload_))));
  CHECK(SUCCEEDED(upload_->Map(0,nullptr,(void**)&mapped)));ResetCommands();
 }
 Target& Make(uint64_t key,bool depth=false){auto&t=targets_[key];t.gw=t.gh=64;t.depth=depth;t.data=uint32_t(key);CHECK(CreateTargetResource(t,{}));CHECK(CreateTargetView(t));return t;}
 std::vector<uint8_t> Pixels(Target&t){auto r=ReadTarget(t);CHECK(r.res);Transition(r.res,*r.state,D3D12_RESOURCE_STATE_COPY_SOURCE);std::vector<uint8_t>v;CHECK(ReadBack(r.res,64,64,v));return v;}
'''

FALLBACK = r'''
struct FeatureDevice {
 uint32_t max=4;bool fail=false;
 HRESULT CheckFeatureSupport(D3D12_FEATURE,void* data,UINT){auto*q=(D3D12_FEATURE_DATA_MULTISAMPLE_QUALITY_LEVELS*)data;q->NumQualityLevels=q->SampleCount<=max?1:0;return fail?E_FAIL:S_OK;}
};
class SelectionFixture {public:
 FeatureDevice feature;FeatureDevice* dev_=&feature;std::unordered_map<uint64_t,Target> targets_;
'''

DRIVER = r'''
const char* triangle=R"(
float4 vs(uint id:SV_VertexID):SV_Position {
 float2 p[3]={float2(-0.83,0.79),float2(0.88,0.61),float2(-0.31,-0.86)};
 return float4(p[id],0.3,1);
}
float4 ps():SV_Target{return float4(1,1,1,1);}
)";
void Run(bool warp){
 D3D12Backend b;b.Init(warp);CHECK(b.SelectSamples(0)==1&&b.SelectSamples(3)==1);
 for(uint32_t requested:{1u,2u,4u,1u}){
  settings.msaa_samples=requested;b.ApplySettings();CHECK(b.targets_.empty());CHECK(b.free_rtv_.size()==127&&b.free_dsv_.size()==63);
  CHECK(g_msaa_samples.load()==b.msaa_samples_);CHECK(b.msaa_samples_<=requested);uint32_t n=b.msaa_samples_;
  auto&c=b.Make(100+requested);auto&z=b.Make(200+requested,true);
  CHECK(c.res->GetDesc().SampleDesc.Count==n&&z.res->GetDesc().SampleDesc.Count==n);
  uint64_t h;auto*vs=b.Compile(triangle,"vs","vs_5_0",h);auto*ps=b.Compile(triangle,"ps","ps_5_0",h);
  PsoKey key{};key.samples=n;key.has_rt=key.has_ds=1;key.rtfmt=kBgra;key.topo=2;key.src=1;key.wmask=15;key.zen=key.zwrite=1;key.zfunc=0x201;
  D3D12_GRAPHICS_PIPELINE_STATE_DESC desc{};b.FillPipelineDesc(key,vs,ps,desc);CHECK(desc.SampleDesc.Count==n);
  b.bound_rt_=&c;b.bound_ds_=&z;CHECK(b.SamplesPerPixel()==float(n));b.bound_rt_=b.bound_ds_=nullptr;
  ComPtr<ID3D12PipelineState> pso;CHECK(SUCCEEDED(CreateMeasuredPipeline(b.dev_.Get(),desc,pso)));
  auto rh=b.Cpu(b.rtv_heap_.Get(),c.view,b.rtv_inc_),dh=b.Cpu(b.dsv_heap_.Get(),z.view,b.dsv_inc_);
  b.cl_->OMSetRenderTargets(1,&rh,FALSE,&dh);b.SetFullViewport(64,64);b.cl_->SetPipelineState(pso.Get());b.cl_->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);b.bound_rt_=&c;b.bound_ds_=&z;State count_state{};count_state.simple[kMCountEnable>>2]=1;
  b.counted_.clear();uint32_t query=b.BeginCountedDraw(count_state);CHECK(query!=kNoQuery);b.cl_->DrawInstanced(3,1,0,0);b.EndCountedDraw(query);
  CHECK(b.counted_.size()==1&&b.counted_[0].samples_per_pixel==float(n));
  b.reports_.push_back({64,b.counted_,b.signal+1});guest[19]=1;b.DeliverReports();CHECK(guest[19]==1);
  auto pixels=b.Pixels(c);unsigned edge=0,white=0,black=0;for(size_t i=0;i<pixels.size();i+=4){auto v=pixels[i];edge+=v>0&&v<255;white+=v==255;black+=v==0;}
  CHECK(white>300&&black>300);CHECK(n==1?edge==0:edge>20);
  b.DeliverReports();CHECK(guest[19]==0&&guest[16]==47&&guest[17]==0);
  CHECK(guest[18]==uint32_t(std::lround(double(b.query_counts_[query])/n)));
  CHECK(guest[18]>=white&&guest[18]<=white+edge);
  // The extension pass resolves a source that is also its output target, then restores its RTV state.
  ID3D12Resource* sources[3]={c.res.Get(),nullptr,nullptr};DXGI_FORMAT formats[3]={kBgra,kBgra,kBgra};float params[8]={0,0,1,1,0,1,1,1};
  b.Pass(kBlitHlsl,"psmain",kBgra,rh,64,64,sources,formats,params,-1);CHECK(c.state==D3D12_RESOURCE_STATE_RENDER_TARGET);CHECK(b.Pixels(c)==pixels);
  auto depth=b.Pixels(z);CHECK(depth.size()==pixels.size());unsigned front=0;for(size_t i=0;i<depth.size();i+=4){float f;memcpy(&f,&depth[i],4);CHECK(f>=0&&f<=1);front+=fabs(f-.3f)<.0001f;CHECK(pixels[i]>0?fabs(f-.3f)<.0001f:f==0);}
  CHECK(front>300);
  auto* feedback=b.Feedback(c);CHECK(feedback&&feedback->GetDesc().SampleDesc.Count==1);
  b.Transition(feedback,c.fb_state,D3D12_RESOURCE_STATE_COPY_SOURCE);
  std::vector<uint8_t> fp;CHECK(b.ReadBack(feedback,64,64,fp));CHECK(fp==pixels);
  auto&copy=b.Make(300+requested);auto r=b.ReadTarget(c);b.CopyByDraw(c,r.res,*r.state,copy,{0,0,0});CHECK(b.Pixels(copy)==pixels);
  auto&zd=b.Make(400+requested,true);auto*dps=b.EnsureDepthCopyPipeline(n);CHECK(dps);b.DrawDepthCopy(z,zd,dps);CHECK(b.Pixels(zd)==depth);
  auto src=b.PrepareCopySource(c,{});CHECK(src.res->GetDesc().SampleDesc.Count==1);std::vector<uint8_t>rp;CHECK(b.ReadBack(src.res,64,64,rp));CHECK(rp==pixels);
  auto cr=b.ReadTarget(c);auto down=b.Shrink(cr.res,*cr.state,cr.fmt,32,32,{});CHECK(down&&down->GetDesc().SampleDesc.Count==1);
  std::vector<uint8_t>reduced;CHECK(b.ReadBack(down.Get(),32,32,reduced));CHECK(reduced.size()==4096);
  if(n==1){auto&region=b.Make(500+requested);auto rr=b.ReadTarget(c);b.CopyByRegion(c,rr.res,*rr.state,region,{0,0,0});CHECK(b.Pixels(region)==pixels);}
  // Partial clears are an existing Minority path: preserve G/B/A and pixels outside the rect.
  auto&masked=b.Make(600+requested);const float base[]={0.25f,0.5f,0.75f,1};
  b.cl_->ClearRenderTargetView(b.Cpu(b.rtv_heap_.Get(),masked.view,b.rtv_inc_),base,0,nullptr);
  auto before_mask=b.Pixels(masked);b.Transition(masked.res.Get(),masked.state,D3D12_RESOURCE_STATE_RENDER_TARGET);
  const float red[]={1,0,0,0};b.ClearChannels(masked,red,D3D12_COLOR_WRITE_ENABLE_RED,{{8,10,32,42}});
  auto mp=b.Pixels(masked);for(unsigned y=0;y<64;++y)for(unsigned x=0;x<64;++x){size_t i=(y*64+x)*4;CHECK(mp[i]==before_mask[i]&&mp[i+1]==before_mask[i+1]&&mp[i+3]==before_mask[i+3]);CHECK(mp[i+2]==((x>=8&&x<32&&y>=10&&y<42)?255:before_mask[i+2]));}
  b.Flush();size_t rtv=b.free_rtv_.size();bool had=z.resolved_view!=~0u;b.ReleaseTarget(b.targets_.find(200+requested));CHECK(b.free_rtv_.size()==rtv+unsigned(had));
  printf("requested=%u active=%u edge_pixels=%u color/depth/feedback/copy/readback passed\n",requested,n,edge);
 }
 b.Flush();b.CheckErrors();
}
int main(){SelectionFixture f;CHECK(f.SelectSamples(4)==4);f.feature.max=2;CHECK(f.SelectSamples(4)==2);f.feature.max=1;CHECK(f.SelectSamples(4)==1);f.feature.fail=true;CHECK(f.SelectSamples(2)==1);Run(false);Run(true);puts("MSAA GPU passed");}
'''
