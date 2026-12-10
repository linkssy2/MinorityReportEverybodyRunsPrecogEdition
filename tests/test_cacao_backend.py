"""Actual backend AO boundary/settings methods with real production GPU passes.

Target lookup, depth-read resolution and shader-cache storage are local fixture
boundaries; native viewport/state routing, Begin restoration, ApplySettings and
Cacao itself are compiled directly from production. No game or live input.
"""
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

from test_draw_accent_queue import function
from test_cacao_gpu import DRIVER as GPU_DRIVER

ROOT = Path(__file__).resolve().parents[1]
SDK = ROOT / "sdk/runtime"


class CacaoBackendTests(unittest.TestCase):
    def test_actual_boundary_routes_restores_and_retires(self):
        compiler = shutil.which("clang++")
        if not compiler:
            self.skipTest("clang++ required")
        source = (SDK / "gpu/d3d12.cpp").read_text(encoding="utf-8")
        methods = "\n".join(function(source, name) for name in (
            "void D3D12Backend::AmbientOcclusion(", "void D3D12Backend::Begin()",
            "void D3D12Backend::ApplySettings()"))
        preamble = GPU_DRIVER[:GPU_DRIVER.index("std::vector<unsigned char> run(")]
        fixture = preamble + BACKEND + methods + CHECKS
        with tempfile.TemporaryDirectory(prefix="xbexbe-gtao-backend-", dir=ROOT / "out") as temporary:
            folder = Path(temporary)
            cpp, exe = folder / "test.cpp", folder / "test.exe"
            cpp.write_text(fixture, encoding="utf-8")
            r = subprocess.run([compiler, "-std=c++20", "-O1", "-DXBE_RELEASE", "-fuse-ld=lld", "-I", str(SDK), str(cpp),
                                str(SDK / "gpu/cacao.cpp"), "-o", str(exe), "-ld3d12", "-ldxgi", "-ld3dcompiler"],
                               capture_output=True, text=True, timeout=90)
            self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
            r = subprocess.run([str(exe)], capture_output=True, text=True, timeout=90)
            self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
            self.assertIn("CACAO backend passed", r.stdout)
            print(r.stdout.strip())


BACKEND = r'''
#include <atomic>
#include <unordered_map>
#include "gpu/state.h"
using namespace gpu;
namespace app {
struct Mode {UINT width=W,height=H;};
struct Settings {bool ambient_occlusion=true;UINT msaa_samples=1;};
static Mode mode;
static Settings settings;
Mode RenderSize(){return mode;}
Settings Get(){return settings;}
float RenderScale(UINT){return float(mode.height)/479;}
}
namespace texturedumper {bool Update(){return false;}}
namespace logx {bool SessionEnabled(){return false;}}
namespace diag {bool Perf(){return false;}}
static unsigned logs=0;
static unsigned report_calls=0;
#define LOG_FIRST(...) (++logs)
#define LOGR(...) (++report_calls)
static struct {unsigned settings_changes=0;} g_perf;
static std::atomic<UINT> g_msaa_samples{1};
struct Target {
    ComPtr<ID3D12Resource> res;
    UINT w=W,h=H,gw=641,gh=479,view=0,resolved_view=~0u,data=0;
    bool drawn=true,depth=false;
    DXGI_FORMAT fmt=F;
    D3D12_RESOURCE_STATES state=D3D12_RESOURCE_STATE_COMMON;
};
class D3D12Backend;
struct Extension {
    bool remake=false;unsigned resets=0;
    bool Settings(){return remake;}
    void Reset(D3D12Backend&){++resets;}
};
class D3D12Backend {
public:
    Fixture& fixture;
    ComPtr<ID3D12Device> dev_;
    ComPtr<ID3D12GraphicsCommandList> cl_;
    ComPtr<ID3D12DescriptorHeap> srv_heap_,smp_heap_;
    ComPtr<ID3D12RootSignature> root_;
    Cacao cacao_;
    bool cacao_active_=false,read_fail=false,outline_bound_=true;
struct {} binds_;
void ReleasePackTextures(){}
void DiscardDrawOutline(void*,const char*){}
    UINT guest_w_=641,guest_h_=479,msaa_requested_=1,msaa_samples_=1;
    float scale_x_=float(W)/641,scale_=float(H)/479;
    Extension* ext_=nullptr;
    Target* bound_rt_=nullptr;Target* bound_ds_=nullptr;
    std::unordered_map<UINT,Target> targets_;
    std::vector<UINT> free_dsv_,free_rtv_;
    struct Frame {std::vector<std::shared_ptr<void>> effects;} frame;
    struct TargetRead {ID3D12Resource* res;D3D12_RESOURCE_STATES* state;DXGI_FORMAT fmt;};
    struct Change {ID3D12Resource* resource;D3D12_RESOURCE_STATES before,after;};
    std::vector<Change> changes;
    unsigned reads=0,flushes=0;
    explicit D3D12Backend(Fixture& f):fixture(f),dev_(f.device),cl_(f.list) {
        D3D12_DESCRIPTOR_HEAP_DESC hd{};hd.NumDescriptors=1;hd.Flags=D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
        hd.Type=D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
        CHECK(SUCCEEDED(dev_->CreateDescriptorHeap(&hd,IID_PPV_ARGS(&srv_heap_))));
        hd.Type=D3D12_DESCRIPTOR_HEAP_TYPE_SAMPLER;
        CHECK(SUCCEEDED(dev_->CreateDescriptorHeap(&hd,IID_PPV_ARGS(&smp_heap_))));
        D3D12_ROOT_SIGNATURE_DESC desc{};ComPtr<ID3DBlob> blob,error;
        CHECK(SUCCEEDED(D3D12SerializeRootSignature(&desc,D3D_ROOT_SIGNATURE_VERSION_1,&blob,&error)));
        CHECK(SUCCEEDED(dev_->CreateRootSignature(0,blob->GetBufferPointer(),blob->GetBufferSize(),IID_PPV_ARGS(&root_))));
    }
    Target* FindTarget(const Surface& surface,bool depth) {
        auto it=targets_.find(surface.data);
        return it!=targets_.end()&&it->second.depth==depth?&it->second:nullptr;
    }
    TargetRead ReadTarget(Target& target) {
        ++reads;
        return {read_fail?nullptr:target.res.Get(),&target.state,DXGI_FORMAT_R32_FLOAT};
    }
    void Transition(ID3D12Resource* r,D3D12_RESOURCE_STATES& state,D3D12_RESOURCE_STATES wanted){
        changes.push_back({r,state,wanted});fixture.transition(r,state,wanted);state=wanted;
    }
    D3D12_CPU_DESCRIPTOR_HANDLE View(const Target&) {return fixture.rtvs->GetCPUDescriptorHandleForHeapStart();}
    ID3DBlob* Compile(const std::string& s,const char* entry,const char* profile,uint64_t& hash){
        hash=0;return fixture.compile(s,entry,profile);
    }
    Frame& CurrentFrame(){return frame;}
    void Flush(){++flushes;fixture.submit();frame.effects.clear();}
    UINT SelectSamples(UINT requested){return requested;}
    void AmbientOcclusion(const State&,const std::array<float,16>&);
    void Begin();
    void ApplySettings();
};
'''


CHECKS = r'''
void verifyBackend(IDXGIAdapter* adapter,const char* name) {
    Fixture f(adapter);D3D12Backend backend(f);
    const State base=[] {State s;s.rt.data=1;s.zs.data=2;s.viewport={321,15,307,450,0,1};return s;}();
    Target color,depth;depth.depth=true;depth.data=2;depth.fmt=DXGI_FORMAT_R32_FLOAT;
    color.data=1;color.res=f.texture(F,D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET);
    depth.res=f.texture(DXGI_FORMAT_R32_FLOAT,D3D12_RESOURCE_FLAG_NONE);
    // A real depth step must occlude; a flat plane should remain clear.
    std::vector<float> scene(W*H,1.f-ndc(3.f));
    for(UINT y=0;y<H;++y)for(UINT x=0;x<3*W/4;++x)scene[y*W+x]=1.f-ndc(2.5f);
    f.upload(depth.res.Get(),scene);depth.state=D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;
    const auto rtv=f.rtvs->GetCPUDescriptorHandleForHeapStart();f.device->CreateRenderTargetView(color.res.Get(),nullptr,rtv);
    f.transition(color.res.Get(),color.state,D3D12_RESOURCE_STATE_RENDER_TARGET);color.state=D3D12_RESOURCE_STATE_RENDER_TARGET;
    const float clear[]{.8f,.6f,.4f,.37f};f.list->ClearRenderTargetView(rtv,clear,0,nullptr);
    backend.targets_[1]=color;backend.targets_[2]=depth;
    auto unchanged=[&](const State& state){
        backend.bound_rt_=&backend.targets_[1];backend.bound_ds_=&backend.targets_[2];
        backend.AmbientOcclusion(state,projection());
        CHECK(backend.reads==0&&backend.changes.empty()&&backend.frame.effects.empty());
        CHECK(backend.bound_rt_==&backend.targets_[1]&&backend.bound_ds_==&backend.targets_[2]);
        CHECK(f.compiled.empty()&&!backend.cacao_active_);
    };
    State invalid=base;
    invalid=base;invalid.viewport.w=0;unchanged(invalid);
    invalid=base;invalid.viewport.h=0;unchanged(invalid);
    invalid=base;invalid.viewport.min_z=.1f;unchanged(invalid);
    invalid=base;invalid.viewport.max_z=.9f;unchanged(invalid);
    invalid=base;invalid.viewport.x=UINT_MAX;unchanged(invalid);
    invalid=base;invalid.viewport.h=UINT_MAX;unchanged(invalid);
    invalid=base;invalid.rt.data=99;unchanged(invalid);
    invalid=base;invalid.zs.data=99;unchanged(invalid);
    backend.targets_[1].drawn=false;unchanged(base);backend.targets_[1]=color;
    backend.targets_[2].w=W-1;unchanged(base);backend.targets_[2]=depth;
    backend.targets_[2].h=H-1;unchanged(base);backend.targets_[2]=depth;
    backend.targets_[2].gw=640;unchanged(base);backend.targets_[2]=depth;
    backend.targets_[2].gh=480;unchanged(base);backend.targets_[2]=depth;
    backend.targets_[1].gw=backend.targets_[2].gw=0;unchanged(base);
    backend.targets_[1]=color;backend.targets_[2]=depth;
    backend.targets_[1].gh=backend.targets_[2].gh=0;unchanged(base);
    backend.targets_[1]=color;backend.targets_[2]=depth;

    // Resolve/read failure restores the original graphics binding contract.
    backend.read_fail=true;backend.AmbientOcclusion(base,projection());
    CHECK(backend.reads==1&&backend.changes.empty()&&backend.frame.effects.empty());
    CHECK(!backend.bound_rt_&&!backend.bound_ds_);backend.read_fail=false;

    // Actual component rejects this projection, and the backend still restores
    // bindings without retaining a token or claiming an applied effect.
    auto unsupported=projection();unsupported[8]=.1f;
    backend.AmbientOcclusion(base,unsupported);
    CHECK(f.compiled.empty()&&backend.frame.effects.empty()&&!backend.cacao_active_);
    CHECK(!backend.bound_rt_&&!backend.bound_ds_);backend.changes.clear();

    backend.AmbientOcclusion(base,projection());
    CHECK(backend.cacao_active_&&backend.frame.effects.size()==1&&f.compiled.size()==gpu::Cacao::ShaderSources().size());
    CHECK(!backend.bound_rt_&&!backend.bound_ds_&&logs==0&&report_calls>0);
    CHECK(backend.changes.size()==2);
    CHECK(backend.changes[0].resource==depth.res.Get()&&backend.changes[0].after==D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
    CHECK(backend.changes[1].resource==color.res.Get()&&backend.changes[1].after==D3D12_RESOURCE_STATE_RENDER_TARGET);
    std::weak_ptr<void> lifetime=backend.frame.effects[0];
    app::settings.ambient_occlusion=false;backend.ApplySettings();
    CHECK(!backend.cacao_active_&&!lifetime.expired()&&backend.flushes==0);
    const auto pixels=f.read(color.res.Get(),1); // completes the real GPU fence
    backend.frame.effects.clear();CHECK(lifetime.expired());
    const D3D12_RECT expected{LONG(uint64_t(321)*W/641),LONG(uint64_t(15)*H/479),
        LONG(uint64_t(628)*W/641),LONG(uint64_t(465)*H/479)};
    unsigned affected=0;
    for(UINT y=0;y<H;y++)for(UINT x=0;x<W;x++){
        const UINT i=(y*W+x)*4;
        bool inside=x>=UINT(expected.left)&&x<UINT(expected.right)&&y>=UINT(expected.top)&&y<UINT(expected.bottom);
        CHECK(pixels[i+3]==94);
        if(!inside)CHECK(pixels[i]==204&&pixels[i+1]==153&&pixels[i+2]==102);
        else if(pixels[i]<202)++affected;
    }
    CHECK(affected>10);f.noErrors();

    // The native scheduling hook gates Off. ApplySettings itself must neither
    // create GPU passes nor repeat a reset/flush once already disabled.
    auto compiled=f.compiled.size();backend.ApplySettings();
    CHECK(f.compiled.size()==compiled&&backend.flushes==0&&backend.frame.effects.empty());

    // Re-enable then recreate targets: the actual settings method flushes the
    // outstanding pass, releases its token, returns RTV/DSV slots and resets AO.
    app::settings.ambient_occlusion=true;
    backend.targets_[1].state=D3D12_RESOURCE_STATE_COPY_SOURCE;
    backend.AmbientOcclusion(base,projection());
    CHECK(backend.cacao_active_&&backend.frame.effects.size()==1);
    lifetime=backend.frame.effects[0];app::mode.height=H+1;
    backend.ApplySettings();
    CHECK(backend.flushes==1&&backend.targets_.empty()&&!backend.cacao_active_);
    CHECK(backend.frame.effects.empty()&&lifetime.expired());
    CHECK(backend.free_rtv_.size()==1&&backend.free_dsv_.size()==1);
    CHECK(!backend.bound_rt_&&!backend.bound_ds_);f.noErrors();
    app::mode={};app::settings={};
    printf("%s: actual AO/Begin/ApplySettings passed; odd pixel rect %ld,%ld-%ld,%ld;15 early gates; failure restoration; fence-safe disable/recreate\n",
        name,expected.left,expected.top,expected.right,expected.bottom);
}
int main(){
    ComPtr<ID3D12Debug> debug;if(SUCCEEDED(D3D12GetDebugInterface(IID_PPV_ARGS(&debug))))debug->EnableDebugLayer();
    ComPtr<IDXGIFactory4> factory;CHECK(SUCCEEDED(CreateDXGIFactory1(IID_PPV_ARGS(&factory))));
    ComPtr<IDXGIAdapter1> hardware;
    for(UINT i=0;factory->EnumAdapters1(i,&hardware)!=DXGI_ERROR_NOT_FOUND;i++){
        DXGI_ADAPTER_DESC1 d{};hardware->GetDesc1(&d);
        if(!(d.Flags&DXGI_ADAPTER_FLAG_SOFTWARE)&&SUCCEEDED(D3D12CreateDevice(hardware.Get(),D3D_FEATURE_LEVEL_11_0,__uuidof(ID3D12Device),nullptr)))break;
        hardware.Reset();
    }
    if(hardware)verifyBackend(hardware.Get(),"Hardware");
    ComPtr<IDXGIAdapter> warp;CHECK(SUCCEEDED(factory->EnumWarpAdapter(IID_PPV_ARGS(&warp))));verifyBackend(warp.Get(),"WARP");
    puts("CACAO backend passed");
}
'''

if __name__ == "__main__":
    unittest.main()
