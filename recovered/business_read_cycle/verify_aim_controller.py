"""Original4599C and recovered controller, real EB2 CPU, driver API boundary."""
from pathlib import Path
import argparse,ctypes as C,hashlib,json,random,socket,struct,time
if socket.gethostname().upper()!='PC-20260922EB2':raise SystemExit('Verified EB2 only')
p=argparse.ArgumentParser()
for name in ['image','probe','output']:p.add_argument('--'+name,type=Path,required=True)
p.add_argument('--count',type=int,default=4096);p.add_argument('--start',type=int,default=0)
a=p.parse_args();a.output.mkdir(exist_ok=False);raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
lib=C.CDLL(str(a.probe));probe=lib.aim_controller_probe;probe.argtypes=[C.c_void_p,C.c_void_p,C.c_uint];probe.restype=C.c_uint
schema=lib.aim_controller_schema;schema.argtypes=[C.c_void_p];schema.restype=C.c_uint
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
special=[0,0x80000000,1,0x80000001,0x007fffff,0x807fffff,0x00800000,0x80800000,0x7f7fffff,0xff7fffff,0x7f800000,0xff800000,0x7fc12345,0xffc54321,0x7f812345,0xff812345]
def make(n):
 rng=random.Random(0x4599c000+n);v=bytearray(rng.randbytes(packet_size))
 def w(r,fmt,*args):write(v,B+r,fmt,*args)
 def q(r,fmt,*args):write(v,P+r,fmt,*args)
 def fp(r,value):
  if n>=128 and n%23==0:w(r,'<I',rng.choice(special))
  elif n>=128 and n%23==1:w(r,'<I',rng.getrandbits(32))
  else:w(r,'<f',value)
 w(0x2a6616,'<B',n%3!=0);w(0x2a6618,'<i',1+n%20);w(0x2a655c,'<B',[0,1,2,5,10,12,255][n%7])
 for r in [0x2a655a,0x2a655b,0x2a6761,0x2a6762,0x2a66c1,0x2a7580,0x2a7583,0x287682]:w(r,'<B',int(rng.randrange(3)==0))
 w(0x287682,'<B',n%5==0);w(0x2a7580,'<B',n%5==1)
 fp(0x2a65ac,rng.uniform(300,1000));fp(0x2a65ec,[.016,.001,.002,.05,-.1][n%5]);fp(0x2a65f0,rng.uniform(.5,2));fp(0x2a65f4,rng.uniform(.2,2))
 for j in range(20):fp(0x2a661c+j*8,float(j*100));fp(0x2a6620+j*8,rng.uniform(300,1000))
 for j in range(3):
  fp(0x2a7588+j*4,0. if n%31==0 else rng.uniform(-10000,10000));fp(0x2a673c+j*4,rng.uniform(-50,50));fp(0x2876e0+j*4,rng.uniform(-100,100));fp(0x2876f0+j*4,rng.uniform(-180,180));fp(0x2a75a8+j*4,rng.uniform(-180,180))
  fp(0x2877a8+j*4,rng.uniform(-1000,1000));fp(0x28a9e8+j*4,rng.uniform(-1000,1000))
 fp(0x2a6764,rng.uniform(-50,50));fp(0x2a66dc,[0,.5,.7,.8,1][n%5]);fp(0x2a66c4,rng.uniform(-90,90));fp(0x2a66c8,rng.uniform(-180,180))
 w(0x2a66fc,'<4f',*( [0,0,0,1] if n%3==0 else [.5,.5,.5,.5] if n%3==1 else [rng.uniform(-1,1) for _ in range(4)]))
 w(0x20ad54,'<I',[1,4,5,16,88,89,90,101,115,116,117,128,172,173,174,178,179,180,181,0xffffffff][n%20])
 fp(0x2a75bc,rng.uniform(-1,4));w(0x2876a8,'<2f',rng.uniform(.05,5),rng.uniform(.05,5));fp(0x2876ec,rng.uniform(200,1600));fp(0x2e8e70,rng.choice([0.,800.,1600.]))
 w(0x287700,'<16f',1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1)
 for r in [0x2a6144,0x2a6146,0x2a6148,0x2a614a]:w(r,'<h',rng.choice([-100,-50,0,50,100,32767,-32768]))
 for r in [0x2a617a,0x2a617c,0x2a617e,0x2a6180,0x2a6184]:w(r,'<h',rng.choice([0,1,3,10,100,-1,-100]))
 w(0x2a6178,'<B',n%3!=0);w(0x2a60fa,'<h',rng.choice([0,1,10,100,32767,-32768]));w(0x2e7f70,'<i',rng.choice([0,1,64,144,1000,0x7fffffff,-1]))
 now=rng.randrange(-100000,100000);w(0x2876b0,'<q',now)
 for r in [0x2a78a8,0x2a78c8,0x2a78f0]:w(r,'<q',now-rng.choice([-1,0,149,150,151,299,300,301,399,400,401,5000]))
 for r in [0x2a78b0,0x2a78b4,0x2a78b8,0x2a78bc,0x2a78d0,0x2a78d4,0x2a78d8,0x2a78dc,0x2a78e8,0x2a78ec,0x2a78f8,0x2a78fc,0x2a7900,0x2a7904]:fp(r,rng.uniform(-10,10))
 # Original angle-normalization loops do not terminate for infinite/huge state.
 for r in [0x2a78c0,0x2a78e0,0x2a7908,0x2a790c]:w(r,'<f',rng.uniform(-1440,1440))
 stamp=rng.getrandbits(64);w(0x2876c0,'<Q',stamp);w(0x2a7598,'<Q',(stamp-rng.choice([0,1,10,100,10000,-1,-100,1<<63]))&0xffffffffffffffff)
 world=rng.uniform(-100,100);w(0x28774c,'<f',world);w(0x2a75a0,'<f',world-rng.choice([0,.0001,.001,.005,.01,.1,-.1]))
 q(5,'<B',0x26 if n%2 else 0);q(8,'<I',0x0f5a4abd if n%3 else rng.getrandbits(32))
 q(0x70,'<f',rng.choice([0.,.5,1.,2.,-1.]));q(0x74,'<I',(n%4)|4);q(0x78,'<I',n%7==0);q(0x7c,'<I',n%3);q(0x80,'<I',0);q(0x84,'<I',0xffffffff)
 return v
rows=[];failures=[];started=time.monotonic()
for n in range(a.start,a.start+a.count):
 data=make(n);left=C.create_string_buffer(bytes(data));right=C.create_string_buffer(bytes(data));csr=[0x1f80,0x3f80,0x5f80,0x7f80,0x9fc0][n%5]
 lc=probe(left,image,csr);rc=probe(right,None,csr);expected,actual=left.raw[:packet_size],right.raw[:packet_size]
 quaternion=bool(lc&0x10000);large_angle=bool(lc&0x20000);scalar_abi=quaternion or large_angle;mask=0xffffffc0 if scalar_abi else 0xffffffff;ok=expected==actual and (lc&mask)==(rc&mask)
 rows.append({'id':n,'match':ok,'projection_only':read(data,P+0x78,'<I'),'driver_calls':read(expected,P+0x80,'<I'),'pending_changed':read(data,B+0x2a75b4,'<Q')!=read(expected,B+0x2a75b4,'<Q'),'original_mxcsr':lc&0xffff,'recovered_mxcsr':rc&0xffff,'quaternion_scalar_abi':quaternion,'euler_large_angle_scalar_abi':large_angle,'mxcsr_status_compared':not scalar_abi})
 if not ok:
  differences=[{'address':hex(address),'original':expected[off:off+size].hex(),'recovered':actual[off:off+size].hex()} for address,size,off in fields if expected[off:off+size]!=actual[off:off+size]]
  failures.append({'id':n,'original_csr':lc,'recovered_csr':rc,'fields':differences})
  for name,value in [('input',data),('original',expected),('recovered',actual)]:(a.output/('failed-'+name+'.bin')).write_bytes(value)
  break
k.VirtualFree(image,0,0x8000)
result={'status':'PASS' if not failures else 'FAIL','cases':len(rows),'start':a.start,'count':a.count,'mismatches':len(failures),'original_functions':['4599C'],'native_unmodified_original':True,'original_B718_executes':True,'driver_boundary_only':True,'whole_application':False,'mxcsr_control_compared':True,'mxcsr_full_status_cases':sum(r['mxcsr_status_compared'] for r in rows),'quaternion_scalar_abi_cases':sum(r['quaternion_scalar_abi'] for r in rows),'driver_calls':sum(r['driver_calls'] for r in rows),'pending_updates':sum(r['pending_changed'] for r in rows),'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'seconds':time.monotonic()-started,'source_identity':{name:hashlib.sha256((Path(__file__).parent/name).read_bytes()).hexdigest() for name in ['aim_controller.hpp','aim_controller.cpp','aim_controller_probe.cpp','verify_aim_controller.py']}}
for name,value in [('result.json',result),('rows.json',rows),('failures.json',failures),('schema.json',fields)]:(a.output/name).write_text(json.dumps(value,indent=2)+'\n',encoding='utf-8')
print(json.dumps(result),flush=True);print(json.dumps(failures),flush=True);raise SystemExit(0 if result['status']=='PASS' else 1)
