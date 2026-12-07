"""Native Linux source installation; shader compilation uses the game's Proton prefix."""
from pathlib import Path
import hashlib, json, os, queue, signal, struct, subprocess, threading, uuid

XBE_SHA1='3ebd5be4c69767b9c3e690d0483faca4d5efa36f'

class Cancelled(Exception):
    pass

def check_cancel(cancel):
    if cancel.is_set():raise Cancelled('Installation canceled. You can retry.')

def read_xbe(path):
    with path.open('rb') as stream:
        size=path.stat().st_size
        def read(offset,count):
            if offset<0 or count<0 or offset>size-count:raise ValueError('Truncated Xbox image.')
            stream.seek(offset);data=stream.read(count)
            if len(data)!=count:raise ValueError('Truncated Xbox image.')
            return data
        if path.suffix.lower()=='.xbe':
            if not 0<size<=64*1024*1024:raise ValueError('Invalid executable size.')
            return read(0,size)
        for partition in (0,0x18300000):
            if size<partition+65536+2048:continue
            volume=read(partition+65536,2048)
            if volume[:20]!=b'MICROSOFT*XBOX*MEDIA' or volume[0x7ec:]!=b'MICROSOFT*XBOX*MEDIA':continue
            sector,length=struct.unpack_from('<II',volume,20)
            if not 14<=length<=16*1024*1024:raise ValueError('Invalid Xbox directory.')
            table=read(partition+sector*2048,length);pending=[0];seen=set()
            while pending:
                at=pending.pop()
                if at in seen or at<0 or at>len(table)-14:raise ValueError('Invalid or cyclic Xbox directory.')
                seen.add(at);left,right,sector,length,attributes,n=struct.unpack_from('<HHIIBB',table,at)
                if left==65535:continue
                if at+14+n>len(table):raise ValueError('Invalid Xbox filename.')
                if left:pending.append(left*4)
                if right:pending.append(right*4)
                if not attributes&16 and table[at+14:at+14+n].lower()==b'default.xbe':
                    if not 0<length<=64*1024*1024:raise ValueError('Invalid executable size.')
                    return read(partition+sector*2048,length)
    raise ValueError('No default.xbe found in this Xbox ISO.')

def validate(path):
    if hashlib.sha1(read_xbe(path)).hexdigest()!=XBE_SHA1:raise ValueError('This is not the supported Minority Report disc revision.')

def source(root):
    assets=root/'assets'
    if (assets/'default.xbe').is_file():return assets/'default.xbe'
    images=[p for p in assets.iterdir() if p.is_file() and p.suffix.lower()=='.iso'] if assets.exists() else []
    if len(images)>1:raise ValueError('Keep only one Xbox ISO in assets, then retry.')
    return images[0] if images else None

def import_iso(root,selected,progress,cancel):
    if source(root):raise ValueError('A game source already exists. It will not be overwritten.')
    if selected.suffix.lower()!='.iso':raise ValueError('Select an Xbox ISO (.iso).')
    progress('Verifying selected Xbox ISO…');check_cancel(cancel);validate(selected)
    assets=root/'assets';assets.mkdir(exist_ok=True)
    destination=assets/selected.name;temporary=assets/('.precog-import-'+uuid.uuid4().hex+'.tmp')
    try:
        total=selected.stat().st_size;copied=0;last=-1
        with selected.open('rb') as inp,temporary.open('xb') as out:
            while block:=inp.read(4*1024*1024):
                check_cancel(cancel);out.write(block);copied+=len(block)
                percent=copied*100//total
                if percent!=last:progress(f'Copying ISO to assets: {percent}%');last=percent
            out.flush();os.fsync(out.fileno())
        check_cancel(cancel);validate(temporary)
        # Atomic no-replace publication; a racing or existing ISO is never overwritten.
        os.link(temporary,destination)
    finally:
        temporary.unlink(missing_ok=True)

def atomic_json(path,value):
    path.parent.mkdir(parents=True,exist_ok=True);temp=path.with_name(path.name+'.'+uuid.uuid4().hex+'.tmp')
    try:
        with temp.open('x',encoding='utf-8') as f:json.dump(value,f);f.flush();os.fsync(f.fileno())
        os.replace(temp,path)
    finally:temp.unlink(missing_ok=True)

def state(root,argv):
    game=root/'GameData';disc=source(root)
    if not disc:raise ValueError('Select your Xbox ISO to install.')
    paths=[disc,Path(argv[0]),game/'MinorityReport.exe',game/'MinorityReport.dll',game/'Precog Shader Prep.exe']
    shaders=sorted((game/'shader-sources').glob('*.hlsl'))
    if not shaders:raise ValueError('Shader catalogue is missing. Extract the complete package.')
    paths+=shaders
    return [[str(p.resolve()),p.stat().st_size,p.stat().st_mtime_ns] for p in paths]

def ready(root,argv):
    try:
        receipt=json.loads((root/'GameData/cache/linux-install-v1.json').read_text())
        native=(root/'GameData/cache/shader-install-v1.txt').read_text().strip()
        return receipt['state']==state(root,argv) and receipt['shader_identity']==native and native.startswith('v1:')
    except (OSError,ValueError,KeyError):return False

def helper(root,argv,env,option,progress,cancel):
    command=argv[:2]+[str(root/'GameData/Precog Shader Prep.exe'),option]
    logs=root/'GameData/logs';logs.mkdir(exist_ok=True)
    with (logs/'linux-install.log').open('a',encoding='utf-8') as log:
        process=subprocess.Popen(command,cwd=root/'GameData',env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,
                                 text=True,encoding='utf-8',errors='replace',start_new_session=True)
        lines=queue.Queue()
        def read():
            for line in process.stdout:lines.put(line)
        reader=threading.Thread(target=read,daemon=True);reader.start()
        try:
            while process.poll() is None or reader.is_alive() or not lines.empty():
                check_cancel(cancel)
                try:line=lines.get(timeout=.1)
                except queue.Empty:continue
                log.write(line);log.flush()
                if line.startswith(('Prepared shader','PASS prepared')):progress(line.strip())
            return process.wait()
        finally:
            if process.poll() is None:
                if os.name=='posix':os.killpg(process.pid,signal.SIGTERM)
                else:process.terminate()
                try:process.wait(timeout=3)
                except subprocess.TimeoutExpired:
                    if os.name=='posix':os.killpg(process.pid,signal.SIGKILL)
                    else:process.kill()
                    process.wait()
            reader.join(timeout=3);process.stdout.close()

def install(root,argv,env,selected,progress,cancel,run_helper=helper):
    receipt=root/'GameData/cache/linux-install-v1.json';receipt.unlink(missing_ok=True)
    if selected is not None:import_iso(root,selected,progress,cancel)
    progress('Verifying your Xbox game…');check_cancel(cancel)
    initial=state(root,argv);validate(source(root));check_cancel(cancel)
    (root/'.proton').mkdir(mode=0o700,exist_ok=True)
    progress('Preparing Proton and shaders…')
    if run_helper(root,argv,env,'--install',progress,cancel)!=0:raise ValueError('Shader preparation failed. See GameData/logs/linux-install.log, then retry.')
    check_cancel(cancel)
    if state(root,argv)!=initial:raise ValueError('Installation files changed. Retry setup.')
    native=(root/'GameData/cache/shader-install-v1.txt').read_text().strip()
    if not native.startswith('v1:'):raise ValueError('Shader installation receipt is missing.')
    atomic_json(receipt,dict(state=initial,shader_identity=native))
    progress('Installation complete. Select Play Game.')
