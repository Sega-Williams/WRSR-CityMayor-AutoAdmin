import re, struct, sys
from capstone import Cs, CS_ARCH_X86, CS_MODE_64
from capstone.x86 import X86_OP_MEM, X86_REG_RIP

EXE = r"C:\Program Files (x86)\Steam\steamapps\common\SovietRepublic\SOVIET64.exe"
b = open(EXE, 'rb').read()
pe = struct.unpack_from('<I', b, 0x3c)[0]
ns = struct.unpack_from('<H', b, pe + 6)[0]
opt = struct.unpack_from('<H', b, pe + 20)[0]
sec_off = pe + 24 + opt
base = struct.unpack_from('<Q', b, pe + 24 + 24)[0]
secs = []
for i in range(ns):
    o = sec_off + i * 40
    name = b[o:o+8].rstrip(b'\0').decode('latin1')
    vsize, va, rsize, roff = struct.unpack_from('<IIII', b, o + 8)
    secs.append((name, va, vsize, roff, rsize))

def off_to_rva(off):
    for n, va, vs, ro, rs in secs:
        if ro <= off < ro + rs:
            return va + off - ro
    return None

def rva_to_off(rva):
    for n, va, vs, ro, rs in secs:
        if va <= rva < va + max(vs, rs):
            return ro + rva - va
    return None

def strings_in_section(name):
    for n, va, vs, ro, rs in secs:
        if n != name:
            continue
        data = b[ro:ro+rs]
        for m in re.finditer(rb'[\x20-\x7e]{4,}', data):
            yield va + m.start(), m.group().decode('latin1')

def build_xref_map():
    targets = {}
    for rva, s in strings_in_section('.rdata'):
        targets.setdefault(rva, []).append(s)
    xrefs = {}
    for n, va, vs, ro, rs in secs:
        if n != '.text':
            continue
        data = b[ro:ro+rs]
        for i in range(len(data) - 7):
            if data[i] in (0x48, 0x4C) and data[i+1] == 0x8D and (data[i+2] & 0xC7) == 0x05:
                disp = struct.unpack_from('<i', data, i+3)[0]
                target = va + i + 7 + disp
                if target in targets:
                    xrefs.setdefault(target, []).append(va + i)
    return targets, xrefs

targets, xrefs = build_xref_map()
md = Cs(CS_ARCH_X86, CS_MODE_64)
md.detail = True

def annotate(ins):
    mark = ''
    if ins.mnemonic == 'lea' and len(ins.operands) >= 2:
        op = ins.operands[1]
        if op.type == X86_OP_MEM and op.mem.base == X86_REG_RIP:
            target = ins.address + ins.size + op.mem.disp
            rva = target - base
            if rva in targets:
                mark += '  ; "' + targets[rva][0] + '"'
    if ins.mnemonic in ('call', 'jmp'):
        mark += '  ; ' + ins.mnemonic.upper()
    return mark

def disasm(rva, count=100, length=None):
    off = rva_to_off(rva)
    if off is None:
        print('bad rva', hex(rva)); return
    n = 0
    for ins in md.disasm(b[off:off + (count*15 if length is None else length)], base + rva):
        print(f'0x{ins.address:x}: {ins.mnemonic}\t{ins.op_str}{annotate(ins)}')
        n += 1
        if n >= count:
            break

def cmd_strings(pattern):
    rx = re.compile(pattern, re.I)
    for rva, s in strings_in_section('.rdata'):
        if rx.search(s):
            xs = [hex(x) for x in xrefs.get(rva, [])[:4]]
            print(f'{hex(rva)} {s!r} xrefs={xs}')

def cmd_xrefs(pattern):
    rx = re.compile(pattern, re.I)
    for rva, strs in targets.items():
        for s in strs:
            if rx.search(s):
                for x in xrefs.get(rva, []):
                    print(f'xref {hex(x)} -> {rva} {s!r}')

def cmd_dis(rva, count=100):
    disasm(int(rva, 0), count)

if __name__ == '__main__':
    cmd = sys.argv[1]
    if cmd == 'strings':
        cmd_strings(sys.argv[2])
    elif cmd == 'xrefs':
        cmd_xrefs(sys.argv[2])
    elif cmd == 'dis':
        cmd_dis(sys.argv[2], int(sys.argv[3]) if len(sys.argv) > 3 else 100)
    elif cmd == 'info':
        print('base', hex(base), 'sections')
        for s in secs: print(s)
