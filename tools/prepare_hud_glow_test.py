"""Extract private generated font queues and the two native glare draw entries."""
from pathlib import Path
import re
from check_initializer_seeds import read

assert read(0x1eaf7e,8).hex() == 'e80d62ffff83c420'
names = [0x1ead90, 0x1eae90, 0x18e4d0, 0x19ff20]
source = '\n'.join(p.read_text() for p in Path('generated/game').glob('x86_recomp.*.cpp'))
parts = []
for address in names:
    start = source.index(f'X86_FUNC(__imp__sub_{address:08X}) {{')
    end = source.index('\nX86_WEAK_FUNC', start)
    parts.append(source[start:end].replace('__imp__sub_', 'sub_'))
code = '\n'.join(parts)
calls = sorted(set(re.findall(r'sub_([0-9A-F]{8})\(ctx, base\)', code)))
out = '// PRIVATE original title code; do not distribute.\n'
out += ''.join(f'X86_FUNC(sub_{address});\n' for address in calls) + code
for address in calls:
    if address not in {'001F43A0', '001E0FD0', '001E1190'} and int(address,16) not in names:
        out += f'\nX86_FUNC(sub_{address}){{CHECK(false);}}\n'
Path('analysis/hud_glow_native_fixture.inc').write_text(out)
print('Prepared native font queue and flare/glow entry fixtures')
