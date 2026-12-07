"""Install only hash-reviewed staged artwork; never replace game binaries or user data."""
from pathlib import Path
import datetime
import hashlib
import json
import os
import re
import shutil
import struct
import subprocess
from PIL import Image
from prepare_restored_textures import material_pixels, verify_material_mips

root=Path(__file__).resolve().parents[1]
METHOD='Mixed reviewed artwork restoration with source-preserving fallback'

def sha(path):return hashlib.sha256(path.read_bytes()).hexdigest()
def read(path):return json.loads(path.read_text(encoding='utf-8'))
def closed():
    subprocess.run(['powershell','-NoProfile','-Command',
                    'if (Get-Process MinorityReport -ErrorAction SilentlyContinue) { exit 2 }'],check=True)

def validate_review(record,asset,project):
    if asset.get('import_approved') is not True:raise ValueError(f'Unapproved artwork: {record["key"]}')
    art=(project/asset['art']).resolve()
    if not art.is_relative_to(project.resolve()):raise ValueError('Artwork leaves project')
    digest=sha(art)
    if not digest==asset.get('reviewed_art_sha256')==record.get('reviewed_art_sha256')==record['art_sha256']:
        raise ValueError(f'Stale artwork review/staging: {record["key"]}')
    if asset.get('kind')!='hud' and (record.get('full_artwork_rgb') is not True or record['alpha']!='original'):
        raise ValueError('Material requires full artwork and original alpha')
    if record['alpha']!=('artwork' if asset.get('alpha')=='artwork' else 'original'):
        raise ValueError('Staged alpha mode does not match reviewed artwork')
    if bool(record.get('preserve_hud_halo'))!=bool(asset.get('preserve_hud_halo')):
        raise ValueError('Staged HUD halo mode does not match reviewed artwork')
    if record.get('atlas_layout')!=asset.get('atlas_layout'):
        raise ValueError('Staged atlas layout does not match reviewed artwork')
    return art

def replace_with_rollback(changes,backup,guard):
    backup.mkdir(parents=True,exist_ok=False)
    prepared=[]
    for i,(source,target) in enumerate(changes):
        prior=backup/f'prior-{i}-{target.name}';pending=backup/f'pending-{i}-{target.name}'
        shutil.copy2(target,prior);shutil.copy2(source,pending)
        if sha(prior)!=sha(target) or sha(pending)!=sha(source):raise ValueError('Backup/staging hash mismatch')
        prepared.append((pending,target,prior))
    guard()
    try:
        for pending,target,_ in prepared:os.replace(pending,target)
        for source,target in changes:
            if sha(source)!=sha(target):raise ValueError('Installed data differs from staged copy')
        guard()
    except BaseException:
        for _,target,prior in prepared:shutil.copy2(prior,target)
        raise
    return prepared

def main():
    closed()
    game=root/'out/build/windows';pack=game/'textures/replacement/precog-hd'
    stage=root/'generated/private/hd_restored'
    baseline=root/'out/build/armed-reload/textures/replacement/precog-hd-4x'
    manifest=read(pack/'manifest.json');staged=read(stage/'manifest.json')
    catalog=read(root/'art/hd-restoration/catalog.json')
    assets={r['key']:r for r in catalog['textures']}
    rows={r['file']:r for r in manifest['files']}
    baseline_rows={r['file']:r for r in read(baseline/'manifest.json')['files']}
    assert len(rows)==len(manifest['files'])==2599
    for name,row in rows.items():
        if not re.fullmatch(r'\d+x\d+_[0-9a-f]{16}_\d+\.dds',name):raise ValueError('Invalid pack filename')
        assert sha(pack/name)==row['sha256'],f'Installed texture differs: {name}'
    assert len({r['key'] for r in staged['textures']})==len(staged['textures'])
    changes=[];installed=[]
    for record in staged['textures']:
        name=record['file'];row=rows[name];asset=assets[record['key']]
        assert name.split('_')[1]==record['key']
        art=validate_review(record,asset,root)
        assert record['baseline_sha256']==baseline_rows[name]['sha256']==sha(baseline/name),'Original baseline differs'
        assert sha(stage/name)==record['dds_sha256'],'Staged DDS changed'
        assert (record['width'],record['height'])==(row['original']['width']*4,row['original']['height']*4)
        data=(stage/name).read_bytes();header=struct.unpack('<32I',data[:128]);w,h=record['width'],record['height']
        assert header[0]==0x20534444 and header[3:5]==(h,w) and header[7]==max(w,h).bit_length()
        assert header[2]&0x20000 and header[27]&0x401008==0x401008,'DDS mip flags missing'
        assert header[22:27]==(32,0xff0000,0xff00,0xff,0xff000000)
        assert len(data)==128+sum(max(1,w>>n)*max(1,h>>n)*4 for n in range(header[7]))
        if asset.get('kind')!='hud':
            with Image.open(art) as picture:pixels=material_pixels(picture,record['width'],record['height'],asset.get('atlas_layout'))
            verify_material_mips(data,pixels,(baseline/name).read_bytes(),record['width'],record['height'])
        if record['dds_sha256']!=row['sha256']:changes.append((stage/name,pack/name))
        row.update(sha256=record['dds_sha256'],bytes=(stage/name).stat().st_size,
                   method='reviewed HUD restoration' if asset.get('kind')=='hud' else 'reviewed artwork restoration',
                   art=asset['art'],art_sha256=record['art_sha256'],reviewed_art_sha256=record['reviewed_art_sha256'],
                   atlas_layout=asset.get('atlas_layout'))
        installed.append(dict(key=record['key'],file=name,sha256=record['dds_sha256'],art_sha256=record['art_sha256']))
    if not installed:raise ValueError('No reviewed staged assets')
    menu_stage=root/'generated/private/hd_menu_restored'
    menu_assets={key:a for key,a in assets.items() if a.get('menu_asset') and a.get('import_approved') is True}
    menu_records=read(menu_stage/'manifest.json')['textures'] if menu_assets else []
    assert {r['key'] for r in menu_records}==set(menu_assets),'Menu staging does not match reviewed catalog'
    assert len(menu_records)==len(menu_assets),'Duplicate menu key'
    for record in menu_records:
        name=record['file'];asset=menu_assets[record['key']]
        assert re.fullmatch(r'\d+x\d+_[0-9a-f]{16}_\d+\.dds',name) and name.split('_')[1]==record['key']
        validate_review(record,asset,root)
        data=(menu_stage/name).read_bytes();header=struct.unpack('<32I',data[:128]);w,h=record['width'],record['height']
        assert sha(menu_stage/name)==record['dds_sha256']
        assert header[0]==0x20534444 and header[3:5]==(h,w) and header[7]==max(w,h).bit_length()
        assert header[2]&0x20000 and header[27]&0x401008==0x401008,'Menu DDS mip flags missing'
        assert header[22:27]==(32,0xff0000,0xff00,0xff,0xff000000)
        assert len(data)==128+sum(max(1,w>>n)*max(1,h>>n)*4 for n in range(header[7]))
        target=game/'textures/replacement/menus'/name
        if sha(target)!=record['dds_sha256']:changes.append((menu_stage/name,target))
    restored=sum(r.get('method') in ('reviewed artwork restoration','reviewed HUD restoration') for r in rows.values())
    manifest.update(method=METHOD,complete=False,processing_complete=True,actual_restored_count=restored,
                    remaining_unrestored_count=len(rows)-restored,filter='Full reviewed artwork on restored rows; source-preserving fallback elsewhere')
    manifest.setdefault('fallback_constraints',manifest.get('constraints',{}))
    manifest['constraints']={'original_material_alpha':True,'hud_exceptions':[r['file'] for r in rows.values() if r.get('method')=='reviewed HUD restoration']}
    manifest['summary']['bytes']=sum(r['bytes'] for r in rows.values())
    stamp=datetime.datetime.now(datetime.timezone.utc).strftime('%Y%m%dT%H%M%S%fZ')
    backup=root/'analysis/baselines'/('installed-before-restored-art-'+stamp)
    assert backup.resolve().is_relative_to(root.resolve()) and not backup.exists()
    pending_manifest=stage/('install-manifest-'+stamp+'.json')
    pending_manifest.write_text(json.dumps(manifest,indent=2)+'\n',encoding='utf-8')
    changes.append((pending_manifest,pack/'manifest.json'))
    preserved={str(p.relative_to(game)):sha(p) for p in game.rglob('*') if p.is_file() and p.suffix.lower() in ('.toml','.sav','.dat','.xbe','.exe','.dll','.pdb')}
    def guard():
        closed()
        assert all(sha(game/name)==digest for name,digest in preserved.items()),'Binaries/user data changed'
        current_assets={a['key']:a for a in read(root/'art/hd-restoration/catalog.json')['textures']}
        for record in staged['textures']:
            validate_review(record,current_assets[record['key']],root)
            assert sha(stage/record['file'])==record['dds_sha256'],'Staged artwork changed during install'
        for record in menu_records:
            validate_review(record,current_assets[record['key']],root)
            assert sha(menu_stage/record['file'])==record['dds_sha256'],'Menu artwork changed during install'
    prepared=replace_with_rollback(changes,backup,guard)
    assert all(sha(pack/r['file'])==r['sha256'] for r in installed)
    assert all(sha(game/'textures/replacement/menus'/r['file'])==r['dds_sha256'] for r in menu_records)
    receipt=dict(installed_utc=datetime.datetime.now(datetime.timezone.utc).isoformat(),backup=str(backup),
                 installed=installed,changed_texture_files=len(changes)-1,preserved=preserved,manifest_sha256=sha(pack/'manifest.json'),
                 rollback=[dict(target=str(target),prior=str(prior)) for _,target,prior in prepared],
                 actual_restored_count=restored,remaining_unrestored_count=len(rows)-restored,full_restoration_complete=False,
                 menu_restorations=menu_records,
                 launched=False,live_verified=False)
    (backup/'receipt.json').write_text(json.dumps(receipt,indent=2)+'\n',encoding='utf-8')
    (root/'analysis/hd-textures/restored-art-install.json').write_text(json.dumps(receipt,indent=2)+'\n',encoding='utf-8')
    print(f'PASS installed {len(installed)} gameplay and {len(menu_records)} menu assets; {restored}/2599 gameplay restorations; binaries and user data unchanged; not launched')

if __name__=='__main__':main()
