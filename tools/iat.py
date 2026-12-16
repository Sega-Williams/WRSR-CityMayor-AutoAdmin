import struct, sys

b = open(r"C:\Program Files (x86)\Steam\steamapps\common\SovietRepublic\SOVIET64.exe", 'rb').read()
pe = struct.unpack_from('<I', b, 0x3c)[0]
opt = struct.unpack_from('<H', b, pe + 20)[0]
# data dirs at opt+112 (PE32+)
import_rva, import_size = struct.unpack_from('<II', b, pe + 24 + 120)
print('import dir', hex(import_rva), hex(import_size))

def rva2off(rva):
    ns = struct.unpack_from('<H', b, pe + 6)[0]
    so = pe + 24 + opt
    for i in range(ns):
        o = so + i*40
        vs, va, rs, ro = struct.unpack_from('<IIII', b, o+8)
        if va <= rva < va + max(vs, rs):
            return ro + rva - va
    return None

o = rva2off(import_rva)
while True:
    orig, ts, fc, name_rva, ft = struct.unpack_from('<IIIII', b, o)
    if orig == 0 and ts == 0 and fc == 0 and name_rva == 0 and ft == 0:
        break
    no = rva2off(name_rva)
    dll = b[no:b.find(b'\0', no)].decode('latin1')
    t = o
    while True:
        v = struct.unpack_from('<Q', b, t)[0]
        if v == 0:
            break
        if v & 0x8000000000000000:
            func = (v & 0xFFFFFFFFFFFF) & 0xFFFF
            nm = struct.unpack_from('<H', b, t + 8)[0]
        else:
            nm = v
            func = None
        no2 = rva2off(nm)
        if no2 is None:
            t += 8
            continue
        no2 += 2  # hint
        fname = b[no2:b.find(b'\0', no2)].decode('latin1')
        rva_slot = t - rva2off(import_rva) + import_rva
        print(f'{rva_slot:08x} {dll} {fname} ordinal={func}')
        t += 8
    o += 20
