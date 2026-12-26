"""Native first install. Only the owner's copy supplies game data and translated code."""
import concurrent.futures, fcntl, gzip, hashlib, json, os, re, shutil, struct, subprocess, sys, tempfile
from pathlib import Path

kit = Path(__file__).resolve().parent
def digest(p):
    return hashlib.sha256(p.read_bytes()).hexdigest()

def extract(iso, out):
    expected=json.loads((kit/'inputs.json').read_text())
    with iso.open('rb') as f:
        def read(offset,size):
            f.seek(offset)
            block=f.read(size)
            if len(block)!=size: raise ValueError("Truncated disc")
            return block
        def directory(prefix,sector,length):
            if not 14<=length<=16777216: raise ValueError("Invalid directory length")
            table=read(base+2048*sector,length)
            seen=set()
            todo=[0]
            while todo:
                i=todo.pop()
                if i in seen or i+14>length: raise ValueError("Invalid directory tree")
                seen.add(i)
                l,r,s,n,attr,k=struct.unpack_from('<HHIIBB',table,i)
                if l==65535: continue
                if i+14+k>length: raise ValueError("Invalid filename")
                if l: todo.append(l*4)
                if r: todo.append(r*4)
                name=prefix+table[i+14:i+14+k].decode('latin1').lower()
                if name=='hero' and attr&16: directory('hero/',s,n)
                elif name in expected and not attr&16:
                    size,sha=expected.pop(name)
                    if size!=n: raise ValueError("Unsupported disc revision")
                    data=read(base+2048*s,n)
                    if hashlib.sha256(data).hexdigest()!=sha: raise ValueError("Wrong disc file "+name)
                    (out/name).write_bytes(data)
        (out/'hero').mkdir(parents=True)
        for base in (0,0x18300000):
            volume=read(base+65536,2048)
            if volume[:20]==volume[-20:]==b'MICROSOFT*XBOX*MEDIA':
                directory('',*struct.unpack_from('<II',volume,20))
                break
        if expected: raise ValueError("Select the supported USA Xbox ISO. Missing "+next(iter(expected)))

def skin(work):
    data=gzip.decompress((work/'assets/shelle3.gz').read_bytes())
    def u(i): return struct.unpack_from('<I',data,i)[0]
    i=32
    entries=[]
    for _ in range(u(28)):
        n=u(i)
        i+=4
        entries.append((data[i:i+n].rstrip(b'\0').decode().lower(),u(i+n)))
        i+=n+4
    files={}
    for name,size in entries:
        files[name]=data[i:i+size]
        i=(i+size+3)&~3
    if i!=len(data): raise ValueError("Invalid KAPF alignment")
    glyphs=re.findall(rb'(?m)^\s*(\d+) x (\d+) y (\d+) w (\d+) gx (-?\d+) gy (-?\d+) gw (\d+) gh (\d+)\s*$',files['eurostib.fdf'])
    if len(glyphs)!=96: raise ValueError("Invalid font")
    with (work/'generated/private/menu_skin_data.h').open('w') as f:
        print('#pragma once\n#include <cstdint>\nnamespace menu_skin::data {\nstruct Glyph { int code,x,y,advance,offset_x,offset_y,width,height; };\ninline constexpr Glyph glyphs[] = {',file=f)
        for g in glyphs: print('    {'+', '.join(str(int(x)) for x in g)+'},',file=f)
        print('};',file=f)
        names=dict(font='eurostib',arrow='arrow',strip='topstrip',slider='sliderbars',coin='logocoin')
        for key in [*names,'sgun','pcrf','mach','smfl','gren','hbat']:
            x=files[names.get(key,'ui_icon_'+key)+'.xpr']
            at=struct.unpack_from('<I',x,8)[0]
            fmt=struct.unpack_from('<I',x,24)[0]
            w,h,kind=1<<((fmt>>20)&15),1<<((fmt>>24)&15),(fmt>>8)&255
            dims={'font':(256,256),'arrow':(64,64),'strip':(256,128),'slider':(128,32),'coin':(64,64)}
            if (x[:4]!=b'XPR0' or (w,h)!=dims.get(key,(128,128)) or
                kind not in ((12,) if key in names else (14,15)) or
                len(x)-at!=(w*h//2 if key in names else w*h)):
                raise ValueError("Invalid texture "+key)
            if key in names:
                print(f'inline constexpr int {key}_width={w}, {key}_height={h};',file=f)
            else: print(f'inline constexpr int {key}_format={kind};',file=f)
            print('inline constexpr uint8_t '+key+('_dxt1' if key in names else '_dxt')+'[] = {',file=f)
            for j in range(at,len(x),32): print(','.join(map(str,x[j:j+32]))+',',file=f)
            print('};',file=f)
        print('}',file=f)

def build(iso,work,cxx):
    extract(iso,work/'assets')
    shutil.copytree(kit/'tools',work/'tools')
    shutil.copytree(kit/'src',work/'src')
    private=work/'generated/private'
    private.mkdir(parents=True)
    shutil.copyfile(kit/'subtitle.h',private/'precog_title_data.h')
    skin(work)
    for name in ('ammo-holster','gun-controls-replay','live-activation'):
        (work/f'analysis/{name}-20261119').mkdir(parents=True)
    gen=work/'generated/game'
    subprocess.run([kit/'xbe_recomp',kit/'game.toml',work/'assets/default.xbe',gen,'--xdk',kit/'xdk'],cwd=work,check=True)
    for name in ('turn','nicki','reload','crouch'):
        subprocess.run([sys.executable,'-B',work/f'tools/prepare_{name}_pose.py'],cwd=work,check=True)
    sources=[gen/'x86_func_mapping.cpp']+[gen/f'x86_recomp.{i}.cpp' for i in range(64)]
    sources+=[work/'src/game/shoulder_pose.cpp',work/'src/game/nicki_secondary.cpp',work/'src/common/pc_controls.cpp']
    def compile_one(src):
        flags=['-I',kit/'guest'] if src.parent==gen else ['-I',kit/'include','-I',work/'src','-include',kit/'include/platform.h','-DXBE_QUIET_RELEASE']
        obj=work/(src.name+'.o')
        include=kit/'compiler/include'
        paths=['c++/12','x86_64-linux-gnu/c++/12','c++/12/backward','../lib/clang/14.0.0/include','x86_64-linux-gnu','.']
        headers=[arg for path in paths for arg in ('-isystem',include/path)]
        subprocess.run([cxx,'-nostdinc',*headers,'-std=c++20','-msse4.1','-O1','-fno-strict-aliasing',*flags,'-c',src,'-o',obj],check=True)
        return obj
    with concurrent.futures.ThreadPoolExecutor(min(6,os.cpu_count() or 1)) as pool:
        objects=[]
        for obj in pool.map(compile_one,sources):
            objects.append(obj)
            print(f'progress {0.15+0.75*len(objects)/len(sources):.3f} Compiling game {len(objects)}/{len(sources)}',flush=True)
    link=kit/'compiler/link'
    libs=['libstdc++.so.6','libvulkan.so.1','libz.so.1','libm.so.6','libgcc.a','libgcc_s.so.1','libc.so.6','libc_nonshared.a','crtendS.o','crtn.o']
    subprocess.run([kit/'compiler/bin/ld.lld','-pie','-s','--dynamic-linker','/lib64/ld-linux-x86-64.so.2',
                    link/'Scrt1.o',link/'crti.o',link/'crtbeginS.o',kit/'host.o',*objects,
                    *(link/name for name in libs),'-o',work/'MinorityReport'],check=True)

def install_hd(source,data):
    """Import only the separately released HD pack. Leave existing packs untouched."""
    import zipfile
    dest=data/'textures/replacement'
    if dest.exists() or dest.is_symlink():
        raise ValueError('Back up and move your existing textures/replacement folder first')
    parts=[source.with_suffix(f'.{i:03d}') for i in (1,2,3)] if source.suffix=='.001' else [source]
    if sum(p.stat().st_size for p in parts)!=6052120235:
        raise ValueError('Select the joined HD ZIP or part .001 with all three parts together')
    if shutil.disk_usage(data).free<21_000_000_000:
        raise ValueError('Allow 21 GB free for checking and installing the HD pack')
    with tempfile.TemporaryDirectory(dir=data) as tmp:
        root=Path(tmp)
        archive=root/'hd.zip'
        h=hashlib.sha256()
        with archive.open('xb') as out:
            for p in parts:
                print('Verifying',p.name,flush=True)
                with p.open('rb') as f:
                    while chunk:=f.read(4*1024*1024):
                        h.update(chunk)
                        out.write(chunk)
        if h.hexdigest()!='1b583aa781f0356d637e57e35e3cd8d54df6b9f6f01c302a1c9276c17e0b2446':
            raise ValueError('HD archive checksum mismatch')
        with zipfile.ZipFile(archive) as z:
            files=[p for p in z.namelist() if p.startswith('textures/replacement/')]
            if sum(p.endswith('.dds') for p in files)!=2614 or 'textures/replacement/precog-hd/manifest.json' not in files:
                raise ValueError('Unexpected HD pack layout')
            for i,name in enumerate(files):
                if i%250==0: print(f'Installing HD textures {i}/{len(files)}',flush=True)
                z.extract(name,root)
        dest.parent.mkdir(exist_ok=True)
        (root/'textures/replacement').rename(dest)
    print('HD pack installed. Select HD Texture Pack in Graphics and save settings.')

def game_data(root):
    """Follow relocated folders once, before creating files or starting the compiler."""
    if not root.is_absolute(): raise ValueError("Expected absolute data directory")
    install=kit.parent
    local=install/'recompdata'
    for name in ('','GameData'):
        path=root/name
        if path.is_symlink() and not path.is_dir():
            raise ValueError(f"Storage unavailable at {path}. Mount the card or repair the link.")
        root=path.resolve()
        if (root.is_relative_to(install) and root!=local/name) or install.is_relative_to(root):
            raise ValueError("Unsafe managed data folder")
    return root

def select_location(default,root):
    data=game_data(root)
    if not root.is_dir(): raise ValueError("Mount the drive and choose an existing folder.")
    if data.exists() and any(data.iterdir()) and not (data/'assets/game.iso').is_file() and not (data/'native.lock').exists():
        raise ValueError("This GameData folder is in use. Choose an empty folder.")
    if os.statvfs(root).f_flag & os.ST_NOEXEC:
        raise ValueError("This drive does not allow running games. Choose another drive.")
    data.mkdir(exist_ok=True)
    with tempfile.NamedTemporaryFile(dir=data): pass
    with tempfile.NamedTemporaryFile(dir=default,mode='w',delete=False) as f:
        json.dump(str(root),f)
    Path(f.name).replace(default/'location.json')
    return data

def main():
    managed=os.environ.get('RECOMPLAUNCHER_DATA')
    if os.environ.get('RECOMPLAUNCHER')=='1' and not managed:
        raise ValueError("RecompLauncher did not supply a data directory")
    root=Path(managed) if managed else Path(os.environ.get('XDG_DATA_HOME',Path.home()/'.local/share'))/'precog-edition'
    if not managed:
        default=root
        default.mkdir(parents=True,exist_ok=True)
        config=default/'location.json'
        if config.is_file(): root=Path(json.loads(config.read_text()))
    data=game_data(root)
    if not managed and len(sys.argv)==1:
        import runpy
        runpy.run_path(str(kit/'launcher.py'))['launch'](kit,data,default,select_location)
        return
    if not managed and root!=default and not data.is_dir():
        raise ValueError("Game storage unavailable. Mount the drive or choose another install folder.")
    data.mkdir(parents=True,exist_ok=True)
    if len(sys.argv)>2: sys.argv[2]=str(Path(sys.argv[2]).absolute())
    os.chdir(data)
    game=data/'MinorityReport'
    disc=data/'assets/game.iso'
    ready=data/'native-version'
    with (data/'native.lock').open('a') as lock:
        fcntl.flock(lock,fcntl.LOCK_EX|fcntl.LOCK_NB)
        mode=sys.argv[1] if len(sys.argv)>1 else 'play'
        if mode=='install-hd' and len(sys.argv)==3:
            return install_hd(Path(sys.argv[2]),data)
        if mode not in ('prepare','play'): raise SystemExit("Use prepare <ISO>, install-hd <ZIP or .001>, or play")
        version=(kit/'version').read_text()
        selected=Path(sys.argv[2]) if mode=='prepare' and len(sys.argv)>2 else disc
        if not selected.is_file():
            if managed: raise ValueError('Select your Xbox ISO in RecompLauncher')
            chosen=os.fsdecode(subprocess.check_output([kit/'select-iso']))
            if not chosen: return
            selected=Path(chosen)
        if selected!=disc or not game.exists() or not ready.exists() or ready.read_text()!=version:
            cxx=kit/'compiler/bin/clang++'
            with tempfile.TemporaryDirectory(dir=data) as tmp:
                work=Path(tmp)
                if selected!=disc:
                    print('Copying disc image',flush=True)
                    shutil.copyfile(selected,work/'game.iso')
                    selected=work/'game.iso'
                print('progress 0.12 Compiling native game',flush=True)
                build(selected,work,cxx)
                print("progress 0.92 Preparing Vulkan shaders and pipelines",flush=True)
                env=os.environ.copy()
                env.pop('LD_LIBRARY_PATH',None)
                subprocess.run([work/'MinorityReport','--prepare-shaders',kit/'shaders'],env=env,check=True)
                for cached in (work/'shadercache').rglob('*'):
                    if cached.is_file():
                        dest=data/cached.relative_to(work)
                        dest.parent.mkdir(parents=True,exist_ok=True)
                        cached.replace(dest)
                disc.parent.mkdir(exist_ok=True)
                if selected!=disc: selected.replace(disc)
                (work/'MinorityReport').replace(game)
                (work/'version').write_text(version)
                (work/'version').replace(ready)
        if mode=='prepare': print('progress 1 Ready to play',flush=True)
        if mode!='prepare':
            os.set_inheritable(lock.fileno(),True)
            os.environ.pop('LD_LIBRARY_PATH',None)
            if os.environ.pop('PRECOG_DIAGNOSTICS',None)=='1':
                (data/'logs').mkdir(exist_ok=True)
                with (data/'logs/native-diagnostics.log').open('wb') as capture:
                    os.dup2(capture.fileno(),1)
                    os.dup2(capture.fileno(),2)
            os.execv(game,[str(game),'--game',str(disc)])

if __name__=='__main__': main()
