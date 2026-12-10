"""Extract the original cached storage transition for an offline regression."""
from pathlib import Path
import re
import check_storage_contract
root = Path(__file__).resolve().parent.parent
source = (root/'generated/game/x86_recomp.46.cpp').read_text()
native = re.search(r'X86_FUNC\(__imp__sub_001C91B0\) \{.*?\n\}', source, re.S)[0].replace('__imp__sub_', 'sub_')
native += '\n' + re.search(r'X86_FUNC\(__imp__sub_001C6B80\) \{.*?\n\}', source, re.S)[0].replace('__imp__sub_', 'sub_')
targets = sorted(set(re.findall(r'\bsub_([0-9A-F]{8})\(ctx, base\)', native)))
stubs = '\n'.join(f'X86_FUNC(sub_{x}) {{ Unexpected(0x{x}); }}' for x in targets)
(root/'analysis/storage_phase_native.inc').write_text('// PRIVATE original-derived fixture; do not distribute.\n'+stubs+'\n'+native)
