"""Pin the original receiver/stack/field contracts used by read-only probes."""
import struct
from check_initializer_seeds import read, cfg

hooks = {h['at']: h['call'] for h in cfg['hook']}
expected_hooks = {
    0x62410: 'MinorityProgressionEmit',
    0x62350: 'MinorityProgressionDeliver',
    0x65f33: 'MinorityProgressionDoor',
    0x6d4b6: 'MinorityProgressionActor',
}
for address, name in expected_hooks.items():
    assert hooks[address] == name
for address, expected in {
    0x62410: '53568b74240c578bf98b4734',
    0x62350: '568b742408578b7c2410578bcee87e',
    0x65f2a: '8b425450e8cdfefcff85c08b4424007526506a1850',
    0x6d4ac: '8b42385650e84a89fcff8bf085f68b442408750f8348',
    0x6d3c5: 'c706b8802800',
    0x66100: 'c702907d2800',
    0x6d532: '8b46548b503083c0308954241c8b48',
    0x6219e: '895e10895e148946188a44240c895e1c895e20895e24895e28885e2c',
}.items():
    assert read(address, len(bytes.fromhex(expected))) == bytes.fromhex(expected), hex(address)
assert struct.unpack('<I', read(0x287d90 + 0x14, 4))[0] == 0x663b0
print('PASS: original progression probe locations, receiver/stack contracts and door/actor fields')
