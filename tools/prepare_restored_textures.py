"""Stage explicitly reviewed artwork, retaining full RGB and the selected alpha source."""
from pathlib import Path
import hashlib
import json
import struct
import subprocess
import numpy as np
from PIL import Image

root=Path(__file__).resolve().parents[1]
ffmpeg='C:/Games/Steam/steamapps/common/ShareX/ShareX/ffmpeg.exe'

def sha(path):return hashlib.sha256(path.read_bytes()).hexdigest()

def reviewed_art(asset):
    if asset.get('import_approved') is not True:return None
    art=(root/asset['art']).resolve()
    if not art.is_relative_to(root.resolve()):raise ValueError('Artwork must be inside the project')
    if asset.get('reviewed_art_sha256')!=sha(art):raise ValueError(f'Artwork changed since review: {art}')
    return art

def material_pixels(picture,w,h,atlas_layout=None):
    # Material alpha is a separate mask: never let premultiplication discard the artwork's RGB.
    picture=picture.convert('RGB')
    if atlas_layout is None:
        result=picture.resize((w,h),Image.Resampling.LANCZOS)
    else:
        cw,ch=atlas_layout['canvas']
        if not all(type(v) is int and v>0 for v in (cw,ch)) or w%cw or h%ch:
            raise ValueError('Atlas canvas must divide output dimensions')
        result=Image.new('RGB',(w,h));occupied=[]
        if not atlas_layout['regions']:raise ValueError('Atlas has no regions')
        for region in atlas_layout['regions']:
            source=region['source'];target=region['target']
            for rect,bounds in ((source,picture.size),(target,(cw,ch))):
                if len(rect)!=4 or not all(type(v) is int for v in rect):raise ValueError('Invalid atlas rectangle')
                l,t,r,b=rect
                if not (0<=l<r<=bounds[0] and 0<=t<b<=bounds[1]):raise ValueError('Atlas rectangle outside image')
            l,t,r,b=target
            if any(l<ar and r>al and t<ab and b>at for al,at,ar,ab in occupied):
                raise ValueError('Atlas destination regions overlap')
            occupied.append(target)
            box=(l*w//cw,t*h//ch,r*w//cw,b*h//ch)
            result.paste(picture.crop(source).resize((box[2]-box[0],box[3]-box[1]),Image.Resampling.LANCZOS),box)
    return result.convert('RGBA').tobytes('raw','BGRA')

def resize_cutout(art,raw,resize):
    # Cutout RGB outside alpha can contain arbitrary editor colors; filter premultiplied coverage.
    filters='format=gbrapf32le,premultiply=inplace=1,'+resize+',unpremultiply=inplace=1,format=bgra'
    subprocess.run([ffmpeg,'-v','error','-y','-i',str(art),'-vf',filters,
                    '-frames:v','1','-f','rawvideo','-pix_fmt','bgra',str(raw)],check=True)


def hud_fit_filter(size,bounds,target,w,h,preserve_halo=False):
    x,y,r,b=bounds;tx,ty,tr,tb=target
    if not preserve_halo:
        return f'crop={r-x}:{b-y}:{x}:{y},scale={tr-tx}:{tb-ty}:flags=lanczos,pad={w}:{h}:{tx}:{ty}:color=black@0'
    # Align the opaque bounds without discarding softer authored pixels outside them.
    sw,sh=size
    rw=max(1,round(sw*(tr-tx)/(r-x)));rh=max(1,round(sh*(tb-ty)/(b-y)))
    ox=round(tx-x*rw/sw);oy=round(ty-y*rh/sh)
    px=max(0,ox);py=max(0,oy);cx=max(0,-ox);cy=max(0,-oy)
    pw=max(rw+px,w+cx);ph=max(rh+py,h+cy)
    return f'scale={rw}:{rh}:flags=lanczos,pad={pw}:{ph}:{px}:{py}:color=black@0,crop={w}:{h}:{cx}:{cy}'

def verify_material_mips(data,pixels,source,w,h):
    expected=np.frombuffer(pixels,dtype=np.uint8).reshape(h,w,4).copy()
    expected[:,:,3]=np.frombuffer(source[131:128+w*h*4:4],dtype=np.uint8).reshape(h,w)
    offset=128
    while True:
        size=expected.size
        if data[offset:offset+size]!=expected.tobytes():
            raise ValueError(f'Full artwork/mask did not survive in {expected.shape[1]}x{expected.shape[0]} mip')
        offset+=size
        mh,mw,_=expected.shape
        if mw==1 and mh==1:break
        ys=np.minimum(np.arange(max(1,mh//2))*2,mh-1)
        xs=np.minimum(np.arange(max(1,mw//2))*2,mw-1)
        total=np.zeros((len(ys),len(xs),4),dtype=np.uint16)
        for dy in (0,1):
            for dx in (0,1):total+=expected[np.minimum(ys+dy,mh-1)[:,None],np.minimum(xs+dx,mw-1)]
        expected=((total+2)//4).astype(np.uint8)
    if offset!=len(data):raise ValueError('Unexpected DDS mip payload length')

def stage_asset(asset,art,original,row,out,packer):
    assert sha(original)==row['sha256']
    raw=out/(asset['key']+'.bgra');dds=out/row['file']
    source=original.read_bytes()
    header=struct.unpack('<32I',source[:128]);h,w=header[3:5]
    assert header[0]==0x20534444 and 0<w<=16384 and 0<h<=16384
    assert header[22:27]==(32,0xff0000,0xff00,0xff,0xff000000)
    assert len(source)>=128+w*h*4,'Truncated original DDS'
    art_alpha=asset.get('alpha')=='artwork'
    preserve_halo=asset.get('preserve_hud_halo',False)
    assert not preserve_halo or (art_alpha and asset.get('fit_hud_bounds')),'HUD halo preservation requires artwork alpha and fitting'
    target=None
    if art_alpha:
        assert not asset.get('atlas_layout'),'Atlas layout uses original independent alpha'
        assert asset.get('kind')=='hud','Artwork alpha is restricted to standalone HUD assets'
        resize=f'scale={w}:{h}:flags=lanczos'
        if asset.get('fit_hud_bounds'):
            with Image.open(art) as picture:
                art_size=picture.size
                bounds=picture.convert('RGBA').getchannel('A').point(lambda a:255 if a>127 else 0).getbbox()
            target=Image.frombytes('RGBA',(w,h),source[128:128+w*h*4],'raw','BGRA').getchannel('A').point(lambda a:255 if a>127 else 0).getbbox()
            assert bounds and target
            resize=hud_fit_filter(art_size,bounds,target,w,h,preserve_halo)
        resize_cutout(art,raw,resize)
        pixels=raw.read_bytes();alphas=pixels[3::4]
        assert min(alphas)==0 and max(alphas)==255,'HUD requires a transparent cutout'
        assert 0.005<sum(a>127 for a in alphas)/len(alphas)<0.8,'Unexpected HUD coverage'
    else:
        assert not asset.get('fit_hud_bounds'),'HUD fitting requires artwork alpha'
        with Image.open(art) as picture:pixels=material_pixels(picture,w,h,asset.get('atlas_layout'))
        raw.write_bytes(pixels)
    subprocess.run([str(packer),str(original),str(raw),str(dds),
                    '--art-alpha' if art_alpha else '--material'],check=True)
    data=dds.read_bytes();header=struct.unpack('<32I',data[:128]);levels=max(w,h).bit_length()
    assert header[3:5]==(h,w) and header[7]==levels
    assert header[2]&0x20000 and header[27]&0x401008==0x401008,'DDS must advertise its mip chain'
    assert len(data)==128+sum(max(1,w>>n)*max(1,h>>n)*4 for n in range(levels))
    expected_alpha=pixels[3::4] if art_alpha else source[131:128+w*h*4:4]
    assert data[131:128+w*h*4:4]==expected_alpha,'Selected alpha changed'
    if not art_alpha:verify_material_mips(data,pixels,source,w,h)
    if target:
        actual=Image.frombytes('L',(w,h),expected_alpha).point(lambda a:255 if a>127 else 0).getbbox()
        assert actual and all(abs(a-b)<=1 for a,b in zip(actual,target)),'HUD attachment bounds changed'
    assert data[128:128+w*h*4]!=source[128:128+w*h*4],'Artwork was not integrated'
    assert sha(art)==asset['reviewed_art_sha256'],'Artwork changed during import'
    return dict(key=asset['key'],file=row['file'],art_sha256=sha(art),dds_sha256=sha(dds),
                        baseline_sha256=row['sha256'],width=w,height=h,mips=levels,alpha='artwork' if art_alpha else 'original',
                        full_artwork_rgb=not art_alpha,atlas_layout=asset.get('atlas_layout'),
                        preserve_hud_halo=preserve_halo,
                        reviewed_art_sha256=asset['reviewed_art_sha256'],status='staged; not live verified')

def restore_menus(out,compiler):
    catalog=json.loads((root/'art/hd-restoration/catalog.json').read_text())
    approved=[(a,reviewed_art(a)) for a in catalog['textures'] if a.get('menu_asset')]
    approved=[(a,p) for a,p in approved if p is not None]
    if not approved:return
    private=root/'generated/private/hd_menu_restored';private.mkdir(parents=True,exist_ok=True)
    packer=private/'restore.exe'
    subprocess.run([compiler,'-std=c++20','-O2',str(root/'tools/prepare_restored_texture.cpp'),'-o',str(packer)],check=True)
    records=[]
    for asset,art in approved:
        matches=list(out.glob('*_'+asset['key']+'_*.dds'))
        assert len(matches)==1,'Menu artwork must match exactly one generated original'
        original=matches[0]
        row=dict(file=original.name,sha256=sha(original))
        record=stage_asset(asset,art,original,row,private,packer)
        # The baseline is generated first on every build; artwork must survive rebuilds too.
        (out/original.name).write_bytes((private/original.name).read_bytes())
        records.append(record)
    (private/'manifest.json').write_text(json.dumps(dict(textures=records,complete=False),indent=2)+'\n',encoding='utf-8')

def main():
    catalog=json.loads((root/'art/hd-restoration/catalog.json').read_text())
    approved=[(asset,reviewed_art(asset)) for asset in catalog['textures']]
    approved=[(asset,art) for asset,art in approved if art is not None and not asset.get('menu_asset')]
    if not approved:raise ValueError('No hash-bound, explicitly approved artwork to import')
    assert len({asset['key'] for asset,_ in approved})==len(approved),'Duplicate approved texture key'
    baseline=root/'out/build/armed-reload/textures/replacement/precog-hd-4x'
    base_manifest=json.loads((baseline/'manifest.json').read_text())
    rows={r['file'].split('_')[1]:r for r in base_manifest['files']}
    out=root/'generated/private/hd_restored';out.mkdir(parents=True,exist_ok=True)
    records=[]
    for asset,art in approved:
        row=rows[asset['key']]
        records.append(stage_asset(asset,art,baseline/row['file'],row,out,root/'generated/private/hd_textures/restore.exe'))
    (out/'manifest.json').write_text(json.dumps(dict(complete=False,method='Full reviewed artwork replacement; original material alpha retained',
                                                    textures=records,skipped_unreviewed=len(catalog['textures'])-len(approved)),indent=2)+'\n',encoding='utf-8')
    print(f'PASS {len(records)} reviewed assets staged; complete artwork survives all material mips; original masks/HUD bounds preserved')

if __name__=='__main__':main()
