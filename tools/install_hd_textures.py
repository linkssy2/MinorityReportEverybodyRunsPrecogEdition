"""Install only the audited optional pack, preserving the executable and user data."""
from pathlib import Path
import hashlib
import json
import shutil
import subprocess
import datetime
import sys

root=Path(__file__).resolve().parents[1]
if sys.argv[1:] not in ([],['realesrgan'],['faithful']):raise ValueError('Expected no argument, realesrgan or faithful')
mode=sys.argv[1] if sys.argv[1:] else 'filtered'
replacement=mode!='filtered'
stage=root/({'realesrgan':'out/texture-packs/realesrgan-4x','faithful':'out/texture-packs/precog-faithful-4x'}.get(mode,'out/build/armed-reload/textures/replacement/precog-hd-4x'))
game=root/'out/build/windows'
destination=game/'textures/replacement/precog-hd'
manifest=json.loads((stage/'manifest.json').read_text())
if mode=='faithful':
    assert manifest.get('complete') is True and len(manifest['files'])==2599
    assert manifest.get('method')=='Source-preserving 4x enhancement with selected generated material detail'
    assert sum(r['method']=='reviewed HUD restoration' for r in manifest['files'])==9
def sha(path):return hashlib.sha256(path.read_bytes()).hexdigest()
subprocess.run(['powershell','-NoProfile','-Command',"if (Get-Process MinorityReport -ErrorAction SilentlyContinue) { exit 2 }"],check=True)
backup=root/({'realesrgan':'analysis/hd-textures/filtered-4x/installed-pack','faithful':'analysis/hd-textures/before-faithful/installed-pack'}.get(mode,'analysis/hd-textures/2x/installed-pack'))
assert destination.resolve().is_relative_to(root.resolve()) and backup.resolve().is_relative_to(root.resolve())
if backup.exists():raise ValueError('Backup exists; inspect previous installation before retrying')
if destination.exists():
    previous=json.loads((destination/'manifest.json').read_text())
    assert previous['scale']==(4 if replacement else 2),'Unexpected prior scale'
    assert previous.get('method')!='Real-ESRGAN local neural super-resolution','Neural pack already installed'
    for row in previous['files']:assert sha(destination/row['file'])==row['sha256'],'Prior pack differs'
before={str(p.relative_to(game)):sha(p) for p in game.rglob('*') if p.is_file() and
        (p.suffix.lower() in ('.toml','.sav','.dat','.xbe') or p.name in ('MinorityReport.exe','MinorityReport.pdb'))}
pending=destination.with_name('precog-hd-installing')
if pending.exists():raise ValueError('Incomplete installation exists; inspect it before retrying')
pending.mkdir(parents=True)
for row in manifest['files']:
    source=stage/row['file'];assert sha(source)==row['sha256'],source
    target=pending/row['file'];shutil.copy2(source,target);assert sha(target)==row['sha256'],target
shutil.copy2(stage/'manifest.json',pending/'manifest.json')
assert all(sha(game/name)==digest for name,digest in before.items()),'Existing data changed during install'
if destination.exists():
    backup.parent.mkdir(parents=True,exist_ok=True)
    destination.rename(backup)
try:pending.rename(destination)
except Exception:
    if backup.exists() and not destination.exists():backup.rename(destination)
    raise
record=dict(installed_utc=datetime.datetime.now(datetime.timezone.utc).isoformat(),
            executable_sha256=sha(game/'MinorityReport.exe'),
            pack=str(destination),manifest_sha256=sha(destination/'manifest.json'),summary=manifest['summary'],
            preserved=before,backup=str(backup),scale=4,method=manifest.get('method','filtered'),launched=False,live_acceptance=False)
(root/'analysis/hd-textures/install-verification.json').write_text(json.dumps(record,indent=2)+'\n',encoding='utf-8')
print('PASS installed',len(manifest['files']),'verified textures; preserved',len(before),'existing payload/data files; not launched')
