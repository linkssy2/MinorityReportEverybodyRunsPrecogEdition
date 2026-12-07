"""Pin world-frame boundaries against the private original executable."""
import tomllib
from pathlib import Path
import prepare_shoulder_run_root_test as original
assert original.read(0x23810,4)==bytes.fromhex('83ec1053')
assert original.read(0x244b2,5)==bytes.fromhex('a118f82d00')
cfg=tomllib.loads(Path('config/game.toml').read_text(encoding='utf-8-sig'))
for address,name in [(0x23813,'MinorityNickiPoseBegin'),(0x244b2,'MinorityNickiPoseEnd')]:
    assert [h for h in cfg['hook'] if h['at']==address]==[dict(at=address,call=name)]
print('PASS original Nicki world entry/exit instruction bytes and configured hook boundaries')
