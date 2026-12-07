"""Connect original logical input, contextual selector and native grab request."""
from pathlib import Path
import prepare_shoulder_lock_test
import prepare_pc_block_test as block

Path('analysis/pc_contextual_grab_native_fixture.inc').write_text(
    '// PRIVATE original target-controller and bitset accessors.\n'+
    block.function(0x29390)+'\n'+block.function(0x1171f0)+'\n'+
    'void LoadGrabConstants(){\n'+''.join(f'W(0x{a:x},0x{int.from_bytes(block.original.read(a,4),"little"):x}u);\n' for a in (0x287790,0x287794,0x2875b8,0x2875bc,0x2875c0,0x2875c4))+'}\n')
print('PASS contextual grab original query/input/request helpers prepared')
