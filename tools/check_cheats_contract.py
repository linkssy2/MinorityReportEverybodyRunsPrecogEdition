"""Pin reversible hero roster eligibility and its native menu consumers."""
import hashlib
import struct
from check_initializer_seeds import read, cfg

eligible = [0x1b6ff4, 0x1b7045, 0x1b7096, 0x1b70e7, 0x1b7138,
            0x1b7189, 0x1b71da, 0x1b722b, 0x1b727c, 0x1b72cd]
offsets = [0x190b, 0x190d, 0x190c, 0x190e, 0x190f,
           0x1910, 0x1911, 0x1912, 0x1913, 0x1914]
hooks = {h['at']: h['call'] for h in cfg['hook']}
expected_hooks = {address: 'MinorityHeroesEligible' for address in eligible}
expected_hooks.update({0x1b6f90: 'MinorityHeroesBegin', 0x1bc02e: 'MinorityHeroesRefresh',
                       0x1bc3e3: 'MinorityHeroesHighlight'})
for address, name in expected_hooks.items():
    assert hooks.get(address) == name, (hex(address), name)
assert {address: name for address, name in hooks.items() if name.startswith('MinorityHeroes')} == expected_hooks

# Each hook is after MOV CL,[profile+earned] and before TEST CL,CL.
# Ten fallback tests consume original cheat mask bits 6..15, leaving those bits intact.
for index, (address, offset) in enumerate(zip(eligible, offsets)):
    assert read(address - 6, 6) == b'\x8a\x88' + struct.pack('<I', offset), hex(address)
    assert read(address, 4) == bytes.fromhex('84c9750e'), hex(address)
    fallback = read(address + 4, 12)
    register = 1 if index % 2 == 0 else 2
    assert fallback[:2] == bytes([0x8b, 0x80 | register << 3])
    assert fallback[2:6] == struct.pack('<I', 0x5a8)
    assert fallback[6:9] == bytes([0xc1, 0xe8 | register, index + 6])
    assert fallback[9:12] == bytes([0xf6, 0xc0 | register, 1])

# Full original ranges independently bind the surrounding branches, native row IDs,
# roster clearing, cached-list consumers, highlight counter and ownership tree.
for begin, end, digest in [
    (0x1b6f90, 0x1b7315, '5710af6e7227caab7d86a1e49b2215d10f11fdd30d588fac6b0dcd769cd83889'),
    (0x1bc02e, 0x1bc406, 'e1af54adc7e0660281f02f331b8cacc7d32874718e331f13bf04b39043ce40d7'),
    (0x1bb8b5, 0x1bb8ed, 'dae52755a97990e52650d3976806d7ca09eeb792a5809d112e95c97ee2bcb6f5'),
    (0x1b94fc, 0x1b965c, '697a6b7a014ba69b2faa18bd1048f8a26cd877c5b6855c88d439c09d7628fa0f'),
    (0x1b8d70, 0x1b8e34, '0edd2422a767d9bae92e369abdc2a464c8cd38460138c6a9207b997635d45842'),
    (0x1c11d0, 0x1c1244, '69d98a3a9d878651ac3e2224fb8034fda26e0d21e40939f726fe5cd4c6108464'),
    (0x1bd075, 0x1bd361, '6c1bf34492f99be96e70f788c0e8c9cac82c913c836b7c06d5bfca905d872e46'),
    (0x975f0, 0x97640, '0f6c9374c9ce2964a45c4e13be9a89351a9e9baf4c88d28eeeb83153e52bf49d'),
    (0x3d530, 0x3d580, 'e023990685abd9895977270473c82f9e0f89cd05b8082305ee45ccbb43bcdc64'),
    (0x98044, 0x98052, 'cdb07c1233a1d871282106d4fe4e7a6fdf60fc0719545bc3a352a09317cce6a6'),
]:
    assert hashlib.sha256(read(begin, end - begin)).hexdigest() == digest, hex(begin)

assert read(0x1bc02e, 14) == bytes.fromhex('8b57302b572c83e2fc83fa087330')
assert read(0x1bc3e3, 20) == bytes.fromhex('8b442414898670050000c7866c05000003000000')
assert read(0x1c1c6a, 6) == bytes.fromhex('c70020f72800')  # roster leaf vtable

for address, text in {
    0x2b8ee0: 'JOHN ANDERTON', 0x2b8f8c: 'AGENT KEN NARA', 0x2b8fa8: 'NIKKI JAMESON',
    0x2b8fc4: 'AGENT BEN MOSELY', 0x2b8fe4: 'CLOWN JOHN', 0x2b9000: 'SUPER JOHN',
    0x2b9018: 'G.I. JOHN', 0x2b9034: 'CONVICT JOHN', 0x2b9050: 'ROBOT JOHN',
    0x2b9068: 'ZOMBIE JOHN', 0x2b9080: 'LIZARD JOHN',
    0x2bb090: 'hero_ookie', 0x2bb09c: 'hero_nikki', 0x2bb0a8: 'hero_moseley',
    0x2bb0b8: 'hero_clown', 0x2bb0c4: 'hero_superjohn', 0x2bb0d4: 'hero_gijohn',
    0x2bb0e0: 'hero_convict', 0x2bb0f0: 'hero_robot', 0x2bb0fc: 'hero_zombie',
    0x2bb108: 'hero_lizard',
}.items():
    assert read(address, len(text) + 1) == text.encode() + b'\0', hex(address)

print('PASS: exact original hero roster, ten earned/cheat predicates, row identities, refresh ownership tree and highlight mapping')
