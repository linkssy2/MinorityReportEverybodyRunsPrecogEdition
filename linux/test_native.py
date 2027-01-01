"""Run from Linux with a locally prepared Windows header and an unpacked AppImage."""
import json, re, subprocess, sys, tempfile
from pathlib import Path
import prepare

root=Path(__file__).resolve().parents[1]
app=Path(sys.argv[1]).resolve()
schema=Path(sys.argv[2])
def payloads(p):
    text=p.read_text()
    return {k:[int(n,0) for n in re.findall(r'0x[\da-fA-F]+|-?\d+',v)]
            for k,v in re.findall(r'(\w+)\[\]\s*=\s*\{(.*?)\};',text,re.S)}
with tempfile.TemporaryDirectory() as t:
    d=Path(t)
    (d/'assets').symlink_to(root/'assets',target_is_directory=True)
    (d/'generated/private').mkdir(parents=True)
    prepare.skin(d)
    header='generated/private/menu_skin_data.h'
    arrays=payloads(d/header)
    assert len(arrays)==12 and arrays==payloads(root/header)
    print('PASS all 96 glyph records and 11 menu texture payloads')
    prepare.kit=app/'usr'
    (d/'bad.iso').write_bytes(bytes(70000))
    try: prepare.extract(d/'bad.iso',d/'bad')
    except ValueError: pass
    else: raise AssertionError('invalid disc accepted')
    install=d/'app'
    prepare.kit=install/'usr'
    prepare.kit.mkdir(parents=True)
    managed=install/'recompdata'
    managed.mkdir()
    folder=managed/'GameData'
    assert prepare.game_data(managed)==folder
    card=d/'Micro SD'/'Precog'
    card.mkdir(parents=True)
    folder.symlink_to(card)
    assert prepare.game_data(managed)==card
    folder.unlink()
    for target in (prepare.kit,install,d,card/'missing'):
        folder.symlink_to(target)
        try: prepare.game_data(managed)
        except ValueError: pass
        else: raise AssertionError(f'unsafe link accepted {target}')
        folder.unlink()
    alias=d/'linked data'
    alias.symlink_to(card)
    assert prepare.game_data(alias)==card/'GameData'
    prepare.kit=app/'usr'
    print('PASS relocated GameData, linked data root, missing card and unsafe targets')
import jsonschema
m=json.loads((app/'recomplauncher.json').read_text())
jsonschema.validate(m,json.loads(schema.read_text()))
assert (app/'AppRun').stat().st_mode&0o111
for asset in ('launcher.py','cover.png','tcltk/tk8.6/tk.tcl','tcltk/tcl8.6/init.tcl'):
    assert (app/'usr'/asset).stat().st_size,asset
assert any((app/'usr/compiler/lib/python3.10/lib-dynload').glob('_tkinter.*.so'))
assert m['prepare']['args']==['prepare','{input:game}']
assert 'repo' not in m and m['start']['opens']=='game'
assert m['start']['args']==['play']
assert m['folders']['game']==[{'path':'{data}/GameData/assets'}]
assert m['saves']==['{data}/GameData/hdd','{data}/GameData/settings.toml']
assert 'ao' in {option['id'] for option in m['settings']}
for exe in ['select-iso','compiler/bin/python3.10','compiler/bin/clang++','compiler/bin/ld.lld']:
    path=app/'usr'/exe
    assert path.stat().st_mode & 0o111
    with path.open('rb') as f: assert f.read(5)==b'\x7fELF\x02'
recipes=app/'usr/shaders/draw-states.bin'
assert recipes.stat().st_size>0 and recipes.stat().st_size%264==0
for prefix in ('vs','ps'):
    assert any((app/'usr/shaders').glob(prefix+'_*.hlsl'))
for p in app.rglob('*'):
    if not p.is_file(): continue
    assert p.suffix.lower() not in ('.exe','.dll','.iso','.xbe','.gz','.xpr','.dds','.pyd'),p
    assert p.name!='MinorityReport' and 'x86_recomp.' not in p.name,p
    with p.open('rb') as f: assert f.read(2)!=b'MZ',p
symbols=subprocess.check_output(['nm','--defined-only',app/'usr/host.o'],text=True)
assert 'X86FuncMappings' not in symbols and '__imp__sub_00011000' not in symbols
print('PASS invalid ISO rejected, manifest schema, native payload checks')
