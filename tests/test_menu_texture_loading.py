"""Exercise production Take with deterministic disk/worker substitutes."""
import pathlib,subprocess,sys,json,re
root=pathlib.Path(__file__).resolve().parents[1]
source=pathlib.Path(sys.argv[2]) if len(sys.argv)>2 else root/'sdk/runtime/gpu/texturedumper.cpp'
text=source.read_text()
queue=json.loads((root/'analysis/hd-textures/restoration-queue.json').read_text())['entries']
expected={r['key'] for r in queue if any(o['source'].startswith('textures/xbox/levels/') or o['source']=='textures/xbox/loadbar.xpr' for o in r['origins'])}
menu_keys={p.stem.split('_')[1] for p in (root/'out/build/windows/textures/replacement/menus').glob('*.dds')}
assert len(expected)==125 and len(menu_keys)==15
header=(root/'src/common/loading_textures.h').read_text()
assert set(re.findall(r'case 0x([0-9a-f]{16})ull',header))==expected
take=text[text.index('Lookup Take('):text.index('\n}  // namespace gpu::texturedumper',text.index('Lookup Take('))]
fixture=r'''
#include <cassert>
#include <cstdint>
#include <cwchar>
#include <filesystem>
#include <functional>
#include <mutex>
#include <optional>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include <cstdio>
#include "common/loading_textures.h"
namespace app {
struct { bool (*synchronous_texture)(uint64_t)=pc::SynchronousLoadingTexture; } kGame;
}
namespace fs=std::filesystem;
#define LOGR(...) ((void)0)
struct Image { unsigned width=0,height=0; };
enum class Lookup { None,Loading,Ready };
struct {
 struct { bool replacing=true; } set;
 fs::path pack_dir=L"C:/pack";
 std::unordered_map<uint64_t,fs::path> files;
 std::mutex lock;
 std::unordered_map<uint64_t,std::optional<Image>> loaded;
 std::unordered_set<uint64_t> asked;
 uint32_t revision=1;
} g;
std::vector<std::function<void()>> jobs;
unsigned loads=0;
void Post(std::function<void()> f){jobs.push_back(std::move(f));}
void Load(uint64_t key,const fs::path&,uint32_t revision){
 std::lock_guard l(g.lock); ++loads;
 if(revision!=g.revision)return;
 if(key==3)g.loaded[key]=std::nullopt;
 else g.loaded[key]=Image{1024,512};
}
'''+take+r'''
int main(){
 g.files={{1,L"C:/pack/MeNuS/title.dds"},{2,L"C:/pack/precog-hd/wall.dds"},
          {3,L"C:/pack/menus/broken.dds"},{4,L"C:/pack/menus-off/other.dds"}};
 Image image;
 assert(Take(1,image)==Lookup::Ready); // first menu draw must never use Loading fallback
 assert(image.width==1024 && loads==1 && jobs.empty());
 assert(Take(3,image)==Lookup::None); // broken files safely retain original
 assert(Take(3,image)==Lookup::None && loads==2 && jobs.empty());
 assert(Take(2,image)==Lookup::Loading && jobs.size()==1);
 assert(Take(2,image)==Lookup::Loading && jobs.size()==1); // no duplicate worker request
 jobs[0](); jobs.clear();
 assert(Take(2,image)==Lookup::Ready && loads==3);
 assert(Take(4,image)==Lookup::Loading && jobs.size()==1); // exact category only
 assert(Take(999,image)==Lookup::None);
 // Cover every known level/story card and loading-bar identity, not only level2.
 jobs.clear();
 for(uint64_t key : {ALL_LOADING_KEYS}) {
  g.files[key]=L"C:/pack/precog-hd/loading.dds";
  assert(Take(key,image)==Lookup::Ready && jobs.empty());
 }
 // Model a new pack revision before the retained-buffer scenario below.
 g.asked.clear(); g.loaded.clear();
 for(uint64_t key : {ALL_MENU_KEYS}) {
  g.files[key]=L"C:/pack/menus/menu.dds";
  assert(Take(key,image)==Lookup::Ready && jobs.empty());
 }
 // The title draws a fixed loading screen into three buffers, then re-presents them.
 // No background completion may be required to make the FIRST buffer HD.
 jobs.clear();
 for(uint64_t key : {0x1cba212b503434ecull,0x0bae325744cce303ull}) {
  g.files[key]=L"C:/pack/precog-hd/loading.dds";
  bool cached=false;
  for(int buffer=0;buffer<3;++buffer) {
   if(!cached)cached=Take(key,image)==Lookup::Ready;
   assert(cached && jobs.empty());
  }
 }
 app::kGame.synchronous_texture=nullptr;
 g.files[5]=L"C:/pack/precog-hd/ordinary.dds";
 assert(Take(5,image)==Lookup::Loading && jobs.size()==1);
 g.set.replacing=false;
 assert(Take(1,image)==Lookup::None);
 std::puts("PASS first-draw menus/loading image/bar across three buffers, failure fallback, asynchronous gameplay, deduplication, category and disabled/missing lookup");
}
'''
fixture=fixture.replace('ALL_LOADING_KEYS',','.join('0x'+key+'ull' for key in sorted(expected)))
fixture=fixture.replace('ALL_MENU_KEYS',','.join('0x'+key+'ull' for key in sorted(menu_keys)))
folder=root/'generated/private/menu_loading_test';folder.mkdir(exist_ok=True)
cpp=folder/'test.cpp';exe=folder/'test.exe';cpp.write_text(fixture)
subprocess.run([sys.argv[1],'-std=c++20','-I'+str(root/'src'),str(cpp),'-o',str(exe)],check=True)
subprocess.run([str(exe)],check=True)
