import struct, sys
EXE = r"C:\Program Files (x86)\Steam\steamapps\common\SovietRepublic\SOVIET64.exe"
b=open(EXE,'rb').read(); pe=struct.unpack_from('<I',b,0x3c)[0]; ns=struct.unpack_from('<H',b,pe+6)[0]; opt=struct.unpack_from('<H',b,pe+20)[0]; so=pe+24+opt
base=struct.unpack_from('<Q',b,pe+24+24)[0]; secs=[]
for i in range(ns):
 o=so+i*40; vs,va,rs,ro=struct.unpack_from('<IIII',b,o+8); secs.append((va,vs,ro,rs))
def r2o(r):
 for va,vs,ro,rs in secs:
  if va<=r<va+max(vs,rs): return ro+r-va
start=int(sys.argv[1],0); size=int(sys.argv[2],0); imm=int(sys.argv[3],0)
o=r2o(start); d=b[o:o+size]; pat=struct.pack('<I',imm); i=0
while True:
 i=d.find(pat,i)
 if i<0: break
 print(f'0x{base+start+i:x}')
 i+=1
