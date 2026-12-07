"""Independent checks for hidden material RGB and every generated character mip."""
from pathlib import Path
import json
import struct
import numpy as np

root=Path(__file__).resolve().parents[1]
pack=root/'out/texture-packs/precog-faithful-4x'
baseline=root/'out/build/armed-reload/textures/replacement/precog-hd-4x'
manifest=json.loads((pack/'manifest.json').read_text())
assert manifest['complete'] and len(manifest['files'])==2599
records=[]
for key in ('c73f84af52c56dc6','9caa5a02c24daa89','463dc4e22ffbd125','f590c53b61a888df'):
    row=next(x for x in manifest['files'] if key in x['file'])
    data=(pack/row['file']).read_bytes();old=(baseline/row['file']).read_bytes()
    header=struct.unpack('<32I',data[:128]);w,h=header[4],header[3]
    image=np.frombuffer(data[128:128+w*h*4],dtype=np.uint8).reshape(h,w,4)
    assert data[131:128+w*h*4:4]==old[131:128+w*h*4:4]
    start=128+w*h*4+(w//2)*(h//2)*4
    native=np.frombuffer(old[start:start+(w//4)*(h//4)*4],dtype=np.uint8).reshape(h//4,w//4,4)
    mask=np.repeat(np.repeat((native[:,:,3]==0)&(native[:,:,:3].max(2)>80),4,0),4,1)
    recovered=float((image[:,:,:3].max(2)[mask]>40).mean()) if mask.any() else 1.
    assert recovered>.95,(key,recovered)
    offset=128+w*h*4;current=image
    for level in range(1,header[7]):
        if current.shape[0]==1:current=np.repeat(current,2,axis=0)
        if current.shape[1]==1:current=np.repeat(current,2,axis=1)
        nh,nw=current.shape[0]//2,current.shape[1]//2
        expected=((current.astype(np.uint32).reshape(nh,2,nw,2,4).sum(axis=(1,3))+2)//4).astype(np.uint8)
        actual=np.frombuffer(data[offset:offset+nw*nh*4],dtype=np.uint8).reshape(nh,nw,4)
        np.testing.assert_array_equal(actual,expected)
        offset+=nw*nh*4;current=actual
    assert offset==len(data)
    records.append({'key':key,'restored_bright_zero_alpha_fraction':recovered,'verified_mips':header[7],'original_alpha_equal':True})
(root/'analysis/hd-textures/material-mip-verification.json').write_text(json.dumps(records,indent=2)+'\n')
print('PASS four character atlases: original alpha, hidden RGB recovery, all independently averaged material mip levels')
