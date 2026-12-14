"""EB2-only, bit-exact original native CPU vs recovered geometry pose math."""
from pathlib import Path
import argparse,ctypes as C,hashlib,json,random,socket,struct,time
assert socket.gethostname().upper()=='PC-20260922EB2'
p=argparse.ArgumentParser()
for name in ['image','probe','reference','output']:p.add_argument('--'+name,type=Path,required=True)
a=p.parse_args();a.output.mkdir(exist_ok=False);raw=a.image.read_bytes()
assert hashlib.sha256(raw).hexdigest()=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
k=C.WinDLL('kernel32',use_last_error=True)
k.VirtualAlloc.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32,C.c_uint32];k.VirtualAlloc.restype=C.c_void_p
k.VirtualProtect.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32,C.POINTER(C.c_uint32)];k.VirtualProtect.restype=C.c_int
k.VirtualFree.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32];k.VirtualFree.restype=C.c_int
image=k.VirtualAlloc(None,len(raw),0x3000,4);assert image
C.memmove(image,raw,len(raw));old=C.c_uint32();assert k.VirtualProtect(image,len(raw),2,C.byref(old))
for offset,length in [(0x2000,0x1000),(0x24000,0x1000),(0x27000,0x2000),(0x32000,0x1000)]:
 assert k.VirtualProtect(image+offset,length,0x20,C.byref(old))
native=C.CDLL(str(a.reference)).native_geometry_pose_reference
native.argtypes=[C.c_void_p,C.c_uint32,C.c_void_p,C.c_void_p,C.c_uint32];native.restype=None
probe=C.CDLL(str(a.probe)).geometry_pose_probe
probe.argtypes=[C.c_uint32,C.c_void_p,C.c_void_p,C.c_uint32];probe.restype=None
names=['rotate_pose_vector','inverse_rotate_pose_vector','compose_pose','inverse_pose','pose_matrix']
rvas=[0x32af8,0x32bc0,0x24b80,0x281d4,0x27ef8]
def fb(x):return struct.unpack('<I',struct.pack('<f',x))[0]
rng=random.Random(0x281d432af8);cases=[]
identity=[0,0,0,fb(1),fb(2),fb(3),fb(4)]+[0]*9
edge=[0,0x80000000,1,0x80000001,0x007fffff,0x807fffff,0x00800000,0x80800000,0x7f7fffff,0xff7fffff,0x7f800000,0xff800000,0x7fc12345,0xffc54321,0x7f812345,0xff812345,fb(1),fb(-1)]
for mode in range(5):
 for i in range(512):cases.append((mode,[fb(rng.uniform(-100,100)) for _ in range(32)],f'finite-{i}',0x1f80))
 for i in range(128):cases.append((mode,[rng.getrandbits(32) for _ in range(32)],f'raw-{i}',0x1f80))
 for csr in [0x1f80,0x9fc0,0x3f80,0x5f80,0x7f80]:
  for i,x in enumerate(edge):
   for pos in range(7):
    first=list(identity);second=list(identity);first[pos]=x;second[(pos+1)%7]=edge[(i+3)%len(edge)]
    cases.append((mode,first+second,f'edge-{i}-{pos}',csr))
  for i in range(16):cases.append((mode,[fb(rng.uniform(-10,10)) for _ in range(32)],f'rounding-{i}',csr))
failures=[];rows=[];start=time.monotonic()
with (a.output/'cases.jsonl').open('w',encoding='utf-8') as log:
 for mode,values,label,csr in cases:
  inputs=(C.c_uint32*32)(*values);expected=(C.c_uint32*16)(*([0xcccccccc]*16));actual=(C.c_uint32*16)(*([0xcccccccc]*16))
  native(image,mode,inputs,expected,csr);probe(mode,inputs,actual,csr)
  row={'mode':names[mode],'rva':hex(rvas[mode]),'case':label,'mxcsr':hex(csr),'match':list(expected)==list(actual)};rows.append(row)
  if not row['match']:
   row.update(input=[hex(v) for v in values],expected=[hex(v) for v in expected],actual=[hex(v) for v in actual]);failures.append(row)
  log.write(json.dumps(row)+'\n')
  if len(failures)>=5:break
assert k.VirtualFree(image,0,0x8000)
result={'status':'FAIL' if failures else 'PASS','cases':len(rows),'planned':len(cases),'mismatches':len(failures),'counts':{n:sum(r['mode']==n for r in rows) for n in names},'seconds':time.monotonic()-start,'scope':'five original native CPU functions and original quaternion multiplication; byte exact outputs incl padding; FTZ/DAZ and rounding modes; no original code in production; not full-worker/application acceptance'}
for name,value in [('result',result),('failures',failures)]: (a.output/(name+'.json')).write_text(json.dumps(value,indent=2))
print(json.dumps(result),flush=True);raise SystemExit(bool(failures))
