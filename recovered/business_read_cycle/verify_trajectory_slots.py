"""EB2-only original CPU comparison for 74C38,74C58,74DD4."""
from pathlib import Path
import argparse,ctypes as C,hashlib,json,random,socket,struct,time
assert socket.gethostname().upper()=='PC-20260922EB2'
p=argparse.ArgumentParser()
for n in ['image','probe','output']:p.add_argument('--'+n,type=Path,required=True)
p.add_argument('--count',type=int,default=512);p.add_argument('--start',type=int,default=0)
a=p.parse_args();a.output.mkdir(exist_ok=False)
raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
k=C.WinDLL('kernel32',use_last_error=True)
k.VirtualAlloc.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32,C.c_uint32];k.VirtualAlloc.restype=C.c_void_p
k.VirtualProtect.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32,C.POINTER(C.c_uint32)];k.VirtualProtect.restype=C.c_int
k.VirtualFree.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32];k.VirtualFree.restype=C.c_int
B=0x140000000;image=k.VirtualAlloc(B,len(raw),0x3000,4);assert image==B
C.memmove(image,raw,len(raw));old=C.c_uint32();assert k.VirtualProtect(B+0x1000,0x10a000,0x20,C.byref(old))
lib=C.CDLL(str(a.probe));probe=lib.trajectory_slots_probe
probe.argtypes=[C.c_uint,C.c_void_p,C.c_void_p,C.c_void_p,C.c_uint,C.POINTER(C.c_uint)];probe.restype=C.c_uint
special=[0,0x80000000,1,0x80000001,0x7fffff,0x800000,0x7f7fffff,0xff7fffff,0x7f800000,0xff800000,0x7fc12345,0x7f812345]
rows=[];failures=[];started=time.monotonic()
for mode in range(3):
 for n in range(a.start,a.start+a.count):
  rng=random.Random(0x74dd4000+n);data=bytearray(rng.randbytes(4*0x1a28));request=C.create_string_buffer(rng.randbytes(0x5c))
  for i in range(4):
   data[i*0x1a28+0x1a25]=rng.choice([1,2,127,255]) if n&(1<<i) else 0
   category=(n//16)%4 # independent of occupancy, including all-full NaN cases
   bits=rng.choice(special) if category==0 else rng.getrandbits(32) if category==1 else struct.unpack('<I',struct.pack('<f',float((n+i)%7)))[0]
   struct.pack_into('<I',data,i*0x1a28+0x50,bits)
  left=C.create_string_buffer(bytes(data));right=C.create_string_buffer(bytes(data));lr=C.c_uint();rr=C.c_uint();csr=[0x1f80,0x3f80,0x5f80,0x7f80,0x9fc0][n%5]
  lc=probe(mode,left,request,image,csr,C.byref(lr));rc=probe(mode,right,request,None,csr,C.byref(rr))
  match=left.raw==right.raw and lc==rc and lr.value==rr.value
  rows.append({'mode':mode,'id':n,'match':match,'return':lr.value,'mxcsr':lc})
  if not match:
   failures.append({'mode':mode,'id':n,'original_csr':lc,'recovered_csr':rc,'original_return':lr.value,'recovered_return':rr.value,
                    'first_different_byte':next((i for i,(x,y) in enumerate(zip(left.raw,right.raw)) if x!=y),None)})
   for label,value in [('input',data),('request',request.raw),('original',left.raw),('recovered',right.raw)]:(a.output/('failed-'+label+'.bin')).write_bytes(value)
   break
 if failures:break
assert k.VirtualFree(image,0,0x8000)
result={'status':'FAIL' if failures else 'PASS','cases':len(rows),'mismatches':len(failures),'start':a.start,'per_function_count':a.count,
        'functions':['74C38','74C58','74DD4'],'scope':'Complete four-slot state and MXCSR on original CPU; no application/DMA acceptance',
        'original_unmodified':True,'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'seconds':time.monotonic()-started,
        'source_identity':{n:hashlib.sha256((Path(__file__).parent/n).read_bytes()).hexdigest() for n in ['trajectory_slots.hpp','trajectory_slots.cpp','trajectory_slots_probe.cpp','verify_trajectory_slots.py']}}
for n,value in [('result.json',result),('rows.json',rows),('failures.json',failures)]:(a.output/n).write_text(json.dumps(value,indent=2)+'\n',encoding='utf-8')
print(json.dumps(result));print(json.dumps(failures));raise SystemExit(bool(failures))
