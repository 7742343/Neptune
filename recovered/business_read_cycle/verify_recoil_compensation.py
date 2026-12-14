"""Original5F2C7 gate +5F53B..5FC58, native CPU in verified EB2 only."""
from pathlib import Path
import argparse,ctypes as C,hashlib,json,random,socket,struct,time
if socket.gethostname().upper()!='PC-20260922EB2':raise SystemExit('Verified EB2 only')
p=argparse.ArgumentParser()
for name in ['image','probe','output']:p.add_argument('--'+name,type=Path,required=True)
p.add_argument('--count',type=int,default=128);p.add_argument('--start',type=int,default=0)
a=p.parse_args();a.output.mkdir(exist_ok=False);raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
lib=C.CDLL(str(a.probe));probe=lib.recoil_compensation_probe;probe.argtypes=[C.c_void_p,C.c_void_p,C.c_uint];probe.restype=C.c_uint
schema=lib.recoil_compensation_schema;schema.argtypes=[C.c_void_p];schema.restype=C.c_uint
triples=(C.c_uint64*512)();number=schema(triples);fields=[tuple(triples[i*3:i*3+3]) for i in range(number)]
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
image=k.VirtualAlloc(B,len(raw),0x3000,4);assert image==B;C.memmove(image,raw,len(raw))
C.memmove(image+0x62d9f,b'\x48\x83\xc4\x60\xc3',5)
old=C.c_uint32();assert k.VirtualProtect(image+0x1000,0x10a000,0x20,C.byref(old))
special=[0,0x80000000,1,0x80000001,0x007fffff,0x807fffff,0x00800000,0x80800000,0x7f7fffff,0xff7fffff,0x7f800000,0xff800000,0x7fc12345,0xffc54321,0x7f812345,0xff812345]
ids=[0x06a2aa10,0x113deb9e,0x4f4e5b1c,0xd0c03eee,0xe5cd38d7]
def make(n):
 rng=random.Random(0x5f2c7000+n);v=bytearray(rng.randbytes(packet_size))
 def w(r,fmt,*args):write(v,B+r,fmt,*args)
 def q(r,fmt,*args):write(v,P+r,fmt,*args)
 w(0x2a6160,'<B',n%23==0);w(0x28769d,'<B',n%31==0);w(0x2e8204,'<B',n%37==0);w(0x2a655c,'<B',0 if n%29==0 else 10)
 w(0x2a66d0,'<B',0 if n%41==0 else 1+n%2);q(8,'<I',0 if n%43==0 else ids[n%5]);w(0x2a6fe8,'<Q',0 if n%4==0 else P+0x2000);w(0x2a6fe0,'<Q',P+0x5000)
 for r in [0x2a614c,0x2a7625]:w(r,'<B',n%5!=0 if r==0x2a614c else n%13==0)
 w(0x2a6150,'<h',0x42);w(0x2a6152,'<h',0x43)
 w(0x2876f0,'<3f',rng.uniform(-75,75),rng.uniform(-180,180),0);w(0x2a75a8,'<3f',rng.uniform(-75,75),rng.uniform(-180,180),0)
 for r in [0x2a6140,0x2a6142]:w(r,'<h',rng.choice([-100,0,50,100,200]))
 w(0x2a60fa,'<h',rng.choice([-100,0,1,10,100]));w(0x2e7f70,'<I',rng.choice([0,64,144,240,0xffffffff]));w(0x2876a8,'<2f',rng.choice([.01,.1,1,-.1]),rng.choice([.01,.1,1,-.1]))
 now=10000+n;w(0x2876c0,'<Q',now);w(0x2a7598,'<Q',(now-rng.choice([-1,0,1,10,100]))&0xffffffffffffffff);w(0x28774c,'<f',100);w(0x2a75a0,'<f',rng.choice([99.99,99,100,101]))
 q(0x51f8,'<16f',1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1);q(0x52f0,'<3f',rng.uniform(-100,100),rng.uniform(-100,100),rng.uniform(-100,100));q(0x2368,'<3f',rng.uniform(-5000,5000),rng.uniform(-5000,5000),rng.uniform(-200,200))
 w(0x2a7aa8,'<3f',0,0,rng.uniform(-100,100));w(0x5eafd0,'<192B',*[0]*192);w(0x5eb0d0,'<64B',*[0]*64)
 states=[0]*256
 for key in [0x51,0x45,0x42,0x43]:states[key]=rng.choice([-32768,0]) if key in [0x42,0x43] or n%7==0 else 0
 q(0x200,'<256h',*states);q(0x90,'<I',0);q(0x60,'<B',n%3==0);q(0x6048,'<I',0)
 if n>=128 and n%19==0:
  r=rng.choice([B+0x2a75a0,B+0x2876a8,B+0x2876ac,P+0x2368,P+0x2370,P+0x52f0,P+0x52f8]);write(v,r,'<I',rng.choice(special))
 return v
_base=make
def make(n):
 rng=random.Random(0x6296b000+n);v=_base(n)
 def w(r,fmt,*args):write(v,B+r,fmt,*args)
 def q(r,fmt,*args):write(v,P+r,fmt,*args)
 w(0x28769d,'<B',n%17==0);w(0x2a6559,'<3B',n%19!=0,0,n%23==0);w(0x2a6761,'<2B',n%3!=0,n%2);q(0x6000,'<B',n%4==0)
 for a in [0x2a618c,0x2a618e,0x2a6190,0x2a6182]:w(a,'<h',rng.choice([-32768,-100,-1,0,0,1,25,50,100,150,32767]))
 w(0x2a66f0,'<3f',*[rng.choice([0,0,rng.uniform(-10,10)]) for _ in range(3)])
 w(0x20ada4,'<3f',*[rng.choice([10000,0,rng.uniform(-10,10)]) for _ in range(3)])
 w(0x2c77c4,'<2f',rng.uniform(-.5,.5),rng.uniform(-.5,.5));w(0x2876d0,'<2f',rng.choice([-1,.01,.1,1,10]),rng.choice([-1,.01,.1,1,10]))
 w(0x2876b0,'<q',10000);w(0x2c77d0,'<q',rng.choice([0,9699,9700,9800,10000,10001]));w(0x2c77d8,'<2f',rng.uniform(-5,5),rng.uniform(-5,5));w(0x2c77e0,'<2f',rng.uniform(-5,5),rng.uniform(-5,5));w(0x2c77e8,'<f',rng.uniform(-360,360));w(0x2c77f0,'<2f',rng.uniform(-5,5),rng.uniform(-5,5))
 w(0x2a75b4,'<2i',rng.choice([-2147483648,-100,0,100,2147483647]),rng.choice([-2147483648,-100,0,100,2147483647]))
 w(0x2876e0,'<3f',0,0,0);w(0x2876ec,'<f',800);w(0x2876fc,'<f',600);w(0x287700,'<16f',1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1);w(0x287760,'<3f',0,0,1)
 w(0x2e8e68,'<14f',1600,1200,800,600,1,1,10,12,15,20,11,13,16,21)
 if n>=128 and n%7==0:w(rng.choice([0x2a66f0,0x2a66f4,0x2a66f8,0x20ada4,0x20ada8,0x20adac,0x2c77c4,0x2c77c8,0x2876a8,0x2876ac,0x2876d0,0x2876d4]),'<I',rng.choice(special))
 return v
rows=[];failures=[];started=time.monotonic()
for n in range(a.start,a.start+a.count):
 data=make(n);left=C.create_string_buffer(bytes(data));right=C.create_string_buffer(bytes(data));csr=[0x1f80,0x3f80,0x5f80,0x7f80,0x9fc0][n%5]
 lc=probe(left,image,csr);rc=probe(right,None,csr);expected,actual=left.raw[:packet_size],right.raw[:packet_size];ok=expected==actual and lc==rc
 rows.append({'id':n,'match':ok,'original_csr':lc,'recovered_csr':rc,'pending_changed':read(expected,B+0x2a75b4,'<Q')!=read(data,B+0x2a75b4,'<Q'),'random_advanced':read(expected,B+0x5ea9e0,'<I')!=read(data,B+0x5ea9e0,'<I')})
 if not ok:
  failures.append({'id':n,'csr':[lc,rc],'fields':[{'address':hex(address),'differences':[{'offset':hex(i),'original':expected[off+i:off+i+4].hex(),'recovered':actual[off+i:off+i+4].hex()} for i in range(0,size,4) if expected[off+i:off+i+4]!=actual[off+i:off+i+4]]} for address,size,off in fields if expected[off:off+size]!=actual[off:off+size]]})
  for name,value in [('input',data),('original',expected),('recovered',actual)]:(a.output/('failed-'+name+'.bin')).write_bytes(value)
  break
k.VirtualFree(image,0,0x8000)
result={'status':'PASS' if not failures and len(rows)==a.count else 'FAIL','cases':len(rows),'start':a.start,'mismatches':len(failures),'range':'6296B..62D9F','native_original_body_and_callees':True,'test_private_exits':['62D9F'],'whole_application':False,'full_mxcsr':True,'pending_changes':sum(r['pending_changed'] for r in rows),'random_advances':sum(r['random_advanced'] for r in rows),'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'seconds':time.monotonic()-started,'source_identity':{name:hashlib.sha256((Path(__file__).parent/name).read_bytes()).hexdigest() for name in ['recoil_compensation.hpp','recoil_compensation.cpp','recoil_compensation_probe.cpp','verify_recoil_compensation.py']}}
for name,value in [('result.json',result),('rows.json',rows),('failures.json',failures),('schema.json',fields)]:(a.output/name).write_text(json.dumps(value,indent=2)+'\n',encoding='utf-8')
print(json.dumps(result),flush=True);print(json.dumps(failures),flush=True);raise SystemExit(0 if result['status']=='PASS' else 1)
