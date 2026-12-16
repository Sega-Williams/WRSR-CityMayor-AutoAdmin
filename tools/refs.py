import struct, sys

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
want = int(sys.argv[1], 0)
if want > 0x140000000:
    want -= 0x140000000

for n, va, vs, ro, rs in secs:
    if n != '.text':
        continue
    data = b[ro:ro+rs]
    for i in range(len(data)-8):
        op = data[i]
        op2 = data[i+1]
        modrm = data[i+2]
        if op in (0x48, 0x4C) and op2 in (0x8D, 0x89, 0x8B) and (modrm & 0xC7) == 0x05:
            disp = struct.unpack_from('<i', data, i+3)[0]
            if va + i + 7 + disp == want:
                print(f'REX 0x{0x140000000 + va + i:x}: {op:02x} {op2:02x} {modrm:02x}')
        if op in (0x8D, 0x89, 0x8B) and (modrm := data[i+1]) & 0xC7 == 0x05:
            disp = struct.unpack_from('<i', data, i+2)[0]
            if va + i + 6 + disp == want:
                print(f'NOREX 0x{0x140000000 + va + i:x}: {op:02x} {modrm:02x}')
