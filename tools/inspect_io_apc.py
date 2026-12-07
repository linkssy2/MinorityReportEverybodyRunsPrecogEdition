from check_initializer_seeds import read
from capstone import Cs,CS_ARCH_X86,CS_MODE_32
md=Cs(CS_ARCH_X86,CS_MODE_32)
for addr,size in [(0x1d8730,160),(0x1df240,125),(0x1d8b30,135)]:
 print(f'--- {addr:08X}')
 for a,z,m,o in md.disasm_lite(read(addr,size),addr):print(f'{a:08X}: {m} {o}')
