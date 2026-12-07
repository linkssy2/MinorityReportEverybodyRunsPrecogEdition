from check_initializer_seeds import read
from capstone import Cs,CS_ARCH_X86,CS_MODE_32
md=Cs(CS_ARCH_X86,CS_MODE_32)
for addr,size in [(0x1dacef,130),(0x1d8af0,145)]:
 print(f'--- {addr:08X}')
 for a,z,m,o in md.disasm_lite(read(addr,size),addr):print(f'{a:08X}: {m} {o}')
print('kernel pointers:')
import struct
for addr in (0x285660,):print(hex(addr),hex(struct.unpack('<I',read(addr,4))[0]))
