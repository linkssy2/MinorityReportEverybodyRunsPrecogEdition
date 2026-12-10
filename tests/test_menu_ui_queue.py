"""Actual worker scheduling: overlays retain the state of their submitted frame."""
from pathlib import Path
import shutil,subprocess,tempfile,unittest
from test_ambient_occlusion_queue import PREAMBLE,ROOT,SDK

class MenuUiQueue(unittest.TestCase):
    def test_delayed_present_and_recycled_batch(self):
        compiler=shutil.which('clang++');self.assertIsNotNone(compiler)
        preamble=PREAMBLE.replace('const app::GameInfo app::kGame{};','')
        with tempfile.TemporaryDirectory(dir=ROOT/'analysis',prefix='menu-ui-queue-') as temp:
            folder=Path(temp);(folder/'image_symbols.h').write_text('#pragma once\n')
            cpp=folder/'test.cpp';cpp.write_text(preamble+DRIVER)
            original=(SDK/'gpu/render_thread.cpp').read_text()
            for negative in (False,True):
                thread=folder/'render_thread.cpp'
                thread.write_text(original.replace('if (b.present_ui) b.present_ui();','/* negative witness: discarded snapshot */') if negative else original)
                exe=folder/'test.exe'
                build=subprocess.run([compiler,'-std=c++20','-march=x86-64-v2','-O1','-I',str(folder),'-I',str(SDK),str(cpp),str(thread),'-o',str(exe)],capture_output=True,text=True,timeout=90)
                self.assertEqual(build.returncode,0,build.stdout+build.stderr)
                result=subprocess.run([str(exe)],capture_output=True,text=True,timeout=20)
                self.assertEqual(result.returncode,90 if negative else 0,result.stdout+result.stderr)
                print('PASS '+('missing snapshot rejected' if negative else 'actual queued presentation and batch reuse'))

DRIVER=r'''
#include <atomic>
static unsigned producer=0;
static std::atomic<bool> release_first{false};
thread_local unsigned displayed=0;
std::function<void()> Capture(){
    auto captured=producer;
    if(producer==2)release_first.store(true);
    return [captured]{displayed=captured;};
}
const app::GameInfo app::kGame{.capture_ui=Capture};
struct Recorder final:Backend {
    std::vector<unsigned> frames;
    bool Init(uint32_t,uint32_t)override{return true;}
    void Draw(const State&,uint32_t,uint32_t,uint32_t,const uint8_t*)override{}
    void Clear(const State&,uint32_t,const uint8_t*,uint32_t,uint32_t,float,uint32_t)override{}
    void Copy(const Surface&,const Surface&,uint32_t,uint32_t,uint32_t)override{}
    void Present(const Surface&)override{
        if(frames.empty())while(!release_first.load())std::this_thread::yield();
        frames.push_back(displayed);
    }
    void Sync(uint32_t,uint32_t)override{}
    void SyncLate(uint32_t)override{}
    void SetGamma(const uint8_t*)override{}
    void Flush()override{}
};
int main(){
    auto inner=std::make_unique<Recorder>();auto* recorder=inner.get();
    auto backend=CreateThreadedBackend(std::move(inner));
    producer=1;backend->Present({});
    producer=2;backend->Present({});
    producer=0;backend->Present({});
    for(unsigned i=3;i<100;i++){producer=i;backend->Present({});}
    backend->Flush();
    CHECK(recorder->frames.size()==100);
    CHECK(recorder->frames[0]==1 && recorder->frames[1]==2 && recorder->frames[2]==0);
    for(unsigned i=3;i<100;i++)CHECK(recorder->frames[i]==i);
    backend.reset();
}
'''

if __name__=='__main__':unittest.main()
