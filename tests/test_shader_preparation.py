"""Exercise the actual preparation executable against isolated shader/cache fixtures."""
from pathlib import Path
import hashlib,json,shutil,subprocess,uuid
ROOT=Path(__file__).resolve().parents[1]
source=ROOT/'out/build/windows'
fixture=ROOT/'analysis/launcher'/('shader-preparation-check-'+uuid.uuid4().hex)
fixture.mkdir();shutil.copytree(source/'shader-sources',fixture/'shader-sources')
helper=source/'Precog Shader Prep.exe'
catalog=json.loads((ROOT/'analysis/launcher/shader-prep-catalog.json').read_text())
count=len(catalog['programs'])
assert count>=50
assert {p['profile'] for p in catalog['programs']}=={'vs_5_0','ps_5_0','gs_5_0','cs_5_0'}
assert {
    'FFX_CACAO_PrepareNativeDepthsAndMips', 'FFX_CACAO_PrepareNativeNormals',
    'FFX_CACAO_GenerateQ2', 'FFX_CACAO_EdgeSensitiveBlur2', 'FFX_CACAO_Apply'
} <= {p['entry'] for p in catalog['programs']}
def run(name,success=True):
    result=subprocess.run([str(helper),str(fixture)],capture_output=True,text=True,timeout=60)
    (fixture/(name+'.log')).write_text(result.stdout+result.stderr)
    assert (result.returncode==0)==success,(name,result.returncode,result.stdout,result.stderr)
    return result.stdout
assert f'cache_hits=0 compiled={count}' in run('cold')
assert f'cache_hits={count} compiled=0' in run('warm')
record=next((fixture/'cache/d3dcompile-v1').glob('*.bin'));before=record.read_bytes();record.write_bytes(b'corrupt')
assert f'cache_hits={count-1} compiled=1' in run('repair')
assert record.read_bytes()==before
shader=next((fixture/'shader-sources').glob('*.hlsl'));original=shader.read_bytes();shader.write_bytes(original+b'\n')
run('source-corrupt',False);shader.write_bytes(original)
saved=fixture/'held-source.hlsl';shader.rename(saved);run('source-missing',False);saved.rename(shader)
assert f'cache_hits={count} compiled=0' in run('restored')
# Compiler identity changes intentionally invalidate prior production caches.
# Compare a second cold preparation instead of depending on a developer's cache.
reference=fixture/'reference';shutil.copytree(source/'shader-sources',reference/'shader-sources')
result=subprocess.run([str(helper),str(reference)],capture_output=True,text=True,timeout=60)
(fixture/'reference.log').write_text(result.stdout+result.stderr)
assert result.returncode==0 and f'cache_hits=0 compiled={count}' in result.stdout
reference_cache=reference/'cache/d3dcompile-v1'
shared=list((fixture/'cache/d3dcompile-v1').glob('*.bin'))
assert len(shared)==count
assert all(p.read_bytes()==(reference_cache/p.name).read_bytes() for p in shared)
# Exercise the installation entry point used by both launchers, including an
# older helper's receipt. A failed preparation must never leave PLAY enabled.
installed=fixture/helper.name
shutil.copy2(helper,installed)
shutil.copy2(source/'d3dcompiler_47.dll',fixture/'d3dcompiler_47.dll')
def install(option,expected=0):
    result=subprocess.run([str(installed),option],capture_output=True,text=True,timeout=60)
    with (fixture/'installation.log').open('a') as log:log.write(option+'\n'+result.stdout+result.stderr+f'EXIT {result.returncode}\n')
    assert result.returncode==expected,(option,result.stdout,result.stderr)
    return result.stdout
receipt=fixture/'cache/shader-install-v1.txt'
install('--check-install',2)
install('--install');install('--check-install')
receipt.write_text('v1:previous-build:previous-compiler\n')
install('--check-install',2)
shader.write_bytes(b'corrupt');install('--install',1)
assert not receipt.exists()
shader.write_bytes(original);install('--install');install('--check-install')
report=dict(helper_sha256=hashlib.sha256(helper.read_bytes()).hexdigest(),cold_compiled=count,warm_hits=count,independent_cache_byte_matches=len(shared),corrupt_cache_repaired=True,missing_and_corrupt_source_rejected=True,installation_receipt_upgrade_failure_retry_passed=True,evidence=str(fixture))
(ROOT/'analysis/launcher/shader-preparation-final.json').write_text(json.dumps(report,indent=2)+'\n')
print(f'PASS actual helper: {count} cold compiles, {count} warm hits, {len(shared)} byte-identical independent cache entries, corrupt-cache repair, missing/corrupt sources fail.')
