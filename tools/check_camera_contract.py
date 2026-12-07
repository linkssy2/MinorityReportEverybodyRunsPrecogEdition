"""Pin camera-led shoulder framing to Minority Report's original XBE."""
import hashlib
import check_fov_contract  # Same active hero, mode, flow and letterbox ownership.
from check_initializer_seeds import read, cfg

hooks = {h['at']: h['call'] for h in cfg['hook']}
assert hooks[0x4335e] == 'MinorityShoulderPosition'
assert hooks[0x4350d] == 'MinorityShoulderCollisionTransition'
assert next(h for h in cfg['hook'] if h['at']==0x4350d)['on_true']==0x43534
assert hooks[0x438ae] == 'MinorityShoulderPublish'
assert hooks[0x438b3] == 'MinorityShoulderLook'
assert hooks[0x438c3] == 'MinorityShoulderLookDone'
assert hooks[0x43a2a] == 'MinorityShoulderCornerReset'
assert next(h for h in cfg['hook'] if h['at']==0x43a2a)['on_true']==0x43a41
assert all(site not in hooks for site in (0x3ea8a, 0x3ef08, 0x42dca))
# Whole original functions pin the stack-local liveness and both collision routes,
# plus the native orientation builder consumed by the executable fixture.
for address, size, digest in [
    (0x424d0, 0x160e, '5a349d9c63d4d77b5a33f756b46bad95bb2613aae70aa57b9638f802a987e6b0'),
    (0x3de00, 0x81, '3d67b03cc4689589f2975592ffb21c2fe774395a9c73cd180273c083a2c29d67'),
    (0x3e6a0, 0x64, 'aca4c6bc84e630b9fe1f0165d1687bb1b2c9b6f3ae022c3c4d5f05824f8e36a4'),
    (0x416b0, 0x5d0, 'f18238a46c756ad93cd944b5df1c1851c3f2dbe9111dd05d11df92be81bc2793'),
    (0x3fd30, 0x150, 'e0c47951760f105205a0ef6de598b78f2f9300c7334da45bd3e26bf5ce715ecc'),
    (0x29a50, 0x22d, 'b4e047788e268fc805796bcad176bf67d81458a8f8f9c518347d617dcfd1871f'),
    (0x35c20, 0x52, 'dbf5dd596c4ca11e926c4b193c0f323e6a051db13fdfada8f651778b9204103e'),
    (0x4f450, 0x67, '4cd94ebe73e86781ee221f982f21bbbe6604a1a162dd10bca3b1689dd5b65561'),
    (0xaec10, 0x104, 'eecc422d8fc5aac064b13fcd0f9858084cc06546402a95fbacca9bb82df5b30f'),
]:
    assert hashlib.sha256(read(address, size)).hexdigest() == digest, hex(address)
for address, expected in {
    0x424d0: '81ec0c010000535657894c240c',
    0x42709: 'd99424b4000000d95c2420d9442458d8442450d99424b8000000d95c246cd944244cd884249c000000d99424bc000000d95c2440',
    0x4335e: '8b1540642800d98424b4000000d98424b80000008b8424bc000000',
    0x433c8: '8b54240c83ba2c020000020f845b010000',
    0x43419: '8d4424145051',
    0x4345d: 'e86e7b0000',
    0x43477: '8d5424105250',
    0x434f6: 'e8257b0000',
    0x434fb: '83f80275348b4c240c83b92c020000027427680000803fe889b1ffff8b44240c8b4c24748b54247805d403000089088b4c247c895004894808',
    0x438a6: '51d958088b4c2410e87dc4ffff',
    0x438b3: '8b4c240c8d911402000052e83da5ffff8b4c240c',
    0x438d6: 'ff90d8020000',
    0x43a26: '84c074178b4c240ce87ddcffff8b44240c8188cc02000080000000',
}.items():
    expected = bytes.fromhex(expected)
    assert read(address, len(expected)) == expected, hex(address)
print('PASS: original shoulder seams, native collision anchor/transition, corrected-position history publisher and temporary look-at contracts')

