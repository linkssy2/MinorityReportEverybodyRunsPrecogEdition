"""Inventory original disc textures, including every private KAPF archive."""
from pathlib import Path
from collections import Counter
import gzip
import hashlib
import json
import struct

ROOT = Path(__file__).resolve().parents[1]


def u32(data, offset):
    if offset < 0 or offset+4 > len(data):
        raise ValueError('Truncated field')
    return struct.unpack_from('<I', data, offset)[0]


def package(data):
    data = gzip.decompress(data)
    if data[:4] != b'KAPF' or len(data) < 32:
        raise ValueError('Not a KAPF package')
    at = 32
    entries = []
    count = u32(data, 28)
    if count > len(data)//8:
        raise ValueError('Invalid package count')
    for _ in range(count):
        length = u32(data, at); at += 4
        if not 0 < length <= 4096 or at+length+4 > len(data):
            raise ValueError('Invalid package name')
        name = data[at:at+length].rstrip(b'\0').decode('ascii'); at += length
        size = u32(data, at); at += 4
        entries.append((name, size))
    for name, size in entries:
        if at+size > len(data):
            raise ValueError('Truncated package payload')
        yield name, data[at:at+size]
        at = (at+size+3)&~3
    if at != len(data):
        raise ValueError('Unexpected package tail')


def describe(data):
    if data[:4] == b'XPR0':
        total, header = u32(data, 4), u32(data, 8)
        if not 32 <= header <= total == len(data):
            raise ValueError('Invalid XPR bounds')
        word = u32(data, 24)
        return dict(container='XPR', width=1<<((word>>20)&15), height=1<<((word>>24)&15),
                    format=(word>>8)&255, levels=(word>>16)&15, depth=1<<(word>>28),
                    cube=bool(word&4), header_bytes=header, common=u32(data,12),
                    data_offset=u32(data,16), size_word=u32(data,28))
    if data[:4] == b'DDS ':
        if len(data)<128 or u32(data,4)!=124 or u32(data,76)!=32:
            raise ValueError('Invalid DDS header')
        return dict(container='DDS', width=u32(data,16), height=u32(data,12),
                    fourcc=data[84:88].decode('ascii',errors='replace'), bits=u32(data,88),
                    levels=max(1,u32(data,28)), caps2=u32(data,112))
    raise ValueError('Unknown texture container')


def audit():
    manifest = json.loads((ROOT/'analysis/disc_manifest.json').read_text())
    rows, archives, errors = [], [], []
    def add(source, name, data):
        row = dict(source=source, name=name, bytes=len(data), sha256=hashlib.sha256(data).hexdigest())
        try:
            row.update(describe(data))
        except (ValueError, struct.error) as error:
            row['error']=str(error); errors.append(row)
        rows.append(row)
    for entry in manifest['files']:
        path=ROOT/'assets'/entry['path']
        data=path.read_bytes()
        if len(data)!=entry['size'] or hashlib.sha256(data).hexdigest()!=entry['sha256']:
            raise ValueError('Original disc mismatch: '+entry['path'])
        suffix=path.suffix.lower()
        if suffix=='.gz':
            count=0
            for name, payload in package(data):
                if Path(name).suffix.lower() in ('.xpr','.dds'):
                    add(entry['path'],name,payload);count+=1
            archives.append(dict(path=entry['path'],textures=count,sha256=entry['sha256']))
        elif suffix in ('.xpr','.dds'):
            add(entry['path'],path.name,data)
    unique={row['sha256']:row for row in rows}
    summary=dict(verified_disc_files=len(manifest['files']),archives=len(archives),
                 texture_occurrences=len(rows),unique_containers=len(unique),errors=len(errors),
                 formats=dict(Counter(str(r.get('format',r.get('fourcc','unknown'))) for r in unique.values())),
                 sizes=dict(Counter(f"{r.get('width')}x{r.get('height')}" for r in unique.values())))
    out=ROOT/'analysis/hd-textures';out.mkdir(parents=True,exist_ok=True)
    (out/'inventory.json').write_text(json.dumps(dict(summary=summary,archives=archives,textures=rows,errors=errors),indent=2)+'\n',encoding='utf-8')
    print(json.dumps(summary,indent=2))
    if errors: raise ValueError('Texture audit has errors; see inventory.json')


if __name__=='__main__':
    audit()
