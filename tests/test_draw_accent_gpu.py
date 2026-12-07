"""Actual shader-generator/constants and offscreen D3D12 pixels; no game or window.

Reuse the MSAA fixture's controlled device shell and original backend methods.
The pixel shader and constant filling are the production implementations.
"""
from pathlib import Path
import os
import re
import shutil
import subprocess
import tempfile
import unittest

from test_io_apc import function
from test_msaa_gpu import PREAMBLE, BACKEND

ROOT = Path(__file__).resolve().parents[1]
SDK = ROOT / "sdk/runtime"


def fixture_source():
    source = (SDK / "gpu/d3d12.cpp").read_text(encoding="utf-8")
    hlsl = "\n".join(source[source.index(f"const char* {name} ="):source.index('\n)";', source.index(f"const char* {name} =")) + 5]
                     for name in ("kBlitHlsl", "kDepthHlsl", "kDepthMsHlsl", "kClearHlsl", "kOutlineHlsl"))
    structs = "\n".join(source[source.index(f"struct {name} {{"):source.index("\n};", source.index(f"struct {name} {{")) + 4]
                        for name in ("BlitOptions", "ShrinkOptions", "PsoKey", "DrawBinds", "GuestExtent"))
    helpers = "\n".join(function(source, n) for n in (
        "D3D12_RESOURCE_DESC BufferDesc(", "D3D12_RESOURCE_DESC Texture2DDesc(",
        "D3D12_BLEND Blend(", "D3D12_BLEND_OP BlendOp(", "D3D12_COMPARISON_FUNC Cmp(",
        "D3D12_COMPARISON_FUNC ReversedCmp(", "D3D12_STENCIL_OP StencilOp(", "D3D12_PRIMITIVE_TOPOLOGY_TYPE TopologyType(",
        "void FillDepthStencilDesc(", "void Color(", "uint32_t SimpleState(", "void FillSurfaceConstants("))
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
        "void D3D12Backend::CopyByDraw(", "void D3D12Backend::CopyByRegion(", "void D3D12Backend::Copy(",
        "D3D12Backend::CopySource D3D12Backend::PrepareCopySource(",
        "ComPtr<ID3D12Resource> D3D12Backend::Shrink(", "bool D3D12Backend::ReadBack(",
        "bool D3D12Backend::CreateRootSignature(", "void D3D12Backend::FillPipelineDesc(",
        "bool D3D12Backend::EnsureQueries(", "uint32_t D3D12Backend::BeginCountedDraw(",
        "void D3D12Backend::EndCountedDraw(", "void D3D12Backend::DeliverReports(",
        "void D3D12Backend::ApplySettings(", "float D3D12Backend::SamplesPerPixel(", "void D3D12Backend::Pass(",
        "void D3D12Backend::DiscardDrawOutline(", "void D3D12Backend::ClearCopiedDrawOutline(", "bool D3D12Backend::PrepareDrawOutline(",
        "ID3D12PipelineState* D3D12Backend::EnsureDrawOutlinePipeline(", "void D3D12Backend::FinishDrawOutline("))
    methods = methods.replace("D3D12Backend::", "").replace("uint32_t samples) {", "uint32_t samples = 1) {")
    methods = methods.replace("std::optional<uint32_t> sampler_slot) {", "std::optional<uint32_t> sampler_slot = {}) {")
    methods = methods.replace("const Target* target, const char* reason, uint32_t flags) {", "const Target* target = nullptr, const char* reason = nullptr, uint32_t flags = 0) {")
    depth_constants = source[source.index("constexpr DXGI_FORMAT kDepthTypeless"):source.index("const char* kDepthHlsl")]
    preamble = re.sub(r"uint64_t gpu::Hash\(.*?\n}\n", "", PREAMBLE, count=1, flags=re.S)
    preamble = preamble.replace('unsigned shrinks=0,settings_changes=0;', 'double copy=0;unsigned shrinks=0,settings_changes=0;')
    preamble += '\n#include <cstdlib>\n#define LOGR(...) do {printf(__VA_ARGS__);printf("\\n");} while(0)\n'
    preamble += 'struct PerfScope{explicit PerfScope(double&) {}}; bool gpu::CopySurfaceMemory(const Surface&,const Surface&,uint32_t,uint32_t,uint32_t){CHECK(false);return false;}\n'
    backend = BACKEND.replace(' void DiscardDrawOutline(const Target* = nullptr,const char* = nullptr,uint32_t = 0){} // no selected geometry in this resource-only fixture\n', '')
    backend = backend.replace(' void ClearCopiedDrawOutline(const Target&,const D3D12_RECT&){} // no selected geometry in this resource-only fixture\n', '')
    backend += ('Target* FindTarget(const Surface& s,bool){auto it=targets_.find(s.data);return it==targets_.end()?nullptr:&it->second;}\n'
                'Target* EnsureTarget(const Surface& s,bool d){return FindTarget(s,d);}\n'
                'void UploadTarget(Target&,const Surface&){CHECK(false);} void CapSave(Target&,const char*){CHECK(false);}\n')
    backend = backend.replace('ReadBack(r.res,64,64,v)', 'ReadBack(r.res,t.w,t.h,v)')
    members = source[source.index('    struct OutlineMask {'):source.index('    bool outline_bound_ = false;')+len('    bool outline_bound_ = false;')]
    return (preamble + '#include <d3d12shader.h>\nconstexpr float kAlphaTestAlways=7;\nbool app::Widescreen(){return true;} float app::RenderAspect(){return 16.f/9.f;}\n' + depth_constants + hlsl + structs + helpers +
            rects + backend + 'uint32_t bb_w_=96,bb_h_=54;uint64_t frame_=0;\n' + members + methods + "\n};\n" + DRIVER)


class DrawOutlineGpuTests(unittest.TestCase):
    def test_real_material_alpha_depth_and_default_pixels(self):
        compiler = shutil.which("clang++")
        self.assertIsNotNone(compiler, "VS clang++ required; use run_draw_accent_gpu.ps1")
        fixture = fixture_source()
        (ROOT / "analysis/draw-outline-gpu-fixture.cpp").write_text(fixture, encoding="utf-8")
        with tempfile.TemporaryDirectory(prefix="draw-outline-gpu-", dir=ROOT / "analysis") as temporary:
            folder = Path(temporary)
            cpp, exe = folder / "test.cpp", folder / "test.exe"
            cpp.write_text(fixture, encoding="utf-8")
            command = [compiler, "-std=c++20", "-O1", "-fuse-ld=lld", "-I", str(SDK), str(cpp),
                       str(SDK / "gpu/shaders.cpp"), "-o", str(exe), "-ld3d12", "-ldxgi", "-ld3dcompiler"]
            result = subprocess.run(command, capture_output=True, text=True, timeout=90)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            for trace in ("0", "1"):
                result = subprocess.run([str(exe)], capture_output=True, text=True, timeout=90,
                                        env={**os.environ, "MR_CAMERA_TRACE": trace})
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                self.assertIn("Draw outline GPU passed", result.stdout)
                self.assertEqual("event=outline_discard" in result.stdout, trace == "1")
                print(f"MR_CAMERA_TRACE={trace}\n{result.stdout.strip()}")
            # The previous whole-target invalidation loses an unrelated silhouette.
            wrong_copy = fixture.replace('CopyList l{.count = count,', 'DiscardDrawOutline(dst_t,"copy"); CopyList l{.count = count,')
            self.assertNotEqual(wrong_copy, fixture)
            cpp.write_text(wrong_copy, encoding="utf-8")
            result = subprocess.run(command, capture_output=True, text=True, timeout=90)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            result = subprocess.run([str(exe)], capture_output=True, text=True, timeout=90)
            self.assertEqual(result.returncode, 90, result.stdout + result.stderr)
            self.assertIn("changed>20", result.stderr)
            print("PASS: previous whole-target copy invalidation fails the unaffected-silhouette pixel witness.")
            # Missing interior rejection must fail actual body-pixel preservation.
            wrong = fixture.replace('if (covered(p, sample) > 0) discard;', '// missing interior rejection')
            self.assertNotEqual(wrong,fixture)
            cpp.write_text(wrong,encoding="utf-8")
            result = subprocess.run(command, capture_output=True, text=True, timeout=90)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            result = subprocess.run([str(exe)], capture_output=True, text=True, timeout=90)
            self.assertEqual(result.returncode, 90, result.stdout + result.stderr)
            self.assertIn("inside", result.stderr)
            print("PASS: omitted interior rejection fails the body-interior pixel witness.")


DRIVER = r'''
constexpr std::array<float,4> ink{1.f,.12f,.10f,.55f};
const char* vertex=R"(
VOut vs(uint id:SV_VertexID) {
 float2 q[6]={float2(0,0),float2(0,1),float2(1,0),float2(1,0),float2(0,1),float2(1,1)};
 float2 p=lerp(mat[1].xy,mat[1].zw,q[id]);p.x+=(p.y-mat[1].y)*mat[2].x;
 VOut o=(VOut)0;o.pos=float4(p/surf.xy*float2(2,-2)+float2(-1,1),surf.w,1);
 o.d0=mat[0];o.b0=o.d0;o.tc0=float4(q[id],0,1);o.tc1=o.tc2=o.tc3=o.tc0;o.fogamt=1;return o;
}
)";
struct Image {std::vector<uint8_t> color,depth;};
struct DrawFixture {
 D3D12Backend b;Target *color=nullptr,*depth=nullptr,*texture=nullptr;uint32_t texture_slot=0,sampler_slot=0;
 unsigned cases=0;std::vector<ComPtr<ID3D12PipelineState>> pipelines;
 void Init(bool warp){b.Init(warp);sampler_slot=b.EnsureBlitSamplers();}
 Target& Make(uint64_t key,uint32_t width,uint32_t height,bool isdepth=false){auto&t=b.targets_[key];t.gw=width;t.gh=height;t.depth=isdepth;t.data=uint32_t(key);CHECK(b.CreateTargetResource(t,{}));CHECK(b.CreateTargetView(t));return t;}
 void Resize(uint32_t width,uint32_t height,uint32_t samples,float display_scale=1){
  while(!b.targets_.empty())b.ReleaseTarget(b.targets_.begin());
  CHECK(!b.outline_.color&&!b.outline_.depth);b.bound_rt_=b.bound_ds_=nullptr;b.outline_bound_=false;
  b.msaa_samples_=samples;b.bb_w_=uint32_t(width*display_scale);b.bb_h_=uint32_t(height*display_scale);
  color=&Make(100,width,height);depth=&Make(200,width,height,true);
  auto saved=b.msaa_samples_;b.msaa_samples_=1;texture=&Make(300,64,64);b.msaa_samples_=saved;
  texture_slot=b.AllocSrvSlots(4);D3D12_SHADER_RESOURCE_VIEW_DESC sv{};sv.Format=kBgra;sv.ViewDimension=D3D12_SRV_DIMENSION_TEXTURE2D;
  sv.Shader4ComponentMapping=D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;sv.Texture2D.MipLevels=1;
  for(unsigned i=0;i<4;++i)b.dev_->CreateShaderResourceView(texture->res.Get(),&sv,b.Cpu(b.srv_heap_.Get(),texture_slot+i,b.srv_inc_));
  Texture(1);
 }
 void Clear(){
  b.DiscardDrawOutline(color);b.DiscardDrawOutline(depth);
  b.Transition(color->res.Get(),color->state,D3D12_RESOURCE_STATE_RENDER_TARGET);b.Transition(depth->res.Get(),depth->state,D3D12_RESOURCE_STATE_DEPTH_WRITE);
  const float rgba[]{.04f,.04f,.04f,.3f};b.cl_->ClearRenderTargetView(b.Cpu(b.rtv_heap_.Get(),color->view,b.rtv_inc_),rgba,0,nullptr);
  b.cl_->ClearDepthStencilView(b.Cpu(b.dsv_heap_.Get(),depth->view,b.dsv_inc_),D3D12_CLEAR_FLAG_DEPTH,0,0,0,nullptr);
 }
 void Texture(float value){
  b.Transition(texture->res.Get(),texture->state,D3D12_RESOURCE_STATE_RENDER_TARGET);const float rgba[]={value,value,value,1};
  b.cl_->ClearRenderTargetView(b.Cpu(b.rtv_heap_.Get(),texture->view,b.rtv_inc_),rgba,0,nullptr);b.Transition(texture->res.Get(),texture->state,D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
 }
 void Draw(std::array<float,4> rect,std::array<float,4> rgba={.25f,.15f,.08f,.6f},bool selected=false,float z=.3f,
           bool zwrite=true,int material=0,bool alpha_test=false,bool blend=false,float slope=0,bool additive=false){
  b.Transition(color->res.Get(),color->state,D3D12_RESOURCE_STATE_RENDER_TARGET);b.Transition(depth->res.Get(),depth->state,D3D12_RESOURCE_STATE_DEPTH_WRITE);
  auto rh=b.Cpu(b.rtv_heap_.Get(),color->view,b.rtv_inc_),dh=b.Cpu(b.dsv_heap_.Get(),depth->view,b.dsv_inc_);
  b.cl_->OMSetRenderTargets(1,&rh,FALSE,&dh);b.bound_rt_=color;b.bound_ds_=depth;b.outline_bound_=false;
  State state{};state.zscale=1;state.rs[kRsZEnable]=1;state.simple[kMZWriteEnable>>2]=zwrite;state.draw_accent=selected?ink:std::array<float,4>{};
  bool mask=b.PrepareDrawOutline(state);
  PixelKey shader{};shader.alphatest=alpha_test;shader.outline=mask?(blend?2:1):0;
  if(material==1){shader.programmable=1;shader.final_abcd=4;shader.final_efg=0x14<<8;}
  if(material==2){shader.tex[0].kind=kTex2D;shader.ff[0][0]=4;shader.ff[0][1]=2;shader.ff[0][2]=0;}
  auto source=PixelHlsl(shader)+vertex;uint64_t hash;auto*vs=b.Compile(source,"vs","vs_5_0",hash);auto*ps=b.Compile(source,"main","ps_5_0",hash);
  if(mask){ComPtr<ID3D12ShaderReflection> reflection;CHECK(SUCCEEDED(D3DReflect(ps->GetBufferPointer(),ps->GetBufferSize(),IID_PPV_ARGS(&reflection))));D3D12_SHADER_VARIABLE_DESC v{};
   CHECK(SUCCEEDED(reflection->GetConstantBufferByName("DC")->GetVariableByName("accent")->GetDesc(&v)));CHECK(v.StartOffset==offsetof(DrawConstants,accent)&&v.Size==16);}
  PsoKey key{};key.samples=b.msaa_samples_;key.has_rt=key.has_ds=1;key.rtfmt=kBgra;key.topo=2;key.src=1;key.wmask=15;key.zen=1;key.zwrite=zwrite;key.zfunc=0x201;key.outline=mask;
  if(blend){key.blend=1;key.src=0x302;key.dst=0x303;key.op=0x8006;}
  if(additive){key.blend=1;key.src=key.dst=1;key.op=0x8006;key.zfunc=0x203;}
  D3D12_GRAPHICS_PIPELINE_STATE_DESC desc{};b.FillPipelineDesc(key,vs,ps,desc);
  auto plainkey=key;plainkey.outline=0;D3D12_GRAPHICS_PIPELINE_STATE_DESC plain{};b.FillPipelineDesc(plainkey,vs,ps,plain);
  CHECK(memcmp(&plain.BlendState.RenderTarget[0],&desc.BlendState.RenderTarget[0],sizeof(desc.BlendState.RenderTarget[0]))==0);
  CHECK(memcmp(&plain.DepthStencilState,&desc.DepthStencilState,sizeof(desc.DepthStencilState))==0);
  ComPtr<ID3D12PipelineState> pso;CHECK(SUCCEEDED(CreateMeasuredPipeline(b.dev_.Get(),desc,pso)));
  b.SetFullViewport(color->w,color->h);b.cl_->SetPipelineState(pso.Get());
  if(alpha_test){state.simple[kMAlphaTestEnable>>2]=1;state.simple[kMAlphaRef>>2]=127;state.simple[kMAlphaFunc>>2]=0x204;}
  DrawConstants constants{};FillSurfaceConstants(state,{color->w,color->h},constants);constants.surf[3]=z;
  std::copy(rgba.begin(),rgba.end(),constants.mat[0]);std::copy(rect.begin(),rect.end(),constants.mat[1]);constants.mat[2][0]=slope;
  auto upload=b.Upload(sizeof(constants));memcpy(upload.cpu,&constants,sizeof(constants));b.cl_->SetGraphicsRootConstantBufferView(0,upload.gpu);b.cl_->SetGraphicsRootConstantBufferView(1,upload.gpu);
  b.cl_->SetGraphicsRootDescriptorTable(2,b.Gpu(b.srv_heap_.Get(),texture_slot,b.srv_inc_));b.cl_->SetGraphicsRootDescriptorTable(3,b.Gpu(b.smp_heap_.Get(),sampler_slot,b.smp_inc_));
  b.cl_->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);b.cl_->DrawInstanced(6,1,0,0);pipelines.push_back(pso);++cases;color->drawn=true;
 }
 Image Read(){return {b.Pixels(*color),b.Pixels(*depth)};}
 std::vector<uint8_t> Samples(){
  if(b.msaa_samples_==1)return b.Pixels(*color);
  const char* source=R"(
Texture2DMS<float4> image : register(t0);
float4 vs(uint id:SV_VertexID):SV_Position {float2 p=float2((id<<1)&2,id&2);return float4(p*float2(2,-2)+float2(-1,1),0,1);}
float4 ps(float4 p:SV_Position):SV_Target {uint w,h,n;image.GetDimensions(w,h,n);return image.Load(int2(uint(p.x)/n,uint(p.y)),uint(p.x)%n);}
)";
  uint64_t hash;auto*vs=b.Compile(source,"vs","vs_5_0",hash);auto*ps=b.Compile(source,"ps","ps_5_0",hash);
  auto desc=b.FullScreenPipelineDesc(vs,ps,kBgra,1);ComPtr<ID3D12PipelineState> pipeline;CHECK(SUCCEEDED(CreateMeasuredPipeline(b.dev_.Get(),desc,pipeline)));
  const uint32_t saved=b.msaa_samples_;b.msaa_samples_=1;auto& scratch=Make(1000+pipelines.size(),color->w*saved,color->h);b.msaa_samples_=saved;
  b.Transition(color->res.Get(),color->state,D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
  uint32_t slot=b.AllocSrvSlots(4);D3D12_SHADER_RESOURCE_VIEW_DESC view{};view.Format=kBgra;view.ViewDimension=D3D12_SRV_DIMENSION_TEXTURE2DMS;view.Shader4ComponentMapping=D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
  b.dev_->CreateShaderResourceView(color->res.Get(),&view,b.Cpu(b.srv_heap_.Get(),slot,b.srv_inc_));
  auto target=b.Cpu(b.rtv_heap_.Get(),scratch.view,b.rtv_inc_);b.cl_->OMSetRenderTargets(1,&target,FALSE,nullptr);
  b.SetFullViewport(scratch.w,scratch.h);b.cl_->SetPipelineState(pipeline.Get());b.cl_->SetGraphicsRootDescriptorTable(2,b.Gpu(b.srv_heap_.Get(),slot,b.srv_inc_));
  b.cl_->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);b.cl_->DrawInstanced(3,1,0,0);pipelines.push_back(pipeline);
  return b.Pixels(scratch);
 }
 void Finish(){b.FinishDrawOutline();CHECK(!b.outline_.color&&!b.outline_.depth);}
};
void Compare(const Image& before,const Image& after,uint32_t width,uint32_t height,const std::array<float,4>& rect,bool expectedge=true,float physicalscale=1){
 CHECK(before.depth==after.depth);unsigned changed=0,inside=0,distant=0;
 for(uint32_t y=0;y<height;++y)for(uint32_t x=0;x<width;++x){size_t i=(y*width+x)*4;CHECK(before.color[i+3]==after.color[i+3]);
  bool equal=memcmp(&before.color[i],&after.color[i],4)==0;
  if(x>rect[0]+1&&x+1<rect[2]&&y>rect[1]+1&&y+1<rect[3]){++inside;CHECK(equal&&"inside must stay native");}
  float dx=std::max({rect[0]-float(x)-1,0.f,float(x)-rect[2]});float dy=std::max({rect[1]-float(y)-1,0.f,float(y)-rect[3]});
  if(sqrt(dx*dx+dy*dy)*physicalscale>4.5f){++distant;CHECK(equal);}
  changed+=!equal;
 }
 CHECK(inside>20&&distant>20);CHECK(expectedge?changed>20:changed==0);
}
void Scene(DrawFixture& f,int material,bool selected){f.Draw({28,12,56,42},{.25f,.15f,.08f,.6f},selected,.3f,true,material);}
void Run(bool warp){
 DrawFixture f;f.Init(warp);
 for(uint32_t samples:{1u,2u,4u}){
  CHECK(f.b.SelectSamples(samples)==samples);f.Resize(96,54,samples);
  for(int material=0;material<3;++material){
   f.Clear();Scene(f,material,false);auto normal=f.Read();f.Finish();CHECK(f.Read().color==normal.color);
   f.Clear();Scene(f,material,true);auto captured=f.Read();CHECK(normal.color==captured.color&&normal.depth==captured.depth);
   f.Finish();auto outline=f.Read();Compare(captured,outline,96,54,{28,12,56,42});CHECK(f.color->drawn);
   // A later no-Z-write/additive-style pass does not erase the union mask.
   f.Clear();Scene(f,material,true);f.Draw({28,12,56,42},{.25f,.15f,.08f,.6f},false,.31f,false,material);auto before=f.Read();f.Finish();Compare(before,f.Read(),96,54,{28,12,56,42});
  }
  // Equal-depth light replays use the same owned mesh; clearing its tag erases coverage.
  auto light=[&](bool selected){f.Draw({28,12,56,42},{.08f,.04f,.02f,0},selected,.3f,true,0,false,false,0,true);};
  f.Clear();Scene(f,0,false);light(false);auto lit_native=f.Read();
  f.Clear();Scene(f,0,true);light(false);auto erased=f.Read();f.Finish();Compare(erased,f.Read(),96,54,{28,12,56,42},false);
  f.Clear();Scene(f,0,true);light(true);auto lit_selected=f.Read();
  CHECK(lit_native.color==lit_selected.color&&lit_native.depth==lit_selected.depth);
  f.Finish();Compare(lit_selected,f.Read(),96,54,{28,12,56,42});
  printf("%s samples=%u: old cleared light-pass tag erases outline; retained tag preserves outline and native lit pixels\n",warp?"WARP":"hardware",samples);
  // Execute actual Copy, including its real region/drawn dispatch and guest lists.
  // The native title saves/restores only the upper-left64x64 pixels of a640x480 target.
  auto copy=[&](const std::array<int32_t,4>& r,int32_t x,int32_t y){
   for(unsigned i=0;i<4;++i)kernel::W32(16+i*4,uint32_t(r[i]));kernel::W32(32,uint32_t(x));kernel::W32(36,uint32_t(y));
   Surface source{},dest{};source.data=300;dest.data=100;f.texture->drawn=true;f.b.Copy(source,dest,1,16,32);
  };
  f.Clear();Scene(f,0,true);copy({0,0,8,8},0,0);auto copied_corner=f.Read();f.Finish();Compare(copied_corner,f.Read(),96,54,{28,12,56,42});
  // Overwriting the body itself removes that coverage; a copy cannot leave a ghost.
  f.Clear();Scene(f,0,true);copy({0,0,28,30},28,12);auto copied_body=f.Read();f.Finish();CHECK(f.Read().color==copied_body.color);
  for(int kind=0;kind<2;++kind){f.Clear();Scene(f,0,true);if(kind)copy({0,0,8,8},120,100);else copy({4,4,4,8},0,0);auto empty=f.Read();f.Finish();Compare(empty,f.Read(),96,54,{28,12,56,42});}
  const uint32_t saved_samples=f.b.msaa_samples_;f.b.msaa_samples_=1;auto& scratch=f.Make(400,96,54);f.b.msaa_samples_=saved_samples;
  Surface main_surface{},scratch_surface{};main_surface.data=100;scratch_surface.data=400;
  f.Clear();Scene(f,0,true);f.b.Copy(main_surface,scratch_surface,0,0,0);auto unrelated=f.Read();f.Finish();Compare(unrelated,f.Read(),96,54,{28,12,56,42});
  f.Clear();Scene(f,0,true);f.b.Copy(scratch_surface,main_surface,0,0,0);CHECK(!f.b.outline_.color&&!f.b.outline_.depth);auto replaced=f.Read();f.Finish();CHECK(f.Read().color==replaced.color);
  f.Resize(640,480,samples);f.Clear();f.Draw({240,120,360,300},{.25f,.15f,.08f,.6f},true);copy({0,0,64,64},0,0);
  auto native_corner=f.Read();f.Finish();Compare(native_corner,f.Read(),640,480,{240,120,360,300});f.Resize(96,54,samples);
  printf("%s samples=%u: actual Copy preserves remote silhouette; body/full overwrite removes coverage; empty/outside/other-target copies preserve scene\n",warp?"WARP":"hardware",samples);
  // Separate overlapping body pieces form one silhouette, without internal seams.
  f.Clear();f.Draw({28,12,46,42},{.25f,.15f,.08f,.6f},true);f.Draw({40,12,56,42},{.25f,.15f,.08f,.6f},true,.31f);auto joined=f.Read();f.Finish();Compare(joined,f.Read(),96,54,{28,12,56,42});
  // Foreground drawn after the target clears its covered samples and blocks nearby spill.
  f.Clear();Scene(f,0,true);f.Draw({43,0,90,54},{.8f,.1f,.1f,1},false,.8f,true,0,false,false,.17f);auto occluded=f.Read();auto before_samples=f.Samples();f.Finish();auto edges=f.Read();auto after_samples=f.Samples();CHECK(edges.depth==occluded.depth);
  unsigned foreground=0,mixed=0;
  for(unsigned y=0;y<54;++y)for(unsigned x=0;x<96;++x){size_t i=(y*96+x)*4;
   if(occluded.color[i+2]>=203&&occluded.color[i+1]<=26){++foreground;CHECK(memcmp(&edges.color[i],&occluded.color[i],4)==0);}
   if(occluded.color[i+2]>64&&occluded.color[i+2]<203)++mixed;
  }
  CHECK(foreground>1000);if(samples>1)CHECK(mixed>10);
  unsigned mixed_sample_pixels=0;
  for(unsigned y=0;y<54;++y)for(unsigned x=0;x<96;++x){unsigned foreground_samples=0;
   for(unsigned sample=0;sample<samples;++sample){size_t i=((y*96+x)*samples+sample)*4;
    if(before_samples[i+2]>=203&&before_samples[i+1]<=26){++foreground_samples;CHECK(memcmp(&before_samples[i],&after_samples[i],4)==0&&"foreground MSAA sample changed");}}
   mixed_sample_pixels+=foreground_samples>0&&foreground_samples<samples;
  }
  if(samples>1)CHECK(mixed_sample_pixels>10);
  // Fully blocked actor never creates a silhouette.
  f.Clear();f.Draw({0,0,96,54},{.8f,.1f,.1f,1},false,.8f);Scene(f,0,true);auto blocked=f.Read();f.Finish();CHECK(f.Read().color==blocked.color);
  // Alpha discard and unsupported no-depth-write selected layers stay unchanged.
  for(int reason=0;reason<3;++reason){f.Clear();f.Draw({28,12,56,42},{.25f,.15f,.08f,reason==2?0.f:.25f},true,.3f,reason!=1,0,reason==0,reason==2);auto omitted=f.Read();f.Finish();CHECK(f.Read().color==omitted.color);}
  // No selection after finish and the next native context cannot retain an old outline.
  f.Clear();Scene(f,0,false);auto off=f.Read();f.Finish();CHECK(f.Read().color==off.color);
  f.Clear();Scene(f,0,true);f.b.DiscardDrawOutline(f.depth,"clear",1);auto reset=f.Read();f.Finish();CHECK(f.Read().color==reset.color);
  // Target recreation/sample changes discard old ownership; width remains physical pixels.
  for(float scale:{.5f,2.f}){f.Resize(96,54,samples,scale);f.Clear();Scene(f,0,true);auto before=f.Read();f.Finish();Compare(before,f.Read(),96,54,{28,12,56,42},true,scale);}
  f.Resize(128,72,samples);f.Clear();Scene(f,0,true);auto resized=f.Read();f.Finish();Compare(resized,f.Read(),128,72,{28,12,56,42});
  // Native HUD drawn after composite overwrites the outline normally.
  f.Draw({0,0,128,72},{.2f,.3f,.4f,.8f},false,.9f,false);auto hud=f.Read();f.Finish();CHECK(f.Read().color==hud.color);
  printf("%s samples=%u: unchanged interiors/alpha/depth, union, alpha discard, late occluder, no-Z-write skip, clear/resize/context/HUD passed\n",warp?"WARP":"hardware",samples);
 }
 f.b.Flush();f.b.CheckErrors();printf("%s actual native material/MRT/composite draws=%u\n",warp?"WARP":"hardware",f.cases);
}
int main(){Run(false);Run(true);puts("Draw outline GPU passed");}
'''

if __name__ == "__main__":
    unittest.main(verbosity=2)
