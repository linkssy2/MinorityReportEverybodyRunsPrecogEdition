"""Reproducible local Real-ESRGAN pack; native pixels in, original alpha retained."""
from pathlib import Path
import hashlib
import json
import struct
import subprocess
import time
from PIL import Image

ROOT=Path(__file__).resolve().parents[1]
WORK=ROOT/'generated/private/realesrgan'
BASE=ROOT/'out/build/armed-reload/textures/replacement/precog-hd-4x'
OUT=ROOT/'out/texture-packs/realesrgan-4x'
TOOL=ROOT/'tools/external/realesrgan/runtime'

def sha(path):return hashlib.sha256(path.read_bytes()).hexdigest()

def native_pixels(data):
    if len(data)<128:raise ValueError('Short DDS')
    header=struct.unpack('<32I',data[:128]);w,h=header[4],header[3]
    if header[0]!=0x20534444 or header[22:27]!=(32,0xff0000,0xff00,0xff,0xff000000) or w%4 or h%4:
        raise ValueError('Expected original-containing BGRA 4x DDS')
    offset=128+w*h*4+(w//2)*(h//2)*4
    size=(w//4)*(h//4)*4
    if len(data)<offset+size:raise ValueError('Missing native mip')
    return w//4,h//4,data[offset:offset+size]

def main():
    start=time.time();WORK.mkdir(parents=True,exist_ok=True);OUT.mkdir(parents=True,exist_ok=True)
    inputs=WORK/'inputs';outputs=WORK/'outputs'
    inputs.mkdir(exist_ok=True);outputs.mkdir(exist_ok=True)
    manifest=json.loads((BASE/'manifest.json').read_text())
    identity={str(p.relative_to(ROOT)):sha(p) for p in [TOOL/'realesrgan-ncnn-vulkan.exe',TOOL/'models/realesrgan-x4plus.param',TOOL/'models/realesrgan-x4plus.bin',ROOT/'generated/private/hd_textures/restore.exe']}
    settings=dict(model='realesrgan-x4plus',scale=4,gpu=0,tile=256,threads='2:2:2',face_enhancement=False,alpha='original filtered 4x alpha; not neural generated',identity=identity,baseline_manifest_sha256=sha(BASE/'manifest.json'))
    receipt=WORK/'run-settings.json'
    if receipt.exists() and json.loads(receipt.read_text())!=settings:raise ValueError('Existing run has different model/source settings')
    receipt.write_text(json.dumps(settings,indent=2)+'\n',encoding='utf-8')
    for i,row in enumerate(manifest['files']):
        path=BASE/row['file'];assert sha(path)==row['sha256'],path
        w,h,pixels=native_pixels(path.read_bytes())
        assert (w,h)==(row['original']['width'],row['original']['height'])
        destination=inputs/(row['file']+'.png')
        if not destination.exists():Image.frombytes('RGBA',(w,h),pixels,'raw','BGRA').convert('RGB').save(destination)
        if i%250==0:print(f'Exported {i+1}/{len(manifest["files"])} verified native textures',flush=True)
    assert len(list(inputs.glob('*.png')))==len(manifest['files'])
    print('Running full Real-ESRGAN batch; detailed GPU log: analysis/hd-textures/realesrgan-inference.log',flush=True)
    with (ROOT/'analysis/hd-textures/realesrgan-inference.log').open('wb') as log:
        subprocess.run([str(TOOL/'realesrgan-ncnn-vulkan.exe'),'-i',str(inputs),'-o',str(outputs),'-m',str(TOOL/'models'),'-n',settings['model'],'-s','4','-g','0','-t','256','-j','2:2:2','-f','png','-v'],stdout=log,stderr=subprocess.STDOUT,check=True)
    records=[]
    for i,row in enumerate(manifest['files']):
        path=BASE/row['file'];w=row['original']['width']*4;h=row['original']['height']*4
        # The tool retains the input stem, including .dds.
        image=outputs/(row['file']+'.png')
        with Image.open(image) as pic:
            assert pic.size==(w,h),(image,pic.size)
            pixels=pic.convert('RGBA').tobytes('raw','BGRA')
        raw=WORK/'pack.bgra';raw.write_bytes(pixels);dest=OUT/row['file']
        subprocess.run([str(ROOT/'generated/private/hd_textures/restore.exe'),str(path),str(raw),str(dest)],check=True,stdout=subprocess.DEVNULL)
        data=dest.read_bytes();base=path.read_bytes();header=struct.unpack('<32I',data[:128]);levels=max(w,h).bit_length()
        assert header[7]==levels and len(data)==128+sum(max(1,w>>n)*max(1,h>>n)*4 for n in range(levels))
        assert data[131:128+w*h*4:4]==base[131:128+w*h*4:4],row['file']
        rgb=Image.frombytes('RGBA',(w,h),data[128:128+w*h*4],'raw','BGRA').convert('RGB')
        extrema=rgb.getextrema()
        original_extrema=Image.frombytes('RGBA',(w,h),base[128:128+w*h*4],'raw','BGRA').convert('RGB').getextrema()
        assert max(high-low for low,high in extrema)>0 or max(high-low for low,high in original_extrema)==0,'Unexpected blank output'
        records.append(dict(row,sha256=hashlib.sha256(data).hexdigest(),bytes=len(data),method=settings['model'],source_baseline_sha256=row['sha256'],neural_png_sha256=sha(image)))
        if i%250==0:print(f'Packaged and checked {i+1}/{len(manifest["files"])} textures',flush=True)
    assert {r['file'] for r in records}=={r['file'] for r in manifest['files']}
    result=dict(manifest,files=records,method='Real-ESRGAN local neural super-resolution',settings=settings,elapsed_seconds=time.time()-start)
    result['summary']=dict(manifest['summary'],bytes=sum(r['bytes'] for r in records))
    result['sources']={p:sha(ROOT/p) for p in ['tools/prepare_realesrgan_pack.py','tools/prepare_restored_texture.cpp','tools/prepare_hd_textures.cpp','src/common/hd_menu_filter.h']}
    (OUT/'manifest.json').write_text(json.dumps(result,indent=2)+'\n',encoding='utf-8')
    (ROOT/'analysis/hd-textures/realesrgan-manifest.json').write_text(json.dumps(result,indent=2)+'\n',encoding='utf-8')
    print('PASS complete pack:',json.dumps(result['summary']),flush=True)

if __name__=='__main__':main()
