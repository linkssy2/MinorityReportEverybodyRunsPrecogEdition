"""Joint preview of the original Xbox sampler output; no authoring imports."""
from pathlib import Path
import json, math, struct
from PIL import Image, ImageDraw, ImageFont

root = Path(__file__).resolve().parents[1]
directory = root / 'analysis/live-activation-20261119'
layout = json.loads((directory / 'turn-preview-layout.json').read_text())
data = (directory / 'turn-native-positions.bin').read_bytes()
assert len(data) == 54 * 241 * 59 * 12
names = layout['bones']; parents = layout['parents']; index = {n: i for i, n in enumerate(names)}
font_path = 'C:/Windows/Fonts/arial.ttf'
small = ImageFont.truetype(font_path, 14); normal = ImageFont.truetype(font_path, 18)
large = ImageFont.truetype(font_path, 25)
keep = ['PELVIS', 'SPINE', 'SPINE1', 'SPINE2', 'NECK', 'HEAD']
keep += [s + '_' + p for s in ('L', 'R') for p in ('CLAVICLE', 'UPPERARM', 'FOREARM', 'HAND', 'THIGH', 'CALF', 'FOOT', 'TOE0')]

def pose(clip, phase):
    frame = min(240, max(0, round(phase * 240)))
    return [struct.unpack_from('<3f', data, ((clip * 241 + frame) * 59 + b) * 12) for b in range(59)]

def panel(source, variant, cycle_phase, width=280, height=280):
    clip = 36 + source if variant == 0 else source * 2 + (variant == 1)
    phase = cycle_phase / layout['cycles'][source * 2]
    points = pose(clip, phase); original = pose(36 + source, phase)
    image = Image.new('RGB', (width, height), '#111923'); draw = ImageDraw.Draw(image)
    feet = [index[s + '_TOE0'] for s in ('L', 'R')]
    floor = min(pose(36 + source, 0)[b][1] for b in feet)
    def xy(p): return (width * .49 + 103 * (p[0] - .75 * p[2]), height - 42 - 103 * (p[1] - floor + .12 * p[2]))
    draw.line([xy((-.9, floor, 0)), xy((.9, floor, 0))], fill='#34404b', width=1)
    for b in keep:
        i = index[b]; parent = parents[i]
        if parent < 0: continue
        if variant and b.split('_')[-1] in ('THIGH', 'CALF', 'FOOT', 'TOE0'):
            draw.line([xy(original[parent]), xy(original[i])], fill='#4b5560', width=2)
        color = '#60c4ff' if b.startswith('L_') else '#ffb464' if b.startswith('R_') else '#cbd5df'
        draw.line([xy(points[parent]), xy(points[i])], fill=color, width=4)
        x, y = xy(points[i]); draw.ellipse((x-2, y-2, x+2, y+2), fill=color)
    label = 'RETAIL' if not variant else 'LEFT PIVOT' if variant < 0 else 'RIGHT PIVOT'
    draw.text((10, 8), label, font=normal, fill='white')
    draw.text((10, 32), f'Cycle {cycle_phase:.2f}', font=small, fill='#9daaba')
    draw.text((10, height-24), 'L leg blue / R leg orange', font=small, fill='#9daaba')
    return image

sources = (0, 7, 17)
phases = (0, .16, .32, .50, .66, .82)
sheet = Image.new('RGB', (1680, 1920), '#080f17'); draw = ImageDraw.Draw(sheet)
draw.text((15, 12), 'Native packed turn poses - original upper body and fixed actor root', font=large, fill='white')
draw.text((15, 47), 'Gray lower-body ghost is retail at the same phase. Native solver output; no skinning or runtime turn acceptance implied.', font=normal, fill='#aab7c5')
for group, source in enumerate(sources):
    for direction_row, direction in enumerate((-1, 1)):
        for col, phase in enumerate(phases):
            sheet.paste(panel(source, direction, phase), (col*280, 120+group*600+direction_row*280))
    draw.text((10, 87+group*600), layout['names'][source], font=normal, fill='#c5d5e6')
sheet.save(directory / 'turn-native-preview-sheet.png')

frames = []
for frame in range(48):
    image = Image.new('RGB', (840, 1010), '#080f17'); draw = ImageDraw.Draw(image)
    draw.text((12, 10), 'Native sampler / fixed actor root / retail | left | right', font=normal, fill='white')
    for row, source in enumerate(sources):
        for column, variant in enumerate((0, -1, 1)):
            image.paste(panel(source, variant, frame/48), (column*280, 70+row*310))
        draw.text((10, 47+row*310), layout['names'][source], font=normal, fill='#c5d5e6')
    frames.append(image)
frames[0].save(directory / 'turn-native-preview.gif', save_all=True, append_images=frames[1:], duration=20, loop=0)
print('PASS native packed joint sheet and animated retail/left/right comparisons; fixed actor root, no skinning')
