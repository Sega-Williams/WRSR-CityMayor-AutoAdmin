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

def off2va(off):
    for n, va, vs, ro, rs in secs:
        if ro <= off < ro + rs:
            return base + va + off - ro, n
    return None, '?'

off = int(sys.argv[1], 0)
span = int(sys.argv[2]) if len(sys.argv) > 2 else 48
start = max(0, off-span)
va, sec = off2va(start)
md = Cs(CS_ARCH_X86, CS_MODE_64); md.detail = True
print(f'raw=0x{off:x} section={sec} startva={va:x}')
for ins in md.disasm(b[start:off+span], va):
    mark = ' <--' if ins.address <= off < ins.address+ins.size else ''
    print(f'0x{ins.address:x}: {ins.mnemonic}\t{ins.op_str}{mark}')
