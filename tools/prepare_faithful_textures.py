"""4x source-preserving detail enhancement; generated images supply texture, never layout."""
from pathlib import Path
import hashlib
import json
import re
import shutil
import struct
import subprocess
import sys
import numpy as np
from PIL import Image, ImageFilter

ROOT=Path(__file__).resolve().parents[1]
BASE=ROOT/'out/build/armed-reload/textures/replacement/precog-hd-4x'
OUT=ROOT/'out/texture-packs/precog-faithful-4x'
WORK=ROOT/'generated/private/faithful_textures'
DONORS={
    '98a6f84feb46399d':('98a6f84feb46399d-wall-approved.png',None),
    '463dc4e22ffbd125':('463dc4e22ffbd125-head-candidate.png',None),
    'f590c53b61a888df':('f590c53b61a888df-uniform-candidate.png',None),
    '9caa5a02c24daa89':('9caa5a02c24daa89-nicki-color-corrected.png',[(0,.32,.65,.76),(0,.77,.47,1),(.83,.24,1,1)]),
    'c73f84af52c56dc6':('c73f84af52c56dc6-robot-color-corrected.png',None),
}

def sha(path):return hashlib.sha256(path.read_bytes()).hexdigest()

def soft_asset(width,height,names):
    return min(width,height)<=32 or any(re.search(r'(^p_|smoke|flare|spark|glow|particle|lightning|explos|^fire|flame|reticle|crosshair|font|eurosti|^ui_|shadow|^blood|^beam)',name,re.I) for name in names)

def material_source(data):
    if len(data)<128:raise ValueError('Truncated DDS')
    header=struct.unpack('<32I',data[:128]);w,h=header[4],header[3]
    if header[0]!=0x20534444 or header[22:27]!=(32,0xff0000,0xff00,0xff,0xff000000) or not w or not h or w%4 or h%4 or max(w,h)>16384:
        raise ValueError('Expected original-containing 4x BGRA DDS')
    offset=128+w*h*4+(w//2)*(h//2)*4
    if len(data)<offset+(w//4)*(h//4)*4:raise ValueError('Missing native mip')
    # Alpha is a separate mask, not permission to erase the original color channels.
    native=Image.frombytes('RGBA',(w//4,h//4),data[offset:offset+(w//4)*(h//4)*4],'raw','BGRA')
    rgb=native.convert('RGB').resize((w,h),Image.Resampling.LANCZOS)
    rgba=np.asarray(rgb.convert('RGBA')).copy()
    rgba[:,:,3]=np.frombuffer(data[131:128+w*h*4:4],dtype=np.uint8).reshape(h,w)
    return rgba

def blur(rgb,radius):
    return np.asarray(Image.fromarray(np.uint8(np.clip(rgb,0,255))).filter(ImageFilter.GaussianBlur(radius)),dtype=np.float32)

def enhance(rgba,donor=None,boxes=None):
    """Keep alpha and each original-texel cell's mean; bound any new subpixel contrast."""
    h,w,_=rgba.shape
    if h%4 or w%4:raise ValueError('Expected 4x dimensions')
    base=rgba[:,:,:3].astype(np.float32)
    delta=(base-blur(base,1.4))*1.5
    if donor is not None:
        candidate=np.asarray(donor.convert('RGB').resize((w,h),Image.Resampling.LANCZOS),dtype=np.float32)
        # A missing/redesigned region cannot replace source pixels or donate texture there.
        difference=np.mean(np.abs(blur(candidate,4)-blur(base,4)),axis=2)
        confidence=np.clip((24-difference)/16,0,1)
        if boxes is not None:
            regions=np.zeros((h,w),dtype=np.float32)
            for x,y,r,b in boxes:regions[int(y*h):int(b*h),int(x*w):int(r*w)]=1
            confidence*=regions
        grain=np.mean(candidate-blur(candidate,1.2),axis=2)
        delta+=np.clip(grain,-12,12)[:,:,None]*confidence[:,:,None]*.75
    active=((base.min(axis=2)>20)&(base.max(axis=2)<235))[:,:,None]
    delta=np.clip(delta,-16,16)*active
    blocks=delta.reshape(h//4,4,w//4,4,3)
    masks=active.reshape(h//4,4,w//4,4,1)
    count=np.maximum(1,masks.sum(axis=(1,3),keepdims=True))
    blocks-=blocks.sum(axis=(1,3),keepdims=True)/count*masks
    peak=np.max(np.abs(blocks),axis=(1,3,4),keepdims=True)
    blocks*=np.minimum(1,16/np.maximum(peak,1))
    result=rgba.copy();result[:,:,:3]=np.rint(base+delta).astype(np.uint8)
    means=(result[:,:,:3].astype(np.float32)-base).reshape(h//4,4,w//4,4,3).mean(axis=(1,3))
    assert np.max(np.abs(means))<=.5, 'Original texel-cell brightness changed'
    assert np.max(np.abs(result[:,:,:3].astype(np.int16)-rgba[:,:,:3].astype(np.int16)))<=16
    assert np.array_equal(result[:,:,3],rgba[:,:,3])
    return result

def main():
    preview=sys.argv[1:]==['--preview']
    if sys.argv[1:] not in ([],['--preview']):raise ValueError('Expected --preview or no arguments')
    WORK.mkdir(parents=True,exist_ok=True)
    output=WORK/'preview' if preview else OUT
    output.mkdir(parents=True,exist_ok=True)
    manifest=json.loads((BASE/'manifest.json').read_text())
    coverage=json.loads((ROOT/'analysis/hd-textures/restoration-coverage.json').read_text())
    names={r['key']:[o['name'] for o in r['origins']] for r in coverage['pack_entries']}
    installed=ROOT/'out/build/windows/textures/replacement/precog-hd'
    hud=json.loads((ROOT/'analysis/hd-textures/hud-install.json').read_text())['installed']
    hud_hashes={Path(name.replace('\\','/')).name:digest for name,digest in hud.items() if name.endswith('.dds')}
    records=[]
    for n,row in enumerate(manifest['files']):
        name=row['file'];key=name.split('_')[1]
        if preview and key not in DONORS:continue
        source=BASE/name
        assert sha(source)==row['sha256'],source
        if name in hud_hashes:
            assert sha(installed/name)==hud_hashes[name]
            shutil.copy2(installed/name,output/name)
            method='reviewed HUD restoration'
            extra={}
        else:
            data=source.read_bytes();header=struct.unpack('<32I',data[:128]);w,h=header[4],header[3]
            assert header[22:27]==(32,0xff0000,0xff00,0xff,0xff000000)
            rgba=material_source(data)
            donor=None;boxes=None;extra={}
            if key in DONORS:
                filename,boxes=DONORS[key];path=ROOT/'art/hd-restoration'/filename
                with Image.open(path) as image:donor=image.convert('RGB')
                extra={'detail_donor':str(path.relative_to(ROOT)),'detail_donor_sha256':sha(path),'detail_regions':boxes}
            soft=soft_asset(w//4,h//4,names[key])
            result=rgba if soft else enhance(rgba,donor,boxes)
            raw=WORK/'pack.bgra';raw.write_bytes(Image.fromarray(result).tobytes('raw','BGRA'))
            subprocess.run([str(ROOT/'generated/private/hd_textures/restore.exe'),str(source),str(raw),str(output/name),'--material'],check=True,stdout=subprocess.DEVNULL)
            packed=(output/name).read_bytes()
            assert packed[131:128+w*h*4:4]==data[131:128+w*h*4:4]
            assert len(packed)==128+sum(max(1,w>>i)*max(1,h>>i)*4 for i in range(max(w,h).bit_length()))
            method='source-preserving upscale (soft effect/UI)' if soft else 'source-preserving detail transfer' if donor else 'source-preserving edge enhancement'
            if preview:
                Image.fromarray(result).convert('RGB').save(output/(key+'.png'))
                # Comparison only; full-size packed texture is unchanged.
                sample=Image.new('RGB',(1024,512));sample.paste(Image.fromarray(rgba).convert('RGB').resize((512,512)),(0,0));sample.paste(Image.fromarray(result).convert('RGB').resize((512,512)),(512,0));sample.save(output/(key+'-comparison.png'))
        records.append(dict(row,sha256=sha(output/name),bytes=(output/name).stat().st_size,method=method,source_baseline_sha256=row['sha256'],**extra))
        print(f'{n+1}/{len(manifest["files"])} {name}: {method}',flush=True)
    if not preview:assert len(records)==len(manifest['files'])==2599
    result=dict(manifest,files=records,method='Source-preserving 4x enhancement with selected generated material detail',complete=not preview,
                filter='independent color/mask; bounded detail; soft effects/UI unsharpened',
                constraints={'original_alpha':True,'max_rgb_change':16,'max_native_cell_mean_change':.5,'hud_exceptions':list(hud_hashes)},
                generator_sha256=sha(Path(__file__)),baseline_manifest_sha256=sha(BASE/'manifest.json'))
    result['summary']=dict(manifest['summary'],bytes=sum(x['bytes'] for x in records))
    (output/'manifest.json').write_text(json.dumps(result,indent=2)+'\n',encoding='utf-8')
    print(f'PASS {len(records)} textures packaged; alpha, bounded detail, texel-cell means and complete mip payloads verified',flush=True)

if __name__=='__main__':main()
