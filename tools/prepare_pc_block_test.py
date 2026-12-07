"""Extract the original normal block/grab decision and command constructors."""
from pathlib import Path
import re, hashlib, json
import prepare_pc_crouch_test as original

hooks = {0x54405: ('MinorityPcBlockPress', 0x54494),
         0x5440d: ('MinorityPcGrabTarget', 0x5441d),
         0x54494: ('MinorityPcGrabNoBlock', 0x544c9),
         0x544e8: ('MinorityPcBlockHeld', None)}
for address, (name, target) in hooks.items():
    expected = dict(at=address, call=name)
    if target: expected['on_true'] = target
    assert [h for h in original.cfg['hook'] if h['at'] == address] == [expected]
assert hashlib.sha256(original.read(0x543f6, 0x11d)).hexdigest() == '6af6b6097b6a528cc4f122a2a5a906ec7b3263cb5cafd4cf33b6e49072fbf743'

def function(address):
    m = re.search(r'X86_FUNC\(__imp__sub_'+f'{address:08X}'+r'\) \{.*?\n\}', original.sources, re.S)
    assert m, hex(address)
    return m[0].replace('__imp__sub_', 'sub_')

body = function(0x54040)
body = re.sub(r'\tX86_SAVE_FLAGS\(\);\n\t(?:\{ bool hook = )?MinorityPc(?:BlockPress|GrabNoBlock|BlockHeld|GrabTarget)\(ctx, base\);[^\n]*\n', '', body)
assert not re.search(r'MinorityPc(?:BlockPress|GrabNoBlock|BlockHeld|GrabTarget)\(', body)
start = body.index('\t// 000543F6 ')
end = body.index('\t// 00054513 ')
piece = body[start:end]
piece = re.sub(r'loc_00054513:\s*$', '', piece)
if 'loc_0005441D:' not in piece: piece = piece.replace('\t// 0005441D ', 'loc_0005441D:\n\t// 0005441D ')
for address, (name, target) in hooks.items():
    marker = f'\t// {address:08X} '
    call = f'if ({name}(ctx, base)) goto loc_{target:08X};' if target else f'{name}(ctx, base);'
    insertion = '\tif(native_hooks) { X86_SAVE_FLAGS(); '+call+' cf=ctx.cf; zf=ctx.zf; sf=ctx.sf; of=ctx.of; pf=ctx.pf; }\n'
    piece = piece.replace(marker, insertion+marker)
for a, end_address in ((0x54a0c, 0x54a34), (0x54c01, 0x54c25)):
    begin = body.index(f'loc_{a:08X}:')
    if end_address == 0x54c25: tail = body[begin:body.rfind('\n}')]
    else: tail = body[begin:body.index(f'\t// {end_address:08X} ')]
    piece += '\n'+tail
calls = set(int(x,16) for x in re.findall(r'sub_([0-9A-F]{8})\(ctx, base\)',piece))
out = ['// PRIVATE original54040 decision slice and unchanged native command constructors.\n']
out += [f'X86_FUNC(sub_{a:08X});\n' for a in sorted(calls)]
out += ['X86_FUNC(NativeBlockDecision) {\nX86_LOAD_FLAGS(); uint32_t ca=0,cb=0;\n', piece,
        '\nloc_00054513: return;\n}\n', function(0x55f70)+'\n', function(0x55fa0)+'\n']
trace_hooks = {0x5832b: 'MinorityPcGrabRequestTarget', 0x5839f: 'MinorityPcGrabQueryTrace', 0x583d0: 'MinorityPcGrabRequestTrace'}
assert hashlib.sha256(original.read(0x58310, 0xd5)).hexdigest() == '123c2a4271abb6b251678753b5c6e01d65fc3ea8aab97c1ee0cfaaa14a5fd651'
for address, name in trace_hooks.items():
    assert [h for h in original.cfg['hook'] if h['at'] == address] == [dict(at=address, call=name)]
grab = function(0x58310)
grab = re.sub(r'\tX86_SAVE_FLAGS\(\);\n\tMinorityPcGrab(?:QueryTrace|RequestTrace|RequestTarget)\(ctx, base\);[^\n]*\n', '', grab)
assert 'MinorityPcGrab' not in grab
for address, name in trace_hooks.items():
    marker = f'\t// {address:08X} '
    grab = grab.replace(marker, '\tif(native_hooks) { X86_SAVE_FLAGS(); '+name+'(ctx, base); cf=ctx.cf; zf=ctx.zf; sf=ctx.sf; of=ctx.of; pf=ctx.pf; }\n'+marker)
out += ['X86_FUNC(sub_00035C20);\nX86_FUNC(sub_00147B30);\n', grab+'\n']
Path('analysis/pc_block_native_fixture.inc').write_text(''.join(out))
Path('analysis/pc-block-native-witness.json').write_text(json.dumps(dict(
    hooks={hex(a): [n,hex(t) if t else None] for a,(n,t) in hooks.items()},
    original_slice='0x543F6..0x54513', command_constructors=['0x55F70','0x55FA0'],
    grab_request='original58310 including obstruction result and type12 construction',
    trace_hooks={hex(a): n for a,n in trace_hooks.items()},
    boundaries=['native target lookup/eligibility fixture','obstruction result and property lookup','command allocator/enqueue','post-command grapple execution not simulated'],
),indent=2)+'\n')
print('PASS original54040 block/grab decision bytes/config, native branches and block command constructors')
