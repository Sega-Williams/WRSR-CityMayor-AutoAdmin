import struct, sys

b = open(r"C:\Program Files (x86)\Steam\steamapps\common\SovietRepublic\SOVIET64.exe", 'rb').read()
pe = struct.unpack_from('<I', b, 0x3c)[0]
opt = struct.unpack_from('<H', b, pe + 20)[0]
imp = struct.unpack_from('<II', b, pe + 24 + 120)[0]
ns = struct.unpack_from('<H', b, pe + 6)[0]
so = pe + 24 + opt
secs = []
for i in range(ns):
    o = so + i*40
    vs, va, rs, ro = struct.unpack_from('<IIII', b, o+8)
    secs.append((va, vs, ro, rs))

def r2o(r):
    for va, vs, ro, rs in secs:
        if va <= r < va + max(vs, rs):
            return ro + r - va
    return None

want = int(sys.argv[1], 0) if len(sys.argv) > 1 else None
o = r2o(imp)
while True:
    of, ts, fc, nr, ft = struct.unpack_from('<IIIII', b, o)
    if not any((of, ts, fc, nr, ft)):
        break
    no = r2o(nr)
    dll = b[no:b.find(b'\0', no)].decode('latin1')
    to = r2o(of)
    i = 0
    while True:
        v = struct.unpack_from('<Q', b, to + i*8)[0]
        if v == 0:
            break
        slot = ft + i*8
        nmr = v if not (v >> 63) else struct.unpack_from('<H', b, to + i*8 + 8)[0]
        no2 = r2o(nmr)
        name = b[no2+2:b.find(b'\0', no2+2)].decode('latin1') if no2 else f'ord_{nmr}'
        if want is None or slot == want or name.lower() == str(want).lower():
            print(f'{slot:08x} {dll} {name}')
        i += 1
    o += 20
