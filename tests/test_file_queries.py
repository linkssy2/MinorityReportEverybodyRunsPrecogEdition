"""Actual file-query exports: metadata parity without needless filesystem calls."""
from pathlib import Path
import hashlib
import json
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
SDK = ROOT / "sdk/runtime"
HARNESS = r'''
#include <cstdio>
#include <cstdlib>
#include <cstdarg>
#include <chrono>
#include <filesystem>
#include "kernel/kernel.h"
#include "kernel/exports.h"
#define CHECK(x) do { if (!(x)) { std::fprintf(stderr,"line %d: %s\n",__LINE__,#x); std::exit(90); } } while(0)
alignas(64) static uint8_t memory[0x1000000];
uint8_t* kernel::g_base=memory;
static kernel::KernelFn exports[400];
static std::mutex handles_lock, dispatch_lock;
static std::condition_variable changed;
static std::unordered_map<uint32_t,kernel::ObjectRef> handles;
static uint32_t next_handle=0x1000;
static thread_local kernel::ThreadRef active;
void logx::Write(Level,const char*,...) {}
void logx::Flush() {}
namespace kernel {
void RegisterExport(uint32_t n,const char*,KernelFn f) { CHECK(n<400);exports[n]=f; }
Thread* Current() { return active.get(); }
ThreadRef CurrentRef() { return active; }
uint32_t NewHandle(ObjectRef p) { std::lock_guard l(handles_lock);auto h=next_handle;next_handle+=4;handles[h]=p;return h; }
ObjectRef FromHandle(uint32_t h) { std::lock_guard l(handles_lock);auto it=handles.find(h);return it==handles.end()?nullptr:it->second; }
bool CloseHandle(uint32_t h) { std::lock_guard l(handles_lock);return handles.erase(h)!=0; }
int32_t SetEvent(Object& o) { std::lock_guard l(dispatch_lock);int old=o.signal;o.signal=1;changed.notify_all();return old; }
int32_t ResetEvent(Object& o) { std::lock_guard l(dispatch_lock);int old=o.signal;o.signal=0;return old; }
void SignalChanged() { changed.notify_all(); }
void QueueApc(Thread& t,uint32_t fn,uint32_t a,uint32_t b,uint32_t c) {
    std::lock_guard l(t.apc_lock);t.apcs.push_back({fn,a,b,c});changed.notify_all();
}
}
#include "kernel/files.cpp"
static uint32_t Call(unsigned ordinal,std::initializer_list<uint32_t> args,uint32_t sp=0xF00000) {
    X86Context c{};c.esp=sp;kernel::W32(sp,0xABCDEF01);unsigned i=0;
    for(auto v:args)kernel::W32(sp+4+4*i++,v);
    CHECK(exports[ordinal]);exports[ordinal](c,memory);CHECK(c.esp==sp+4+4*i);return c.eax;
}
static uint32_t Open(const std::string& path,uint32_t options,bool use_open=false) {
    using namespace kernel;CHECK(path.size()<400);std::memcpy(memory+0x500,path.c_str(),path.size());
    W16(0x400,uint16_t(path.size()));W16(0x402,uint16_t(path.size()));W32(0x404,0x500);
    W32(0x300,0);W32(0x304,0x400);W32(0x308,0);
    auto status=use_open?Call(202,{0x200,0x80100080,0x300,0x220,1,options})
                        :Call(190,{0x200,0x80100080,0x300,0x220,0,0x80,1,1,options});
    CHECK(status==kSuccess);return R32(0x200);
}
'''


OBSERVERS = r'''
static unsigned size_calls=0, flush_calls=0;
static uintmax_t ObservedSize(const std::filesystem::path& p,std::error_code& ec) {
    ++size_calls; return std::filesystem::file_size(p,ec);
}
static int ObservedFlush(FILE* fp) { ++flush_calls; return std::fflush(fp); }
'''

DRIVER = r'''
static bool prior_checks=false;
static void Query(uint32_t handle,uint32_t cls,unsigned sizes,unsigned flushes) {
    using namespace kernel;
    if(prior_checks&&FileFromHandle(handle)->fp){sizes=cls==34?3:2;flushes=1;}
    size_calls=flush_calls=0;
    std::memset(memory+0x23F,0xCD,0x42);
    W32(0x220,0xABABABAB);W32(0x224,0xCDCDCDCD);
    auto status=Call(211,{handle,0x220,0x240,0x40,cls});
    CHECK(memory[0x23F]==0xCD&&memory[0x280]==0xCD);
    std::printf("query=%u sizes=%u flushes=%u\n",cls,size_calls,flush_calls);
    CHECK(size_calls==sizes&&flush_calls==flushes);
    if(cls==999) { CHECK(status==kInvalidParameter&&R32(0x220)==0xABABABAB);return; }
    CHECK(status==0&&R32(0x220)==0);
    CHECK(R32(0x224)==(cls==4?0x28:cls==5?0x18:cls==34?0x38:cls==14?8:4));
}
int main(int argc,char** argv) {
    using namespace kernel;CHECK(argc==3);const std::filesystem::path folder=argv[1];
    prior_checks=std::string(argv[2])=="parity";
    std::filesystem::create_directories(folder);
    const auto path=folder/"source.bin";
    {FILE* fp=std::fopen(path.string().c_str(),"wb");CHECK(fp);std::fputs("abc",fp);std::fclose(fp);}
    MountDefaults(folder.string(),(folder/"data").string());
    auto h=Open("D:\\source.bin",0x20);auto f=FileFromHandle(h);f->pos=123;
    // This is also the old-source negative control: the same real export performs
    // two metadata lookups plus a flush before this otherwise in-memory result.
    Query(h,14,0,0);CHECK(R64(0x240)==123);
    for(unsigned i=8;i<64;++i)CHECK(memory[0x240+i]==0);
    Query(h,16,0,0);CHECK(R32(0x240)==0);
    for(unsigned i=0;i<64;++i)CHECK(memory[0x240+i]==0);
    Query(h,22,0,0);CHECK(R32(0x240)==0);
    Query(h,999,0,0);
    if(std::string(argv[2])=="negative")return 0;
    // A buffered write must still be published before each metadata class.
    char buffering[4096];CHECK(std::setvbuf(f->fp,buffering,_IOFBF,sizeof(buffering))==0);
    uint64_t length=3;
    for(uint32_t cls:{4u,5u,34u}) {
        Seek(f->fp,length);CHECK(std::fwrite("ABCDE",1,5,f->fp)==5);length+=5;
        Query(h,cls,cls==4?0:1,1);
        CHECK(std::filesystem::file_size(path)==length);
        if(cls==4) { CHECK(R64(0x240)!=0&&R32(0x260)==0x80); }
        if(cls==5) { CHECK(R64(0x240)==4096&&R64(0x248)==length&&R32(0x250)==1); }
        if(cls==34) { CHECK(R64(0x260)==4096&&R64(0x268)==length&&R32(0x270)==0x80); }
    }
    // Metadata errors retain existing returned values/status behavior; cached
    // position/mode never depend on a still-existing pathname.
    const auto saved=f->host;f->host=folder/"missing.bin";
    Query(h,14,0,0);CHECK(R64(0x240)==123);
    Query(h,16,0,0);CHECK(R32(0x240)==0);
    Query(h,5,1,1);CHECK(R64(0x248)==UINT64_MAX);
    f->host=saved;
    // Original seek and transfer exports share the handle state and publish exact bytes.
    W64(0x280,7);CHECK(Call(226,{h,0x220,0x280,8,14})==0);
    Query(h,14,0,0);CHECK(R64(0x240)==7);
    memory[0x3000]=0x12;memory[0x3001]=0x34;memory[0x3002]=0x56;
    CHECK(Call(236,{h,0,0,0,0x220,0x3000,3,0})==0&&R32(0x224)==3);
    Query(h,14,0,0);CHECK(R64(0x240)==10);
    W64(0x280,7);CHECK(Call(219,{h,0,0,0,0x220,0x3010,3,0x280})==0);
    CHECK(std::memcmp(memory+0x3000,memory+0x3010,3)==0&&R32(0x224)==3);
    // Moving the guard outward must not double-lock truncation/allocation paths.
    W64(0x280,12);CHECK(Call(226,{h,0x220,0x280,8,20})==0);
    CHECK(std::filesystem::file_size(path)==12);
    W64(0x280,11);CHECK(Call(226,{h,0x220,0x280,8,19})==0);
    CHECK(std::filesystem::file_size(path)==11);
    f.reset();CHECK(CloseHandle(h));
    // Invalid handles still leave the output and IOSB alone.
    W32(0x240,0x12345678);W32(0x220,0x87654321);size_calls=flush_calls=0;
    CHECK(Call(211,{0xBAD,0x220,0x240,0x40,14})==kInvalidHandle);
    CHECK(R32(0x240)==0x12345678&&R32(0x220)==0x87654321&&!size_calls&&!flush_calls);
    // Disc standard information uses immutable directory metadata, not a host path.
    Disc::Entry entry;entry.name="source.bin";entry.size=0x12345;
    CHECK(OpenOnDisc(&entry,"D:\\source.bin",0x200,0x220,1,0x48)==0);h=R32(0x200);
    Query(h,5,0,0);CHECK(R64(0x240)==0x13000&&R64(0x248)==0x12345);
    Query(h,16,0,0);CHECK(R32(0x240)==0);CHECK(CloseHandle(h));
    // Directory standard information keeps zero size and the Directory flag.
    std::filesystem::create_directories(folder/"sub");h=Open("D:\\sub",0x21);
    Query(h,5,0,0);CHECK(R64(0x248)==0&&memory[0x255]==1);CHECK(CloseHandle(h));
    std::puts("actual metadata queries, buffered writes, errors, disc and directory paths passed");
}
'''


class FileQueryTests(unittest.TestCase):
    def test_original_seek_uses_position_query(self):
        image = (ROOT / 'assets/default.xbe').read_bytes()
        self.assertEqual(hashlib.sha256(image).hexdigest(),
                         '0e5a94f3e5ce33768ba28916abbbc7ac339fce05432fca203e7d963400a181e8')
        sections = json.loads((ROOT / 'analysis/default.xbe.json').read_text())['sections']
        def read(address, length):
            section = next(s for s in sections if s['virtual_address'] <= address and
                           address + length <= s['virtual_address'] + s['raw_size'])
            offset = section['raw_offset'] + address - section['virtual_address']
            return image[offset:offset + length]
        # Class14 / length8 / caller's handle, then the actual ordinal211 thunk.
        self.assertEqual(read(0x1DAAB5, 21), bytes.fromhex('6a0e6a088d45f8508d45f050ff7508ff1590552800'))
        # Title file wrapper requests SEEK_CURRENT and calls that original wrapper.
        self.assertEqual(read(0x1D1B38, 22), bytes.fromhex('8b4914b801000000508b4424086a005051e8148f0000'))

    def test_actual_queries_and_old_source_negative_control(self):
        compiler = shutil.which("clang++")
        if not compiler:
            self.skipTest("clang++ required")
        current = (SDK / "kernel/files.cpp").read_text(encoding="utf-8")
        new = """    // Position queries need only the handle state; metadata must publish buffered writes.
    if (f->fp && (cls == 4 || cls == 5 || cls == 34)) std::fflush(f->fp);
"""
        old = """    uint64_t size = f->dir ? 0 : f->entry ? f->entry->size : fs::file_size(f->host, ec);
    if (f->fp) {
        std::fflush(f->fp);
        size = fs::file_size(f->host, ec);
    }
"""
        self.assertEqual(current.count(new), 1)
        prior = current.replace(new, old).replace(
            "            const uint64_t size = f->dir ? 0 : f->entry ? f->entry->size : fs::file_size(f->host, ec);\n", "", 1)
        with tempfile.TemporaryDirectory(prefix="file-query-", dir=ROOT / "build") as tmp:
            folder = Path(tmp)
            for name, source in (("current", current), ("prior", prior)):
                instrumented = source.replace("fs::file_size(", "ObservedSize(").replace("std::fflush(", "ObservedFlush(")
                native = HARNESS.replace('#include "kernel/files.cpp"', OBSERVERS + instrumented) + DRIVER
                cpp, exe = folder / f"{name}.cpp", folder / f"{name}.exe"
                cpp.write_text(native, encoding="utf-8")
                build = subprocess.run([compiler, "-std=c++20", "-march=x86-64-v2", "-O2", "-fuse-ld=lld",
                                        "-I", str(SDK), str(cpp), str(SDK / "kernel/disc.cpp"), "-o", str(exe)],
                                       capture_output=True, text=True, timeout=60)
                self.assertEqual(build.returncode, 0, build.stdout + build.stderr)
                run = subprocess.run([str(exe), str(folder / name), "negative" if name == "prior" else "all"],
                                     capture_output=True, text=True, timeout=15)
                if name == "prior":
                    self.assertEqual(run.returncode, 90, run.stdout + run.stderr)
                    self.assertIn("query=14 sizes=2 flushes=1", run.stdout)
                    parity = subprocess.run([str(exe), str(folder / "prior-parity"), "parity"],
                                            capture_output=True, text=True, timeout=15)
                    self.assertEqual(parity.returncode, 0, parity.stdout + parity.stderr)
                    print("prior metadata/output parity: " + parity.stdout.strip())
                else:
                    self.assertEqual(run.returncode, 0, run.stdout + run.stderr)
                    self.assertIn("buffered writes, errors, disc and directory paths passed", run.stdout)
                print(name + ": " + run.stdout.strip())


if __name__ == "__main__":
    unittest.main()
