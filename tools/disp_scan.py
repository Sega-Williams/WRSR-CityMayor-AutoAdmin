import struct, sys
from capstone import Cs, CS_ARCH_X86, CS_MODE_64
from capstone.x86 import X86_OP_MEM
EXE = r"C:\Program Files (x86)\Steam\steamapps\common\SovietRepublic\SOVIET64.exe"
b = open(EXE, 'rb').read()
pe = struct.unpack_from('<I', b, 0x3c)[0]
ns = struct.unpack_from('<H', b, pe + 6)[0]
opt = struct.unpack_from('<H', b, pe + 20)[0]
so = pe + 24 + opt
base = struct.unpack_from('<Q', b, pe + 24 + 24)[0]
secs = []
for i in range(ns):
    o = so + i*40
    vs, va, rs, ro = struct.unpack_from('<IIII', b, o+8)
    secs.append((va, vs, ro, rs))
def v2o(v):
    r = v-base
    for va, vs, ro, rs in secs:
        if va <= r < va+max(vs,rs): return ro+r-va
start = int(sys.argv[1],0) if len(sys.argv)>1 else 0x1000
size  = int(sys.argv[2],0) if len(sys.argv)>2 else 0x8b0000
needle = int(sys.argv[3],0) if len(sys.argv)>3 else 0xf9c
md = Cs(CS_ARCH_X86, CS_MODE_64); md.detail = True
off = v2o(base+start); code = b[off:off+size]
seen = 0
for ins in md.disasm(code, base+start):
    for op in ins.operands:
        if op.type == X86_OP_MEM and op.mem.disp == needle:
            print(f'0x{ins.address:x}: {ins.mnemonic}\t{ins.op_str}')
            seen += 1
            break
    if seen >= 200: break
