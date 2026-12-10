"""Connected production inline parsing and render-thread state-delta checks.

No game, device, window or asynchronous worker. DrawUp records through the real
Draw/StateRanges/Delta/SendState/Execute methods. Guest headers and address
translation are controlled; read-back scheduling uses the original bookkeeping.
"""
from pathlib import Path
import hashlib
import json
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
SDK = ROOT / 'sdk/runtime'


def function(source, signature):
    start = source.index(signature)
    brace = source.index('{', start)
    depth = 1
    end = brace + 1
    while depth:
        depth += (source[end] == '{') - (source[end] == '}')
        end += 1
    return source[start:end] + '\n'


class DrawAccentQueueTests(unittest.TestCase):
    def test_connected_inline_and_queued_state(self):
        compiler = shutil.which('clang++')
        self.assertIsNotNone(compiler, 'clang++ required; use run_draw_accent_queue.ps1')
        thread = (SDK / 'gpu/render_thread.cpp').read_text()
        d3d = (SDK / 'xdk/d3d8.cpp').read_text()
        types = thread[thread.index('enum class Op '):thread.index('// equal bytes,')]
        methods = '\n'.join(function(thread, sig) for sig in (
            'void Delta(', 'void SendState(', 'void Execute(', 'uint32_t Put(',
            'void Use(', 'void Written(', 'void ReadBack('))
        methods += function(thread, 'void Draw(const State& s,').replace(' override', '')
        methods += function(thread, 'void Present(const Surface& front)').replace(' override', '')
        methods += function(thread, 'void FinishDrawOutline() override').replace(' override', '')
        inline_globals = d3d[d3d.index('uint32_t g_im_prim ='):d3d.index('// visibility tests: depth passing')]
        constants = d3d[d3d.index('constexpr uint32_t kConstantLoad'):d3d.index('// a constant load or data method')]
        fixture = PREAMBLE + types + function(thread, 'bool Same(') + QUEUE + methods + '\n};\n' + INLINE
        fixture += inline_globals + constants
        fixture += '\n'.join(function(d3d, sig) for sig in (
            'void EndPrimitive()', 'bool ApplyImmediate(', 'bool ApplyConstant(', 'void Walk(uint32_t end) {',
            'std::array<float, 4> SwapDrawAccent(', 'void FinishDrawOutline()'))
        fixture += DRIVER
        (ROOT / 'analysis/draw-accent-queue-fixture.cpp').write_text(fixture)
        (ROOT / 'analysis/draw-accent-queue-witness.json').write_text(json.dumps({
            'sources': {str(p.relative_to(ROOT)): hashlib.sha256(p.read_bytes()).hexdigest()
                        for p in (SDK / 'gpu/state.h', SDK / 'gpu/render_thread.cpp', SDK / 'xdk/d3d8.cpp')},
            'actual_functions': ['StateRanges', 'Same', 'Delta', 'SendState', 'Execute', 'Threaded::Draw', 'Use', 'Written', 'ReadBack',
                                 'Threaded::FinishDrawOutline', 'd3d::FinishDrawOutline', 'SwapDrawAccent', 'Walk', 'ApplyConstant', 'ApplyImmediate', 'EndPrimitive'],
            'boundaries': ['Synchronous queue driver; no worker-thread scheduling or device',
                           'DrawUp records through actual Threaded::Draw; no GPU draw',
                           'Header uses a controlled nonzero copy address; physical address translation is identity',
                           'Submit executes synchronously; Wait only records its call, not OS scheduling',
                           'Visibility push methods omitted; tested commands are inline vertices and Begin/End'],
            'limitation': 'SwapDrawAccent requires a completed draw boundary. Partial Begin/End ownership is observed separately and is outside the title hook contract.',
        }, indent=2) + '\n')
        with tempfile.TemporaryDirectory(prefix='draw-accent-queue-', dir=ROOT / 'analysis') as directory:
            folder = Path(directory)
            cpp, exe = folder / 'fixture.cpp', folder / 'fixture.exe'
            def run(text):
                cpp.write_text(text)
                built = subprocess.run([compiler, '-std=c++20', '-O1', '-msse4.1', '-I', str(SDK), str(cpp), '-o', str(exe)], capture_output=True, text=True, timeout=60)
                self.assertEqual(built.returncode, 0, built.stdout + built.stderr)
                return subprocess.run([str(exe)], capture_output=True, text=True, timeout=30)
            result = run(fixture)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            print(result.stdout.strip())
            # Excluding the accent from the actual state range must lose queued
            # selected/normal ownership, even when the live value later changes.
            wrong = fixture.replace('sizeof(State) - At(s, &s.material)', 'At(s, &s.draw_accent) - At(s, &s.material)')
            wrong = wrong.replace('CHECK(accent_covered);', '// Omitted range is deliberate in this negative control.')
            wrong = wrong.replace('CHECK(state_count==3);', '/* Let the worker execution expose the lost accent. */')
            self.assertNotEqual(wrong, fixture)
            result = run(wrong)
            self.assertEqual(result.returncode, 90, result.stdout + result.stderr)
            self.assertIn('q.inner_->colors==', result.stderr)
            print('PASS omitted-accent state-range negative control loses queued colors and is rejected')
            wrong_order = fixture.replace('    Walk(Dev(kDevPush));\n', '', 1)
            self.assertNotEqual(wrong_order, fixture)
            result = run(wrong_order)
            self.assertEqual(result.returncode, 90, result.stdout + result.stderr)
            self.assertIn('d3d::inline_draws==1&&d3d::dev_reads==1', result.stderr)
            print('PASS omitted-Walk transition negative control loses pending draw ownership and is rejected')
            wrong_finish = fixture.replace('case Op::FinishOutline: inner_->FinishDrawOutline(); break;', 'case Op::FinishOutline: break;')
            self.assertNotEqual(wrong_finish, fixture)
            result = run(wrong_finish)
            self.assertEqual(result.returncode, 90, result.stdout + result.stderr)
            self.assertIn('ordered.inner_->events==', result.stderr)
            print('PASS omitted render-thread outline dispatch is rejected by exact draw/finish/HUD ordering')
            finish_body = function(d3d, 'void FinishDrawOutline()')
            wrong_finish_order = fixture.replace(finish_body, finish_body.replace('    Walk(Dev(kDevPush));\n', ''))
            self.assertNotEqual(wrong_finish_order, fixture)
            result = run(wrong_finish_order)
            self.assertEqual(result.returncode, 90, result.stdout + result.stderr)
            self.assertIn('d3d::inline_draws==1&&d3d::g_walk==d3d::push_end', result.stderr)
            print('PASS omitted outline-boundary console drain is rejected before geometry can cross the finish command')
            wrong_write = fixture.replace('        Written(outline_target_);\n', '')
            self.assertNotEqual(wrong_write, fixture)
            result = run(wrong_write)
            self.assertEqual(result.returncode, 90, result.stdout + result.stderr)
            self.assertIn('readback.inner_->reads.size()==2', result.stderr)
            print('PASS omitted outline write bookkeeping loses the second native read-back and is rejected')


PREAMBLE = r'''
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <chrono>
#include <cstring>
#include <map>
#include <memory>
#include <mutex>
#include <smmintrin.h>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include "gpu/state.h"
#include "app/app.h"
const app::GameInfo app::kGame{};
using namespace gpu;
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"line%d: %s\n",__LINE__,#x);std::exit(90);}}while(0)
#define LOG_FIRST(...) ((void)0)
#define LOGI(...) ((void)0)
constexpr uint32_t kBatchCommands=64;
using Clock=std::chrono::steady_clock;
uint64_t Ns(Clock::time_point){return 0;}
uint64_t g_perf_capture_ns=0,g_perf_sync_late=0,g_perf_sync_block=0;
enum class WaitFor{ReadBack,Frame};
namespace diag {bool Perf(){return false;}}
namespace mem {uint32_t VirtualFromPhysical(uint32_t v){return v;}}
'''

QUEUE = r'''
struct Capture {
    std::vector<std::array<float,4>> colors;
    std::vector<std::shared_ptr<VertexShader>> shaders;
    std::vector<char> events;
    std::vector<uint32_t> reads;
    void Draw(const State& s,uint32_t,uint32_t,uint32_t,const uint8_t*){colors.push_back(s.draw_accent);shaders.push_back(s.vs);events.push_back(s.draw_accent[3]>0?'S':'N');}
    void FinishDrawOutline(){events.push_back('F');}
    void AmbientOcclusion(const State&,const std::array<float,16>&){CHECK(false);}
    void Clear(const State&,uint32_t,const uint8_t*,uint32_t,uint32_t,float,uint32_t){CHECK(false);}
    void Copy(const Surface&,const Surface&,uint32_t,uint32_t,uint32_t){CHECK(false);}
    void Present(const Surface&){events.push_back('P');}
    void WaitGpuFrame(uint64_t){CHECK(false);}
    void Sync(uint32_t data,uint32_t){reads.push_back(data);events.push_back('R');}
    void RecordLate(uint32_t){CHECK(false);}
    void Flush(){CHECK(false);}
    void SetGamma(const uint8_t*){CHECK(false);}
    void ClearReport(){CHECK(false);}
    void GetReport(uint32_t){CHECK(false);}
};
struct Queue {
    State sent_,state_;
    std::vector<Range> ranges_=StateRanges();
    Batch batch;
    Batch* cur_=&batch;
    Surface outline_target_;
    uint32_t outline_depth_=0;
    template<typename T>struct Recent{uint32_t key=0;T* value=nullptr;};
    std::array<Recent<uint64_t>,64> recent_uses_{};
    std::unordered_map<uint32_t,uint64_t> last_use_;
    std::unordered_set<uint32_t> written_;
    std::unordered_set<uint64_t> logged_;
    unsigned submits=0,waits=0;
    uint64_t last_present_=0,presents_=0;
    std::unique_ptr<Capture> inner_=std::make_unique<Capture>();
    uint32_t Header(uint32_t header){return header?header+0x100000:0;}
    void Record(const State& state){Draw(state,0,0,0,nullptr);}
    void Drain(){for(const auto& cmd:batch.cmds)Execute(batch,cmd);batch.cmds.clear();batch.bytes.clear();batch.vs.clear();batch.ps.clear();}
    uint64_t Submit(){++submits;auto id=batch.id;Drain();++batch.id;return id;}
    void Wait(uint64_t,WaitFor,const char*){++waits;}
'''

INLINE = r'''
namespace d3d {
gpu::State g_state;
std::recursive_mutex g_lock;
uint32_t g_scratch_push=0x1000,g_scratch_size=0x4000,g_walk=0x1000,push_end=0x1000;
constexpr uint32_t kDevPush=0;
std::array<uint8_t,0x8000> memory{};
unsigned dev_reads=0,inline_draws=0;
Queue* queue=nullptr;
Queue* g_backend=nullptr;
uint32_t Dev(uint32_t){++dev_reads;return push_end;}
uint32_t R32(uint32_t at){CHECK(at+4<=memory.size());uint32_t v;std::memcpy(&v,memory.data()+at,4);return v;}
void W32(uint32_t at,uint32_t v){CHECK(at+4<=memory.size());std::memcpy(memory.data()+at,&v,4);}
void ApplyVisibilityMethod(uint32_t,uint32_t){} // Visibility-query commands are outside these primitive cases.
void DrawUp(uint32_t prim,uint32_t count,const void* vertices,uint32_t stride){
    CHECK(prim==4&&count==3&&stride==16);CHECK(static_cast<const float*>(vertices)[3]==1.f);
    ++inline_draws;CHECK(queue);queue->Record(g_state);
}
void Walk(uint32_t end);
'''

DRIVER = r'''
void Method(uint32_t method,std::initializer_list<uint32_t> values){
    W32(push_end,method|(uint32_t(values.size())<<18));push_end+=4;
    for(auto value:values){W32(push_end,value);push_end+=4;}
}
void Triangle(bool end=true){
    Method(0x17fc,{4});
    Method(0x1500,{0,0,0});Method(0x1500,{0x3f800000,0,0});Method(0x1500,{0,0x3f800000,0});
    if(end)Method(0x17fc,{0});
}
void Reset(Queue& q){g_state=State{};g_walk=push_end=g_scratch_push;g_im_prim=g_im_mask=0;g_im_vertices.clear();std::fill(std::begin(g_im_attr),std::end(g_im_attr),0.f);dev_reads=inline_draws=0;queue=g_backend=&q;}
} // namespace d3d
int main(){
    const std::array<float,4> normal{},selected{.1f,.8f,1.f,.22f},other{.3f,.6f,.9f,.11f};
    Queue q;State s;
    const size_t off=At(s,&s.draw_accent);bool accent_covered=true;
    for(size_t i=off;i<off+sizeof(s.draw_accent);++i){bool covered=false;for(auto r:q.ranges_)covered|=r.off<=i&&i<r.off+r.len;accent_covered&=covered;}
    CHECK(accent_covered);
    auto shader=std::make_shared<VertexShader>();s.vs=shader;
    s.draw_accent=selected;q.Record(s);s.draw_accent=normal;q.Record(s);s.draw_accent=selected;q.Record(s);q.Record(s);
    const auto state_count=std::count_if(q.batch.cmds.begin(),q.batch.cmds.end(),[](const auto& c){return c.op==Op::State;});CHECK(state_count==3);
    s.draw_accent=other;s.vs.reset();q.Drain();
    CHECK((q.inner_->colors==std::vector<std::array<float,4>>{selected,normal,selected,selected}));
    for(auto& vs:q.inner_->shaders)CHECK(vs==shader);
    std::puts("PASS actual StateRanges/Delta/SendState/Execute preserve selected-normal-selected after live state mutation and coalesce unchanged state");
    {
        Queue ordered;State live;live.draw_accent=selected;ordered.Record(live);
        const size_t before=ordered.batch.cmds.size();ordered.FinishDrawOutline();
        CHECK(ordered.batch.cmds.size()==before+1&&ordered.batch.cmds.back().op==Op::FinishOutline);
        CHECK(ordered.inner_->events.empty()); // The producer does not execute or wait for the backend.
        live.draw_accent=normal;ordered.Record(live);live.draw_accent=other;
        ordered.Drain();
        CHECK((ordered.inner_->events==std::vector<char>{'S','F','N'}));
        CHECK((ordered.inner_->colors==std::vector<std::array<float,4>>{selected,normal}));
        std::puts("PASS actual Threaded::FinishDrawOutline queues selected draw -> outline -> normal HUD draw without synchronous backend execution");
    }
    {
        Queue inline_queue;d3d::Reset(inline_queue);
        auto original=std::make_shared<VertexShader>();d3d::g_state.vs=original;d3d::g_state.vs_handle=1;
        d3d::Triangle();CHECK(d3d::SwapDrawAccent(selected)==normal);CHECK(d3d::inline_draws==1&&d3d::dev_reads==1);
        d3d::Triangle();const auto pending=d3d::g_walk;CHECK(d3d::SwapDrawAccent(selected)==selected);
        CHECK(d3d::dev_reads==1&&d3d::inline_draws==1&&d3d::g_walk==pending);
        CHECK(d3d::SwapDrawAccent(normal)==selected);CHECK(d3d::inline_draws==2&&d3d::dev_reads==2);
        d3d::Triangle();CHECK(d3d::SwapDrawAccent(other)==normal);CHECK(d3d::inline_draws==3&&d3d::dev_reads==3);
        CHECK(d3d::g_state.vs==original&&d3d::g_state.vs_handle==1);
        d3d::g_state.draw_accent={1,0,0,1};inline_queue.Drain();
        CHECK((inline_queue.inner_->colors==std::vector<std::array<float,4>>{normal,selected,normal}));
        std::puts("PASS actual Swap/Walk/ApplyImmediate/EndPrimitive drains completed pending draws before transitions and does not walk same-value calls");
    }
    {
        Queue finish_queue;d3d::Reset(finish_queue);d3d::g_state.draw_accent=selected;
        d3d::Triangle();CHECK(d3d::inline_draws==0);
        d3d::FinishDrawOutline();CHECK(d3d::inline_draws==1&&d3d::g_walk==d3d::push_end);
        CHECK(d3d::g_state.draw_accent==selected&&finish_queue.inner_->events.empty());
        CHECK(d3d::SwapDrawAccent(normal)==selected);d3d::Triangle();d3d::Walk(d3d::push_end);
        d3d::g_state.draw_accent=other;finish_queue.Drain();
        CHECK((finish_queue.inner_->events==std::vector<char>{'S','F','N'}));
        std::puts("PASS actual d3d::FinishDrawOutline drains pending selected geometry before queuing composite and later normal geometry");
        d3d::g_backend=nullptr;d3d::FinishDrawOutline(); // Absent device remains a harmless boundary.
    }
    {
        Queue readback;State live;live.draw_accent=selected;
        live.rt.header=0x1200;live.rt.data=0x8000;live.zs.header=0x1600;
        readback.Record(live);readback.ReadBack(0x8000,false);
        CHECK(readback.inner_->reads.size()==1&&readback.written_.empty());
        const auto batch=readback.batch.id;readback.FinishDrawOutline();
        CHECK(readback.last_use_[0x1200]==batch&&readback.last_use_[0x1600]==batch);
        CHECK(!readback.last_use_.contains(0x101200)&&!readback.last_use_.contains(0x101600));
        CHECK(readback.outline_target_.header==0&&readback.outline_depth_==0);
        readback.ReadBack(0x8000,false);
        CHECK(readback.inner_->reads.size()==2);
        CHECK((readback.inner_->events==std::vector<char>{'S','R','F','R'}));
        readback.FinishDrawOutline();readback.ReadBack(0x8000,false);readback.Drain();
        CHECK(readback.inner_->reads.size()==2);
        std::puts("PASS actual Draw/Use/Written/ReadBack preserves draw -> Sync -> outline -> Sync, original color/depth busy headers and single-finish ownership");
    }
    {
        Queue no_selection;State live;live.rt.header=0x1200;live.rt.data=0x8000;
        no_selection.Record(live);no_selection.ReadBack(0x8000,false);
        no_selection.FinishDrawOutline();no_selection.ReadBack(0x8000,false);no_selection.Drain();
        CHECK(no_selection.inner_->reads.size()==1&&no_selection.submits==1);
        CHECK((no_selection.inner_->events==std::vector<char>{'N','R','F'}));
        Queue retarget;live.draw_accent=selected;retarget.Record(live);retarget.ReadBack(0x8000,false);
        live.draw_accent=normal;live.rt.header=0x1800;live.rt.data=0x9000;retarget.Record(live);
        retarget.ReadBack(0x9000,false);retarget.FinishDrawOutline();
        CHECK(retarget.written_.contains(0x8000)&&!retarget.written_.contains(0x9000));
        Queue frame;live.rt.header=0x1200;live.rt.data=0x8000;live.draw_accent=selected;
        frame.Record(live);frame.ReadBack(0x8000,false);frame.Present(Surface{});
        CHECK(!frame.outline_target_.header&&!frame.outline_depth_);
        frame.FinishDrawOutline();frame.ReadBack(0x8000,false);frame.Drain();CHECK(frame.inner_->reads.size()==1);
        std::puts("PASS no selected draw adds no read-back; later ordinary target does not replace selected ownership; Present drops unfinished ownership");
    }
    {
        Queue partial_queue;d3d::Reset(partial_queue);CHECK(d3d::SwapDrawAccent(selected)==normal);
        d3d::Triangle(false);CHECK(d3d::SwapDrawAccent(normal)==selected);CHECK(!d3d::inline_draws);
        d3d::Method(0x17fc,{0});CHECK(d3d::SwapDrawAccent(other)==normal);CHECK(d3d::inline_draws==1);
        partial_queue.Drain();
        std::puts(partial_queue.inner_->colors[0]==selected?
            "OBSERVATION split inline primitive retained its Begin accent":
            "LIMITATION accent swaps require complete draw boundaries; an unfinished inline primitive uses the accent at its later End");
    }
}
'''

if __name__ == '__main__':
    unittest.main()
