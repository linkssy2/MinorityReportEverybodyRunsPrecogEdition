"""Package Windows, a verified native Linux AppImage and maintained source."""
from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
import argparse, hashlib, json, stat, zipfile, shutil

root=Path(__file__).resolve().parents[1]
portable=root/'playable/Minority Report Everybody Runs - Precog Edition'
parser=argparse.ArgumentParser();parser.add_argument('--version',default='0.1.0');parser.add_argument('--revision',type=int,default=9);parser.add_argument('--fresh-install',action='store_true');parser.add_argument('--launcher-build',type=Path);parser.add_argument('--runtime-build',type=Path);parser.add_argument('--receipt',type=Path);args=parser.parse_args()
if not __import__('re').fullmatch(r'\d+\.\d+\.\d+',args.version):raise ValueError('Invalid version')
if args.revision < 1:raise ValueError('Invalid package revision')
output=root/('releases/Precog-Edition-'+args.version+('-fresh-install-r' if args.fresh_install else '-split-r')+str(args.revision))
output.mkdir(parents=True,exist_ok=True)
tag='Minority-Report-Everybody-Runs-Precog-Edition-'+args.version
def digest(path):
    with path.open('rb') as stream:return hashlib.file_digest(stream,'sha256').hexdigest()
# Packaging reads source files only; snapshot hashes below detect changes during
# archiving without blocking unrelated installed copies of the game.
runtime={}
for path in portable.rglob('*'):
    relative=path.relative_to(portable)
    if path.is_symlink():raise RuntimeError('Linked package member: '+str(path))
    if path.is_file() and not any(p in {'logs','cache','CrashDumps','.proton'} or p.startswith('.precog-') for p in relative.parts):
        runtime[relative.as_posix()]=path
assert {'Play Precog Edition.exe','Precog Edition Launcher.exe','GameData/MinorityReport.exe','GameData/MinorityReport.dll','assets/default.xbe','release-manifest.json','GameData/Precog Update.exe','GameData/Precog Shader Prep.exe'} <= runtime.keys()
assert not any(n.startswith('GameData/assets/') for n in runtime)
assert len([name for name in runtime if name.startswith('GameData/textures/replacement/') and name.endswith('.dds')])==2614
hd={name.removeprefix('GameData/'):path for name,path in runtime.items() if name.startswith('GameData/textures/replacement/')}
runtime={name:path for name,path in runtime.items() if not name.startswith('GameData/textures/') and name!='GameData/portable-manifest.json'}
assert not any(name.startswith('GameData/textures/') for name in runtime)
if args.launcher_build:
    build=args.launcher_build.resolve()
    if not build.is_relative_to(root):raise ValueError('Launcher build must be inside this workspace')
    for name in ['Play Precog Edition.exe','Precog Edition Launcher.exe']:
        runtime[name]=build/name
    for name in ['Precog Update.exe','Precog Shader Prep.exe']:
        runtime['GameData/'+name]=build/name
    runtime['GameData/d3dcompiler_47.dll']=build/'d3dcompiler_47.dll'
    runtime['GameData/licenses/windows-sdk-license.rtf']=build/'licenses/windows-sdk-license.rtf'
    runtime['GameData/licenses/fidelityfx-cacao.txt']=build/'licenses/fidelityfx-cacao.txt'
    runtime={name:path for name,path in runtime.items() if not name.startswith('GameData/shader-sources/')}
    for path in (build/'shader-sources').glob('*.hlsl'):runtime['GameData/shader-sources/'+path.name]=path
if args.runtime_build:
    build=args.runtime_build.resolve()
    if not build.is_relative_to(root) or not args.receipt:raise ValueError('Runtime requires workspace build and verification receipt')
    proof=json.loads(args.receipt.read_text(encoding='utf-8'))
    if proof.get('build_passed') is not True or proof.get('windows_startup_passed') is not True:raise ValueError('Verified build and Windows startup required')
    for name in ['build_log','startup_log']:
        if digest(Path(proof[name]['path']))!=proof[name]['sha256']:raise ValueError('Changed verification evidence: '+name)
    for name,key in [('MinorityReport.exe','verified_exe_sha256'),('MinorityReport.dll','verified_dll_sha256')]:
        if digest(build/name)!=proof[key]:raise ValueError('Stale runtime verification: '+name)
        runtime['GameData/'+name]=build/name
    recipes={p.name:digest(p) for p in (build/'pipeline-recipes').glob('*.pso')}
    if recipes != proof.get('pipeline_recipes',{}):raise ValueError('Pipeline catalogue differs from verified recipes')
    runtime={name:path for name,path in runtime.items() if not name.startswith('GameData/pipeline-recipes/')}
    for name in recipes:runtime['GameData/pipeline-recipes/'+name]=build/'pipeline-recipes'/name
    runtime['GameData/compiler/MinorityReport.lib']=build/'compiler/MinorityReport.lib'
    runtime['GameData/compiler/config/game.toml']=build/'compiler/config/game.toml'
# Package-specific documentation and ledger; leave the user's installed copy intact.
metadata=output/'package-metadata'
metadata.mkdir(exist_ok=True)
if args.fresh_install:
    runtime={name:path for name,path in runtime.items() if not name.startswith(('assets/','GameData/hdd/')) and name!='GameData/settings.toml'}
    assert not any(name.endswith(('.xbe','.iso','.dds','.xmv','.wav','.ogg')) for name in runtime)
    assets_note=metadata/'README-ASSETS.txt'
    assets_note.write_text('Place your supported original Xbox ISO (.iso) in this folder, or select\nINSTALL GAME in the Windows launcher to browse for and copy your ISO here.\nInstallation prepares captured shaders before PLAY GAME becomes available.\nThe game reads the ISO directly; keep it here for play and updates.\nNo original game files are supplied. Expected default.xbe SHA1:\n3ebd5be4c69767b9c3e690d0483faca4d5efa36f\n',encoding='utf-8')
    runtime['assets/README-ASSETS.txt']=assets_note
readme=(portable/'GameData/README.txt').read_text(encoding='utf-8').replace(
    'HD textures are in GameData/textures/replacement. The current verified HD pack,\nincluding the rebuilt menu font, is already included. Restoration is unfinished.',
    'HD textures are a separate HD-Textures ZIP, including the rebuilt menu font.\nNo replacement textures are included in this build. Restoration is unfinished.')
readme=readme.replace('retain rollback\nbackups, and preserve', 'remove verified old program copies after success,\nretain recovery evidence on failure, and preserve')
if args.fresh_install:
    readme=readme.replace('This private\ncopy already contains extracted original assets; no additional ISO is needed.',
        'Place your supported Xbox ISO (.iso) here before starting.\nThe game reads it directly; keep it here for play and updates.')
    readme=readme.replace('No installation or registry configuration is used. Keep the folder writable.',
        'First launch prepares captured shaders locally. Keep the folder writable.')
    readme=readme.replace('This is your private playable copy, including your original game assets and saves.\nIt is not a public redistribution package. Development sources, original ISO,\nbuild outputs, logs and prior evidence remain in the project unchanged.\nFuture saves in this folder are independent of the development build\'s saves.',
        'This is a clean installation package: no original disc files, saves, personal\nsettings, installed textures or shader caches. New saves/settings are created locally.\nThe separate optional HD pack is not required to play.')
(metadata/'README.txt').write_text(readme,encoding='utf-8')
if args.launcher_build:
    readme=readme.replace('Play Precog Edition.exe starts the game directly.', 'Open Precog Edition Launcher.exe and select INSTALL GAME for first setup.\nProgress and shader preparation stay inside the launcher. After success select\nPLAY GAME. Play Precog Edition.exe opens setup when needed, otherwise starts play.')
    readme=readme.replace("The game's installation screen prepares the captured shader catalogue once.", 'The launcher installation prepares the captured shader catalogue once on Windows.')
    (metadata/'README.txt').write_text(readme,encoding='utf-8')
readme=readme.replace('Nothing is published\nyet. Future updates','Compatible updates')
upgrade_notice=(root/'docs/UPDATING.txt').read_text(encoding='utf-8')
(metadata/'README.txt').write_text(upgrade_notice+'\n\n'+readme,encoding='utf-8')
runtime['GameData/README.txt']=metadata/'README.txt'
runtime['recomplauncher.json']=root/'launcher/recomplauncher.json'
runtime['tools/recomplauncher.py']=root/'launcher/recomplauncher.py'
for name in ['installation.py','update.py','gitlab_release.py']:
    runtime['tools/setup/'+name]=root/'launcher/linux'/name
for path in (root/'launcher/python').iterdir():
    if path.is_file():runtime['tools/python/'+path.name]=path
runtime['README-LINUX.txt']=root/'launcher/linux/README-LINUX.txt'
ledger=json.loads((portable/'release-manifest.json').read_text())
ledger['version']=args.version
if args.runtime_build:
    for key in ['build_passed','windows_startup_passed','verified_exe_sha256','verified_dll_sha256']:ledger[key]=proof[key]
    ledger['verification_scope']=proof['scope']
    ledger['verification_receipt_sha256']=digest(args.receipt)
# A fresh launcher build has its own shader catalogue. The portable ledger can
# still refer to obsolete shaders. The platform manifest adds the staged set.
if args.launcher_build:
    catalog=json.loads((root/'analysis/launcher/shader-prep-catalog.json').read_text())
    for name,record in catalog['files'].items():
        if digest(runtime['GameData/shader-sources/'+name])!=record['sha256']:
            raise ValueError('Changed shader source: '+name)
    ledger['files']=[row for row in ledger['files'] if not row['path'].startswith('GameData/shader-sources/')]
for row in ledger['files']:
    path=runtime[row['path']]
    row.update(bytes=path.stat().st_size,sha256=digest(path))
(metadata/'release-manifest.json').write_text(json.dumps(ledger,indent=2)+'\n')
runtime['release-manifest.json']=metadata/'release-manifest.json'
native=root/'out/native-linux/Precog-Edition-Linux-x86_64.AppImage'
with native.open('rb') as stream:
    header=stream.read(20)
if header[:5]!=b'\x7fELF\x02' or header[8:11]!=b'AI\x02' or header[18:20]!=b'\x3e\x00':
    raise ValueError('Expected the native x86-64 type 2 AppImage')
if native.with_suffix('.AppImage.sha256').read_text().split()[0]!=digest(native):
    raise ValueError('Native AppImage differs from the verified build')
runtime={name:path for name,path in runtime.items() if name not in {'Play Precog Edition.sh','README-LINUX.txt'} and not name.startswith('GameData/linux/')}
# Each platform has its own update baseline; a Windows update must not add Linux files.
for flavor,files in [('Windows-x64',runtime)]:
    platform_ledger=dict(ledger)
    managed={row['path'] for row in ledger['files']}|{name for name in files if name.startswith(('tools/','GameData/linux/','GameData/shader-sources/','GameData/pipeline-recipes/','GameData/licenses/'))}|{'GameData/d3dcompiler_47.dll','recomplauncher.json'}
    platform_ledger['files']=[dict(path=name,bytes=path.stat().st_size,sha256=digest(path)) for name,path in sorted(files.items()) if name in managed]
    destination=metadata/(flavor+'-release-manifest.json')
    destination.write_text(json.dumps(platform_ledger,indent=2)+'\n')
    files['release-manifest.json']=destination
assert not any(name.endswith('.sh') or 'linux' in name.lower() for name in runtime)
source={}
source['docs/UPDATING.txt']=root/'docs/UPDATING.txt'
source['docs/RELEASE-0.1.3.md']=root/'docs/RELEASE-0.1.3.md'
source['docs/RELEASE-0.1.5.md']=root/'docs/RELEASE-0.1.5.md'

source['docs/RECOMPLAUNCHER.md']=root/'docs/RECOMPLAUNCHER.md'
source['docs/PIPELINE-PREWARMING.md']=root/'docs/PIPELINE-PREWARMING.md'
suffixes={'.py','.cpp','.h','.hpp','.inl','.inc','.def','.ps1','.bat','.cmake','.toml','.json','.md','.txt','.yml','.yaml','.hlsl','.comp','.c','.sh','.xaml','.manifest','.in','.s','.rc','.cs','.natvis'}
for directory in ['src','config','scripts','tools','tests','sdk','launcher','linux']:
    for path in (root/directory).rglob('*'):
        relative=path.relative_to(root)
        if path.is_symlink():raise RuntimeError('Linked source: '+str(path))
        if any(part in {'.git','__pycache__','assets','bin','obj','out','build'} for part in relative.parts):continue
        if path.is_file() and (path.suffix.lower() in suffixes or path.name in {'CMakeLists.txt','LICENSE','SDK_VERSION','.gitignore','.gitattributes'}):source[relative.as_posix()]=path
for name in ['CMakeLists.txt','CMakePresets.json','README.md','AGENTS.md','.gitignore','.gitattributes','build.bat','release.bat','docs/MENU-SETTINGS.md','docs/RELEASES.md','docs/HD-DOWNLOAD.md','docs/STEAM-DECK-SHADER-FIX.md','docs/SHADER_PIPELINE_AUDIT_2026-12-05.md']:
    path=root/name
    if path.is_file():source[name]=path
for name in ['launcher/assets/precog-cover-clean.png','launcher/assets/precrime-icon.png','launcher/assets/precrime-icon.ico','art/precog-edition.png']:
    source[name]=root/name
for name in ['graphics-settings.png','shoulder-camera.jpg','hd-textures.jpg']:
    source['docs/images/'+name]=root/'docs/images'/name
source_note='''Minority Report Everybody Runs: Precog Edition — maintained source snapshot

Includes project C++ hooks/runtime integration, local Xbox-XBERecomp SDK, tests,
build/preparation scripts, launcher C#/XAML, Linux Vulkan port and launcher artwork.
No original ISO/XBE/disc files, saves, installed texture pack, generated game C++,
derived private headers, build binaries, caches, logs or credentials are included.

This source snapshot is not a standalone playable package. Use the Windows or
native Linux AppImage to play.

For development, supply your supported original assets locally in assets/ and
retain your separately owned restoration artwork/catalog under art/hd-restoration.
Some tests also require local analysis fixtures; these private evidence files are
not part of the source ZIP. See project instructions and scripts/build.ps1.
Generated headers/code are rebuilt from the local game. Launcher-only build uses
scripts/build.ps1 -LauncherOnly and the included icon/cover assets.
Requires the existing Windows Visual Studio C++/LLVM toolchain, CMake/Ninja,
Python preparation dependencies and .NET Framework tools used by this project.
Dependencies may need network access on a clean build machine. This source ZIP
has been inventoried and checksum-verified, not rebuilt on a clean machine.

Windows startup was verified after moving the complete playable folder.
Linux builds use the separate Vulkan runtime described in linux/README.md.
'''.encode()
assert not any(name.startswith(('generated/','assets/','analysis/','out/','playable/')) or name.endswith(('.xbe','.iso','.dll','.exe','.pdb','.dds')) for name in source)
all_paths=set(runtime.values())|{native}|set(source.values())|set(hd.values())
if args.fresh_install:all_paths=set(runtime.values())|{native}|set(source.values())
snapshot={path:(path.stat().st_size,path.stat().st_mtime_ns,digest(path)) for path in all_paths}
def archive(flavor,files,extra=None):

    target=output/(tag+'-'+flavor+'.zip')
    if target.exists():raise RuntimeError('Archive already exists: '+str(target))
    prefix='' if flavor=='HD-Textures' else 'Minority Report Everybody Runs - Precog Edition'+(' - Source' if flavor=='Source' else '')
    def member(name):return prefix+'/'+name if prefix else name
    records=[]
    with zipfile.ZipFile(target,'x',compression=zipfile.ZIP_DEFLATED,compresslevel=6,allowZip64=True) as zip:
        for index,(name,path) in enumerate(sorted(files.items())):
            info=zipfile.ZipInfo.from_file(path,arcname=member(name))
            # ZIP stores even-second DOS timestamps: keep the verified prebuilt DLL newer.
            if name=='GameData/MinorityReport.dll':
                import datetime
                exe_time=zipfile.ZipInfo.from_file(files['GameData/MinorityReport.exe']).date_time
                rounded=datetime.datetime(*exe_time).replace(second=exe_time[5]//2*2)+datetime.timedelta(seconds=4)
                info.date_time=rounded.timetuple()[:6]
            info.create_system=3
            info.external_attr=(stat.S_IFREG | (0o755 if name.endswith('.sh') else 0o644)) << 16
            info.compress_type=zipfile.ZIP_DEFLATED
            with path.open('rb') as src,zip.open(info,'w',force_zip64=True) as dst:
                while chunk:=src.read(1024*1024):dst.write(chunk)
            size,mtime,sha=snapshot[path]
            records.append(dict(path=member(name),bytes=size,sha256=sha))
            if index % 500==0:print(f'{flavor}: archived {index+1}/{len(files)}',flush=True)
        if extra:
            name=member('README-SOURCE.txt' if flavor=='Source' else 'README-PACKAGE.txt' if flavor=='HD-Textures' else 'GameData/README-PACKAGE.txt');zip.writestr(name,extra)
            records.append(dict(path=name,bytes=len(extra),sha256=hashlib.sha256(extra).hexdigest()))
        sums=''.join(row['sha256']+'  '+(row['path'][len(prefix)+1:] if prefix else row['path'])+'\n' for row in records).encode()
        name=member('GameData/SHA256SUMS.txt' if flavor in {'Windows-x64',} else 'SHA256SUMS.txt');zip.writestr(name,sums)
        records.append(dict(path=name,bytes=len(sums),sha256=hashlib.sha256(sums).hexdigest()))
    print(flavor+': verifying every archived member',flush=True)
    with zipfile.ZipFile(target) as zip:
        assert len(zip.namelist())==len(set(zip.namelist()))==len(records)
        for row in records:
            with zip.open(row['path']) as stream:sha=hashlib.file_digest(stream,'sha256').hexdigest()
            assert sha==row['sha256'],row['path']

    checksum=digest(target)
    target.with_suffix('.zip.sha256').write_text(checksum+'  '+target.name+'\n')
    report=dict(archive=target.name,bytes=target.stat().st_size,sha256=checksum,verified_members=len(records),all_member_hashes_and_zip_crc_passed=True,linux_live_tested=False,files=records)
    target.with_suffix('.verification.json').write_text(json.dumps(report,indent=2)+'\n')
    print(f'PASS {flavor}: {target.stat().st_size:,} bytes, {len(records)} verified members',flush=True)
    return {key:value for key,value in report.items() if key!='files'}

def linux_image():
    target=output/native.name
    with native.open('rb') as src,target.open('xb') as dst:
        shutil.copyfileobj(src,dst)
    checksum=digest(target)
    if checksum!=snapshot[native][2]:raise ValueError('Linux copy failed verification')
    target.with_suffix('.AppImage.sha256').write_text(checksum+'  '+target.name+'\n')
    report=dict(archive=target.name,bytes=target.stat().st_size,sha256=checksum,native_linux=True)
    target.with_suffix('.verification.json').write_text(json.dumps(report,indent=2)+'\n')
    return report
build_note=b'''This build contains no HD texture replacements. Install the separate
HD-Textures ZIP through Precog Edition Launcher > Options > Install HD Textures.
The HD ZIP includes the rebuilt menu font and the current restoration work.
Without it, the game uses its original textures and font. Restoration remains
in progress. Any older bundled-pack description refers to the local development
installation, not this split archive. Original assets remain in top-level assets/.
Nothing has been published.
'''
if args.fresh_install:
    build_note=b'''Fresh installation: no original game assets, saves, personal settings,
HD replacements or caches are included. Place your supported Xbox ISO (.iso) in
the top-level assets folder, then start Play Precog Edition.exe. Keep the ISO
there: the game reads it directly. First launch prepares captured shaders locally.
On Windows select INSTALL GAME in the launcher. Setup and shader progress stay
inside the launcher; after successful setup the button changes to PLAY GAME.
If assets is empty, INSTALL GAME opens an ISO picker and copies the selected ISO.
Install the separate optional HD ZIP through launcher Options > Install HD Textures.
Graphics changes apply when Save Settings is selected, without restarting.
'''
hd_note=b'''Install this ZIP through Precog Edition Launcher > Options > Install HD
Textures. It contains texture replacements and their title manifest only, with
checksums; no game executables or original assets. Includes the rebuilt menu font.
This is the current work-in-progress pack, not a claim that every texture is HD.
'''
with ThreadPoolExecutor(max_workers=3) as pool:
    jobs=[pool.submit(archive,'Windows-x64',runtime,build_note),pool.submit(linux_image),pool.submit(archive,'Source',source,source_note)]
    if not args.fresh_install:jobs.append(pool.submit(archive,'HD-Textures',hd,hd_note))
    reports=[job.result() for job in jobs]
for path,(size,mtime,sha) in snapshot.items():
    current=path.stat()
    assert (current.st_size,current.st_mtime_ns)==(size,mtime) and digest(path)==sha,'Source changed during packaging: '+str(path)
(output/'release-verification.json').write_text(json.dumps(dict(date=__import__('datetime').date.today().isoformat(),source_stability_verified=True,fresh_install=args.fresh_install,private_playable_snapshots=not args.fresh_install,archives=reports),indent=2)+'\n')
print('PASS all requested archives and unchanged source files.',flush=True)
