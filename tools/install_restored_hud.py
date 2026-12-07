"""Install the reviewed HUD subset and matching wheel build, with rollback."""
from pathlib import Path
import datetime
import hashlib
import json
import os
import shutil
import subprocess

root=Path(__file__).resolve().parents[1]
game=root/'out/build/windows'
stage=root/'out/build/armed-reload'
pack=game/'textures/replacement/precog-hd'
art=root/'generated/private/hd_restored'
def sha(path):return hashlib.sha256(path.read_bytes()).hexdigest()
subprocess.run(['powershell','-NoProfile','-Command','if (Get-Process MinorityReport -ErrorAction SilentlyContinue) { exit 2 }'],check=True)
catalog=json.loads((root/'art/hd-restoration/catalog.json').read_text())
keys={r['key'] for r in catalog['textures'] if r.get('kind')=='hud'}
assert len(keys)==9
restored=json.loads((art/'manifest.json').read_text())
manifest=json.loads((pack/'manifest.json').read_text())
rows={r['file']:r for r in manifest['files']}
changes=[]
for record in restored['textures']:
    if record['key'] not in keys:continue
    name=record['file'];row=rows[name]
    assert sha(pack/name)==row['sha256']==record['baseline_sha256'],name
    assert sha(art/name)==record['dds_sha256'],name
    changes.append((art/name,pack/name))
    row.update(sha256=record['dds_sha256'],bytes=(art/name).stat().st_size,
               method='reviewed HUD restoration',art_sha256=record['art_sha256'])
assert len(changes)==9
for name in ('MinorityReport.exe','MinorityReport.dll','MinorityReport.pdb','MinorityReport.dll.pdb'):
    if (stage/name).is_file():
        assert (game/name).is_file(),name
        changes.append((stage/name,game/name))
assert any(target.name=='MinorityReport.exe' for _,target in changes)
stamp=datetime.datetime.now(datetime.timezone.utc).strftime('%Y%m%dT%H%M%SZ')
backup=root/'analysis/baselines'/('installed-before-hd-hud-'+stamp)
backup.mkdir(parents=True,exist_ok=False)
preserved={str(p.relative_to(game)):sha(p) for p in game.rglob('*') if p.is_file() and p.suffix.lower() in ('.toml','.sav','.dat','.xbe')}
manifest['restored_hud_keys']=sorted(keys)
manifest['summary']['bytes']=sum(r['bytes'] for r in manifest['files'])
pending_manifest=backup/'new-manifest.json'
pending_manifest.write_text(json.dumps(manifest,indent=2)+'\n',encoding='utf-8')
changes.append((pending_manifest,pack/'manifest.json'))
prepared=[]
for index,(source,target) in enumerate(changes):
    prior=backup/str(target.relative_to(game));prior.parent.mkdir(parents=True,exist_ok=True)
    shutil.copy2(target,prior)
    pending=backup/f'pending-{index}'
    shutil.copy2(source,pending)
    assert sha(pending)==sha(source)
    prepared.append((pending,target,prior))
try:
    for pending,target,_ in prepared:os.replace(pending,target)
    assert all(sha(game/name)==digest for name,digest in preserved.items()),'User data changed'
except BaseException:
    for _,target,prior in prepared:shutil.copy2(prior,target)
    raise
receipt=dict(backup=str(backup),installed={str(target.relative_to(game)):sha(target) for _,target,_ in prepared},
             preserved=preserved,hud_assets=9,launched=False,live_verified=False)
(root/'analysis/hd-textures/hud-install.json').write_text(json.dumps(receipt,indent=2)+'\n',encoding='utf-8')
print('PASS installed nine restored HUD assets and matching wheel build; backed up every replaced file; user data unchanged; not launched')
