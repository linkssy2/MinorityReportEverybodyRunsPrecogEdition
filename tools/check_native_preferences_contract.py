"""Pin original preferences, preset application and cheat dispatch contracts."""
import hashlib
from check_initializer_seeds import read
ranges = [
    (0x1be72f,0x3a,"a51f29251c4f00e3fc8369667b1f98f4b93c37254c644a95d9b38df4c4f69c49"),
    (0x1be908,0x5a,"a3edc2570098e314776d89b7ebf95f02116c5a1c048163e7910b3dd3e17b9a6d"),
    (0x27970,0x27,"559bc61d0f8df83198aee93ed80fbadcea0e9019393f0dc8a789b86d3ae15d0c"),
    (0x50700,0xbb,"d198fa5f0fa4bcd9b44198d369229e2c9ed6d498ad125edcc9c2527fbc57d01e"),
    (0x1b21a0,0x4e,"d5c8311e421b620ec7a6abc525e0926c1989660ff2cc5e1042e7269c14a3bf37"),
    (0x50860,0x27,"e3f428f0fdd93d19a08123483bb5931e9b11a6a8cb9a303f089a013c652b753c"),
    (0x1c068b,0x37,"0ef8f11f03b09537fc467c7d18499dd54e5dff9c3713138fe138ae8e2182a613"),
    (0xb6060,0x40c,"10bf8a73e17ceac22c0b0e3af7513e49d0ba7df86ba80e5a6319a15b10d3e191"),
    (0x2aceb8,0x7c,"c64f7ec979a1268b6fd7fe3f97d168940341027cc98a5aa190011608eb44d3e3"),
    (0x2bb9e0,0x40,"c59fc1968c8f23d54a4037a4bb7b59b23a341884f19edce070b4b5505de1d425"),
    (0x381f0,0x41,"f5138da982f323b0d6f2032a67ed1b1aa1801fd74e89182c998579aaafa77c74"),
]
for address,size,digest in ranges:
    assert hashlib.sha256(read(address,size)).hexdigest()==digest,hex(address)
print("PASS: original Game Settings effects, four-preset setter, cheat types/dispatcher and saved cheat restoration")
