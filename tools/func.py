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
    sections.append((b[o:o+8].rstrip(b'\0').decode(), va, vs, ro, rs))

pdata = None
for n, va, vs, ro, rs in sections:
    if n == '.pdata':
        pdata = (va, vs, ro, rs)
        break

entries = []
for off in range(pdata[2], pdata[2]+pdata[3], 12):
    s, e, u = struct.unpack_from('<III', b, off)
    if s == 0:
        break
    entries.append((s, e))

def find(rva):
    for s, e in entries:
        if s <= rva < e:
            return s, e
    return None

for arg in sys.argv[1:]:
    rva = int(arg, 0)
    if rva > 0x140000000:
        rva -= 0x140000000
    res = find(rva)
    print(arg, ('0x%x - 0x%x (size 0x%x)' % (res[0], res[1], res[1]-res[0])) if res else 'NOT FOUND')
