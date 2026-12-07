"""Measure source-layout/color agreement; flag candidates for visual review, not automatic acceptance."""
from pathlib import Path
import json
import numpy as np
from PIL import Image
from prepare_realesrgan_pack import ROOT, WORK, BASE, native_pixels

manifest=json.loads((BASE/'manifest.json').read_text());records=[]
for row in manifest['files']:
    w,h,pixels=native_pixels((BASE/row['file']).read_bytes())
    source=np.array(Image.frombytes('RGBA',(w,h),pixels,'raw','BGRA'),dtype=np.float32)
    with Image.open(WORK/'outputs'/(row['file']+'.png')) as image:
        assert image.size==(w*4,h*4)
        reduced=np.array(image.convert('RGB').resize((w,h),Image.Resampling.BOX),dtype=np.float32)
    mask=source[:,:,3]>16
    if not np.any(mask):
        records.append(dict(file=row['file'],transparent=True));continue
    a=source[:,:,:3][mask];b=reduced[mask]
    error=float(np.mean(np.abs(a-b)))
    mean_change=np.mean(b-a,axis=0)
    centered_a=a-a.mean();centered_b=b-b.mean()
    denominator=float(np.sqrt(np.sum(centered_a**2)*np.sum(centered_b**2)))
    correlation=float(np.sum(centered_a*centered_b)/denominator) if denominator>1e-6 else None
    flag=error>30 or max(abs(float(x)) for x in mean_change)>20 or (correlation is not None and correlation<.90 and float(a.std())>15)
    records.append(dict(file=row['file'],mean_absolute_rgb_error=error,mean_rgb_shift=mean_change.tolist(),correlation=correlation,review=flag))
result=dict(textures=len(records),flagged=sum(r.get('review',False) for r in records),
            note='Low-resolution color/structure agreement is a screening check, not proof of exact semantic or UV fidelity.',textures_by_error=sorted(records,key=lambda r:r.get('mean_absolute_rgb_error',0),reverse=True))
(ROOT/'analysis/hd-textures/realesrgan-quality.json').write_text(json.dumps(result,indent=2)+'\n',encoding='utf-8')
print(json.dumps({k:v for k,v in result.items() if k!='textures_by_error'},indent=2))
print(json.dumps(result['textures_by_error'][:12],indent=2))
