"""Real renderer queue: world draw ordering and independent co-op projection snapshots."""
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

from test_draw_accent_queue import function
PREAMBLE = '\n#include <algorithm>\n#include <cmath>\n#include <cstdio>\n#include <cstdlib>\n#include <cstring>\n#include <thread>\n#include "app/app.h"\n#include "core/log.h"\n#include "core/diag.h"\n#include "gpu/backend.h"\n#include "gpu/ext.h"\n#include "xdk/hle.h"\n#include "xdk/layout.h"\n#include "cpu/x86_ops.h"\n#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"line %d: %s\\n",__LINE__,#x);std::exit(90);}}while(0)\nusing namespace kernel;\nusing namespace gpu;\n\nalignas(64) static uint8_t memory[0x500000];\nuint8_t* kernel::g_base=memory;\nstatic uint32_t system_next=0x60000;\nuint32_t mem::AllocSystem(uint32_t n,uint32_t align){auto p=(system_next+align-1)&~(align-1);system_next=p+n+16;CHECK(system_next<0x300000);return p;}\nvoid logx::Write(Level,const char*,...){}\nvoid logx::Flush(){}\nuint32_t mem::PhysicalFromVirtual(uint32_t p){return p;}\nuint32_t mem::VirtualFromPhysical(uint32_t p){return p;}\nbool mem::IsCommitted(uint32_t p){return p<sizeof(memory);}\n[[noreturn]] void x86_trap(X86Context&,uint32_t,const char*){CHECK(false);std::abort();}\nuint32_t x86_mmio_read32(X86Context&,uint32_t){CHECK(false);return 0;}\nvoid x86_icall(X86Context&,uint8_t*,uint32_t){CHECK(false);}\nstatic State g_state;\nstatic std::recursive_mutex g_lock;\nstatic std::unique_ptr<Backend> queue;\nstatic bool g_own_constants, pending_draw;\nstatic unsigned walks;\nstatic std::vector<State> drained;\nconstexpr uint32_t kDevice=0x10000,kDevPush=0,kDevBackBuffer=0x1A14,kDevSuperX=0x95C,kDevSuperY=0x960;\nconstexpr uint32_t kRenderState=0x354660,kSimpleEncode=0x310000;\nstatic uint32_t Dev(uint32_t off){return R32(kDevice+off);}\nstatic void SetDev(uint32_t off,uint32_t value){W32(kDevice+off,value);}\nstatic void Walk(uint32_t end){\n    CHECK(end==0x40000);++walks;drained.push_back(g_state);\n    bool got=false;std::thread probe([&]{got=g_lock.try_lock();if(got)g_lock.unlock();});probe.join();\n    CHECK(!got); // actual setter owns its lock before draining older commands\n    if(pending_draw){queue->Draw(g_state,1,0,1,nullptr);pending_draw=false;}\n}\n'

ROOT = Path(__file__).resolve().parents[1]
SDK = ROOT / 'sdk/runtime'
PREAMBLE += '\nconst app::GameInfo app::kGame{};\n'


class AmbientOcclusionQueueTests(unittest.TestCase):
    def test_drains_world_draws_and_copies_both_player_views(self):
        compiler = shutil.which('clang++')
        self.assertIsNotNone(compiler)
        source = (SDK / 'xdk/d3d8.cpp').read_text()
        preamble = PREAMBLE.replace('queue', 'g_backend')
        code = preamble + function(source, 'void ApplyAmbientOcclusion(') + DRIVER
        with tempfile.TemporaryDirectory(prefix='gtao-queue-', dir=ROOT / 'out') as temporary:
            folder = Path(temporary)
            (folder / 'image_symbols.h').write_text('#pragma once\n')
            cpp, exe = folder / 'queue.cpp', folder / 'queue.exe'
            cpp.write_text(code)
            build = subprocess.run([compiler, '-std=c++20', '-march=x86-64-v2', '-O1', '-fuse-ld=lld',
                '-I', str(folder), '-I', str(SDK), str(cpp), str(SDK / 'gpu/render_thread.cpp'),
                '-o', str(exe)], capture_output=True, text=True, timeout=60)
            self.assertEqual(build.returncode, 0, build.stdout + build.stderr)
            result = subprocess.run([str(exe)], capture_output=True, text=True, timeout=20)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            self.assertIn('GTAO queue passed', result.stdout)


DRIVER = r'''
struct Recorder final : Backend {
    struct View { State state; std::array<float,16> projection; };
    std::vector<unsigned> order;
    std::vector<View> views;
    bool Init(uint32_t,uint32_t)override{return true;}
    void Draw(const State& s,uint32_t,uint32_t,uint32_t,const uint8_t*)override{
        CHECK(s.viewport.x==0);order.push_back(1);
    }
    void AmbientOcclusion(const State& s,const std::array<float,16>& p)override{
        CHECK(R32(s.rt.header+4)==0x81000 && R32(s.zs.header+4)==0x82000);
        views.push_back({s,p});order.push_back(2);
    }
    void Clear(const State&,uint32_t,const uint8_t*,uint32_t,uint32_t,float,uint32_t)override{order.push_back(3);}
    void Copy(const Surface&,const Surface&,uint32_t,uint32_t,uint32_t)override{CHECK(false);}
    void Present(const Surface&)override{CHECK(false);}
    void Sync(uint32_t,uint32_t)override{CHECK(false);}
    void SyncLate(uint32_t)override{CHECK(false);}
    void SetGamma(const uint8_t*)override{CHECK(false);}
    void Flush()override{}
};
int main(){
    _putenv_s("XBE_CAPTURE_DIR","");_putenv_s("XBE_PERF","");
    std::array<float,16> projection{};projection[0]=1.25f;projection[5]=2.f;
    ApplyAmbientOcclusion(projection);CHECK(walks==0);
    auto inner=std::make_unique<Recorder>();auto* recorder=inner.get();
    g_backend=CreateThreadedBackend(std::move(inner));
    SetDev(kDevPush,0x40000);
    g_state.rt={0x50000,0x81000,0,0};g_state.zs={0x50020,0x82000,0,0};
    W32(0x50000,0x40000);W32(0x50004,0x81000);W32(0x50020,0x40000);W32(0x50024,0x82000);
    g_state.viewport={0,0,319,480,0,1};pending_draw=true;
    ApplyAmbientOcclusion(projection);
    g_state.viewport={321,0,319,480,0,1};projection[0]=1.5f;projection[5]=2.5f;
    ApplyAmbientOcclusion(projection);
    g_backend->Clear(g_state,0,nullptr,kClearZ|kClearStencil,0,1,0);
    CHECK(g_backend->Busy(0x50000) && g_backend->Busy(0x50020));
    projection.fill(99);g_state.viewport={};g_state.rt.data=0;
    W32(0x50004,0xDEADBEEF);W32(0x50024,0xDEADBEEF);
    g_backend->Flush();
    CHECK(walks==2 && recorder->order==std::vector<unsigned>({1,2,2,3}));
    CHECK(recorder->views.size()==2);
    CHECK(recorder->views[0].state.viewport.x==0 && recorder->views[1].state.viewport.x==321);
    CHECK(recorder->views[0].projection[0]==1.25f && recorder->views[1].projection[0]==1.5f);
    CHECK(recorder->views[0].projection[5]==2.f && recorder->views[1].projection[5]==2.5f);
    CHECK(!g_backend->Busy(0x50000)&&!g_backend->Busy(0x50020));
    g_backend.reset();
    std::puts("GTAO queue passed: drained opaque draws before AO and depth clear; immutable co-op camera and surface headers; fences");
}
'''


if __name__ == '__main__':
    unittest.main()
