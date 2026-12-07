"""Read-only original-resource audit for an in-place character switch.

Does not load guest resources, change saves, or expose an unverified switch.
"""
import ast
import gzip
import hashlib
import json
import re
import struct
from pathlib import Path

from check_initializer_seeds import read, root
from jog_animation import Ebf

# Reuse the existing pack reader without running its artwork-generation module.
tree = ast.parse((root / 'tools/prepare_unarmed_locomotion.py').read_text())
reader = ast.Module(body=[n for n in tree.body if isinstance(n, ast.FunctionDef)
                         and n.name in ('u', 'package')], type_ignores=[])
namespace = dict(gzip=gzip, struct=struct)
exec(compile(reader, 'existing private pack reader', 'exec'), namespace)
package = namespace['package']
roster = ('precrime', 'nara', 'nikki', 'moseley', 'clown', 'super',
          'gijohn', 'convict', 'robot', 'zombie', 'lizard')
packs = {}
rows = []
for name in roster:
    path = root / 'assets/hero' / (name + '.gz')
    packed = path.read_bytes()
    entries = package(packed)
    folded = {key.lower(): value for key, value in entries.items()}
    assert len(folded) == len(entries), name
    rigs = [key for key in entries if key.lower().endswith('.ebf')]
    assert len(rigs) == 1, (name, rigs)
    nodes = Ebf(entries[rigs[0]]).parse()
    packs[name] = folded
    rows.append(dict(name=name, archive_sha256=hashlib.sha256(packed).hexdigest(),
                     entries=len(entries), expanded_bytes=sum(map(len, entries.values())),
                     rig=rigs[0], nodes=len(nodes),
                     hierarchy=[dict(name=n['tail'][0], parent=n['parent']) for n in nodes]))

conflicts = []
for i, left in enumerate(roster):
    for right in roster[i+1:]:
        common = packs[left].keys() & packs[right].keys()
        different = sorted(key for key in common if packs[left][key] != packs[right][key])
        conflicts.append(dict(left=left, right=right, shared_names=len(common),
                              different_payload_names=different))

# Pin the original selector store and the loader's unload-before-publish sequence.
assert read(0x97629, 6) == bytes.fromhex('89156cdb2d00')
assert read(0x98044, 5) == bytes.fromhex('a16cdb2d00')
assert read(0x98080, 5) == bytes.fromhex('e82bfcffff')
assert read(0x9808b, 6) == bytes.fromhex('893568db2d00')
source = (root / 'generated/game/x86_recomp.13.cpp').read_text()
functions = {}
for address in (0x975f0, 0x97cb0, 0x97fb0, 0x98250):
    body = re.search(r'X86_FUNC\(__imp__sub_' + f'{address:08X}' + r'\) \{.*?\n\}', source, re.S)
    assert body, hex(address)
    instructions = re.findall(r'^\s*// ([0-9A-F]{8} .*)$', body[0], re.M)
    functions[f'{address:08X}'] = instructions
output = root / 'analysis/live-hero-switch'
output.mkdir(exist_ok=True)
(output / 'resource-audit.json').write_text(json.dumps(dict(
    roster=rows, pairwise_resource_names=conflicts, native_instructions=functions,
    live_switch_verified=False, game_state_modified=False,
    unresolved=['separate resource ownership and rollback',
                'bone/animation binding for differing skeletons',
                'weapon, physics and scripted attachment ownership',
                'repeat switching and level teardown lifetime']), indent=2) + '\n')
for row in rows:
    print(f"{row['name']}: {row['nodes']} rig nodes, {row['entries']} resources")
print('Pairs with same-name/different-payload resources:',
      sum(bool(pair['different_payload_names']) for pair in conflicts))
print('PASS original selector/loader sequence and all11 resource inventories; live switching NOT established.')
