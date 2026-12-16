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

pdata = next((va, vs, ro, rs) for n, va, vs, ro, rs in secs if n == '.pdata')
funcs = []
for off in range(pdata[2], pdata[2]+pdata[3], 12):
    s, e, u = struct.unpack_from('<III', b, off)
    if s == 0: break
    funcs.append((s, e-s))

def r2o(rva):
    for n, va, vs, ro, rs in secs:
        if va <= rva < va + max(vs, rs):
            return ro + rva - va
    return None

pat = bytes.fromhex(sys.argv[1])
top = int(sys.argv[2]) if len(sys.argv) > 2 else 20
counts = []
for s, sz in funcs:
    o = r2o(s)
    if o is None: continue
    d = b[o:o+sz]
    n = d.count(pat)
    if n:
        counts.append((n, s, sz))
counts.sort(reverse=True)
for n, s, sz in counts[:top]:
    print(f'0x{base+s:x} size=0x{sz:x} count={n}')
