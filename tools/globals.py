import struct, sys
from capstone import Cs, CS_ARCH_X86, CS_MODE_64
from capstone.x86 import X86_OP_MEM, X86_REG_RIP, X86_REG_R14, X86_REG_R15, X86_REG_RBP, X86_REG_RBX

b = open(r"C:\Program Files (x86)\Steam\steamapps\common\SovietRepublic\SOVIET64.exe", 'rb').read()
pe = struct.unpack_from('<I', b, 0x3c)[0]
ns = struct.unpack_from('<H', b, pe + 6)[0]
opt = struct.unpack_from('<H', b, pe + 20)[0]
so = pe + 24 + opt
secs = []
for i in range(ns):
    o = so + i*40
    vs, va, rs, ro = struct.unpack_from('<IIII', b, o+8)
    secs.append((b[o:o+8].rstrip(b'\0').decode(), va, vs, ro, rs))

def r2o(r):
    for n, va, vs, ro, rs in secs:
        if va <= r < va + max(vs, rs):
            return ro + r - va
    return None

start = int(sys.argv[1], 0)
end = int(sys.argv[2], 0)
md = Cs(CS_ARCH_X86, CS_MODE_64)
md.detail = True
o = r2o(start)
code = b[o:o + (end-start)]
for ins in md.disasm(code, 0x140000000 + start):
    if ins.mnemonic == 'mov' and len(ins.operands) == 2:
        dst, src = ins.operands
        if dst.type == X86_OP_MEM and dst.mem.base == X86_REG_RIP and src.type == 4 and src.reg in (X86_REG_R14, X86_REG_R15):
            target = ins.address + ins.size + dst.mem.disp
            print(f'0x{ins.address:x}: mov [global 0x{target:016x}], {src.reg}')
