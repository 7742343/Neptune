"""Compare exact [5A9F2,5AC92) output and MXCSR with real EB2 CPU execution."""
from pathlib import Path
import argparse,ctypes as C,hashlib,json,random,socket,struct
if socket.gethostname().upper()!='PC-20260922EB2':raise SystemExit('Verified EB2 only')
p=argparse.ArgumentParser()
for key in ['image','probe','output']:p.add_argument('--'+key,type=Path,required=True)
p.add_argument('--count',type=int,default=4096);a=p.parse_args();a.output.mkdir(exist_ok=False)
raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest();assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
lib=C.CDLL(str(a.probe));probe=lib.actor_overlay_parameters_probe;probe.argtypes=[C.c_void_p]*4+[C.c_uint];probe.restype=C.c_uint
k=C.WinDLL('kernel32',use_last_error=True);k.VirtualAlloc.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32,C.c_uint32];k.VirtualAlloc.restype=C.c_void_p
k.VirtualProtect.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32,C.POINTER(C.c_uint32)];k.VirtualProtect.restype=C.c_int
k.VirtualFree.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32];k.VirtualFree.restype=C.c_int
image=k.VirtualAlloc(0x140000000,len(raw),0x3000,4);assert image==0x140000000;C.memmove(image,raw,len(raw))
assert raw[0x5ac92:0x5ac94]==b'\x0f\x85';C.memmove(image+0x5ac92,b'\xc3',1);old=C.c_uint32();assert k.VirtualProtect(image+0x5a000,0x1000,0x20,C.byref(old))
rows=[];failures=[];rng=random.Random(0x5a9f2000)
special=[0,0x80000000,0x7f800000,0xff800000,0x7fc12345,0x7f812345,1,0x80000001,0x7f7fffff,0xff7fffff,0x3f800000,0xbf800000]
for n in range(a.count):
 options=bytearray(rng.randbytes(0x2a1));metrics=bytearray(rng.randbytes(56));result=rng.randbytes(28)
 def w(r,fmt,v):struct.pack_into(fmt,options,r-0x2a60e0,v)
 w(0x2a61e6,'<B',[0,0,1,255][n%4]);w(0x2a61e7,'<B',[0,1,0,255][n%4])
 for r in [0x2a61dc,0x2a61d6,0x2a61ce]:w(r,'<h',[-32768,-1,0,1,15,100,32767][(n+r)%7] if n%3==0 else rng.randrange(-32768,32768))
 for off in [16,20]:struct.pack_into('<I',metrics,off,special[(n+off)%len(special)] if n%3 else rng.getrandbits(32))
 left=C.create_string_buffer(result);right=C.create_string_buffer(result);o=C.create_string_buffer(bytes(options));m=C.create_string_buffer(bytes(metrics));csr=[0x1f80,0x3f80,0x5f80,0x7f80,0x9fc0][n%5]
 lc=probe(o,m,left,image,csr);rc=probe(o,m,right,None,csr);ok=left.raw==right.raw and lc==rc
 rows.append({'id':n,'match':ok,'original_csr':lc,'recovered_csr':rc})
 if not ok:
  failures.append({'id':n,'original':left.raw.hex(),'recovered':right.raw.hex(),'original_csr':lc,'recovered_csr':rc,'input_csr':csr,'options':options.hex(),'metrics':metrics.hex()});break
k.VirtualFree(image,0,0x8000)
report={'status':'PASS' if not failures and len(rows)==a.count else 'FAIL','cases':len(rows),'mismatches':len(failures),'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'failures':failures}
(a.output/'result.json').write_text(json.dumps(report,indent=2));(a.output/'rows.json').write_text(json.dumps(rows));print(json.dumps(report),flush=True)
raise SystemExit(bool(failures))
