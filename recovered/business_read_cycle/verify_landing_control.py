"""Original65B5C..65F9C pitch/yaw controls versus source, EB2."""
from pathlib import Path
import argparse,ctypes as C,hashlib,json,random,socket,struct,time
assert socket.gethostname().upper()=='PC-20260922EB2'
p=argparse.ArgumentParser()
for name in ['image','probe','output']:p.add_argument('--'+name,type=Path,required=True)
p.add_argument('--count',type=int,default=128);p.add_argument('--start',type=int,default=0)
a=p.parse_args();a.output.mkdir(exist_ok=False);raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
lib=C.CDLL(str(a.probe));probe=lib.landing_control_probe;probe.argtypes=[C.c_void_p,C.c_void_p,C.c_uint];probe.restype=C.c_uint
schema=lib.landing_control_schema;schema.argtypes=[C.c_void_p];schema.restype=C.c_uint
values=(C.c_uint64*256)();number=schema(values);fields=[tuple(values[i*3:i*3+3]) for i in range(number)]
packet_size=max(off+size for _,size,off in fields);B,P=0x140000000,0x7e000000000
def offset(address):
 for begin,size,off in fields:
  if begin<=address<begin+size:return off+address-begin
 raise KeyError(hex(address))
def write(v,address,fmt,*values):struct.pack_into(fmt,v,offset(address),*values)
def read(v,address,fmt):return struct.unpack_from(fmt,v,offset(address))[0]
k=C.WinDLL('kernel32',use_last_error=True)
k.VirtualAlloc.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32,C.c_uint32];k.VirtualAlloc.restype=C.c_void_p
k.VirtualProtect.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32,C.POINTER(C.c_uint32)];k.VirtualProtect.restype=C.c_int
k.VirtualFree.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32];k.VirtualFree.restype=C.c_int
image=k.VirtualAlloc(B,len(raw),0x3000,4);assert image==B;C.memmove(image,raw,len(raw))
code=bytes.fromhex('48 83 c4 40 c3')
C.memmove(B+0x65f9c,code,len(code))
old=C.c_uint32();assert k.VirtualProtect(B+0x1000,0x10a000,0x20,C.byref(old))
edges=[0,0x80000000,1,0x80000001,0x7fffff,0x800000,0x7f7fffff,0xff7fffff,0x7f800000,0xff800000,0x7fc12345,0x7f812345]
def make(n):
 rng=random.Random(0x65b5c000+n);v=bytearray(rng.randbytes(packet_size))
 def w(r,fmt,*args):write(v,B+r,fmt,*args)
 def q(r,fmt,*args):write(v,P+r,fmt,*args)
 now=10000+n
 w(0x2876b0,'<q',now);w(0x2876c0,'<Q',now)
 w(0x2a7598,'<Q',now-rng.choice([0,1,10,100,1000]));w(0x2ca4d0,'<Q',now-rng.choice([0,1,10,100,1000]))
 w(0x2ca4d8,'<q',now-rng.choice([-10,0,1,20,100,1000]))
 w(0x2ca4e0,'<B',rng.choice([0,1,9,10,11,254,255]));w(0x2ca4e4,'<f',rng.choice([0,.25,.5,10,80]));w(0x2ca4e8,'<B',n%3)
 w(0x2a60fa,'<h',rng.choice([0,1,10,100]));w(0x2e7f70,'<I',rng.choice([0,60,144,240,1000]))
 w(0x2a6192,'<B',n%3);w(0x2a6194,'<h',rng.choice([1,2,5,6,16,32,70,255]));w(0x2a6196,'<h',rng.choice([-100,0,1,50,100,500]))
 pitch=rng.choice([0,45,60,85,rng.uniform(45,85)])
 w(0x2c8824,'<3f',rng.choice([-181,-180,0,180,181,359,360]),pitch,rng.uniform(0,20))
 w(0x2a6798,'<2f',rng.choice([pitch,45,85,pitch-.25,pitch+.251,pitch+5]),rng.uniform(-360,360))
 w(0x2876a8,'<2f',rng.choice([0,.001,.1,.5,1]),.1)
 w(0x2a542e,'<2B',n%2,(n//2)%2)
 w(0x28774c,'<f',100);w(0x2a75a0,'<f',rng.choice([100,99.99,99.9,100.01]))
 w(0x2876f0,'<3f',0,rng.choice([0,.01,1]),0);w(0x2a75a8,'<3f',0,0,0)
 w(0x2a75b4,'<2i',rng.randrange(-10,11),rng.randrange(-10,11))
 q(0x7c,'<3I',n%3,0,0xffffffff);q(0x100,'<6B',int(n%7!=0),int(n%3!=0),int(n%5!=0),[255,0,1,2,3,4,127][n%7],(n//7)%2,0)
 q(0x108,'<2I',0,0);q(0x200,'<256h',*[rng.choice([-32768,0,1]) for _ in range(256)])
 if n%8==1:
  w(0x2c8824,'<3f',45,60,2);w(0x2a6798,'<2f',65,0);w(0x2a6192,'<B',1);w(0x2a6196,'<h',100);w(0x2a60fa,'<h',1);w(0x2e7f70,'<I',144)
  w(0x2ca4d0,'<Q',now-1000);w(0x2ca4d8,'<q',now-1000);w(0x2a7598,'<Q',now-1000);w(0x2a75a0,'<f',99.9);w(0x2876a8,'<f',.1)
  q(0x7c,'<I',1);q(0x100,'<4B',1,1,1,(n//8)%4)
 if n>=128 and n%5==0:
  w(rng.choice([0x2c8824,0x2c8828,0x2a6798,0x2a679c,0x2876a8,0x2ca4e4,0x28774c,0x2a75a0,0x2876f0,0x2876f4]),'<I',rng.choice(edges))
 if n>=128 and n%17==0:
  w(rng.choice([0x2876c0,0x2a7598,0x2ca4d0,0x2876b0,0x2ca4d8]),'<Q',rng.choice([0,1,0x7fffffffffffffff,0x8000000000000000,0xffffffffffffffff]))
 return v
rows=[];failures=[];started=time.monotonic();operations=0;key_calls=0;driver_calls=0;pending_updates=0;full_csr=0
for n in range(a.start,a.start+a.count):
 data=make(n);left=C.create_string_buffer(bytes(data));right=C.create_string_buffer(bytes(data));csr=[0x1f80,0x3f80,0x5f80,0x7f80,0x9fc0][n%5]
 lc=probe(left,image,csr);rc=probe(right,None,csr);expected,actual=left.raw[:packet_size],right.raw[:packet_size];ok=expected==actual and lc==rc;full_csr+=lc==rc
 operations+=read(expected,P+0x108,'<I');key_calls+=read(expected,P+0x10c,'<I');driver_calls+=read(expected,P+0x80,'<I')
 pending_updates+=read(data,B+0x2a75b4,'<i')!=read(expected,B+0x2a75b4,'<i')
 rows.append({'id':n,'match':ok,'csr':[lc,rc],'operations':read(expected,P+0x108,'<I'),'keys':read(expected,P+0x10c,'<I'),'used':read(expected,P+0x105,'<B')})
 if not ok:
  failures.append({'id':n,'csr':[lc,rc],'fields':[{'address':hex(addr),'size':size,'differences':[{'offset':i,'original':expected[off+i:off+min(size,i+4)].hex(),'recovered':actual[off+i:off+min(size,i+4)].hex()} for i in range(0,size,4) if expected[off+i:off+min(size,i+4)]!=actual[off+i:off+min(size,i+4)]][:12]} for addr,size,off in fields if expected[off:off+size]!=actual[off:off+size]]})
  for label,value in [('input',data),('original',expected),('recovered',actual)]:(a.output/('failed-'+label+'.bin')).write_bytes(value)
  break
k.VirtualFree(image,0,0x8000)
result={'status':'PASS' if not failures and len(rows)==a.count else 'FAIL','cases':len(rows),'start':a.start,'mismatches':len(failures),'full_packet':True,'full_packet_and_mxcsr':full_csr==len(rows),'full_mxcsr_cases':full_csr,'mxcsr_policy':'full MXCSR','operations':operations,'keys':key_calls,'driver_calls':driver_calls,'pending_updates':pending_updates,'original_range':'65B5C..65F9C','whole_application':False,'seconds':time.monotonic()-started,'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'source_identity':{name:hashlib.sha256((Path(__file__).parent/name).read_bytes()).hexdigest() for name in ['landing_control.hpp','landing_control.cpp','landing_control_probe.cpp','verify_landing_control.py']}}
for name,value in [('result.json',result),('rows.json',rows),('failures.json',failures),('schema.json',fields)]:(a.output/name).write_text(json.dumps(value,indent=2)+'\n',encoding='utf-8')
print(json.dumps(result),flush=True);print(json.dumps(failures),flush=True);raise SystemExit(result['status']!='PASS')
