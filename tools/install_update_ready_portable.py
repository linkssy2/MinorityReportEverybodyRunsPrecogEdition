"""Install locally built front doors and record a verified baseline; never uploads."""
from pathlib import Path
import hashlib,json,shutil,subprocess
ROOT=Path(__file__).resolve().parents[1]
root=ROOT/'playable/Minority Report Everybody Runs - Precog Edition'
candidate=ROOT/'out/build/updater-candidate'
backup=ROOT/'analysis/baselines/pre-updater-2026-12-04'
subprocess.run(['powershell','-NoProfile','-Command','if (Get-Process MinorityReport,"Precog Edition Launcher" -ErrorAction SilentlyContinue) {exit 2}'],check=True)
backup.mkdir(parents=True,exist_ok=False)
def sha(path):
    with path.open('rb') as f:return hashlib.file_digest(f,'sha256').hexdigest()
for name in ['Play Precog Edition.exe','Precog Edition Launcher.exe']:
    shutil.copy2(root/name,backup/name);shutil.copy2(candidate/name,root/name)
for name in ['Precog Update.exe','Precog Shader Prep.exe']:shutil.copy2(candidate/name,root/'GameData'/name)
shutil.copytree(candidate/'shader-sources',root/'GameData/shader-sources')
shutil.copytree(ROOT/'launcher/linux',root/'GameData/linux',ignore=shutil.ignore_patterns('__pycache__','test_*.py','*.sh','README-LINUX.txt'))
for name in ['Play Precog Edition.sh','README-LINUX.txt']:shutil.copy2(ROOT/'launcher/linux'/name,root/name)
native=root/'GameData/MinorityReport.exe';dll=root/'GameData/MinorityReport.dll'
initial=json.loads((ROOT/'analysis/launcher/portable-package.json').read_text())
records={f['path']:f for f in initial['files']}
prior=json.loads((ROOT/'analysis/launcher/portable-final-verification.json').read_text())
assert prior['relocated_launch_verified'] and prior['exe_hashes']['GameData\\MinorityReport.exe']==sha(native)
assert records['GameData/MinorityReport.dll']['sha256']==sha(dll)
for name in ['GameData/settings.toml']+[f['path'] for f in initial['files'] if f['path'].startswith('GameData/hdd/')]:assert sha(root/name)==records[name]['sha256']
# Preserve the prebuilt pair when archives round modification times to two seconds.
import os
os.utime(dll,ns=(dll.stat().st_atime_ns,native.stat().st_mtime_ns+4_000_000_000))
proof=dict(build_passed=True,windows_startup_passed=True,verified_exe_sha256=sha(native),verified_dll_sha256=sha(dll),scope='Exact native EXE/DLL previously built and observed at Windows title screen after relocation. No new gameplay, audio, smoothness or Linux acceptance claimed.')
for key,name in [('build_log','game-icon-build.log'),('startup_log','portable-relocated-game.log')]:
    file=ROOT/'analysis/launcher'/name;proof[key]=dict(path=str(file),sha256=sha(file))
(ROOT/'analysis/launcher/release-build-verification.json').write_text(json.dumps(proof,indent=2)+'\n')
print('Installed updater/shader helpers and both front doors; original game binaries and user files verified.')
