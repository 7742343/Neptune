"""Original trajectory preparation, native CPU in verified EB2 only."""
from pathlib import Path
import argparse,ctypes as C,hashlib,json,random,socket,struct,time
if socket.gethostname().upper()!='PC-20260922EB2':raise SystemExit('Verified EB2 only')
p=argparse.ArgumentParser()
for name in ['image','probe','output']:p.add_argument('--'+name,type=Path,required=True)
p.add_argument('--count',type=int,default=128);p.add_argument('--start',type=int,default=0)
a=p.parse_args();a.output.mkdir(exist_ok=False);raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
lib=C.CDLL(str(a.probe));probe=lib.launch_display_probe;probe.argtypes=[C.c_void_p,C.c_void_p,C.c_uint];probe.restype=C.c_uint
schema=lib.launch_display_schema;schema.argtypes=[C.c_void_p];schema.restype=C.c_uint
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
C.memmove(image+0x61c23,b'\x48\x83\xc4\x60\xc3',5)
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
 w(0x2a6160,'<B',n%13!=0);w(0x2a6161,'<B',n%2);w(0x2a66d0,'<B',n%4);w(0x2a66d8,'<B',rng.choice([0,0x10]));w(0x2a6fe0,'<Q',0 if n%17==0 else P+0x5000)
 for r in range(0x2a6162,0x2a6174,2):w(r,'<h',rng.choice([-100,-1,0,1,20,50,100,1000,32767]))
 w(0x2a6174,'<B',n%3);w(0x2c5c58,'<B',n%3==0);w(0x2c5c46,'<B',n%5==0)
 for r in [0x2c5c48,0x2c5c60,0x2c5d08,0x2c5d18,0x2a7aa8]:w(r,'<3f',rng.uniform(-1000,1000),rng.uniform(-1000,1000),rng.uniform(-1000,1000))
 w(0x2d23c8,'<3f',0,0,0) if n%2==0 else w(0x2d23c8,'<3f',rng.uniform(-100,100),rng.uniform(-100,100),rng.uniform(-100,100))
 w(0x2c5d24,'<f',rng.choice([-1,0,1,98,99,99.9,99.97,100,101]));w(0x2c5d28,'<B',n%2)
 w(0x2a6fd8,'<Q',P+0x10000)
 for i in range(72):
  off=0x10000+i*0x8a8;q(off,'<B',0 if n%9==0 else rng.randrange(2));q(off+0x89,'<B',rng.randrange(2));q(off+0x8d,'<2B',rng.randrange(8)==0,rng.randrange(8)==0);q(off+0x254,'<B',rng.randrange(2));q(off+0x8a0,'<Q',P+0x10000+(64+i)*0x8a8 if i<8 else 0)
  for pos in [0x368,0x3a4,0x688,0x37c,0x390,0x3b8,0x408,0x458,0x4a8]:q(off+pos,'<3f',rng.uniform(-15000,15000),rng.uniform(-15000,15000),rng.uniform(-100,100))
  q(off+0x248,'<2f',rng.uniform(-1,1),rng.uniform(-1,1));q(off+8,'<I',i+1)
 if n%8==1:
  for i in range(72):
   off=0x10000+i*0x8a8;q(off,'<B',1);q(off+0x89,'<B',1);q(off+0x8d,'<2B',0,0);q(off+0x368,'<3f',i*50,i*100,0)
 if n>=128 and n%11==0:w(rng.choice([0x2c5d24,0x2c5d18,0x2c5d08,0x2a7aa8]),'<I',rng.choice(special))
 return v

_prepare=make
def make(n):
 rng=random.Random(0x610d0000+n);v=_prepare(n)
 def w(r,fmt,*args):write(v,B+r,fmt,*args)
 def q(r,fmt,*args):write(v,P+r,fmt,*args)
 q(0x7600,'<3B',n%11!=0,n%2,n%13!=0);q(0x760c,'<f',rng.choice([-20,0,10,25,100]));q(0x7610,'<B',n%2)
 w(0x2a655c,'<B',0 if n%17==0 else 10);w(0x2a66d0,'<B',n%5);w(0x2a66d4,'<f',rng.choice([-1,0,1,2,4,5,10]));w(0x2a66c0,'<B',n%19!=0)
 w(0x20ad94,'<f',rng.choice([0,2.5,5,10]));w(0x20ae38,'<f',rng.choice([-1,0,.5,1,2,5]));w(0x2c5c58,'<B',n%7==0);w(0x2a7625,'<B',n%23==0)
 w(0x28eff4,'<i',n%13);q(0x194,'<I',0);q(0x198,'<I',rng.choice([0,23,24,192,1024,4096,65536,65536]))
 w(0x2876e0,'<3f',0,0,0);w(0x2876ec,'<f',800);w(0x2876fc,'<f',600);w(0x287700,'<16f',1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1)
 w(0x2e8e68,'<14f',1600,1200,800,600,rng.choice([.5,1,1.5]),rng.choice([.5,1,1.5]),10,12,15,20,11,13,16,21)
 w(0x2c5d30,'<Ii',n%3!=0,rng.choice([-1,0,1,3,7,8]));w(0x2c5d40,'<f',rng.choice([-1,0,.1,.5,1,2,5]))
 w(0x2c5d44,'<3f',rng.uniform(-500,500),rng.uniform(-300,300),rng.uniform(100,1000))
 count=rng.choice([0,1,2,4,16,64,384]);w(0x2c7550,'<i',count);hits=n%9;w(0x2c76f4,'<i',hits)
 for i in range(384):
  w(0x2c5d50+i*16,'<4f',-200+i*2,-100+i,rng.uniform(100,1000),i*.016)
 for i in range(8):
  w(0x2c7554+i*12,'<3f',rng.uniform(-500,500),rng.uniform(-300,300),rng.uniform(100,1000));w(0x2c7634+i*12,'<3f',1,0,0);w(0x2c7694+i*12,'<3f',0,1,0);w(0x2c7614+i*4,'<f',i*.25)
 q(0x7000,'<i',n%5);q(0x74dc,'<i',n%9)
 for i in range(8):q(0x701c+i*0x98+12,'<3f',rng.uniform(-500,500),rng.uniform(-300,300),rng.uniform(100,1000))
 if n>=128 and n%17==0:write(v,rng.choice([B+0x20ad94,B+0x20ae38,B+0x2c5d40,B+0x2c5d44,P+0x760c,B+0x2e8e7c]),'<I',rng.choice(special))
 return v
rows=[];failures=[];started=time.monotonic()
for n in range(a.start,a.start+a.count):
 data=make(n);left=C.create_string_buffer(bytes(data));right=C.create_string_buffer(bytes(data));csr=[0x1f80,0x3f80,0x5f80,0x7f80,0x9fc0][n%5]
 lc=probe(left,image,csr);rc=probe(right,None,csr);expected,actual=left.raw[:packet_size],right.raw[:packet_size];ok=expected==actual and lc==rc
 rows.append({'id':n,'match':ok,'original_csr':lc,'recovered_csr':rc,'draw_bytes':read(expected,P+0x194,'<I'),'reset':read(expected,B+0x2c76f8,'<I')==0})
 if not ok:
  failures.append({'id':n,'csr':[lc,rc],'fields':[{'address':hex(address),'differences':[{'offset':hex(i),'original':expected[off+i:off+i+4].hex(),'recovered':actual[off+i:off+i+4].hex()} for i in range(0,size,4) if expected[off+i:off+i+4]!=actual[off+i:off+i+4]]} for address,size,off in fields if expected[off:off+size]!=actual[off:off+size]]})
  for name,value in [('input',data),('original',expected),('recovered',actual)]:(a.output/('failed-'+name+'.bin')).write_bytes(value)
  break
k.VirtualFree(image,0,0x8000)
result={'status':'PASS' if not failures and len(rows)==a.count else 'FAIL','cases':len(rows),'start':a.start,'mismatches':len(failures),'range':'610D0..61C23','native_original_body_and_callees':True,'test_private_exits':['61C23'],'whole_application':False,'full_mxcsr':True,'draw_bytes':sum(r['draw_bytes'] for r in rows),'nonempty_draws':sum(r['draw_bytes']>0 for r in rows),'reset':sum(r['reset'] for r in rows),'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'seconds':time.monotonic()-started,'source_identity':{name:hashlib.sha256((Path(__file__).parent/name).read_bytes()).hexdigest() for name in ['launch_display.hpp','launch_display.cpp','launch_status_text.hpp','launch_display_probe.cpp','verify_launch_display.py']}}
for name,value in [('result.json',result),('rows.json',rows),('failures.json',failures),('schema.json',fields)]:(a.output/name).write_text(json.dumps(value,indent=2)+'\n',encoding='utf-8')
print(json.dumps(result),flush=True);print(json.dumps(failures),flush=True);raise SystemExit(0 if result['status']=='PASS' else 1)

