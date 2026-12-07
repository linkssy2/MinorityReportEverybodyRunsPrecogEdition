"""Build the private HD pack from verified disc assets; never modify originals."""
from pathlib import Path
import hashlib
import json
import re
import subprocess
import sys
from audit_hd_textures import ROOT, package, describe

def sha(data): return hashlib.sha256(data).hexdigest()

def build(compiler, output):
    output=Path(output).resolve();output.mkdir(parents=True,exist_ok=True)
    private=ROOT/'generated/private/hd_textures';private.mkdir(parents=True,exist_ok=True)
    inventory=json.loads((ROOT/'analysis/hd-textures/inventory.json').read_text())
    assert not inventory['errors']
    # Use exactly the runtime hash/swizzle implementation, as the HD menu builder does.
    shader=(ROOT/'sdk/runtime/gpu/shaders.cpp').read_text();texture=(ROOT/'sdk/runtime/gpu/texture.cpp').read_text()
    generated='#include <cstdint>\n#include <cstring>\n#include <bit>\nuint32_t Log2(uint32_t x){return std::bit_width(x)-1;}\n'
    generated+=shader[shader.index('uint64_t Hash('):shader.index('\nnamespace {',shader.index('uint64_t Hash('))]
    generated+=texture[texture.index('void SwizzleMasks('):texture.index('uint8_t Expand5(',texture.index('void SwizzleMasks('))]
    (ROOT/'generated/private/menu_hash.h').write_text(generated,encoding='utf-8')
    exe=private/'prepare.exe'
    subprocess.run([compiler,'-std=c++20','-O2',str(ROOT/'tools/prepare_hd_textures.cpp'),'-o',str(exe)],check=True)
    test=private/'test.exe'
    subprocess.run([compiler,'-std=c++20','-O2',str(ROOT/'tests/hd_texture_pack_test.cpp'),'-o',str(test)],check=True)
    subprocess.run([str(test)],check=True)
    original=json.loads((ROOT/'analysis/disc_manifest.json').read_text())
    containers={}
    for entry in original['files']:
        path=ROOT/'assets'/entry['path'];data=path.read_bytes()
        if len(data)!=entry['size'] or sha(data)!=entry['sha256']:raise ValueError('Disc mismatch: '+entry['path'])
        files=package(data) if path.suffix.lower()=='.gz' else [(path.name,data)]
        for name,payload in files:
            if Path(name).suffix.lower() not in ('.dds','.xpr'):continue
            digest=sha(payload)
            if digest not in containers:
                p=private/(digest+Path(name).suffix.lower());p.write_bytes(payload)
                containers[digest]=dict(path=p,metadata=describe(payload),origins=[])
            containers[digest]['origins'].append(dict(source=entry['path'],name=name))
    assert len(containers)==inventory['summary']['unique_containers']
    menu_keys={p.stem.split('_')[1] for p in (output.parent/'menus').glob('*.dds')}
    if len(menu_keys)!=15:raise ValueError('Build the existing HD menus first (15 assets expected)')
    # Containers with the same native level-zero key use the richest authored mip chain.
    records={};coverage=[]
    for index,(digest,item) in enumerate(sorted(containers.items(),key=lambda pair:pair[1]['metadata']['levels'],reverse=True)):
        result=subprocess.run([str(exe),str(item['path']),str(private/'converted')],capture_output=True,text=True,check=True)
        name=result.stdout.strip();assert re.fullmatch(r'\d+x\d+_[0-9a-f]{16}_\d+\.dds',name),name
        key=name.split('_')[1];source=private/'converted'/name
        category='existing HD Menus' if key in menu_keys else 'HD Texture Pack'
        coverage.append(dict(container_sha256=digest,key=key,category=category,origins=item['origins']))
        if key not in menu_keys and key not in records:
            data=source.read_bytes();destination=output/name
            if destination.exists() and sha(destination.read_bytes())!=sha(data):
                raise ValueError('Existing pack differs; use a fresh output folder: '+str(destination))
            if not destination.exists():destination.write_bytes(data)
            records[key]=dict(file=name,sha256=sha(data),bytes=len(data),source_sha256=digest,
                              original=item['metadata'],scale=4)
        if index%100==0:print(f'{index+1}/{len(containers)} containers; {len(records)} pack textures',flush=True)
    actual={p.name for p in output.glob('*.dds')}
    assert actual=={r['file'] for r in records.values()},'Stale/untracked pack files'
    manifest=dict(scale=4,filter='independent RGB and alpha cubic; original authored lower mips',
                  inventory_sha256=sha((ROOT/'analysis/hd-textures/inventory.json').read_bytes()),
                  sources={p:sha((ROOT/p).read_bytes()) for p in ['tools/prepare_hd_textures.cpp','tools/prepare_hd_textures.py','src/common/hd_menu_filter.h','tests/hd_texture_pack_test.cpp']},
                  files=list(records.values()),coverage=coverage,
                  summary=dict(containers=len(containers),pack_textures=len(records),menu_keys=len(menu_keys),bytes=sum(r['bytes'] for r in records.values())))
    (output/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n',encoding='utf-8')
    (ROOT/'analysis/hd-textures/pack-manifest.json').write_text(json.dumps(manifest,indent=2)+'\n',encoding='utf-8')
    print(json.dumps(manifest['summary']))

if __name__=='__main__':build(sys.argv[1],sys.argv[2])
