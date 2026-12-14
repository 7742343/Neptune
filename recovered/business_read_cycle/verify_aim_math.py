"""Exact EB2 CPU differential for original aiming math and geometric scores."""
from pathlib import Path
import argparse,ctypes as C,hashlib,json,random,socket,struct,time
if socket.gethostname().upper()!='PC-20260922EB2':raise SystemExit('Verified EB2 only')
p=argparse.ArgumentParser()
for name in ['image','probe','output']:p.add_argument('--'+name,type=Path,required=True)
p.add_argument('--count',type=int,default=4096);p.add_argument('--start',type=int,default=0);p.add_argument('--mode',type=int,choices=range(6))
a=p.parse_args();a.output.mkdir(exist_ok=False);raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
lib=C.CDLL(str(a.probe));probe=lib.aim_math_probe;probe.argtypes=[C.c_uint,C.c_void_p,C.c_void_p,C.c_uint];probe.restype=C.c_uint
schema=lib.aim_math_schema;schema.argtypes=[C.c_void_p];schema.restype=C.c_uint
triples=(C.c_uint64*256)();number=schema(triples);fields=[tuple(triples[i*3:i*3+3]) for i in range(number)]
packet_size=max(size+off for _,size,off in fields);B,P=0x140000000,0x7e000000000
def offset(address):
 for begin,size,off in fields:
  if begin<=address<begin+size:return off+address-begin
 raise KeyError(hex(address))
def write(v,address,fmt,*args):struct.pack_into(fmt,v,offset(address),*args)
def read(v,address,fmt):return struct.unpack_from(fmt,v,offset(address))[0]
k=C.WinDLL('kernel32',use_last_error=True)
k.VirtualAlloc.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32,C.c_uint32];k.VirtualAlloc.restype=C.c_void_p
k.VirtualProtect.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32,C.POINTER(C.c_uint32)];k.VirtualProtect.restype=C.c_int
k.VirtualFree.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32];k.VirtualFree.restype=C.c_int
image=k.VirtualAlloc(B,len(raw),0x3000,4);assert image==B;C.memmove(image,raw,len(raw));old=C.c_uint32();assert k.VirtualProtect(image+0x1000,0x10a000,0x20,C.byref(old))
special=[0,0x80000000,1,0x80000001,0x007fffff,0x807fffff,0x00800000,0x80800000,0x7f7fffff,0xff7fffff,0x7f800000,0xff800000,0x7fc12345,0xffc54321,0x7f812345,0xff812345,0x3f800000,0xbf800000]
def make(mode,n):
 rng=random.Random(0xf5bf0000+mode*100000+n);v=bytearray(rng.randbytes(packet_size))
 def q(r,fmt,*args):write(v,P+r,fmt,*args)
 def fp(address,value):
  if n>=32 and n%13==0:write(v,address,'<I',rng.choice(special))
  elif n>=32 and n%13==1:write(v,address,'<I',rng.getrandbits(32))
  else:write(v,address,'<f',value)
 for j in range(3):
  fp(B+0x2876e0+j*4,rng.uniform(-10,10))
  for off in [0,0x10,0x20,0x30]:fp(P+off+j*4,0. if n%11==0 else rng.uniform(-20,20))
 for j in range(16):fp(B+0x287700+j*4,float(j%5==0) if n%3==0 else rng.uniform(-1,1))
 for j in range(4):
  q(0x40+j*4,'<I',special[(n+j)%len(special)] if n%3 else rng.getrandbits(32))
 for j in range(6):fp(P+0x60+j*4,0. if n%7==0 else rng.uniform(-20,20))
 for off in [0x90,0x94,0x98,0x9c]:fp(P+off,2. if off==0x98 else rng.uniform(-5,15))
 q(0xa4,'<B',n%2);q(0xa5,'<B',n%3!=0)
 for i in range(16):q(0x3000+i*0x184+0x183,'<B',0 if n%4==0 else int(n%4==1 or i%3==0))
 q(0x1000+0x1e,'<B',n%11==0);q(0x1000+0x18,'<B',10 if n%7==0 else 12)
 for i in range(19):
  q(0x1000+0x4f9+i,'<B',int(n%4==0 or n%4==2 and i%3!=0 or n%4==3 and rng.randrange(2)))
  for j in range(3):fp(P+0x1000+0x37c+i*20+j*4,rng.uniform(-20,20))
 q(0x1000+0x69c,'<B',n%3!=0)
 for j in range(3):fp(P+0x1000+0x688+j*4,rng.uniform(-20,20))
 low=rng.getrandbits(32);width=rng.choice([1,2,3,17,65536,0xffffffff]);q(0xa8,'<I',low);q(0xac,'<I',(low+width-1)&0xffffffff)
 return v
rows=[];failures=[];started=time.monotonic();modes=range(6) if a.mode is None else [a.mode]
for mode in modes:
 for n in range(a.start,a.start+a.count):
  data=make(mode,n);left=C.create_string_buffer(bytes(data));right=C.create_string_buffer(bytes(data));csr=[0x1f80,0x3f80,0x5f80,0x7f80,0x9fc0][n%5]
  lc=probe(mode,left,image,csr);rc=probe(mode,right,None,csr);expected,actual=left.raw[:packet_size],right.raw[:packet_size];ok=expected==actual and lc==rc
  rows.append({'mode':mode,'id':n,'match':ok,'score_bits':hex(read(expected,P+0x98,'<I')),'result':read(expected,P+0xa6,'<B'),'mxcsr':lc})
  if not ok:
   differences=[{'address':hex(address),'original':expected[off:off+size].hex(),'recovered':actual[off:off+size].hex()} for address,size,off in fields if expected[off:off+size]!=actual[off:off+size]]
   failures.append({'mode':mode,'id':n,'original_csr':lc,'recovered_csr':rc,'fields':differences})
   for name,value in [('input',data),('original',expected),('recovered',actual)]:(a.output/('failed-'+name+'.bin')).write_bytes(value)
   break
 if failures:break
k.VirtualFree(image,0,0x8000)
result={'status':'PASS' if not failures else 'FAIL','cases':len(rows),'start':a.start,'per_mode_count':a.count,'modes':list(modes),'mismatches':len(failures),'original_functions':['F4FB0/F5BF0','4450','45574','368F8','44E08','B4E14'],'native_unmodified_original':True,'whole_application':False,'mxcsr_flags_compared':True,'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'seconds':time.monotonic()-started,'source_identity':{name:hashlib.sha256((Path(__file__).parent/name).read_bytes()).hexdigest() for name in ['aim_math.hpp','aim_math.cpp','aim_math_probe.cpp','verify_aim_math.py']}}
for name,value in [('result.json',result),('rows.json',rows),('failures.json',failures),('schema.json',fields)]:(a.output/name).write_text(json.dumps(value,indent=2)+'\n',encoding='utf-8')
print(json.dumps(result),flush=True);print(json.dumps(failures),flush=True);raise SystemExit(0 if result['status']=='PASS' else 1)
