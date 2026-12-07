"""Read PE icon resources without executing any packaged executable."""
import ctypes as C
from ctypes import wintypes as W
import hashlib, json, struct
from pathlib import Path

root=Path(__file__).resolve().parents[1]
folder=root/'playable/Minority Report Everybody Runs - Precog Edition'
ico=(root/'launcher/assets/precrime-icon.ico').read_bytes()
count=struct.unpack_from('<H',ico,4)[0]
expected=set()
for i in range(count):
    size,offset=struct.unpack_from('<II',ico,6+i*16+8)
    expected.add(hashlib.sha256(ico[offset:offset+size]).hexdigest())
k=C.WinDLL('kernel32',use_last_error=True)
k.LoadLibraryExW.argtypes=[W.LPCWSTR,W.HANDLE,W.DWORD];k.LoadLibraryExW.restype=W.HMODULE
k.FreeLibrary.argtypes=[W.HMODULE]
k.FindResourceW.argtypes=[W.HMODULE,C.c_void_p,C.c_void_p];k.FindResourceW.restype=C.c_void_p
k.LoadResource.argtypes=[W.HMODULE,C.c_void_p];k.LoadResource.restype=C.c_void_p
k.LockResource.argtypes=[C.c_void_p];k.LockResource.restype=C.c_void_p
k.SizeofResource.argtypes=[W.HMODULE,C.c_void_p];k.SizeofResource.restype=W.DWORD
Callback=C.WINFUNCTYPE(W.BOOL,W.HMODULE,C.c_void_p,C.c_void_p,C.c_void_p)
k.EnumResourceNamesW.argtypes=[W.HMODULE,C.c_void_p,Callback,C.c_void_p]
reports=[]
for relative in ['Play Precog Edition.exe','Precog Edition Launcher.exe','GameData/MinorityReport.exe']:
    file=folder/relative
    module=k.LoadLibraryExW(str(file),None,0x22)
    assert module, C.get_last_error()
    try:
        names=[]
        @Callback
        def collect(module,kind,name,param):
            assert name <= 65535, 'Expected integer icon resource ID'
            names.append(name);return True
        assert k.EnumResourceNamesW(module,14,collect,None)
        def read(kind,name):
            handle=k.FindResourceW(module,name,kind);assert handle
            size=k.SizeofResource(module,handle)
            return C.string_at(k.LockResource(k.LoadResource(module,handle)),size)
        group=read(14,names[0]);n=struct.unpack_from('<H',group,4)[0]
        hashes=set()
        for i in range(n):
            icon_id=struct.unpack_from('<H',group,6+i*14+12)[0]
            hashes.add(hashlib.sha256(read(3,icon_id)).hexdigest())
        assert hashes == expected and n == 7, relative
        if relative.startswith('GameData/'):
            assert names[0] == 1, 'Runtime loads icon resource 1'
        reports.append(dict(file=relative,icon_resource=names[0],frames=n,all_frames_match=True))
    finally:k.FreeLibrary(module)
(root/'analysis/launcher/portable-icon-resources.json').write_text(json.dumps(reports,indent=2)+'\n')
print('PASS: both front-door EXEs and game EXE embed all seven identical shield icon sizes; game resource ID is 1.')
