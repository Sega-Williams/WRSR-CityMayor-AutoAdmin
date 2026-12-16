"""Static analysis helpers for the local SOVIET64.exe build.

Builds a function table from .pdata and counts direct calls / string references.
Usage examples:
  python tools/catalog.py strcmp 0x140892266 20
  python tools/catalog.py calls 0x140096831 30
  python tools/catalog.py strings 0x140094020 80
"""
import re
import struct
import sys

EXE = r"C:\Program Files (x86)\Steam\steamapps\common\SovietRepublic\SOVIET64.exe"
b = open(EXE, 'rb').read()
pe = struct.unpack_from('<I', b, 0x3c)[0]
ns = struct.unpack_from('<H', b, pe + 6)[0]
opt = struct.unpack_from('<H', b, pe + 20)[0]
so = pe + 24 + opt
base = struct.unpack_from('<Q', b, pe + 24 + 24)[0]
secs = []
for i in range(ns):
    o = so + i * 40
    name = b[o:o+8].rstrip(b'\0').decode('latin1')
    vs, va, rs, ro = struct.unpack_from('<IIII', b, o+8)
    secs.append((name, va, vs, ro, rs))

def r2o(rva):
    for n, va, vs, ro, rs in secs:
        if va <= rva < va + max(vs, rs):
            return ro + rva - va
    return None

def va2rva(va):
    return va - base

def sec_of(rva):
    for n, va, vs, ro, rs in secs:
        if va <= rva < va + max(vs, rs):
            return n
    return '?'

# .pdata function table
pdata = next((va, vs, ro, rs) for n, va, vs, ro, rs in secs if n == '.pdata')
funcs = []
for off in range(pdata[2], pdata[2]+pdata[3], 12):
    s, e, u = struct.unpack_from('<III', b, off)
    if s == 0:
        break
    funcs.append((s, e - s))

def find_func(rva):
    # binary search not needed for one-off scripts
    for s, sz in funcs:
        if s <= rva < s + sz:
            return s, sz
    return None

# String table from .rdata. Treat each printable run as its own literal.
strings = []
for n, va, vs, ro, rs in secs:
    if n != '.rdata':
        continue
    data = b[ro:ro+rs]
    for m in re.finditer(rb'[\x20-\x7e]{4,}', data):
        strings.append((va + m.start(), m.group().decode('latin1')))
strings_by_rva = dict(strings)

def scan_calls(func_rva, func_size):
    """Yield (instr_rva, target_va) for direct E8 rel32 calls in a function."""
    o = r2o(func_rva)
    if o is None:
        return
    data = b[o:o+func_size]
    for i in range(len(data)-5):
        if data[i] == 0xE8:
            rel = struct.unpack_from('<i', data, i+1)[0]
            yield func_rva + i, base + func_rva + i + 5 + rel

def scan_lea_rip(func_rva, func_size):
    """Yield (instr_rva, target_rva) for RIP-relative LEA targets."""
    o = r2o(func_rva)
    if o is None:
        return
    data = b[o:o+func_size]
    for i in range(len(data)-7):
        if data[i] in (0x48, 0x4C) and data[i+1] == 0x8D and (data[i+2] & 0xC7) == 0x05:
            disp = struct.unpack_from('<i', data, i+3)[0]
            yield func_rva + i, func_rva + i + 7 + disp

def count_target(target_va, top=20):
    counts = []
    for s, sz in funcs:
        n = sum(1 for _, t in scan_calls(s, sz) if t == target_va)
        if n:
            counts.append((n, s, sz))
    counts.sort(reverse=True)
    for n, s, sz in counts[:top]:
        print(f'0x{base+s:x} size=0x{sz:x} calls={n}')

def calls_at(va, top=40):
    rva = va2rva(va)
    f = find_func(rva)
    if not f:
        print('no function'); return
    s, sz = f
    print(f'function 0x{base+s:x} size=0x{sz:x}')
    c = list(scan_calls(s, sz))
    for i, (ir, t) in enumerate(c[:top]):
        print(f'  0x{base+ir:x} -> 0x{t:x}')
    print(f'total calls={len(c)}')

def strings_at(va, top=80):
    rva = va2rva(va)
    f = find_func(rva)
    if not f:
        print('no function'); return
    s, sz = f
    print(f'function 0x{base+s:x} size=0x{sz:x}')
    seen = []
    for ir, tr in scan_lea_rip(s, sz):
        st = strings_by_rva.get(tr)
        if st and (ir, tr, st) not in seen:
            seen.append((ir, tr, st))
    for ir, tr, st in seen[:top]:
        print(f'  0x{base+ir:x} -> 0x{base+tr:x} {st[:120]!r}')
    print(f'total string refs={len(seen)}')

if __name__ == '__main__':
    cmd = sys.argv[1]
    if cmd == 'strcmp':
        count_target(int(sys.argv[2], 0), int(sys.argv[3]) if len(sys.argv) > 3 else 20)
    elif cmd == 'calls':
        calls_at(int(sys.argv[2], 0), int(sys.argv[3]) if len(sys.argv) > 3 else 40)
    elif cmd == 'strings':
        strings_at(int(sys.argv[2], 0), int(sys.argv[3]) if len(sys.argv) > 3 else 80)
    elif cmd == 'funcs':
        for s, sz in funcs[:int(sys.argv[2]) if len(sys.argv) > 2 else 20]:
            print(f'0x{base+s:x} size=0x{sz:x}')
