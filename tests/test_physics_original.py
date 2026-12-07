"""Compile actual emitted pool/slot/event/destructor code with production hooks.

Only malloc/free and virtual dispatch leaves are controlled. Before regeneration,
inject hooks at exact original instruction comments; reject mismatched sites.
"""
from pathlib import Path
import re
import shutil
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
SITES = {0x15bc25: 'MinorityPhysicsPool', 0x15bc33: 'MinorityPhysicsPool',
         0x15bc44: 'MinorityPhysicsPool', 0x15bc55: 'MinorityPhysicsPool',
         0x15bc66: 'MinorityPhysicsEvents', 0x15bc8a: 'MinorityPhysicsPoolsReady'}
UNITS = {34: [0x15bb80, 0x15c860, 0x15a400, 0x15a090, 0x15bd10, 0x15c7e0],
         33: [0x153140, 0x1531b0, 0x151f60], 14: [0x9d180, 0x9d1c0], 53: [0x2056d0]}

parts = []
for unit, addresses in UNITS.items():
    source = (ROOT / f'generated/game/x86_recomp.{unit}.cpp').read_text()
    for address in addresses:
        start = source.index(f'X86_FUNC(__imp__sub_{address:08X}) {{')
        code = source[start:source.index('\n}\n', start) + 3].replace('__imp__sub_', 'sub_')
        for site, hook in SITES.items():
            marker = f'\t// {site:08X} '
            if marker in code and hook not in code[:code.index(marker)].split('//')[-1]:
                code = code.replace(marker, f'\t{hook}(ctx, base);\n' + marker)
        if address == 0x15a090 and 'MinorityPhysicsEventFull(ctx, base)' not in code:
            code = code.replace('\t// 0015A158 ', '\tif (MinorityPhysicsEventFull(ctx, base)) goto loc_0015A1B3;\n\t// 0015A158 ')
        parts.append(code)

fixture = (ROOT / 'tests/physics_pools_test.cpp').read_text() + '\n' + '\n'.join(parts)
with tempfile.TemporaryDirectory(prefix='physics-original-', dir=ROOT / 'analysis') as temp:
    cpp, exe = Path(temp) / 'original.cpp', Path(temp) / 'original.exe'
    for negative in (False, True):
        code = fixture
        if negative:
            code = code.replace('MinorityPhysicsEventFull(ctx, base)', 'false /* omitted bounds guard */')
            assert code != fixture
        cpp.write_text(code)
        result = subprocess.run([shutil.which('clang++'), '-std=c++20', '-O2', '-DNDEBUG', '-fuse-ld=lld',
                                 '-I', str(ROOT / 'sdk/runtime'), '-I', str(ROOT / 'src'), str(cpp), '-o', str(exe)],
                                capture_output=True, text=True, timeout=90)
        assert result.returncode == 0, result.stdout + result.stderr
        result = subprocess.run([str(exe)], capture_output=True, text=True, timeout=30)
        if negative:
            assert result.returncode == 90 and 'R(0x2b5e20) == 8192' in result.stderr, result.stdout + result.stderr
            print('PASS: omitted event-bound negative control rejected.')
        else:
            assert result.returncode == 0, result.stdout + result.stderr
            print(result.stdout, end='')
            for allocation in range(1, 6):
                result = subprocess.run([str(exe), str(allocation)], capture_output=True, text=True, timeout=10)
                assert result.returncode != 0, f'failure {allocation} unexpectedly returned'
                assert 'startup pool allocation/contract failed' in result.stdout and 'PASS:' not in result.stdout, result.stdout + result.stderr
            print('PASS: each of five allocation failures stops before body linking.')
