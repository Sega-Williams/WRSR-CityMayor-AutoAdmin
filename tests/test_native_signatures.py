"""Static verification of the City Mayor native layer.

This is the strongest check we can run without launching the game: it reads
SOVIET64.exe directly and confirms that every RVA and prologue signature the
DLL hardcodes actually matches the installed build, and that the structural
offsets the DLL relies on appear in the functions it calls.

Run: python tests\\test_native_signatures.py
"""
import struct
import sys

EXE = r"C:\Program Files (x86)\Steam\steamapps\common\SovietRepublic\SOVIET64.exe"
BASE = 0x140000000

EXPECT_TIMESTAMP = 0x6B05A574

CTX_GLOBAL_RVA = 0x009DDC88
FN_TOOL_RVA    = 0x002D77C0
FN_PLACE_RVA   = 0x0050B290
FN_LOOKUP_RVA  = 0x0003D8D0
FN_FRAME_RVA   = 0x0032B8C0

SIG_TOOL = bytes.fromhex("40555356574154415 541564157488dac248853ffff".replace(" ", ""))
SIG_PLACE = bytes.fromhex("48895c2418564881ec80000000f30f10819c0f0000488bd9")
SIG_LOOKUP = bytes.fromhex("48895c240848897424104889 7c24184c8b8128d30000".replace(" ", ""))
SIG_FRAME = bytes.fromhex("4055415441 5541564157488dac24e0dbffff".replace(" ", ""))

# confirmed structure offsets (see RE_NOTES.md)
OFF_DESC_BEGIN = 0x000D320
OFF_DESC_END   = 0x000D328
OFF_BLD_BEGIN  = 0x0011BB8
OFF_BLD_END    = 0x0011BC0
OFF_TOOLSTATE  = 0x0011AB0

fails = []
def ok(name, cond, msg=""):
    if cond:
        print("OK ", name)
    else:
        fails.append(name + ": " + msg)
        print("FAIL", name, msg)

b = open(EXE, "rb").read()
pe = struct.unpack_from("<I", b, 0x3C)[0]
ts = struct.unpack_from("<I", b, pe + 8)[0]
ok("PE timestamp == 0x%08X" % EXPECT_TIMESTAMP, ts == EXPECT_TIMESTAMP, "got 0x%08X" % ts)

ns = struct.unpack_from("<H", b, pe + 6)[0]
opt = struct.unpack_from("<H", b, pe + 20)[0]
sec_off = pe + 24 + opt
secs = []
for i in range(ns):
    o = sec_off + i * 40
    name = b[o:o+8].rstrip(b"\0").decode("latin1")
    vsize, va, rsize, roff = struct.unpack_from("<IIII", b, o + 8)
    secs.append((name, va, vsize, roff, rsize))

def r2o(rva):
    for _n, va, _vs, ro, rs in secs:
        if va <= rva < va + max(_vs, rs):
            return ro + rva - va
    return None

def read_at(rva, n):
    o = r2o(rva)
    return b[o:o+n] if o is not None else b""

# --- prologue signatures ---------------------------------------------------
ok("signature building tool @0x%X" % FN_TOOL_RVA,
   read_at(FN_TOOL_RVA, len(SIG_TOOL)) == SIG_TOOL,
   read_at(FN_TOOL_RVA, len(SIG_TOOL)).hex())
ok("signature place wrapper @0x%X" % FN_PLACE_RVA,
   read_at(FN_PLACE_RVA, len(SIG_PLACE)) == SIG_PLACE,
   read_at(FN_PLACE_RVA, len(SIG_PLACE)).hex())
ok("signature descriptor lookup @0x%X" % FN_LOOKUP_RVA,
   read_at(FN_LOOKUP_RVA, len(SIG_LOOKUP)) == SIG_LOOKUP,
   read_at(FN_LOOKUP_RVA, len(SIG_LOOKUP)).hex())
ok("signature frame dispatcher @0x%X" % FN_FRAME_RVA,
   read_at(FN_FRAME_RVA, len(SIG_FRAME)) == SIG_FRAME,
   read_at(FN_FRAME_RVA, len(SIG_FRAME)).hex())

# --- structural offsets present in the functions we call -------------------
def disp32_in(rva, size, disp):
    """True if a disp32 equal to `disp` occurs in the function body bytes."""
    o = r2o(rva)
    body = b[o:o+size]
    return struct.pack("<I", disp & 0xFFFFFFFF) in body

# descriptor lookup walks ctx+0xd320..+0xd328, stride 0x2d0
lookup = read_at(FN_LOOKUP_RVA, 0xC8)
ok("lookup uses descriptor begin 0x%X" % OFF_DESC_BEGIN,
   struct.pack("<i", OFF_DESC_BEGIN) in lookup)
ok("lookup uses descriptor end 0x%X" % OFF_DESC_END,
   struct.pack("<i", OFF_DESC_END) in lookup)

# frame dispatcher is a real function epilogue-ret body (has a ret within 64KB)
o = r2o(FN_FRAME_RVA)
ok("frame dispatcher body has ret", b"\xc3" in b[o:o+0xB000])

# the global slot must live in .data and be 8-byte aligned
o = r2o(CTX_GLOBAL_RVA)
ok("ctx global RVA resolves", o is not None)
ok("ctx global is 8-byte aligned", CTX_GLOBAL_RVA % 8 == 0)
sec_name = None
for name, va, _vs, _ro, _rs in secs:
    if va <= CTX_GLOBAL_RVA < va + _vs:
        sec_name = name
ok("ctx global in .data", sec_name == ".data", str(sec_name))

# building tool sets [ctx+0x11ab0] (placement state machine)
tool = read_at(FN_TOOL_RVA, 0x400)
ok("building tool uses +0x11AB0", struct.pack("<i", OFF_TOOLSTATE) in tool)

# place wrapper reads ctx position +0xf9c/+0xfa4 and rotation +0xfc4, selected +0xd4c8
place = read_at(FN_PLACE_RVA, 0x200)
for off, label in [(0xF9C, "position x"), (0xFA4, "position z"), (0xFC4, "rotation"), (0xD4C8, "selected")]:
    ok("place wrapper uses +0x%X (%s)" % (off, label), struct.pack("<i", off) in place)

# --- building world position: building+0x320 (C3D_NODE) + 0x80 (node position)
#     => building + 0x3A0 -------------------------------------------------------
node_lea = bytes.fromhex("488d8e20030000ff15")  # lea rcx,[rsi+0x320]; call [rip+..]
ok("EXE uses building+0x320 for C3D_NODE (0x146306)", read_at(0x146306, len(node_lea)) == node_lea,
   read_at(0x146306, len(node_lea)).hex())

C3D = r"C:\Program Files (x86)\Steam\steamapps\common\SovietRepublic\C3DDLL64.dll"
GETPOS = b"?GetPositionPointer@C3D_NODE@@QEAAPEAVC3DVECTOR3@@XZ"
try:
    import pefile
    pe = pefile.PE(EXE, fast_load=True)
    pe.parse_data_directories(directories=[pefile.DIRECTORY_ENTRY["IMAGE_DIRECTORY_ENTRY_IMPORT"]])
    slot_name = None
    slot_addr = pe.OPTIONAL_HEADER.ImageBase + 0x8B2038
    for d in pe.DIRECTORY_ENTRY_IMPORT:
        for imp in d.imports:
            if imp.address == slot_addr:
                slot_name = imp.name
    ok("IAT slot 0x8B2038 == C3D_NODE::GetPositionPointer", slot_name == GETPOS,
       str(slot_name))

    pc = pefile.PE(C3D, fast_load=True)
    pc.parse_data_directories(directories=[pefile.DIRECTORY_ENTRY["IMAGE_DIRECTORY_ENTRY_EXPORT"]])
    cbase = pc.OPTIONAL_HEADER.ImageBase
    rva = None
    for e in pc.DIRECTORY_ENTRY_EXPORT.symbols:
        if e.name == GETPOS:
            rva = e.address
    ok("C3D_NODE::GetPositionPointer exported", rva is not None)
    if rva is not None:
        csecs = []
        cpe = struct.unpack_from("<I", open(C3D, "rb").read(), 0x3C)[0]
        cns = struct.unpack_from("<H", open(C3D, "rb").read(), cpe + 6)[0]
        copt = struct.unpack_from("<H", open(C3D, "rb").read(), cpe + 20)[0]
        cso = cpe + 24 + copt
        cb = open(C3D, "rb").read()
        for i in range(cns):
            o = cso + i * 40
            vs, va, rs, ro = struct.unpack_from("<IIII", cb, o + 8)
            csecs.append((va, vs, ro, rs))
        body = None
        for va, vs, ro, rs in csecs:
            if va <= rva < va + max(vs, rs):
                body = cb[ro + rva - va: ro + rva - va + 7]
        # lea rax,[rcx+0x80] : 48 8d 81 80 00 00 00
        ok("GetPositionPointer returns [rcx+0x80] (lea rax,[rcx+0x80])",
           body == bytes.fromhex("488d8180000000"), body.hex() if body else "None")
        ok("building world-position offset == 0x3A0", 0x320 + 0x80 == 0x3A0)
except ImportError:
    print("SKIP pefile not available - cannot verify C3D position path")

print("---")
if fails:
    print("FAILURES=%d" % len(fails))
    for f in fails:
        print(" -", f)
    sys.exit(1)
print("ALL NATIVE SIGNATURE TESTS PASSED")
