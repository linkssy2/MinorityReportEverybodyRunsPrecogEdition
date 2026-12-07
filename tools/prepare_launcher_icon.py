"""Encode the approved transparent artwork as a multi-resolution Windows icon."""
from pathlib import Path
import hashlib, json
from PIL import Image

root = Path(__file__).resolve().parents[1]
source = root / 'launcher/assets/precrime-icon.png'
target = source.with_suffix('.ico')
image = Image.open(source).convert('RGBA')
assert image.width == image.height and image.getchannel('A').getextrema() == (0, 255)
sizes = [(n, n) for n in (16, 24, 32, 48, 64, 128, 256)]
image.save(target, format='ICO', sizes=sizes)
decoded = Image.open(target)
assert decoded.ico.sizes() == set(sizes)
for size in sizes:
    frame = decoded.ico.getimage(size)
    assert frame.size == size and frame.getchannel('A').getextrema() == (0, 255)
report = dict(source=str(source), icon=str(target), sizes=sizes,
              source_sha256=hashlib.sha256(source.read_bytes()).hexdigest(),
              icon_sha256=hashlib.sha256(target.read_bytes()).hexdigest())
(root / 'analysis/launcher/icon-verification.json').write_text(json.dumps(report, indent=2)+'\n')
print('PASS: transparent icon encoded and decoded at all seven Windows sizes.')
