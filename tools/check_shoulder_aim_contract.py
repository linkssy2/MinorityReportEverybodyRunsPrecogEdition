"""Validate the retail-only firearm seams and full native ray contracts."""
import hashlib
from check_initializer_seeds import read,cfg

hooks={0x5793a:'MinorityShoulderGunDirection',0x579b6:'MinorityShoulderGunPoint',
       0x576b1:'MinorityShoulderGunTarget',0x1475fc:'MinorityShoulderAimExcludeHero',0x11033e:'MinorityShoulderGunFacing',0x1601b:'MinorityShoulderProjectileAim'}
configured={h['at']:h for h in cfg['hook']}
for a,name in hooks.items():
    assert configured[a]['call']==name,hex(a)
assert configured[0x1475fc]['on_true']==0x147762
for address,expected in {
    0x5793a:'8b46108b4e148b5618',
    0x579b6:'e8e5cf0500',
    0x576b1:'e89a3f0000',
    0x1475fc:'8b168bcee8',
    0x11033e:'85c0eb2f',
    0x1601b:'6a0ce80ecfff',
}.items():
    expected=bytes.fromhex(expected)
    if address==0x1475fc:expected=bytes.fromhex('8b168bceff5264')
    assert read(address,len(expected))==expected,hex(address)
assert read(0x2877a0,4).hex()=='0000fa43' # Original untargeted distance=500.
for address,size,digest in [
    (0x57730,0x33b,'7a8219e61fca1b365c9623f8814eec2cd8df2587d9d63613bec271685000cb12'),
    (0x573e0,0x349,'5eda4bf9922f6e4e39e814e50a904bf0235dc4d5019b54fa114b3f0906ccc989'),
    (0x147520,0x38a,'22b7c647ad7cb898da6973962046ce34ca0813257728da51e463af9797ddb026'),
    (0x147b30,0xb1,'3a1364145ad264d5d7455bd37cb20fdbbf375461c6f0805595dd99e7dedd8175'),
    (0x2d080,0x47,'c3cde336502762f201fc7f6d0eb1ea1865daa0e45545e9ac7edcadc2f85b35bb'),
    (0x5b650,0x3d,'cfe57ce593de0cec79f34e2cee39315f8d398d78cd01e10706a41172c56cfd39'),
    (0x28ef0,0x30,'11ee23210f17d0459a99aac8e2c2dd64837c8577695ddffb19c0f1ed4b20e4f3'),
    (0x15fad,0x6e,'dec6d36ada90b422cd0a8a2cab29d7279967bb88e3406c4e4f3267e8856717ba'),
    (0x1855a0,0x2f,'29075bf0ad3c018c2d09be110b265bc7c369b1fd52e1625dbbabb387f30c7684'),
    (0x187170,0x75,'57a95a0046417f2deb7ff42e6bafb647d7a40aa3609fd8382a43d7d7c55a50c6'),
    (0xae820,0x5c,'84719916f787e888afd50e8f7485533756851cf0ca71d8f4cc6b991e914b31d5'),
    (0x16dd0,0x6c,'6f073ecde8c768f318d444deedaf5c2c09287fabb1bf1c275b287840018881ca'),
    (0x1620a,0x68,'8ccf67b478a66321ae12d21f547ffb14aaf5f91b50760d535892b6a43891ecdb'),
]:
    assert hashlib.sha256(read(address,size)).hexdigest()==digest,hex(address)
print('PASS: original firearm directions, world-point constructor and scoped ray candidate hooks')
