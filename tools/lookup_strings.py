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

def r2o(rva):
    for n, va, vs, ro, rs in secs:
        if va <= rva < va + max(vs, rs):
            return ro + rva - va
    return None

def cstr(rva):
    o = r2o(rva)
    if o is None: return ''
    return b[o:b.find(b'\0', o)].decode('latin1', 'replace')

target = int(sys.argv[1], 0) if len(sys.argv) > 1 else 0x14003d8d0
for n, va, vs, ro, rs in secs:
    if n != '.text': continue
    data = b[ro:ro+rs]
    for i in range(len(data)-5):
        if data[i] != 0xE8: continue
        rel = struct.unpack_from('<i', data, i+1)[0]
        if base + va + i + 5 + rel != target: continue
        # search preceding 40 bytes for 48 8D 15 / 48 8D 0D etc
        found = ''
        for j in range(max(0, i-48), i-2):
            if data[j] in (0x48,0x4C) and data[j+1] == 0x8D and (data[j+2] & 0xC7) == 0x05:
                disp = struct.unpack_from('<i', data, j+3)[0]
                rva = va + j + 7 + disp
                s = cstr(rva)
                if s and all(32 <= ord(c) < 127 for c in s):
                    found = s
        print(f'0x{base+va+i:x} {found!r}')
