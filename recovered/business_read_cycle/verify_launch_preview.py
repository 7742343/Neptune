"""Original trajectory preparation, native CPU in verified EB2 only."""
from pathlib import Path
import argparse,ctypes as C,hashlib,json,random,socket,struct,time
if socket.gethostname().upper()!='PC-20260922EB2':raise SystemExit('Verified EB2 only')
p=argparse.ArgumentParser()
for name in ['image','probe','output','embree']:p.add_argument('--'+name,type=Path,required=True)
p.add_argument('--count',type=int,default=128);p.add_argument('--start',type=int,default=0)
a=p.parse_args();a.output.mkdir(exist_ok=False);raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
lib=C.CDLL(str(a.probe));probe=lib.launch_preview_probe;probe.argtypes=[C.c_void_p]*7+[C.c_uint];probe.restype=C.c_uint
schema=lib.launch_preview_schema;schema.argtypes=[C.c_void_p];schema.restype=C.c_uint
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
C.memmove(image+0x610d0,b'\x48\x83\xc4\x40\xc3',5)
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

nt=C.WinDLL('ntdll')
def ptr(f):return C.cast(f,C.c_void_p).value
def setptr(r,v):C.memmove(image+r,struct.pack('<Q',v),8)
setptr(0x10b350,ptr(nt.RtlAcquireSRWLockShared));setptr(0x10b348,ptr(nt.RtlReleaseSRWLockShared));setptr(0x2a4988,0);setptr(0x2a4990,0)
assert hashlib.sha256(a.embree.read_bytes()).hexdigest()=='8cdeabd3b0f954f527f692a15bfc73ddb473883df790781a2306f8f1df8980a3'
e=C.CDLL(str(a.embree))
def api(name,args,result):
 f=getattr(e,name);f.argtypes=args;f.restype=result;return f
new_device=api('rtcNewDevice',[C.c_char_p],C.c_void_p);release_device=api('rtcReleaseDevice',[C.c_void_p],None)
new_scene=api('rtcNewScene',[C.c_void_p],C.c_void_p);commit_scene=api('rtcCommitScene',[C.c_void_p],None);release_scene=api('rtcReleaseScene',[C.c_void_p],None)
new_geometry=api('rtcNewGeometry',[C.c_void_p,C.c_uint32],C.c_void_p);buffer=api('rtcSetNewGeometryBuffer',[C.c_void_p,C.c_uint32,C.c_uint32,C.c_uint32,C.c_size_t,C.c_size_t],C.c_void_p)
commit_geometry=api('rtcCommitGeometry',[C.c_void_p],None);attach=api('rtcAttachGeometryByID',[C.c_void_p,C.c_void_p,C.c_uint32],None);release_geometry=api('rtcReleaseGeometry',[C.c_void_p],None)
error=api('rtcGetDeviceError',[C.c_void_p],C.c_uint32);intersect=api('rtcIntersect1',[C.c_void_p,C.c_void_p,C.c_void_p],None);occluded=api('rtcOccluded1',[C.c_void_p,C.c_void_p,C.c_void_p],None)
set_scene=api('rtcSetGeometryInstancedScene',[C.c_void_p,C.c_void_p],None);set_transform=api('rtcSetGeometryTransform',[C.c_void_p,C.c_uint32,C.c_uint32,C.c_void_p],None)
transform=api('rtcGetGeometryTransformFromScene',[C.c_void_p,C.c_uint32,C.c_float,C.c_uint32,C.c_void_p],None)
device=new_device(b'threads=1');assert device;scenes=[];children=[]
for i in range(2):
 child=new_scene(device);tri=new_geometry(device,0);assert child and tri
 vertices=buffer(tri,1,0,0x9003,12,3);indices=buffer(tri,0,0,0x5003,12,1);assert vertices and indices
 C.memmove(vertices,struct.pack('<9f',-3000,-3000,0,3000,-3000,0,0,3000,0),36);C.memmove(indices,struct.pack('<3I',0,1,2),12)
 commit_geometry(tri);attach(child,tri,7);release_geometry(tri);commit_scene(child)
 scene=new_scene(device);inst=new_geometry(device,121);assert scene and inst;set_scene(inst,child)
 matrix=(C.c_float*12)(1,0,0,0,1,0,0,0,1,0,0,-100*i)
 set_transform(inst,0,0x9234,matrix);commit_geometry(inst);attach(scene,inst,13+i);release_geometry(inst);commit_scene(scene)
 assert error(device)==0;scenes.append(scene);children.append(child)
setptr(0x2a4978,scenes[0]);setptr(0x2a4980,scenes[1]);setptr(0x287588,ptr(intersect));setptr(0x287520,ptr(transform));setptr(0x2875e8,ptr(occluded))

_prepare=make
def make(n):
 rng=random.Random(0x609bc000+n);v=_prepare(n)
 def w(r,fmt,*args):write(v,B+r,fmt,*args)
 def q(r,fmt,*args):write(v,P+r,fmt,*args)
 q(0x7600,'<3B',n%11!=0,n%2,n%13!=0)
 w(0x2a655c,'<B',0 if n%17==0 else 10);w(0x2a66d0,'<B',n%5);w(0x2a66d4,'<f',rng.choice([-1,0,1,2,4,5,10]))
 w(0x20ad90,'<B',rng.choice([0,1,2,3,5]));w(0x20ad94,'<f',rng.choice([2.5,5,10]))
 w(0x2c5c44,'<3B',n%2,n%3==0,n%4==1);w(0x2c5c58,'<2B',n%7==0,n%4==2)
 w(0x2c5c54,'<f',rng.choice([99,99.5,99.6,99.7,100,101]));w(0x2c5c40,'<f',rng.choice([-1,0,.01,.1,1,2,4]))
 w(0x20ae38,'<f',rng.choice([-1,0,.5,1,2,5]));w(0x2a7625,'<B',n%19==0);w(0x2a7646,'<B',n%7==0);w(0x2a7647,'<B',n%3==0)
 for i in range(4):
  w(0x2d23e0+i*0x1a28+0x50,'<f',rng.uniform(-10,10))
  w(0x2d23e0+i*0x1a28+0x1a24,'<2B',rng.randrange(2),1 if n%2 else int(i<n%4))
 q(0x7000,'<i',n%5);q(0x7004,'<6f',rng.uniform(-100,100),rng.uniform(-100,100),rng.uniform(1,50),rng.uniform(-10,10),rng.uniform(-10,10),rng.uniform(-10,10))
 q(0x74dc,'<i',n%9);q(0x74e0,'<11f',rng.choice([0,100,500,2120]),980,rng.choice([-1,0,.01,.032,.1,.5,2,5]),100,500,.5,150,200,.27,.33,3)
 for i in range(8):
  target=0x701c+i*0x98
  q(target,'<36f',*[rng.uniform(-200,200) for _ in range(36)])
  q(target+144,'<i',8);q(target+148,'<I',i+1)
 w(0x2a49c0,'<B',n%23!=0);w(0x2a49c1,'<B',1);w(0x2a49c2,'<B',1);w(0x2a49e0,'<3f',0,0,0)
 if n%5==0:w(0x2d23c8,'<3I',0x80000000,0x80000000,0)
 if n>=128 and n%47==0:w(rng.choice([0x2c5c54,0x2c5c40,0x20ad94,0x2a66d4]),'<I',rng.choice(special))
 return v
rows=[];failures=[];started=time.monotonic()
for n in range(a.start,a.start+a.count):
 data=make(n);left=C.create_string_buffer(bytes(data));right=C.create_string_buffer(bytes(data));csr=[0x1f80,0x3f80,0x5f80,0x7f80,0x9fc0][n%5]
 lc=probe(left,image,*scenes,ptr(intersect),ptr(transform),ptr(occluded),csr);rc=probe(right,None,*scenes,ptr(intersect),ptr(transform),ptr(occluded),csr)
 expected,actual=left.raw[:packet_size],right.raw[:packet_size];ok=expected==actual and lc==rc
 rows.append({'id':n,'match':ok,'original_csr':lc,'recovered_csr':rc,'found':read(expected,B+0x2c5d30,'<I'),'samples':read(expected,B+0x2c7550,'<i'),'hits':read(expected,B+0x2c76f4,'<i'),'queued':read(expected,B+0x2c5c59,'<B'),'slots_changed':expected[offset(B+0x2d23e0):offset(B+0x2d23e0)+0x68a0]!=data[offset(B+0x2d23e0):offset(B+0x2d23e0)+0x68a0],'new_fire':bool(read(expected,B+0x2a7646,'<B') and not read(data,B+0x2a7646,'<B'))})
 if not ok:
  failures.append({'id':n,'csr':[lc,rc],'fields':[{'address':hex(address),'differences':[{'offset':hex(i),'original':expected[off+i:off+i+4].hex(),'recovered':actual[off+i:off+i+4].hex()} for i in range(0,size,4) if expected[off+i:off+i+4]!=actual[off+i:off+i+4]]} for address,size,off in fields if expected[off:off+size]!=actual[off:off+size]]})
  for name,value in [('input',data),('original',expected),('recovered',actual)]:(a.output/('failed-'+name+'.bin')).write_bytes(value)
  break
device_error=error(device)
for s in scenes+children:release_scene(s)
release_device(device);k.VirtualFree(image,0,0x8000)
result={'status':'PASS' if not failures and len(rows)==a.count and device_error==0 else 'FAIL','cases':len(rows),'start':a.start,'mismatches':len(failures),'range':'609BC..610D0','native_original_body_and_callees':True,'test_private_exits':['610D0'],'whole_application':False,'full_mxcsr':True,'actual_original_embree':True,'embree_error':device_error,'selected':sum(r['found'] for r in rows),'samples':sum(r['samples'] for r in rows),'hits':sum(r['hits'] for r in rows),'enqueues':sum(r['slots_changed'] for r in rows),'new_fires':sum(r['new_fire'] for r in rows),'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'seconds':time.monotonic()-started,'source_identity':{name:hashlib.sha256((Path(__file__).parent/name).read_bytes()).hexdigest() for name in ['launch_preview.hpp','launch_preview.cpp','launch_preview_probe.cpp','verify_launch_preview.py']}}
for name,value in [('result.json',result),('rows.json',rows),('failures.json',failures),('schema.json',fields)]:(a.output/name).write_text(json.dumps(value,indent=2)+'\n',encoding='utf-8')
print(json.dumps(result),flush=True);print(json.dumps(failures),flush=True);raise SystemExit(0 if result['status']=='PASS' else 1)

