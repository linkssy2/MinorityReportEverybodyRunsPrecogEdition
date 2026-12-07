"""Pin this title's flow, retail-menu and root-page contracts before building."""
import struct
from check_initializer_seeds import read, cfg

hooks = {h['at']: h['call'] for h in cfg['hook']}
for address, name in {0xa1560: 'MinorityMenuSurface', 0x9d970: 'MinorityMenuExit',
                      0x9e010: 'MinorityMenuExit', 0x1c313e: 'MinorityMenuIdle',
                      0x1abf10: 'MinorityMenuPromptRender'}.items():
    assert hooks[address] == name
for address, expected in {
    0xa1560: '83ec08894c2400892510f82d00',
    0x1abf10: '53568bf18b86cc0a000083f8ff57746e83f80774',
    0x9d970: '892510f82d00a118f82d00',
    0x9e010: '892510f82d00a118f82d00',
    0xa3070: 'c7470401000000c707bc962800e8defb1100',
    0xa30db: 'c7400403000000c700e496280083cfff89780c',
    0xa3128: 'c7400405000000c70040962800',
    0xa3159: '6a0c894618e8d4fd1400',
    0xa322b: '893558f82d00',
    0xa15a6: '83390375138b51108a4a16d0e9f6d1f6c1010f8434010000',
    0x9e704: '8b410c83f80374128b5424088b4c82048b0152ff',
    0x9da6b: '8b4424048b50108b4a345150e8346e1200',
    0x9db50: '8b4424048b48108b49346a016a00e8ade31000c20400',
    0xa320e: 'c740040f000000c7007c962800885808',
    0xa22e6: '6a3f8bcbe8f18e1100',
    0x1c0d40: '578bcd895004e855e3ffff',
    0x1abbdc: '8b44240883f8067507b803000000eb1683f8077507b802000000eb0a83f8027505b801000000',
    0x1c2d38: 'a15cce2b008b35b4f72e0083c42483f8ff74118b4e088b11ff5208833d5cce2b000175138b0e6a016a00e8a991feff8b4e048b01ff5008',
    0x1c48b9: 'a0b0f82e0084c0565774158b0dbcf82e008b55',
    0x1c4931: '8b0dc0f82e008b1183c424ff5208',
    0x1bb2dc: '8bae68050000578bcde8665d000083ff01898648050000898640050000',
    0x1c1072: '3959087414',
    0x1bb251: '83ff27c6867405000001',
    0x1bb207: '899ebc0a0000',
    0x1b368e: '8986bc0a0000c7866c05000003000000',
    0x1bf89f: 'c7866c05000005000000',
    0x1b377e: 'c7866c05000000000000',
    0x1b0ee2: 'c7866c05000001000000',
    0x1beb9f: '33c05f5e5d5b83c460c20400',
    0x1b66ae: '8b866c05000083f805775fff248524671b00',
    0x1b66f0: '8bcee839d0ffffe974faffff',
    0x1b66c0: '8bcee859a7ffffe9a4faffff',
    0x1c4cee: '6a318bcee8e964ffff',
    0x1c3612: '89068b0dc4f72e00516a008bc8e84c72ffff8b0e6a01e8b37bffff',
    0x1bb3d0: '6a02e8795c0000898648050000',
    0x1b9aa0: '68e48b2b0051508bf8e8b230efff83c4088bd468f08b2b005257e8a130efff8b8e6805000083c40c6a31e8b17f0000',
    0x1b9afa: '68fc8b2b005051e85a30efff83c40c6a328bcfe82e800000',
    0x1c2cc9: 'a0b8f72e0084c0565774158b',
    0x1c2e45: 'e8d6caffff83f8020f85bf0100008b0e8b8154050000',
    0x1c4993: '83f802756b8bbf540500008d47ff83f80a',
    0x1c30f7: 'a10cbd2d008b88ac1800008b90',
    0x1c313e: '8b80d01800008b15b4f72e008bc8518b0a89442414e8388bfeff',
    0x1abc90: '8b81480500008b400883f802740a83f801740532c0c20400d9442404d81d20632800dfe0f6c4017508b801000000c2040033c0c204',
    0x3b815: 'd886d0180000d99ed0180000',
    0x3b832: 'c786d018000000000000',
}.items():
    assert read(address, len(bytes.fromhex(expected))) == bytes.fromhex(expected), hex(address)
assert struct.unpack('<I', read(0x2896bc + 8, 4))[0] == 0x9d8b0
assert struct.unpack('<I', read(0x289640 + 8, 4))[0] == 0x9da30
assert struct.unpack('<5I', read(0x28967c, 20)) == (0x9d3e0, 0x9f440, 0x9db50, 0xa1f10, 0x9f3a0)
assert read(0x2b8be4, 12) == b'GAME PAUSED\0'
assert read(0x2b8bfc, 15) == b'RETURN TO GAME\0'
assert read(0x2b8c70, 17) == b'COMBAT MANEUVERS\0'
# Back on panel 38 returns zero; renderer completes state 5 -> 0 -> 1.
case = read(0x1bef48 + 0x38 - 0x0e, 1)[0]
assert struct.unpack('<I', read(0x1bef10 + 4 * case, 4))[0] == 0x1beb9f
assert struct.unpack('<6I', read(0x1b6724, 24))[0::5] == (0x1b66c0, 0x1b66f0)
# Successful results panel41 is the Continue/Quit/Replay footer branch.
case = read(0x1b2f0c + 0x41 - 0x0e, 1)[0]
assert struct.unpack('<I', read(0x1b2ec4 + 4 * case, 4))[0] == 0x1b2ba0
assert struct.unpack('<f', read(0x286320, 4))[0] == 60.0
print('PASS: original flow receiver, retail menu slots/vtables, page IDs and exit hooks')
