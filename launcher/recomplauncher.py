"""RecompLauncher adapter, using the packaged Windows Python (also via Proton)."""
from pathlib import Path
import argparse, contextlib, json, os, shutil, subprocess, sys, threading

sys.path.insert(0,str(Path(__file__).resolve().parent/'setup'))
import installation
import update

def progress(message):
    print(' '.join(str(message).split()),flush=True)

def managed_root(package):
    value=os.environ.get('RECOMPLAUNCHER_DATA')
    if os.environ.get('RECOMPLAUNCHER')!='1' or not value or not Path(value).is_absolute():
        raise ValueError('Start through RecompLauncher with an absolute managed data directory.')
    root=Path(value)
    for parent in [root,*root.parents]:
        if parent.is_symlink():raise ValueError('Linked managed directory is not supported.')
    root=root.resolve();package=package.resolve()
    if (root.is_relative_to(package) and root!=package/'recompdata') or package.is_relative_to(root):
        raise ValueError('Managed data must be separate from the downloaded package.')
    return root

@contextlib.contextmanager
def exclusive(root):
    lock=update.safe(root,'GameData/cache/recomplauncher.lock');lock.parent.mkdir(parents=True,exist_ok=True)
    with lock.open('a+b') as stream:
        stream.seek(0);stream.write(b'0');stream.flush();stream.seek(0)
        if os.name=='nt':
            import msvcrt
            msvcrt.locking(stream.fileno(),msvcrt.LK_NBLCK,1)
        else:
            import fcntl
            fcntl.flock(stream,fcntl.LOCK_EX|fcntl.LOCK_NB)
        try:yield
        finally:
            if os.name=='nt':
                stream.seek(0);msvcrt.locking(stream.fileno(),msvcrt.LK_UNLCK,1)

def sync(package,root):
    manifest=update.manifest(package/update.MANIFEST)
    previous=update.manifest(root/update.MANIFEST) if (root/update.MANIFEST).exists() else None
    # Validate the complete source before replacing any installed program file.
    for row in manifest['files']:
        source=update.safe(package,row['path'])
        if source.stat().st_size!=row['bytes'] or update.digest(source)!=row['sha256']:
            raise ValueError('Package verification failed: '+row['path'])
        update.safe(root,row['path'])
    marker=update.safe(root,'GameData/recomplauncher-ready.json');marker.unlink(missing_ok=True)
    for row in manifest['files']:
        target=update.safe(root,row['path'])
        if target.is_file() and update.digest(target)==row['sha256']:continue
        progress('Updating '+row['path']);update.replace(update.safe(package,row['path']),target)
    update.replace(package/update.MANIFEST,root/update.MANIFEST)
    exe=root/'GameData/MinorityReport.exe';dll=root/'GameData/MinorityReport.dll'
    if dll.stat().st_mtime_ns<exe.stat().st_mtime_ns:
        os.utime(dll,ns=(dll.stat().st_atime_ns,exe.stat().st_mtime_ns+2_000_000_000))
    if previous:
        retained={row['path'] for row in manifest['files']}
        for row in previous['files']:
            target=update.safe(root,row['path'])
            if row['path'] not in retained and target.is_file() and update.digest(target)==row['sha256']:
                target.unlink()
    return manifest

def prepare(package,root,game=None,helper=None):
    sync(package,root)
    update.safe(root,'assets');update.safe(root,'GameData/cache/shader-install-v1.txt')
    if installation.source(root) is None:
        if game is None:raise ValueError('Select your supported original Xbox ISO in Easy Setup.')
        installation.import_iso(root,game,progress,threading.Event())
    installation.validate(installation.source(root))
    data=root/'GameData'
    progress('Preparing shaders…')
    (data/'cache/shader-install-v1.txt').unlink(missing_ok=True)
    if helper is None:helper=lambda:subprocess.call([str(data/'Precog Shader Prep.exe'),'--install'],cwd=data)
    if helper()!=0:raise ValueError('Shader preparation failed. Retry Easy Setup.')
    if not (data/'cache/shader-install-v1.txt').read_text().strip().startswith('v1:'):
        raise ValueError('Shader preparation receipt is missing.')
    installation.atomic_json(data/'recomplauncher-ready.json',{'manifest_sha256':update.digest(root/update.MANIFEST)})
    progress('progress 1 Ready to play')

def play(package,root):
    marker=update.safe(root,'GameData/recomplauncher-ready.json')
    if not marker.is_file() or json.loads(marker.read_text()).get('manifest_sha256')!=update.digest(package/update.MANIFEST):
        raise ValueError('Run Easy Setup to install or update this build before playing.')
    manifest=update.manifest(root/update.MANIFEST)
    if update.digest(root/update.MANIFEST)!=update.digest(package/update.MANIFEST):raise ValueError('Run Easy Setup again.')
    for row in manifest['files']:
        if update.digest(update.safe(root,row['path']))!=row['sha256']:raise ValueError('Program files changed. Run Easy Setup again.')
    data=root/'GameData'
    return subprocess.call([str(data/'MinorityReport.exe')],cwd=data)

def main():
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('action',choices=['prepare','play']);parser.add_argument('--game',type=Path)
    args=parser.parse_args()
    try:
        package=Path(__file__).resolve().parents[1];root=managed_root(package)
        with exclusive(root):
            if args.action=='prepare':prepare(package,root,args.game);return 0
            return play(package,root)
    except (OSError,ValueError,KeyError,TypeError) as error:
        print('Precog Edition: '+str(error),file=sys.stderr,flush=True);return 1

if __name__=='__main__':raise SystemExit(main())
