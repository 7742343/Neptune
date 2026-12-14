"""Original5F2C7 gate +5F53B..5FC58, native CPU in verified EB2 only."""
from pathlib import Path
import argparse,ctypes as C,hashlib,json,random,socket,struct,time
if socket.gethostname().upper()!='PC-20260922EB2':raise SystemExit('Verified EB2 only')
p=argparse.ArgumentParser()
for name in ['image','probe','output']:p.add_argument('--'+name,type=Path,required=True)
p.add_argument('--count',type=int,default=128);p.add_argument('--start',type=int,default=0)
a=p.parse_args();a.output.mkdir(exist_ok=False);raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
lib=C.CDLL(str(a.probe));probe=lib.direct_launch_probe;probe.argtypes=[C.c_void_p,C.c_void_p,C.c_uint];probe.restype=C.c_uint
schema=lib.direct_launch_schema;schema.argtypes=[C.c_void_p];schema.restype=C.c_uint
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
for r,b in [(0x5f38f,b'\x31\xc0\x48\x83\xc4\x40\xc3'),(0x5fc58,b'\xf3\x44\x0f\x11\x8d\x00\x67\x00\x00\xf3\x44\x0f\x11\xa5\x04\x67\x00\x00\xb8\x01\x00\x00\x00\x48\x83\xc4\x40\xc3')]:C.memmove(image+r,b,len(b))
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
rows=[];failures=[];started=time.monotonic()
for n in range(a.start,a.start+a.count):
 data=make(n);left=C.create_string_buffer(bytes(data));right=C.create_string_buffer(bytes(data));csr=[0x1f80,0x3f80,0x5f80,0x7f80,0x9fc0][n%5]
 lc=probe(left,image,csr);rc=probe(right,None,csr);expected,actual=left.raw[:packet_size],right.raw[:packet_size]
 route=read(expected,P+0x6048,'<I');full=not route;mask=0xffffffff if full else 0xffffffc0
 ok=expected==actual and (lc&mask)==(rc&mask)
 rows.append({'id':n,'match':ok,'original_csr':lc,'recovered_csr':rc,'full_mxcsr':full,'launch':route,'controller_used':read(expected,P+0x6000,'<B'),'pending_changed':read(expected,B+0x2a75b4,'<Q')!=read(data,B+0x2a75b4,'<Q'),'key_calls':read(expected,P+0x90,'<I')})
 if not ok:
  failures.append({'id':n,'csr':[lc,rc],'fields':[{'address':hex(address),'original':expected[off:off+size].hex(),'recovered':actual[off:off+size].hex()} for address,size,off in fields if expected[off:off+size]!=actual[off:off+size]]})
  for name,value in [('input',data),('original',expected),('recovered',actual)]:(a.output/('failed-'+name+'.bin')).write_bytes(value)
  break
k.VirtualFree(image,0,0x8000)
result={'status':'PASS' if not failures and len(rows)==a.count else 'FAIL','cases':len(rows),'start':a.start,'mismatches':len(failures),'range':'5F2C7 gate +[5F53B,5FC58)','native_original_body_and_callees':True,'test_private_exits':['5F38F','5FC58'],'whole_application':False,'full_mxcsr_cases':sum(r['full_mxcsr'] for r in rows),'launches':sum(r['launch'] for r in rows),'pending_updates':sum(r['pending_changed'] for r in rows),'key_calls':sum(r['key_calls'] for r in rows),'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'seconds':time.monotonic()-started,'source_identity':{name:hashlib.sha256((Path(__file__).parent/name).read_bytes()).hexdigest() for name in ['direct_launch.hpp','direct_launch.cpp','direct_launch_probe.cpp','verify_direct_launch.py']}}
for name,value in [('result.json',result),('rows.json',rows),('failures.json',failures),('schema.json',fields)]:(a.output/name).write_text(json.dumps(value,indent=2)+'\n',encoding='utf-8')
print(json.dumps(result),flush=True);print(json.dumps(failures),flush=True);raise SystemExit(0 if result['status']=='PASS' else 1)
