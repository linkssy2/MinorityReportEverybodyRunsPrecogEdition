"""Local, transactional release updater for the experimental Proton package."""
from pathlib import Path
import hashlib, json, os, re, shutil, time, urllib.request, urllib.error, uuid, zipfile

REPOSITORY='linkssy2/MinorityReportEverybodyRunsPrecogEdition'
MANIFEST='release-manifest.json'

def digest(path):
    h=hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda:stream.read(1024*1024),b''):h.update(block)
    return h.hexdigest()

def owned(name):
    if name=='recomplauncher.json' or name=='tools/recomplauncher.py' or name.startswith(('tools/python/','tools/setup/')):return True
    if re.fullmatch(r'GameData/pipeline-recipes/[0-9a-f]{16}\.pso',name):return True
    return name in {'Play Precog Edition.exe','Precog Edition Launcher.exe','Play Precog Edition.sh','README-LINUX.txt',MANIFEST,'GameData/MinorityReport.exe','GameData/MinorityReport.dll','GameData/d3dcompiler_47.dll','GameData/Precog Update.exe','GameData/Precog Shader Prep.exe','GameData/README.txt'} or bool(re.fullmatch(r'GameData/(msvcp140[^/]*|vcruntime140[^/]*|concrt140)\.dll',name)) or any(name.startswith(p) for p in ['GameData/licenses/','GameData/linux/','GameData/shader-sources/']) or (name.startswith('GameData/compiler/') and not name.startswith('GameData/compiler/work/'))

def safe(root,name):
    if not isinstance(name,str) or any(not p or p in {'.','..'} or p.endswith(('.', ' ')) or re.search(r'[\x00-\x1f\\:<>"|?*]',p) or re.fullmatch(r'(CON|PRN|AUX|NUL|COM[1-9]|LPT[1-9])(\..*)?',p,re.I) for p in name.split('/')):raise ValueError('Unsafe update path')
    path=root
    for part in ['']+name.split('/'):
        path=path/part
        if path.is_symlink():raise ValueError('Linked update path')
    return path

def version(value):
    if not isinstance(value,str) or not re.fullmatch(r'\d{1,4}\.\d{1,4}\.\d{1,4}',value):raise ValueError('Invalid version')
    return tuple(map(int,value.split('.')))

def valid_hash(value):return isinstance(value,str) and bool(re.fullmatch('[0-9a-f]{64}',value))

def read_json(path):
    if path.stat().st_size>8*1024*1024:raise ValueError('Metadata too large')
    return json.loads(path.read_text(encoding='utf-8-sig'))

def manifest(path):
    m=read_json(path);version(m['version'])
    if m['format']!=1 or m['product']!='MinorityReportPrecogEdition' or m['game_xbe_sha1']!='3ebd5be4c69767b9c3e690d0483faca4d5efa36f' or m['build_passed'] is not True or m['windows_startup_passed'] is not True:raise ValueError('Unverified or incompatible release')
    if not 1<=len(m['files'])<=5000:raise ValueError('Invalid file count')
    names=set()
    for f in m['files']:
        name=f['path'];safe(path.parent,name)
        if not owned(name) or name==MANIFEST or name.casefold() in names or not valid_hash(f['sha256']) or not 0<f['bytes']<=1024**3:raise ValueError('Invalid release file')
        names.add(name.casefold())
    files={f['path']:f for f in m['files']}
    for name in ['Play Precog Edition.exe','Precog Edition Launcher.exe','GameData/Precog Update.exe','GameData/MinorityReport.exe','GameData/MinorityReport.dll']:
        if name not in files:raise ValueError('Incomplete prebuilt release')
    if files['GameData/MinorityReport.exe']['sha256']!=m['verified_exe_sha256'] or files['GameData/MinorityReport.dll']['sha256']!=m['verified_dll_sha256']:raise ValueError('Stale verification')
    return m

def fetch(url,limit):
    if not url.startswith(('https://api.github.com/repos/'+REPOSITORY+'/', 'https://github.com/'+REPOSITORY+'/releases/download/')):raise ValueError('Unexpected release host')
    with urllib.request.urlopen(urllib.request.Request(url,headers={'User-Agent':'PrecogEdition/0.1.0'}),timeout=20) as response:
        data=response.read(limit+1)
        if len(data)>limit:raise ValueError('Response too large')
        return data

def check(root):
    if __import__('os').environ.get('RECOMPLAUNCHER')=='1':return None
    current=manifest(root/MANIFEST);best=None
    try:releases=json.loads(fetch('https://api.github.com/repos/'+REPOSITORY+'/releases?per_page=30',4*1024*1024))
    except urllib.error.HTTPError as error:
        if error.code==404:return None
        raise
    for release in releases:
        tag=release['tag_name'];v=tag.removeprefix('v')
        if release['draft'] or release['prerelease'] or not re.fullmatch(r'\d{1,4}\.\d{1,4}\.\d{1,4}',v) or version(v)<=version(current['version']):continue
        name='precog-update-from-'+current['version']+'.json';base='https://github.com/'+REPOSITORY+'/releases/download/'+tag+'/'
        assets={a['name']:a for a in release['assets'] if a.get('state')=='uploaded'}
        if name not in assets or assets[name]['browser_download_url']!=base+name:continue
        offer=json.loads(fetch(base+name,65536));validate_offer(offer,current['version'])
        asset=assets.get(offer['archive'])
        if offer['version']!=v or not asset or asset['browser_download_url']!=base+offer['archive'] or asset['size']!=offer['bytes']:continue
        offer['url']=base+offer['archive']
        if best is None or version(v)>version(best['version']):best=offer
    return best

def validate_offer(o,current):
    if o['from_version']!=current or version(o['version'])<=version(current) or not re.fullmatch(r'Precog-Update-[0-9.]+-to-[0-9.]+\.zip',o['archive']) or not valid_hash(o['sha256']) or not valid_hash(o['manifest_sha256']) or not 0<o['bytes']<=2*1024**3:raise ValueError('Incompatible update')

def replace(source,target):
    target.parent.mkdir(parents=True,exist_ok=True)
    temporary=target.with_name(target.name+'.precog-pending-'+uuid.uuid4().hex)
    with temporary.open('xb') as out,source.open('rb') as src:
        shutil.copyfileobj(src,out);out.flush();os.fsync(out.fileno())
    os.replace(temporary,target)
    if target.suffix=='.sh':target.chmod(0o755)

def recover(root):
    stage=safe(root,'.precog-update');journal=stage/'transaction.json'
    if not journal.exists():return
    rows=read_json(journal)['files']
    if len(rows)>5001:raise ValueError('Invalid recovery journal')
    for row in rows:
        if not owned(row['path']) or not valid_hash(row['new_hash']) or (row['existed'] and not valid_hash(row['old_hash'])):raise ValueError('Invalid recovery record')
        dest=safe(root,row['path']);backup=safe(stage/'backup',row['path'])
        if dest.exists() and digest(dest) not in {row['old_hash'],row['new_hash']}:raise ValueError('Locally modified file during recovery')
        if row['existed']:
            if digest(backup)!=row['old_hash']:raise ValueError('Damaged backup')
            replace(backup,dest)
        elif dest.exists():dest.unlink()
    journal.unlink()

def finish(root):
    stage=safe(root,'.precog-update')
    if stage.exists():
        recover(root)
        new=stage/'payload'/MANIFEST;previous=stage/'backup'/MANIFEST
        if new.exists() and previous.exists() and digest(new)==digest(safe(root,MANIFEST)):
            current=manifest(new);old=manifest(previous)
            for row in current['files']:
                if digest(safe(root,row['path']))!=row['sha256']:raise ValueError('Keep backup: installed verification failed')
            names={r['path'] for r in current['files']}
            for row in old['files']:
                p=safe(root,row['path'])
                if row['path'] not in names and p.exists() and digest(p)==row['sha256']:p.unlink()
            known={'backup/'+r['path']:r['sha256'] for r in old['files']}
            known.update({'payload/'+r['path']:r['sha256'] for r in current['files']})
            known.update({'backup/'+MANIFEST:digest(previous),'payload/'+MANIFEST:digest(new)})
            for name,sha in known.items():
                p=safe(stage,name)
                if p.exists() and digest(p)==sha:p.unlink()
            for name in ('offer.json','update.zip','previous-build-stamp.txt'):
                p=safe(stage,name)
                if p.exists():p.unlink()
            def empty(path):
                if path.is_symlink():raise ValueError('Linked update folder')
                for child in path.iterdir():
                    if child.is_dir():empty(child)
                if not any(path.iterdir()):path.rmdir()
            empty(stage)
            if stage.exists():stage.rename(safe(root,'.precog-update-preserved-'+uuid.uuid4().hex))
        else:stage.rename(safe(root,'.precog-update-backup-'+uuid.uuid4().hex))

def apply(root,archive,offer,guard=lambda:None):
    current=manifest(root/MANIFEST);validate_offer(offer,current['version'])
    if archive.stat().st_size!=offer['bytes'] or digest(archive)!=offer['sha256']:raise ValueError('Archive checksum failed')
    stage=safe(root,'.precog-update');payload=stage/'payload';payload.mkdir(parents=True,exist_ok=True)
    with zipfile.ZipFile(archive) as zip:
        names=zip.namelist()
        if len(set(n.casefold() for n in names))!=len(names) or not all(owned(n) for n in names):raise ValueError('Unexpected archive member')
        for n in names:safe(payload,n)
        meta=zip.getinfo(MANIFEST)
        if meta.file_size>8*1024*1024:raise ValueError('Manifest too large')
        (payload/MANIFEST).write_bytes(zip.read(meta))
        if digest(payload/MANIFEST)!=offer['manifest_sha256']:raise ValueError('Manifest checksum failed')
        target=manifest(payload/MANIFEST)
        if target['version']!=offer['version']:raise ValueError('Wrong target version')
        old={f['path']:f for f in current['files']}
        changed=[f for f in target['files'] if old.get(f['path'],{}).get('sha256')!=f['sha256']]
        if set(names)!={MANIFEST}|{f['path'] for f in changed}:raise ValueError('Wrong delta baseline')
        for f in changed:
            info=zip.getinfo(f['path'])
            if info.file_size!=f['bytes']:raise ValueError('Wrong expanded size')
            dest=safe(payload,f['path']);dest.parent.mkdir(parents=True,exist_ok=True)
            with zip.open(info) as src,dest.open('xb') as out:shutil.copyfileobj(src,out,1024*1024)
            if digest(dest)!=f['sha256']:raise ValueError('File checksum failed')
    for f in target['files']:
        p=safe(payload if f in changed else root,f['path'])
        if p.stat().st_size!=f['bytes'] or digest(p)!=f['sha256']:raise ValueError('Release files changed locally')
    changed.append({'path':MANIFEST,'sha256':offer['manifest_sha256']})
    rows=[];guard()
    for f in changed:
        dest=safe(root,f['path']);exists=dest.exists();sha=digest(dest) if exists else None
        if f['path']!=MANIFEST and exists and old.get(f['path'],{}).get('sha256')!=sha:raise ValueError('Locally modified file')
        if exists:
            backup=safe(stage/'backup',f['path']);backup.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(dest,backup)
            if digest(backup)!=sha:raise ValueError('Backup failed')
        rows.append({'path':f['path'],'existed':exists,'old_hash':sha,'new_hash':f['sha256']})
    journal=stage/'transaction.json'
    with journal.open('x') as stream:json.dump({'files':rows},stream);stream.flush();os.fsync(stream.fileno())
    try:
        for f in changed:guard();replace(safe(payload,f['path']),safe(root,f['path']))
        for f in target['files']:
            if digest(safe(root,f['path']))!=f['sha256']:raise ValueError('Installed checksum failed')
        exe=safe(root,'GameData/MinorityReport.exe');dll=safe(root,'GameData/MinorityReport.dll');stamp=safe(root,'GameData/compiler/work/MinorityReport/built.txt')
        os.utime(dll,ns=(dll.stat().st_atime_ns,exe.stat().st_mtime_ns+2_000_000_000))
        if stamp.exists():stamp.rename(stage/'previous-build-stamp.txt')
        journal.unlink()
    except BaseException:recover(root);raise

def run(root):
    if __import__('os').environ.get('RECOMPLAUNCHER')=='1':
        print('RecompLauncher manages updates for this installation.');return 0
    finish(root);offer=check(root)
    if offer is None:print('No compatible verified update is published.');return 0
    print('Verified release '+offer['version']+'; '+str(offer['bytes'])+' download bytes. Assets and saves stay in place.')
    if input('Install changed program files? [y/N] ').lower()!='y':return 0
    stage=safe(root,'.precog-update');stage.mkdir();archive=stage/'update.zip'
    request=urllib.request.Request(offer['url'],headers={'User-Agent':'PrecogEdition/0.1.0'})
    with urllib.request.urlopen(request,timeout=30) as response,archive.open('xb') as out:
        total=0
        while True:
            block=response.read(1024*1024)
            if not block:break
            total+=len(block)
            if total>offer['bytes']:raise ValueError('Download too large')
            out.write(block)
    apply(root,archive,offer);finish(root);print('Update installed.');return 0
