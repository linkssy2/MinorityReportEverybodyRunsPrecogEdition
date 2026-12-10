"""Actual retirement and loader-release methods: aliases, reload eligibility, GPU fences."""
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest
from test_draw_accent_queue import function

ROOT=Path(__file__).resolve().parents[1]


class TextureRetirementTests(unittest.TestCase):
    def test_idle_pack_retirement_and_reload(self):
        gpu=ROOT/'sdk/runtime/gpu'
        retire=function((gpu/'d3d12.cpp').read_text(),'void D3D12Backend::ReleaseOldTextures(')
        present=function((gpu/'d3d12.cpp').read_text(),'void D3D12Backend::Present(')
        self.assertLess(present.index('Submit(false)'),present.index('ReleaseOldTextures()'))
        self.assertLess(present.index('ReleaseOldTextures()'),present.index('frame_++'))
        release=function((gpu/'texturedumper.cpp').read_text(),'void Release(')
        source=PREAMBLE+release+'\n}\n'+FIXTURE+retire+CHECKS
        with tempfile.TemporaryDirectory(dir=ROOT/'out',prefix='texture-retirement-') as tmp:
            cpp=Path(tmp)/'test.cpp';exe=cpp.with_suffix('.exe');cpp.write_text(source)
            build=subprocess.run([shutil.which('clang++'),'-std=c++20','-O1','-fuse-ld=lld',str(cpp),'-o',str(exe)],capture_output=True,text=True)
            self.assertEqual(build.returncode,0,build.stdout+build.stderr)
            run=subprocess.run([str(exe)],capture_output=True,text=True)
            self.assertEqual(run.returncode,0,run.stdout+run.stderr)
            print(run.stdout.strip())


PREAMBLE=r'''
#include <chrono>
#include <memory>
#include <mutex>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include <cstdio>
#include <cstdlib>
#define CHECK(x) do {if(!(x)){fprintf(stderr,"line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
namespace texturedumper {
struct {std::mutex lock;std::unordered_set<uint64_t> asked;std::unordered_map<uint64_t,int> loaded;} g;
'''
FIXTURE=r'''
struct Tex {
    std::shared_ptr<int> res;
    Tex* swap=nullptr;
    uint32_t pack_gen=7;
    std::chrono::steady_clock::time_point used{};
};
struct D3D12Backend {
    std::unordered_map<uint64_t,Tex> textures_,pack_textures_;
    std::chrono::steady_clock::time_point texture_sweep_{};
    struct {std::vector<std::shared_ptr<int>> garbage;} frame;
    auto& CurrentFrame(){return frame;}
    void ReleaseOldTextures();
};
'''
CHECKS=r'''
int main(){
    using namespace std::chrono;
    D3D12Backend b;
    const auto now=steady_clock::now(),old=now-seconds(20);
    auto pack=std::make_shared<int>(1),original=std::make_shared<int>(2);
    std::weak_ptr<int> packFence=pack,originalFence=original;
    b.pack_textures_[1]={pack,nullptr,7,old};
    b.textures_[2]={original,&b.pack_textures_[1],7,old};
    // A surviving alias is invalidated too, independently of the normal cache.
    b.textures_[3]={std::make_shared<int>(3),&b.pack_textures_[1],7,now};
    b.pack_textures_[4]={std::make_shared<int>(4),nullptr,7,now};
    texturedumper::g.asked={1,4,9};texturedumper::g.loaded[1]=1;
    pack.reset();original.reset();b.ReleaseOldTextures();
    CHECK(b.textures_.size()==1&&b.pack_textures_.size()==1);
    CHECK(!b.textures_[3].swap&&b.textures_[3].pack_gen==0);
    CHECK(!packFence.expired()&&!originalFence.expired());
    CHECK(!texturedumper::g.asked.count(1)&&!texturedumper::g.loaded.count(1));
    CHECK(texturedumper::g.asked.count(4)&&texturedumper::g.asked.count(9));
    CHECK(texturedumper::g.asked.insert(1).second); // next Take can enqueue reload
    b.frame.garbage.clear();CHECK(packFence.expired()&&originalFence.expired());
    b.pack_textures_[4].used=old;
    b.ReleaseOldTextures();CHECK(b.pack_textures_.count(4)); // rate-limited sweep
    b.texture_sweep_=now-seconds(2);b.ReleaseOldTextures();CHECK(b.pack_textures_.empty());
    for(uint64_t level=10;level<18;++level){
        b.pack_textures_[level]={std::make_shared<int>(int(level)),nullptr,7,old};
        texturedumper::g.asked.insert(level);b.texture_sweep_=now-seconds(2);
        b.ReleaseOldTextures();CHECK(b.pack_textures_.empty());b.frame.garbage.clear();
    }
    puts("PASS actual idle retirement: small cache, eight level cycles, aliases, reload eligibility, fence lifetime");
}
'''
