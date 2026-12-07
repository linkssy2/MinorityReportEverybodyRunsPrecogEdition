from check_initializer_seeds import read
from capstone import Cs,CS_ARCH_X86,CS_MODE_32
md=Cs(CS_ARCH_X86,CS_MODE_32)
for addr,size in [(0x24d192,28),(0x24d045,78),(0x24d0e5,65),(0x24d251,24),(0x24cf68,160)]:
 print(f'--- {addr:08X}')
 for a,z,m,o in md.disasm_lite(read(addr,size),addr):print(f'{a:08X}: {m} {o}')
