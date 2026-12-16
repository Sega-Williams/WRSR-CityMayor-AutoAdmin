import struct, sys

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

def r2va(off):
    for n, va, vs, ro, rs in secs:
        if ro <= off < ro + rs:
            return base + va + off - ro, n
    return None, '?'
pat = struct.pack('<Q', int(sys.argv[1], 0))
start = 0
while True:
    i = b.find(pat, start)
    if i < 0: break
    va, n = r2va(i)
    print(f'file=0x{i:x} va=0x{va:x} section={n}')
    start = i + 1
