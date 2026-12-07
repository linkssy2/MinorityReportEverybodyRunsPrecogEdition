"""Keep the original flight vertical-command arithmetic in the input fixture."""
from pathlib import Path
import hashlib, re, struct
from check_initializer_seeds import read

assert read(0x52ca2, 4) == bytes.fromhex('8378302a')
assert hashlib.sha256(read(0x52d2f,0x52dab-0x52d2f)).hexdigest() == '08388cac43c3485d2225750bab347c6faa6b6959f5aa5fb95e8638c37cc85a72'
assert read(0x52d48, 6) == bytes.fromhex('389995050000')
assert struct.unpack('<f', read(0x286428,4))[0] == 1/128
assert struct.unpack('<f', read(0x287604,4))[0] == -1/128
source=Path('generated/game/x86_recomp.6.cpp').read_text()
tail=source[source.index('\t// 00052D2F fld'):source.index('loc_00052DAB:')]
out='// PRIVATE original flight consumer; never distribute generated guest code.\n'
out+='X86_FUNC(sub_000B49A0); X86_FUNC(sub_00055E90); X86_FUNC(sub_00106E50);\n'
out+='X86_FUNC(FlightVertical) { X86_LOAD_FLAGS(); uint32_t ca=0,cb=0;\n'+tail+'\nloc_00052DAB: return;\n}\n'
out+='void FlightConstants(uint8_t* base) {\n'
for address in [0x286ee0,0x286428,0x287604]:
    out+=f'{{ const uint32_t v=0x{int.from_bytes(read(address,4),"little"):08x}; std::memcpy(base+0x{address:x},&v,4); }}\n'
out+='}\n'
Path('analysis/jetpack_native_fixture.inc').write_text(out)
print('Original flight vertical tail SHA256:',hashlib.sha256(read(0x52d2f,0x52dab-0x52d2f)).hexdigest())
