"""Install the final local build after preserving the prior portable program files."""
from pathlib import Path
import hashlib,json,shutil,subprocess,os
ROOT=Path(__file__).resolve().parents[1]
folder=ROOT/'playable/Minority Report Everybody Runs - Precog Edition'
build=ROOT/'out/build/windows'
backup=ROOT/'analysis/baselines/pre-final-portable-install-2026-12-04'
subprocess.run(['powershell','-NoProfile','-Command','if (Get-Process MinorityReport,"Precog Edition Launcher" -ErrorAction SilentlyContinue) {exit 2}'],check=True)
backup.mkdir(parents=True,exist_ok=False)
files={name:build/name for name in ['Play Precog Edition.exe','Precog Edition Launcher.exe']}
for name in ['MinorityReport.exe','MinorityReport.dll','Precog Update.exe','Precog Shader Prep.exe','compiler/MinorityReport.lib']:
    files['GameData/'+name]=build/name
for name in ['launch.py','update.py','gitlab_release.py']:files['GameData/linux/'+name]=ROOT/'launcher/linux'/name
files['README-LINUX.txt']=ROOT/'launcher/linux/README-LINUX.txt'
for path in (build/'shader-sources').glob('*.hlsl'):files['GameData/shader-sources/'+path.name]=path
for name,source in files.items():
    dest=folder/name
    if dest.exists():
        saved=backup/name;saved.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(dest,saved)
    dest.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(source,dest)
for name in ['release-manifest.json','GameData/portable-manifest.json']:
    saved=backup/name;saved.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(folder/name,saved)
exe=folder/'GameData/MinorityReport.exe';dll=folder/'GameData/MinorityReport.dll'
os.utime(dll,ns=(dll.stat().st_atime_ns,exe.stat().st_mtime_ns+4_000_000_000))
assert (folder/'assets/default.xbe').is_file() and not (folder/'GameData/assets').exists()
print('Final build installed; prior program files and metadata retained:',backup)
