from pathlib import Path
import tomllib
from verify_ambient_occlusion import read
hooks={0x1e76e5:('d980440200008b88','MinorityGraphicsProjectionBegin'),0x1e78c3:('a1ac982d008b9080','MinorityGraphicsProjectionEnd'),0x1cc780:('83ec08892510f82d','MinorityGraphicsHudBegin'),0x1cc96d:('c39090f644240401','MinorityGraphicsHudEnd'),0x1e240d:('8b48588b726483c4','MinorityGraphicsQuad'),0x1eae7b:('e81063ffff83c420','MinorityGraphicsText')}
c=tomllib.loads(Path('config/game.toml').read_text(encoding='utf-8-sig'))
hooks[0x1cc90b]=('8b8fd8000000c1e90b','MinorityGraphicsHudCenter')
hooks[0x1eaf7e]=('e80d62ffff83c420','MinorityGraphicsHudText')
hooks[0x161134]=('e837fe070089442414','MinorityGraphicsDistortionProjection')
for at,(hexbytes,name) in hooks.items():
 assert read(at,len(bytes.fromhex(hexbytes)))==bytes.fromhex(hexbytes),(hex(at),name)
 assert any(h['at']==at and h['call']==name for h in c['hook'])
 sources=[p.read_text() for p in Path('generated/game').glob('x86_recomp.*.cpp') if name in p.read_text()]
 assert len(sources)==1
 text=sources[0];positions=[m.start() for m in __import__('re').finditer(name+r'\(ctx, base\)',text)];assert any(f'// {at:08X}' in text[pos:pos+220] for pos in positions)
print('PASS nine graphics hooks: original XBE bytes, config and generated positions; distortion projection and corner HUD isolation')
