"""Seal the locally observed final build and inventory; does not publish anything."""
from pathlib import Path
import hashlib,json,os,shutil,subprocess
from prepare_release_update import ledger
ROOT=Path(__file__).resolve().parents[1]
folder=ROOT/'playable/Minority Report Everybody Runs - Precog Edition'
evidence=ROOT/'analysis/launcher'
def sha(path):
    with path.open('rb') as stream:return hashlib.file_digest(stream,'sha256').hexdigest()
subprocess.run(['powershell','-NoProfile','-Command','if (Get-Process MinorityReport -ErrorAction SilentlyContinue) {exit 2}'],check=True)
startup=evidence/'pc-wording-final-startup.log'
text=startup.read_text()
assert 'UI: save-loading message uses PC; original files unchanged' in text
assert '2614 images' in text
assert 'edition\\assets, sha1 3ebd5be4c69767b9c3e690d0483faca4d5efa36f' in text.lower()
assert 'Game code: building' not in text
native=folder/'GameData/MinorityReport.exe';dll=folder/'GameData/MinorityReport.dll'
assert sha(native)==sha(ROOT/'out/build/windows/MinorityReport.exe') and sha(dll)==sha(ROOT/'out/build/windows/MinorityReport.dll')
proof=dict(build_passed=True,windows_startup_passed=True,verified_exe_sha256=sha(native),verified_dll_sha256=sha(dll),scope='Final native EXE/DLL observed on Windows at installation completion and title/main menu. Integrated shader installation and prior repeat-launch skip verified. PC wording patch logged from the original-qualified loaded string. No new gameplay/audio/smoothness or Linux live acceptance claimed.')
for key,path in [('build_log',evidence/'pc-save-message-build.log'),('startup_log',startup)]:proof[key]=dict(path=str(path),sha256=sha(path))
receipt=evidence/'final-release-build-verification.json';receipt.write_text(json.dumps(proof,indent=2)+'\n')
old=folder/'release-manifest.json'
if old.exists():
    saved=evidence/'superseded-initial-release-manifest.json'
    with saved.open('xb') as stream:stream.write(old.read_bytes())
    old.unlink()
ledger(folder,'0.1.0',receipt)
baseline=json.loads((evidence/'portable-package.json').read_text())
preserved=[]
for row in baseline['files']:
    name=row['path']
    if name.startswith('GameData/assets/'):name=name.replace('GameData/assets/','assets/',1)
    elif not(name.startswith(('GameData/hdd/','GameData/textures/replacement/')) or name=='GameData/settings.toml'):continue
    assert sha(folder/name)==row['sha256'],'Original/user content changed: '+name
    preserved.append(name)
files=[]
for path in sorted(folder.rglob('*')):
    name=path.relative_to(folder)
    if not path.is_file() or str(name).replace('\\','/')=='GameData/portable-manifest.json' or any(part in {'logs','cache','CrashDumps','.proton'} or part.startswith('.precog-') for part in name.parts):continue
    files.append(dict(path=name.as_posix(),bytes=path.stat().st_size,sha256=sha(path)))
report=dict(format=1,title='Minority Report Everybody Runs: Precog Edition',version='0.1.0',files=files,original_assets_saves_settings_and_textures_preserved=len(preserved),windows_startup_verified=True,linux_live_verified=False,shader_setup='Native game installation only; 27 captured shaders; normal starts skip completed setup',published=False)
(folder/'GameData/portable-manifest.json').write_text(json.dumps(report,indent=2)+'\n')
(evidence/'final-release-inventory.json').write_text(json.dumps(report,indent=2)+'\n')
print('PASS final release ledger and',len(files),'inventoried files;',len(preserved),'original/user-content hashes unchanged. Nothing published.')
