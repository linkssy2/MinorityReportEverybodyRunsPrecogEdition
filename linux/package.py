"""Stage an x86-64 AppImage. Never package the development game or translated objects."""
from pathlib import Path
import hashlib,json,shutil,subprocess,sys,tempfile
root=Path(__file__).resolve().parents[1]
build,deps,recomp,out=map(lambda x:Path(x).resolve(),sys.argv[1:])
out.mkdir(parents=True,exist_ok=True)
stage=Path(tempfile.mkdtemp(prefix='precog-',dir=out))
kit=stage/'usr'
kit.mkdir()
def copy(p,d):
    d.parent.mkdir(exist_ok=True,parents=True)
    shutil.copy2(p,d)
def headers(src,d):
    for p in src.rglob('*.h'): copy(p,d/p.relative_to(src))
def hashfile(p):
    h=hashlib.sha256()
    with p.open('rb') as f:
        while block:=f.read(1024*1024):h.update(block)
    return h.hexdigest()
objects=sorted((build/'CMakeFiles/MinorityReport.dir').rglob('*.cpp.o'))
private={'pc_controls.cpp.o','nicki_secondary.cpp.o','shoulder_pose.cpp.o'}
if not private<=set(p.name for p in objects): raise ValueError('Missing title objects')
objects=[p for p in objects if p.name not in private]
if any('x86_recomp' in p.name or 'x86_func_mapping' in p.name for p in objects): raise ValueError("Unexpected game code")
subprocess.run(['ld','-r','-S','-o',kit/'host.o',*objects,build/'sdl3/libSDL3.a',build/'glslang/glslang/libglslang.a',build/'glslang/glslang/libglslang-default-resource-limits.a',build/'glslang/SPIRV/libSPIRV.a',build/'glslang/glslang/libglslang.a'],check=True)
copy(recomp,kit/'xbe_recomp')
from toolchain import stage_tools
stage_tools(kit)
# Bundle Tk locally. The game and the managed setup path do not load Tk.
tk=build/'tk-runtime/usr'
if not tk.is_dir(): tk=Path('/usr')
libs=kit/'compiler/lib'
for name in ('tcl8.6','tk8.6'):
    shutil.copytree(tk/'share/tcltk'/name,kit/'tcltk'/name)
    copy(tk/f'lib/x86_64-linux-gnu/lib{name}.so',libs/f'lib{name}.so')
copy(tk/'lib/libBLT.2.5.so.8.6',libs/'libBLT.2.5.so.8.6')
copy(tk/'lib/x86_64-linux-gnu/libXss.so.1',libs/'libXss.so.1')
shutil.copytree(tk/'lib/python3.10/tkinter',libs/'python3.10/tkinter',ignore=shutil.ignore_patterns('test','__pycache__'))
for p in (tk/'lib/python3.10/lib-dynload').glob('_tkinter.*.so'):
    copy(p,libs/'python3.10/lib-dynload'/p.name)
for name in ('python3-tk','libtk8.6','libtcl8.6','tk8.6-blt2.5','libxss1'):
    copy(tk/'share/doc'/name/'copyright',kit/'licenses'/name)
copy(root/'launcher/assets/precog-cover-clean.png',kit/'cover.png')
copy(root/'linux/launcher.py',kit/'launcher.py')
copy(root/'launcher/linux/gitlab_release.py',kit/'gitlab_release.py')
copy(root/'config/game.toml',kit/'game.toml')
shutil.copytree(root/'sdk/xdk/4831',kit/'xdk/4831')
headers(root/'sdk/runtime/cpu',kit/'guest/cpu')
headers(root/'linux/vendor/runtime',kit/'include')
for file in ['platform.h','sdl_input.h']:copy(root/'linux'/file,kit/'include'/file)
for p in (deps/'imgui').glob('*.h'):copy(p,kit/'include'/p.name)
dep=root/'out/build/release/_deps'
shutil.copytree(dep/'tomlplusplus-src/include/toml++',kit/'include/toml++')
headers(dep/'sdl3-src/include/SDL3',kit/'include/SDL3')
subprocess.run(['cc','-Os','-s','-I',kit/'include',root/'linux/select_iso.c',build/'sdl3/libSDL3.a','-pthread','-lm','-ldl','-o',kit/'select-iso'],check=True)
shaders=build/'native-shaders'
if not all(any(shaders.glob(stage+'_*.hlsl')) for stage in ('vs','ps')):
    raise ValueError('Missing native Vulkan shader samples')
for p in shaders.glob('*.hlsl'):
    if not p.stem.startswith(('vs_','ps_')) or not p.stem[3:].isdigit():
        raise ValueError('Unexpected shader file')
    copy(p,kit/'shaders'/p.name)
copy(shaders/'draw-states.bin',kit/'shaders/draw-states.bin')
for p in (root/'src/common').glob('*.h'):
    if p.name!='clean_menu_font.h':copy(p,kit/'src/common'/p.name)
for file in ['common/pc_controls.cpp','game/shoulder_pose.h','game/shoulder_pose.cpp','game/nicki_secondary.cpp']:copy(root/'src'/file,kit/'src'/file)
for name in ['jog_animation','turn_animation','reload_animation','prepare_unarmed_locomotion','prepare_turn_pose','prepare_crouch_pose','prepare_nicki_pose','prepare_reload_pose']:
    copy(root/f'tools/{name}.py',kit/f'tools/{name}.py')
copy(root/'generated/private/precog_title_data.h',kit/'subtitle.h') # Project subtitle only
copy(root/'linux/prepare.py',kit/'prepare.py')
assets=root/'assets'
inputs=[assets/'default.xbe',assets/'shelle3.gz',*sorted((assets/'hero').glob('*.gz'))]
(kit/'inputs.json').write_text(json.dumps({p.relative_to(assets).as_posix():[p.stat().st_size,hashfile(p)] for p in inputs}))
for name,p in [('CACAO',root/'sdk/runtime/gpu/cacao/LICENSE.txt'),('SDK',root/'sdk/LICENSE'),('VulkanSDK',root/'linux/vendor/LICENSE'),('SDK-notices',root/'linux/vendor/THIRD_PARTY.txt'),('SDL',dep/'sdl3-src/LICENSE.txt'),('ImGui',deps/'imgui/LICENSE.txt'),('toml',dep/'tomlplusplus-src/LICENSE'),('glslang',deps/'glslang/LICENSE.txt'),('AppImage',deps/'appimage-license.txt')]:
    copy(p,kit/'licenses'/name)
(kit/'version').write_text(hashlib.sha256(''.join(hashfile(p) for p in sorted(kit.rglob('*')) if p.is_file()).encode()).hexdigest())
copy(root/'launcher/assets/precrime-icon.png',stage/'precog.png')
(stage/'.DirIcon').symlink_to('precog.png')
(stage/'precog.desktop').write_text('[Desktop Entry]\nType=Application\nName=Precog Edition\nExec=AppRun\nIcon=precog\nCategories=Game;\n')
(stage/'AppRun').write_text('#!/bin/sh\nbase="$(cd "${0%/*}/usr" && pwd -P)"\nexport LD_LIBRARY_PATH="$base/compiler/lib"\nexec "$base/compiler/bin/python3.10" -I -B "$base/prepare.py" "$@"\n')
(stage/'AppRun').chmod(0o755)
manifest=json.loads((root/'launcher/recomplauncher.json').read_text())
manifest['prepare']=dict(program=['Precog-Edition-Linux-x86_64.AppImage','AppRun'],args=['prepare','{input:game}'],label='Importing ISO, compiling game and preparing Vulkan shaders',done=['{data}/GameData/native-version'],keeps_copy=True)
manifest['start'].update(program=['Precog-Edition-Linux-x86_64.AppImage','AppRun'],args=['play'])
manifest['folders']['game']=[{'path':'{data}/GameData/assets'}]

(stage/'recomplauncher.json').write_text(json.dumps(manifest,indent=2))
runtime=deps/'runtime-x86_64'
image=out/'Precog-Edition-Linux-x86_64.AppImage'
with tempfile.TemporaryDirectory(dir=out) as tmp:
    sq=Path(tmp)/'fs'
    subprocess.run(['mksquashfs',stage,sq,'-noappend','-all-root','-no-progress','-comp','zstd','-processors','4'],check=True)
    final=Path(tmp)/image.name
    final.write_bytes(runtime.read_bytes()+sq.read_bytes())
    final.chmod(0o755)
    final.replace(image)
print(stage)
