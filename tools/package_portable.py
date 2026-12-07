"""Create a private, self-contained playable copy; never move development files."""
from pathlib import Path
import argparse, hashlib, json, shutil, subprocess

root = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser()
parser.add_argument('--crt', type=Path, required=True)
args = parser.parse_args()
source = root / 'out/build/windows'
target = root / 'playable/Minority Report Everybody Runs - Precog Edition'
if target.exists():
    raise SystemExit('Portable folder already exists; preserve it and choose a new version before repackaging.')
def closed():
    subprocess.run(['powershell', '-NoProfile', '-Command',
                    'if (Get-Process MinorityReport -ErrorAction SilentlyContinue) {exit 2}'], check=True)
closed()
files = {}
for name in ['Play Precog Edition.exe', 'Precog Edition Launcher.exe']:
    files[name] = source / name
for name in ['MinorityReport.exe', 'MinorityReport.dll', 'd3dcompiler_47.dll', 'settings.toml']:
    files['GameData/' + name] = source / name
for folder in ['hdd', 'textures/replacement', 'licenses', 'compiler']:
    base = source / folder
    for file in base.rglob('*'):
        if file.is_symlink():
            raise RuntimeError(f'Linked source is not portable: {file}')
        if file.is_file() and 'work' not in file.relative_to(base).parts and file.suffix.lower() != '.pdb':
            files['GameData/' + file.relative_to(source).as_posix()] = file
for file in (root / 'assets').rglob('*'):
    if file.is_symlink():
        raise RuntimeError(f'Linked original asset: {file}')
    if file.is_file():
        files['assets/' + file.relative_to(root / 'assets').as_posix()] = file
for file in args.crt.glob('*.dll'):
    files['GameData/' + file.name] = file
    files['GameData/compiler/' + file.name] = file
for name in ['msvcp140.dll', 'vcruntime140.dll', 'vcruntime140_1.dll']:
    assert 'GameData/' + name in files, f'Missing Visual C++ runtime: {name}'
assert all(file.is_file() for file in files.values())
required = sum(file.stat().st_size for file in files.values())
assert shutil.disk_usage(root).free > required + 1024**3
target.mkdir(parents=True)
def digest(file):
    with file.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()
records = []
for index, (name, original) in enumerate(sorted(files.items())):
    destination = target / name
    destination.parent.mkdir(parents=True, exist_ok=True)
    before = original.stat()
    shutil.copy2(original, destination)
    original_hash = digest(original)
    assert digest(destination) == original_hash, name
    after = original.stat()
    assert (before.st_size, before.st_mtime_ns) == (after.st_size, after.st_mtime_ns), f'Source changed: {name}'
    records.append(dict(path=name, bytes=after.st_size, sha256=original_hash))
    if index % 250 == 0:
        print(f'Copied and verified {index+1}/{len(files)} files', flush=True)
closed()
assert (target / 'GameData/MinorityReport.dll').stat().st_mtime_ns >= (target / 'GameData/MinorityReport.exe').stat().st_mtime_ns
(target / 'GameData/README.txt').write_text('''Minority Report Everybody Runs: Precog Edition

Play Precog Edition.exe starts the game directly.
Precog Edition Launcher.exe opens the animated launcher and HD texture installer.

Move the ENTIRE parent folder, including GameData. Do not move either EXE alone.
No installation or registry configuration is used. Keep the folder writable.
Requires 64-bit Windows 10/11 with .NET Framework 4.8 and a Direct3D 12-capable GPU/driver.
Visual C++ runtime DLLs are included. Internet is not required to play.

Your saves are in GameData/hdd. Settings are in GameData/settings.toml.
HD textures are in GameData/textures/replacement. The current verified HD pack,
including the rebuilt menu font, is already included. Restoration is unfinished.
The launcher can install a compatible Precog HD ZIP from Options.
Prior texture packs are retained in GameData/textures/precog-backup-*.
Never launch a second copy of the game during texture installation.

This is your private playable copy, including your original game assets and saves.
It is not a public redistribution package. Development sources, original ISO,
build outputs, logs and prior evidence remain in the project unchanged.
Future saves in this folder are independent of the development build's saves.
''', encoding='utf-8')
report = dict(format=1, title='Minority Report Everybody Runs: Precog Edition',
              copied_files=len(records), copied_bytes=required, files=records,
              initial_saves_copied=True, relocated_launch_verified=False)
(target / 'GameData/portable-manifest.json').write_text(json.dumps(report, indent=2)+'\n')
(root / 'analysis/launcher/portable-package.json').write_text(json.dumps(dict(folder=str(target), **report), indent=2)+'\n')
print(f'PASS portable copy: {len(records)} files, {required:,} bytes; every copied file SHA-256 verified.', flush=True)
