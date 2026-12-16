import struct, sys
from capstone import Cs, CS_ARCH_X86, CS_MODE_64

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
    name = b[o:o+8].rstrip(b'\0').decode('latin1')
    vs, va, rs, ro = struct.unpack_from('<IIII', b, o+8)
    secs.append((name, va, vs, ro, rs))

def r2o(rva):
    for n, va, vs, ro, rs in secs:
        if va <= rva < va + max(vs, rs):
            return ro + rva - va
    return None

target = int(sys.argv[1], 0)
before = int(sys.argv[2]) if len(sys.argv) > 2 else 20
after = int(sys.argv[3]) if len(sys.argv) > 3 else 3
md = Cs(CS_ARCH_X86, CS_MODE_64)
md.detail = True
# find E8 calls
for n, va, vs, ro, rs in secs:
    if n != '.text':
        continue
    data = b[ro:ro+rs]
    for i in range(len(data)-5):
        if data[i] != 0xE8:
            continue
        rel = struct.unpack_from('<i', data, i+1)[0]
        if base + va + i + 5 + rel != target:
            continue
        start = max(0, i-before*16)
        print(f'--- call at 0x{base+va+i:x} ---')
        for ins in md.disasm(data[start:min(len(data), i+5+after*8)], base+va+start):
            mark = ' <-- CALL' if ins.address == base+va+i else ''
            print(f'0x{ins.address:x}: {ins.mnemonic}\t{ins.op_str}{mark}')
