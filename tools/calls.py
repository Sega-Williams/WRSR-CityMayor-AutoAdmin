import struct, sys

b = open(r"C:\Program Files (x86)\Steam\steamapps\common\SovietRepublic\SOVIET64.exe", 'rb').read()
pe = struct.unpack_from('<I', b, 0x3c)[0]
ns = struct.unpack_from('<H', b, pe + 6)[0]
opt = struct.unpack_from('<H', b, pe + 20)[0]
so = pe + 24 + opt
sections = []
for i in range(ns):
    o = so + i*40
    vs, va, rs, ro = struct.unpack_from('<IIII', b, o+8)
    sections.append((va, vs, ro, rs))

want = int(sys.argv[1], 0)
for va, vs, ro, rs in sections:
    if va != 0x1000:
        continue
    data = b[ro:ro+rs]
    for i in range(len(data)-5):
        if data[i] == 0xE8:
            rel = struct.unpack_from('<i', data, i+1)[0]
            target = 0x140000000 + va + i + 5 + rel
            if target == want:
                print(f'0x{0x140000000 + va + i:x}')
