"""Guard shoulder locomotion hooks against this title's original executable."""
import hashlib
from check_initializer_seeds import read, cfg

hooks={h['at']:h for h in cfg['hook']}
for site, name in [(0x3ede3,'MinorityShoulderMovementBasis'), (0x10fd8f,'MinorityShoulderLocomotionFacing'),
                   (0x1108eb,'MinorityShoulderLocomotionSnap'), (0x110383,'MinorityShoulderLocomotionTurn'),
                   (0x110a7a,'MinorityShoulderAnimationBegin'), (0x110a7f,'MinorityShoulderAnimationEnd'),
                   (0x106fa6,'MinorityShoulderAnimationSelect'),
                   (0x1103a0,'MinorityShoulderAnimationRefresh'), (0x13069d,'MinorityShoulderRunRootSingle'), (0x1311db,'MinorityShoulderRunRootBlend')]:
    assert hooks[site]['call']==name,hex(site)
assert hooks[0x1108eb]['on_true']==0x110911
assert hooks[0x106fa6]['on_true']==0x106fab

for address, expected in {
    0x3ede3: '8d4c2438518d967c04',
    0x13069d: '84db0f8447010000',
    0x1103a0: 'd947508a476bd81de0592800',
    0x10569f: 'd9442420d8642418d9e1d815f8962800',
    0x1056c2: '8b4424583bd8d82d545a2800',
    0x1056ea: 'd9442410d80544c82800',
    0x28c848: '610b363b',
    0x28c844: 'abaa2a3d',
    0x1311db: '8b4424108b4808e8f949f0ff',
    0x1075a6: '8b82f40000008b500c8b4424088b048283c004',
    0x10fd8f: 'd9464cd815545a2800',
    0x1108eb: '8b475450680000c8428d4f3c518b8c24d410000053e8ab6dffffc744241800000000eb02ddd8',
    0x110383: 'e82873ffff',
    0x110a7a: 'e8e180ffff',
    0x110a7f: '8d4c2424',
    0x106fa6: 'e885ebffff',
    0x3001b: '8d46148bcec706c85f2800895e5cc7461003000000895e58895e60894654885e',
    0x10f93d: 'c7008ccc2800',
    0x198f7: 'c786740200000000b443',
    0x11025b: '66895664eb24', # command-7 facing offset; applied after the facing hook
    0x111012: '8b4c240488596b', # native one-frame animation-query refresh clear
}.items():
    assert read(address, len(bytes.fromhex(expected))) == bytes.fromhex(expected), hex(address)
for address, size, digest in [
    (0x3e950, 2203, 'd390215bb531238882587564b1c01fe756d1d428b0f09823e71b32ba8dac4c7f'),
    (0x10fc90, 612, '6436dc359604aeaf435c5065cb83a4c63e9752bc10c4d02b4661f76133cb6415'),
    (0x110390, 2006, 'c1121b93ff200125d292430d2b4f9133a73b37d325b043bd995d7b00c0c2fe8e'),
    (0x1102a0, 399, '68f8de4183e66b28699d49a0321055e59a44e7c7ebecb75b1eec61672c977818'),
    (0x107560, 0x64, 'fb5ddeca56a775868de1cf21af348719da1d6b265e44319fee71c565b9570d45'),
    (0x108530, 0x62d, '7418080b4ce2ef2fec3cf001dac3a8ab24a8ac5dc93f712296faa0c4b8db3f4d'),
    (0x108b60, 0x7d, '0606fd8ff8c56987c0ea58ce5638822cbb0836c8c20f8d4b9da9689289d066d3'),
    (0xe5360, 0x6d, 'eb15ba84035050aae7628ed12d8e9eb854addca5b3afc5adf571f4d0b1a021ed'),
]:
    assert hashlib.sha256(read(address, size)).hexdigest() == digest, hex(address)
print('PASS: original movement/facing split, animation direction query, dt=100 snap and normal native turn contracts')

