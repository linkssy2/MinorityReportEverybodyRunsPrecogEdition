"""Export original RGB and separate masks; references are not restored artwork."""
from pathlib import Path
from collections import Counter
import hashlib
import json
import re
import struct
from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
BASE = ROOT / 'out/build/armed-reload/textures/replacement/precog-hd-4x'
OUTPUT = ROOT / 'generated/private/hd_restoration_sources'
QUEUE = ROOT / 'analysis/hd-textures/restoration-queue.json'
PRIORITY = ['bead2476d956fd2f', 'aea927961fdc5bd8', '4a86aee9ef20c92d',
            '7efff40ccefa5730', '6e91388f8edebd6f', 'a8b569e95b6c818a',
            '9bfb2a1f3cff6a3b', 'eccc456dc921c01e', '463dc4e22ffbd125',
            'f590c53b61a888df', '9caa5a02c24daa89', 'c73f84af52c56dc6',
            '7844d2bb544d763a', 'b6f7332264f2a2ab']

def sha(data):
    return hashlib.sha256(data).hexdigest()

def native_pixels(data, width, height):
    if len(data) < 128:
        raise ValueError('Truncated DDS')
    header = struct.unpack('<32I', data[:128])
    if header[0] != 0x20534444 or header[3:5] != (height*4, width*4) or header[22:27] != (32,0xff0000,0xff00,0xff,0xff000000):
        raise ValueError('Expected original-containing 4x BGRA DDS')
    offset = 128 + width*height*4*(16+4)
    size = width*height*4
    if len(data) < offset+size:
        raise ValueError('Missing original native mip')
    return Image.frombytes('RGBA',(width,height),data[offset:offset+size],'raw','BGRA')

def export_exact(image, path):
    if path.exists():
        with Image.open(path) as prior:
            if prior.mode != image.mode or prior.size != image.size or prior.tobytes() != image.tobytes():
                raise ValueError('Existing reference changed: '+str(path))
    else:
        image.save(path)
    with Image.open(path) as saved:
        assert saved.mode == image.mode and saved.size == image.size and saved.tobytes() == image.tobytes()
    return sha(path.read_bytes())

def main():
    OUTPUT.mkdir(parents=True, exist_ok=True)
    coverage = json.loads((ROOT/'analysis/hd-textures/restoration-coverage.json').read_text())
    baseline = json.loads((BASE/'manifest.json').read_text())
    files = {row['file']:row for row in baseline['files']}
    previous = json.loads(QUEUE.read_text()) if QUEUE.exists() else {'entries':[]}
    existing = {row['key']:row for row in previous['entries']}
    catalog = json.loads((ROOT/'art/hd-restoration/catalog.json').read_text())
    art = {row['key']:row for row in catalog['textures']}
    log = (ROOT/'analysis/hd-textures/live-loading-20261120/runtime.log').read_text()
    loaded = set(re.findall(r'texture pack: applied ([0-9a-f]{16})',log))
    menu_files = {p.stem.split('_')[1]:p for p in (ROOT/'generated/private/hd_textures/converted').glob('*.dds')}
    sources = []
    for row in coverage['pack_entries']:
        source = BASE/row['file']
        sources.append((row, source, files[row['file']]['sha256'], 'gameplay'))
    for row in coverage['menu_keys']:
        source = menu_files[row['key']]
        width,height = map(int,source.name.split('_')[0].split('x'))
        sources.append((dict(row,native_width=width,native_height=height,file=source.name),source,None,'existing HD menu'))
    assert len(sources)==2614 and len({row['key'] for row,_,_,_ in sources})==2614
    def priority(item):
        row = item[0]; key=row['key']
        if key in PRIORITY:return PRIORITY.index(key)
        if key in loaded and any('L02_' in o['source'] for o in row['origins']):return 30
        if any(o['source'].startswith('hero/') for o in row['origins']):return 40
        return 50 if key in loaded else 100
    records=[]
    for number,(row,source,expected,category) in enumerate(sorted(sources,key=priority),1):
        data=source.read_bytes()
        if expected is not None and sha(data)!=expected:raise ValueError('Baseline changed: '+str(source))
        image=native_pixels(data,row['native_width'],row['native_height'])
        # Material alpha can be zero where RGB is meaningful; never composite references.
        rgb=image.convert('RGB');alpha=image.getchannel('A')
        rgbpath=OUTPUT/(row['key']+'-rgb.png');alphapath=OUTPUT/(row['key']+'-alpha.png')
        record=dict(existing.get(row['key'],{}), key=row['key'], category=category,
                    native_width=image.width,native_height=image.height,origins=row['origins'],
                    original_reference=str(rgbpath.relative_to(ROOT)),original_mask=str(alphapath.relative_to(ROOT)),
                    reference_sha256=export_exact(rgb,rgbpath),mask_sha256=export_exact(alpha,alphapath),
                    source_container=str(source.relative_to(ROOT)),source_container_sha256=sha(data),
                    reference_is_original_not_restored=True,loaded_in_current_test=row['key'] in loaded,
                    priority=priority((row,source,expected,category)))
        record.setdefault('restoration_status','pending actual artwork')
        if row['key'] in art:
            record['catalog_art']=art[row['key']]['art']
            record['catalog_status']=art[row['key']]['status']
            if art[row['key']].get('kind')=='hud':record.setdefault('reviewed_hud_already_installed',True)
        records.append(record)
        if number%250==0:print(f'{number}/2614 original RGB and separate masks verified',flush=True)
    assert len(records)==2614 and sum(r['category']=='gameplay' for r in records)==2599
    document=dict(scope='All 2599 gameplay keys plus 15 existing HD menu keys',complete=False,
                  reference_export_complete=True,source='native authored mip2 of original-containing 4x pack',
                  notes='Export is not restoration. Pending entries require actual reviewed artwork; preserve masks separately.',
                  counts=dict(Counter(r['category'] for r in records)),entries=records)
    QUEUE.write_text(json.dumps(document,indent=2)+'\n',encoding='utf-8')
    print('PASS 2614 original RGB references and separate alpha masks; exact pixels checked; no pack changes')

if __name__=='__main__':main()
