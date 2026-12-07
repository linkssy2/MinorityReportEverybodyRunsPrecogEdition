"""Verify coverage/hashes/mip bounds, then load every DDS through the production reader."""
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import sys
from PIL import Image

root=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(root/'tools'))
from prepare_restored_textures import material_pixels, verify_material_mips
pack=Path(sys.argv[2]).resolve()
manifest=json.loads((pack/'manifest.json').read_text())
inventory=json.loads((root/'analysis/hd-textures/inventory.json').read_text())
assert {r['container_sha256'] for r in manifest['coverage']}=={r['sha256'] for r in inventory['textures']}
assert sum(len(r['origins']) for r in manifest['coverage'])==15959
compared=0
mixed=manifest.get('method')=='Mixed reviewed artwork restoration with source-preserving fallback'
if mixed:
    restored=sum(r.get('method') in ('reviewed artwork restoration','reviewed HUD restoration') for r in manifest['files'])
    assert manifest['complete'] is False and manifest['processing_complete'] is True
    assert manifest['actual_restored_count']==restored
    assert manifest['remaining_unrestored_count']==len(manifest['files'])-restored
for row in manifest['files']:
    data=(pack/row['file']).read_bytes()
    assert hashlib.sha256(data).hexdigest()==row['sha256']
    header=struct.unpack('<32I',data[:128]);w,h=header[4],header[3]
    assert manifest['scale']==row['scale']==4
    assert (w,h)==(row['original']['width']*4,row['original']['height']*4)
    levels=max(w,h).bit_length();assert header[7]==levels
    assert len(data)==128+sum(max(1,w>>n)*max(1,h>>n)*4 for n in range(levels))
    assert header[23:27]==(0xff0000,0xff00,0xff,0xff000000)
    previous=root/'analysis/hd-textures/2x/staged-pack'/row['file']
    if mixed or manifest.get('method')=='Source-preserving 4x enhancement with selected generated material detail':
        assert row['method'] in ('reviewed artwork restoration','reviewed HUD restoration','source-preserving edge enhancement',
                                 'source-preserving detail transfer','source-preserving upscale (soft effect/UI)')
        if row['method']=='reviewed HUD restoration':
            assert row['file'] in manifest['constraints']['hud_exceptions']
        else:
            baseline=root/'out/build/armed-reload/textures/replacement/precog-hd-4x'/row['file']
            original=baseline.read_bytes()
            assert data[131:128+w*h*4:4]==original[131:128+w*h*4:4],'Material mask changed'
            if row['method']=='reviewed artwork restoration':
                art=(root/row['art']).resolve()
                assert art.is_relative_to(root.resolve())
                assert hashlib.sha256(art.read_bytes()).hexdigest()==row['art_sha256']==row['reviewed_art_sha256']
                with Image.open(art) as picture:pixels=material_pixels(picture,w,h,row.get('atlas_layout'))
                verify_material_mips(data,pixels,original,w,h)
        compared+=1
    elif manifest.get('method')=='Real-ESRGAN local neural super-resolution':
        baseline=root/'out/build/armed-reload/textures/replacement/precog-hd-4x'/row['file']
        original=baseline.read_bytes()
        assert data[131:128+w*h*4:4]==original[131:128+w*h*4:4],'Original alpha changed'
        compared+=1
    elif manifest.get('filter','').startswith('independent RGB') and previous.is_file():
        native_size=(w//4)*(h//4)*4
        start=128+w*h*4+(w//2)*(h//2)*4
        prior=128+(w//2)*(h//2)*4
        assert data[start:start+native_size]==previous.read_bytes()[prior:prior+native_size],'Original native RGB/mask changed'
        compared+=1
    elif previous.is_file():
        assert data[128+w*h*4:]==previous.read_bytes()[128:],'Original 2x/mip chain changed'
        compared+=1
source=(root/'sdk/runtime/gpu/texturedumper.cpp').read_text()
header=(root/'sdk/runtime/gpu/texturedumper.h').read_text()
fixture='''#include <algorithm>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <vector>
#include <cassert>
#include <cstdio>
#include <dxgiformat.h>
namespace fs=std::filesystem;
constexpr uint32_t kMaxSide=16384;
'''
fixture+=header[header.index('struct Level {'):header.index('enum class Lookup')]
fixture+=source[source.index('struct LevelShape {'):source.index('// Names')]
fixture+=source[source.index('constexpr uint32_t FourCC('):source.index('std::vector<uint8_t> DdsHeader(')]
fixture+='''
int main(int argc,char** argv) {
 assert(argc>=2);unsigned count=0;
 auto check=[&](const fs::path& path) {
   Image img;assert(ReadDds(path,img));assert(img.format==DXGI_FORMAT_B8G8R8A8_UNORM);
   assert(img.levels.size()==FullChain(img.width,img.height));++count;
 };
 for(const auto& entry:fs::directory_iterator(argv[1]))if(entry.path().extension()==".dds")check(entry.path());
 for(int i=2;i<argc;++i)check(argv[i]);
 assert(count>2500);std::printf("PASS production DDS reader: %u full mip chains\\n",count);
}
'''
folder=root/'generated/private/hd_textures';cpp=folder/'reader_test.cpp';exe=folder/'reader_test.exe'
cpp.write_text(fixture,encoding='utf-8')
subprocess.run([sys.argv[1],'-std=c++20','-O2',str(cpp),'-o',str(exe)],check=True)
menu_files=[]
if len(sys.argv)>3:
    menus=Path(sys.argv[3]).resolve()
    records=json.loads((root/'generated/private/hd_menu_restored/manifest.json').read_text())['textures']
    for record in records:
        path=menus/record['file']
        assert path.parent==menus and hashlib.sha256(path.read_bytes()).hexdigest()==record['dds_sha256']
        menu_files.append(str(path))
subprocess.run([str(exe),str(pack),*menu_files],check=True)
print('PASS every audited texture accounted for; output hashes, dimensions and complete mip payloads')
if mixed or manifest.get('method')=='Source-preserving 4x enhancement with selected generated material detail':
    print(f'Validated {compared} material-mask/HUD entries')
    if mixed:print(f'Actual reviewed restorations: {restored}; remaining fallback: {len(manifest["files"])-restored}')
elif manifest.get('method'):
    print(f'Compared {compared} original alpha maps')
elif manifest.get('filter','').startswith('independent RGB'):
    print(f'Compared {compared} preserved native mip RGB/masks')
else:
    print(f'Compared {compared} retained 2x/mip chains byte-for-byte')
