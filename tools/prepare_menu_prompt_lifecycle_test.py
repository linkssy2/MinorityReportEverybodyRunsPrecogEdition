"""Private original icon-pool enqueue/render/reset lifecycle evidence."""
from pathlib import Path
import hashlib, re, sys
sys.path.insert(0, str(Path(__file__).resolve().parent))
from check_initializer_seeds import read, root

for begin,end,expected in [
    (0x1cd3a0,0x1cd3ec,'758c67b37e92a814e1fe98cb7384c82d6041ad7499182a7e5cbf9381a8117ee4'),
    (0x1cdb50,0x1cdcad,'d3c0dd3883015c454ad2906e1ad167d328f74ffd97be388c0782a9429045a533'),
    (0x1c0c60,0x1c0cdd,'7657c45713a2f13f323b7cb75c25f21f709de03ad8fa6542061059ae434819ae'),
    (0x1c0d22,0x1c0d53,'e772a5c137af1f674fd2069902d6465f8517acab02a04a1f92643eed1c8dd7fc'),
]:
    assert hashlib.sha256(read(begin,end-begin)).hexdigest() == expected, hex(begin)
source = '\n'.join(p.read_text() for p in (root/'generated/game').glob('x86_recomp.*.cpp'))
parts = {int(m[1],16):m[0].replace('__imp__sub_','sub_') for m in re.finditer(r'X86_FUNC\(__imp__sub_([0-9A-F]+)\) \{.*?\n\}',source,re.S)}
native = parts[0x1cd3a0] + '\n' + parts[0x1cdb50]
native = re.sub(r'\tX86_SAVE_FLAGS\(\);\n\t\{ bool hook = MinorityInputPrompt[^\n]+\n', '', native)
assert 'Minority' not in native
(root/'analysis/menu_prompt_lifecycle_fixture.inc').write_text('// PRIVATE original executable-derived fixture. Do not distribute.\n'+native+'\n')
print('PASS prepared original icon-pool enqueue, native draw and immediate consumed-bit reset; no game launched.')
