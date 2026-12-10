"""Pin automatic PC device selection to this title's original native menu actions."""
import struct
import hashlib
from check_initializer_seeds import read, cfg

hooks = {h['at']: h['call'] for h in cfg['hook']}
assert cfg['functions']['0x001BCE70'] == 'storage_panel_action'
assert hooks[0x1bf400] == 'MinorityStorageSelect'
assert hooks[0x1bdd81] == 'MinorityStorageBack'
assert hooks[0x1c010c] == 'MinorityStorageLoadReady'
assert hooks[0x1bfdf4] == 'MinorityStorageSlotsReady'
assert next(h for h in cfg['hook'] if h['at'] == 0x1bfdf4)['on_true'] == 0x1bfde8
assert next(h for h in cfg['hook'] if h['at'] == 0x1c010c)['on_true'] == 0x1bfdc0
for begin, end, digest in [
    # Empty-load predicate, native one-choice notice, Back and inert dialog result.
    (0x1c6b80, 0x1c6bab, '8ed89095d5494ca39052864363105b5454bf172ffb3c8bd7e639653ab2bcabac'),
    (0x1c7ea0, 0x1c7f58, '89825a105bbe6ce5496fbb5c3c60c4a326671d202cb48fd608171ed52dfe39d1'),
    (0x1b1380, 0x1b147b, '4f92321b585a69d3d410ff178fc535b35c478584fa783e2c0fa39c418753932b'),
    (0x1be246, 0x1be291, 'c5366e97f51698f954837ff5c75754169dbb3c5ae5c89c8b13e197c72e500c59'),
    (0x1bff6e, 0x1bffb6, '65962fc1cf6ca5ad91ba6405112bc22a1adaf054c78d05bcd693db0d6c5b7573'),
    # Phase 0 cached enumeration returns Pending with phase=2; phase 2 always
    # completes the operation or advances to the native error-dialog phase.
    (0x1c91b0, 0x1c9414, '0b374c9c1ea2b84f775ba9fba83dca9a800a2740061df97187f7d62ee65ccd9b'),
    (0x1c0090, 0x1c0111, '6d84954bc638386a204058f94e8e0c1766becf6579bbea2207756efb5414fab6'),
    (0x1bfde8, 0x1bfe09, '7b26397209462a8f4965ed609032228e7fe111913efa47435fdfa60d3a0379bc'),
    (0x1bd600, 0x1bd68d, '23eddacfa106e9b0adefe00e5c8e6b087a417936503ce716fdccef02e5e385d3'),
]:
    assert hashlib.sha256(read(begin, end-begin)).hexdigest() == digest
for address, expected in {
    0x1bf3f3: '83f8040f85ad0400008b5424308d42fe83f8090f879d040000ff2485d8f81b00',
    0x1bf85c: '528bcee8bcf7ffff83f803742183f802753b',
    0x1bf057: 'e914deffff',
    0x1bce70: '83ec60535556578b7c247483ff068bf10f85910e00008b86bc0a00008b40088d48f283f939',
    0x1bd3ca: '8b8ec40a00008b15e0f62e0069c93c4100008a84111c41000084c00f847e0f0000',
    0x1bd427: '8b96c40a0000a1e0f62e0083c4048990404100008b0de0f62e006a08e838980000',
    0x1bd600: '8b96c40a0000a1e0f62e0069d23c4100008a8c021c41000084c90f84490d0000',
    0x1bd65c: '8b8ec40a00008b15e0f62e0083c404898a404100008b0de0f62e006a07e802960000',
    0x1bdd17: '83ff070f85e70600008b86480500008b482c8b96700500008b3c918b4708',
    0x1bdd7e: '8b7f088d47f283f8350f87120e00000fb68848ef1b00ff248d10ef1b',
    0x1be09d: '8bbe680500006a278bcfe8a42f00006a28e9ef010000',
    0x1be291: '8bbe680500006a0d8bcfe8b02d00006a0e33db899e4c050000899e700500',
    0x1be0b3: '83becc0a0000070f853601000083bed00a0000037544',
    0x1be246: '8b8e68050000bd0200000055e8f92d000089864805000089ae7005000089ae4c050000',
    0x1b69b6: 'bb01000000895f1cb804000000895e1c89471889461833ed',
    0x1b69d0: '85ed0f85800000008b0da0082e0068988d2b00',
    0x1b6b1d: '453beb0f8caafeffff',
    0x1b2fe3: '8b15e0f62e008a84161c4100008bcf8b3c99884718',
    0x1c6c80: '8b442404898150410000c7815441000000000000c6814e41000001c20400',
    0x1c93fd: 'c78650410000ffffffff',
    0x1ba8a0: '8b467c3bc357740583f8027556',
    0x1bfd3a: '8b8d3c0500008a410484c0746e8a864c41000084c07464',
    0x1bff40: '8b8dfc0400008a410484c00f8446090000',
    0x1bf943: '8b85f40a00008a400483cfff33db84c0be01000000',
    0x1c0d3e: '8908578bcd895004e855e3ffff',
}.items():
    expected = bytes.fromhex(expected)
    assert read(address, len(expected)) == expected, hex(address)

assert struct.unpack('<I', read(0x1bf084 + 3 * 4, 4))[0] == 0x1bf057  # panel state4
actions = struct.unpack('<10I', read(0x1bf8d8, 40))
assert actions[6 - 2] == 0x1bf85c and actions[7 - 2] == 0x1bf87d
for page, target in {0xe: 0x1bd600, 0x28: 0x1bd3ca, 0x2a: 0x1bd457, 0x2c: 0x1bd68d}.items():
    index = read(0x1beed4 + page - 0xe, 1)[0]
    assert struct.unpack('<I', read(0x1bee80 + index * 4, 4))[0] == target
for page, target in {0xe: 0x1be246, 0x28: 0x1be0b3, 0x2a: 0x1be09d, 0x2c: 0x1be291}.items():
    index = read(0x1bef48 + page - 0xe, 1)[0]
    assert struct.unpack('<I', read(0x1bef10 + index * 4, 4))[0] == target
assert read(0x2b8d98, 9) == b'Harddisk\0'
print('PASS: original sole HDD row, native device/slot action dispatch, busy/error contracts and cancel/confirmation routes')
