"""Build-time only. Stage a private Clang/LLD, Python and Linux link sysroot."""
from pathlib import Path
import re, shutil, subprocess

def stage_tools(kit):
    root=kit/'compiler'
    libs=root/'lib'
    libs.mkdir(parents=True)
    (root/'bin').mkdir()
    packages={'linux-libc-dev','libc6-dev','libgcc-12-dev','libstdc++-12-dev','libclang-common-14-dev','libpython3.10-stdlib'}
    def copy(src,dst):
        dst.parent.mkdir(parents=True,exist_ok=True)
        shutil.copy2(src,dst)
    for name,src in [('clang++','/usr/bin/clang++-14'),('ld.lld','/usr/bin/ld.lld-14'),('python3.10','/usr/bin/python3.10')]:
        copy(src,root/'bin'/name)
    shutil.copytree('/usr/lib/python3.10',libs/'python3.10',ignore=shutil.ignore_patterns('__pycache__','test','tests','ensurepip','idlelib','tkinter','distutils','*.pyc'))
    shutil.copytree('/usr/lib/llvm-14/lib/clang/14.0.0/include',libs/'clang/14.0.0/include')
    files=set()
    for p in [kit/'xbe_recomp',*(root/'bin').iterdir(),*(libs/'python3.10/lib-dynload').glob('*.so')]:
        result=subprocess.check_output(['ldd',p],text=True)
        if 'not found' in result: raise RuntimeError(result)
        for name,src in re.findall(r'(\S+) => (/\S+)',result):
            if name in ('libc.so.6','libm.so.6','libdl.so.2','libpthread.so.0','librt.so.1','libutil.so.1','libresolv.so.2'): continue
            if not (libs/name).exists():
                files.add(str(Path(src).resolve()))
                copy(src,libs/name)
    triple='x86_64-linux-gnu'
    for package in ('libc6-dev','linux-libc-dev','libstdc++-12-dev'):
        for f in subprocess.check_output(['dpkg','-L',package],text=True).splitlines():
            if f.startswith('/usr/include/') and Path(f).is_file(): copy(f,root/f[5:])
    for f in ('Scrt1.o','crti.o','crtn.o','libc.so.6','libc_nonshared.a','libm.so.6','libgcc_s.so.1','libvulkan.so.1','libz.so.1','libstdc++.so.6'):
        src=Path('/usr/lib')/triple/f
        copy(src,root/'link'/f)
        files.add(str(src.resolve()))
    for f in ('crtbeginS.o','crtendS.o','libgcc.a'):
        copy(Path('/usr/lib/gcc')/triple/'12'/f,root/'link'/f)
    packages.update(('clang-14','lld-14','python3.10-minimal','libpython3.10-minimal'))
    for path in files:
        result=subprocess.run(['dpkg-query','-S',path],text=True,capture_output=True)
        if result.returncode: result=subprocess.run(['dpkg-query','-S','*/'+Path(path).name],text=True,capture_output=True,check=True)
        packages.add(result.stdout.split(':')[0])
    for name in sorted(packages):
        copy(Path('/usr/share/doc')/name/'copyright',kit/'licenses'/name)
    shutil.copytree('/usr/share/common-licenses',kit/'licenses/common-licenses')
