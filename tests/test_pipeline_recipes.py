"""Production recipe codec with real DXBC; malformed files never reach prewarming."""
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest
from test_shader_cache import PREAMBLE
from test_io_apc import function

ROOT = Path(__file__).resolve().parents[1]


class PipelineRecipes(unittest.TestCase):
    def test_production_roundtrip_corruption_and_capture_failure(self):
        compiler = shutil.which('clang++')
        self.assertIsNotNone(compiler, 'Visual Studio clang++ environment required')
        source = (ROOT/'sdk/runtime/gpu/d3d12.cpp').read_text()
        key = source[source.index('struct PsoKey {'):source.index('// Blit\'s settings')]
        codec = source[source.index('struct PipelineRecipeHeader {'):source.index('void D3D12Backend::PrewarmPipelines()')]
        digest = source[source.index('using ShaderDigest ='):source.index('std::optional<ShaderDigest> ShaderCompilerIdentity()')]
        fixture = PREAMBLE + '\n#include <cmath>\n' + key + digest
        fixture += function(source, 'bool ShaderBytecode(') + function((ROOT/'sdk/runtime/gpu/shaders.cpp').read_text(), 'uint64_t Hash(') + codec + DRIVER
        with tempfile.TemporaryDirectory(prefix='pipeline-recipes-', dir=ROOT/'analysis') as tmp:
            folder = Path(tmp)
            cpp, exe = folder/'test.cpp', folder/'test.exe'
            cpp.write_text(fixture)
            result = subprocess.run([compiler, '-std=c++20', '-O1', '-fuse-ld=lld', str(cpp),
                                     '-ld3dcompiler', '-lbcrypt', '-o', str(exe)], capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stdout+result.stderr)
            result = subprocess.run([str(exe), str(folder/'capture')], capture_output=True, text=True, timeout=30)
            self.assertEqual(result.returncode, 0, result.stdout+result.stderr)
            print(result.stdout)

    def test_actual_d3d12_prewarm_and_failed_recipe_retry(self):
        compiler = shutil.which('clang++')
        self.assertIsNotNone(compiler)
        source = (ROOT/'sdk/runtime/gpu/d3d12.cpp').read_text()
        key = source[source.index('struct PsoKey {'):source.index('// Blit\'s settings')]
        codec = source[source.index('struct PipelineRecipeHeader {'):source.index('void D3D12Backend::PrewarmPipelines()')]
        digest = source[source.index('using ShaderDigest ='):source.index('std::optional<ShaderDigest> ShaderCompilerIdentity()')]
        preamble = PREAMBLE[:PREAMBLE.index('class D3D12Backend {')]
        fixture = preamble + '\n#include <cmath>\n#include <d3d12.h>\n#include <dxgi1_6.h>\n' + key + GPU_CLASS + digest
        fixture += function(source, 'bool ShaderBytecode(') + function((ROOT/'sdk/runtime/gpu/shaders.cpp').read_text(), 'uint64_t Hash(') + codec
        for name in ('D3D12_BLEND Blend(', 'D3D12_BLEND_OP BlendOp(', 'D3D12_COMPARISON_FUNC Cmp(',
                     'D3D12_STENCIL_OP StencilOp(', 'uint32_t FillInputLayout(',
                     'D3D12_PRIMITIVE_TOPOLOGY_TYPE TopologyType(', 'D3D12_COMPARISON_FUNC ReversedCmp(',
                     'void FillDepthStencilDesc(', 'void D3D12Backend::FillPipelineDesc(',
                     'ID3D12PipelineState* D3D12Backend::EnsurePipeline(', 'void D3D12Backend::PrewarmPipelines('):
            fixture += function(source, name)
        fixture += GPU_DRIVER
        with tempfile.TemporaryDirectory(prefix='pipeline-gpu-', dir=ROOT/'analysis') as tmp:
            folder=Path(tmp);cpp,exe=folder/'test.cpp',folder/'test.exe'
            cpp.write_text(fixture)
            result=subprocess.run([compiler,'-std=c++20','-O1','-fuse-ld=lld',str(cpp),'-ld3dcompiler','-lbcrypt','-ld3d12','-ldxgi','-o',str(exe)],capture_output=True,text=True)
            self.assertEqual(result.returncode,0,result.stdout+result.stderr)
            result=subprocess.run([str(exe),str(folder/'owned')],capture_output=True,text=True,timeout=60)
            self.assertEqual(result.returncode,0,result.stdout+result.stderr)
            print(result.stdout)


DRIVER = r'''
int main(int argc,char** argv) {
 CHECK(argc==2);_putenv_s("XBE_PIPELINE_CAPTURE_DIR",argv[1]);
 const char* source="float4 vs(float4 p:POSITION):SV_Position{return p;} float4 ps():SV_Target{return 1;}";
 ComPtr<ID3DBlob> vs,ps;
 CHECK(SUCCEEDED(D3DCompile(source,strlen(source),nullptr,nullptr,nullptr,"vs","vs_5_0",0,0,&vs,nullptr)));
 CHECK(SUCCEEDED(D3DCompile(source,strlen(source),nullptr,nullptr,nullptr,"ps","ps_5_0",0,0,&ps,nullptr)));
 PsoKey key{};key.samples=4;key.topo=2;key.vs=42;key.ps=87;
 CapturePipelineRecipe(key,vs.Get(),ps.Get());
 auto entry=*std::filesystem::directory_iterator(argv[1]);
 std::ifstream in(entry.path(),std::ios::binary);
 std::vector<uint8_t> valid{std::istreambuf_iterator<char>(in),{}};
 PsoKey decoded{};ComPtr<ID3DBlob> v,p;
 CHECK(DecodePipelineRecipe(valid,decoded,v,p));CHECK(!memcmp(&key,&decoded,sizeof(key)));
 CHECK(v->GetBufferSize()==vs->GetBufferSize()&&!memcmp(v->GetBufferPointer(),vs->GetBufferPointer(),v->GetBufferSize()));
 CHECK(p->GetBufferSize()==ps->GetBufferSize()&&!memcmp(p->GetBufferPointer(),ps->GetBufferPointer(),p->GetBufferSize()));
 auto reject=[&](std::vector<uint8_t> bytes){CHECK(!DecodePipelineRecipe(bytes,decoded,v,p));};
 for(size_t size:{size_t(0),sizeof(PipelineRecipeHeader)-1,valid.size()-1})reject({valid.begin(),valid.begin()+size});
 auto bytes=valid;bytes.push_back(0);reject(bytes);
 for(size_t offset:{size_t(0),size_t(8),size_t(12),size_t(16),sizeof(PipelineRecipeHeader),valid.size()-1}) {
   bytes=valid;bytes[offset]^=0xff;reject(bytes);
 }
 // Even with a valid checksum, unsupported sample counts and damaged DXBC are rejected.
 auto checksum=[&](std::vector<uint8_t>& b){PipelineRecipeHeader h;memcpy(&h,b.data(),sizeof(h));CHECK(ShaderDigestOf(b.data()+sizeof(h),b.size()-sizeof(h),h.checksum));memcpy(b.data(),&h,sizeof(h));};
 bytes=valid;PsoKey bad=key;bad.samples=8;memcpy(bytes.data()+sizeof(PipelineRecipeHeader),&bad,sizeof(bad));checksum(bytes);reject(bytes);
 bytes=valid;bytes[sizeof(PipelineRecipeHeader)+sizeof(PsoKey)]='!';checksum(bytes);reject(bytes);
 _putenv_s("XBE_PIPELINE_CAPTURE_DIR",entry.path().string().c_str());
 CapturePipelineRecipe(key,vs.Get(),ps.Get());CHECK(std::filesystem::file_size(entry.path())==valid.size());
 std::puts("PASS production recipe DXBC roundtrip, checksum, truncation, version, size, sample and blocked-capture recovery");
}
'''

GPU_CLASS = r'''
using PerfClock=std::chrono::steady_clock;
double PerfMs(PerfClock::time_point t){return std::chrono::duration<double,std::milli>(PerfClock::now()-t).count();}
constexpr UINT kBlendDestColor=0x306,kFillWireframe=0x1b01;
constexpr DXGI_FORMAT kDepthFormat=DXGI_FORMAT_D32_FLOAT_S8X24_UINT;
enum class Topology{Points,Lines,Triangles};
struct {unsigned psos=0;}g_perf;
class D3D12Backend {
public:
 ComPtr<ID3D12Device> dev_;ComPtr<ID3D12RootSignature> root_;
 std::unordered_map<uint64_t,ComPtr<ID3D12PipelineState>> psos_;
 bool prewarming_pipelines_=false;unsigned msaa_samples_=4;
 void PrewarmPipelines();
 void FillPipelineDesc(const PsoKey&,ID3DBlob*,ID3DBlob*,D3D12_GRAPHICS_PIPELINE_STATE_DESC&)const;
 ID3D12PipelineState* EnsurePipeline(const PsoKey&,ID3DBlob*,ID3DBlob*);
 void ExpandPoints(D3D12_GRAPHICS_PIPELINE_STATE_DESC&){CHECK(false);}
};
'''

GPU_DRIVER = r'''
int main(int argc,char** argv) {
 CHECK(argc==2);cache_root=argv[1];
 const auto recipes=cache_root/"pipeline-recipes";
 _putenv_s("XBE_PIPELINE_CAPTURE_DIR",recipes.string().c_str());
 ComPtr<IDXGIFactory4> factory;CHECK(SUCCEEDED(CreateDXGIFactory1(IID_PPV_ARGS(&factory))));
 ComPtr<IDXGIAdapter> adapter;CHECK(SUCCEEDED(factory->EnumWarpAdapter(IID_PPV_ARGS(&adapter))));
 D3D12Backend b;CHECK(SUCCEEDED(D3D12CreateDevice(adapter.Get(),D3D_FEATURE_LEVEL_11_0,IID_PPV_ARGS(&b.dev_))));
 D3D12_ROOT_SIGNATURE_DESC root{};root.Flags=D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT;
 ComPtr<ID3DBlob> blob;CHECK(SUCCEEDED(D3D12SerializeRootSignature(&root,D3D_ROOT_SIGNATURE_VERSION_1,&blob,nullptr)));
 CHECK(SUCCEEDED(b.dev_->CreateRootSignature(0,blob->GetBufferPointer(),blob->GetBufferSize(),IID_PPV_ARGS(&b.root_))));
 const char* hlsl="float4 vs(uint i:SV_VertexID):SV_Position{return float4(i,0,0,1);} float4 ps():SV_Target{return 1;}";
 ComPtr<ID3DBlob> vs,ps;
 CHECK(SUCCEEDED(D3DCompile(hlsl,strlen(hlsl),nullptr,nullptr,nullptr,"vs","vs_5_0",0,0,&vs,nullptr)));
 CHECK(SUCCEEDED(D3DCompile(hlsl,strlen(hlsl),nullptr,nullptr,nullptr,"ps","ps_5_0",0,0,&ps,nullptr)));
 PsoKey k{};k.vs=42;k.ps=87;k.topo=2;k.has_rt=1;k.rtfmt=DXGI_FORMAT_R8G8B8A8_UNORM;k.wmask=15;
 for(unsigned samples:{1u,2u,4u}){k.samples=samples;CHECK(b.EnsurePipeline(k,vs.Get(),ps.Get()));}
 CHECK(b.psos_.size()==3);b.psos_.clear();
 _putenv_s("XBE_PIPELINE_CAPTURE_DIR","");
 b.PrewarmPipelines();CHECK(b.psos_.size()==2);CHECK(!b.prewarming_pipelines_);
 unsigned calls=g_perf.psos;k.samples=4;CHECK(b.EnsurePipeline(k,vs.Get(),ps.Get()));CHECK(g_perf.psos==calls);
 b.msaa_samples_=2;b.PrewarmPipelines();CHECK(b.psos_.size()==3);
 b.psos_.clear();b.msaa_samples_=1;b.PrewarmPipelines();CHECK(b.psos_.size()==1);
 calls=g_perf.psos;k.samples=1;CHECK(b.EnsurePipeline(k,vs.Get(),ps.Get()));CHECK(g_perf.psos==calls);
 b.msaa_samples_=2;b.PrewarmPipelines();b.msaa_samples_=4;b.PrewarmPipelines();CHECK(b.psos_.size()==3);
 // A checksum-valid recipe containing the wrong shader stage fails D3D12;
 // the subsequent real draw must retry successfully, not cache a null PSO.
 k.vs=100;_putenv_s("XBE_PIPELINE_CAPTURE_DIR",recipes.string().c_str());
 CapturePipelineRecipe(k,vs.Get(),vs.Get());_putenv_s("XBE_PIPELINE_CAPTURE_DIR","");
 b.msaa_samples_=4;b.PrewarmPipelines();CHECK(b.psos_.size()==3);
 CHECK(b.EnsurePipeline(k,vs.Get(),ps.Get()));CHECK(b.psos_.size()==4);
 std::puts("PASS production D3D12 WARP prewarm, 1/2/4 sample adaptation, cache-hit reuse and failed-recipe draw recovery");
}
'''

if __name__ == '__main__':
    unittest.main()
