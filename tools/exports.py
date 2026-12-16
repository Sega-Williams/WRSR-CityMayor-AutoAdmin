import struct, sys

path = sys.argv[1]
b = open(path, 'rb').read()
pe = struct.unpack_from('<I', b, 0x3c)[0]
opt = struct.unpack_from('<H', b, pe + 20)[0]
exp_rva, exp_size = struct.unpack_from('<II', b, pe + 24 + (112 if opt == 0x10b else 120))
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

o = r2o(exp_rva)
flags, ts, maj, minr, name_rva, base, nfunc, nnames = struct.unpack_from('<IIHHIIII', b, o)
print('dll', b[r2o(name_rva):b.find(b'\0', r2o(name_rva))].decode('latin1'), 'exports', nfunc, nnames)
no = r2o(name_rva)
ao = r2o(struct.unpack_from('<I', b, o+32)[0])
eo = r2o(struct.unpack_from('<I', b, o+36)[0])
for i in range(nnames):
    nr = struct.unpack_from('<I', b, ao + i*4)[0]
    s = b[r2o(nr):b.find(b'\0', r2o(nr))].decode('latin1')
    if len(sys.argv) < 3 or any(x.lower() in s.lower() for x in sys.argv[2:]):
        ordi = struct.unpack_from('<H', b, eo + i*2)[0]
        fr = struct.unpack_from('<I', b, r2o(exp_rva + 20) + ordi*4)[0] if False else 0
        print(s)
