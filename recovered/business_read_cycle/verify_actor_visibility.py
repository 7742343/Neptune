"""Actual EB2 CPU actor visibility differential with original Embree4."""
from pathlib import Path
import argparse,ctypes as C,hashlib,json,math,random,socket,struct,time
if socket.gethostname().upper()!='PC-20260922EB2':raise SystemExit('Verified EB2 only')
p=argparse.ArgumentParser()
for key in ['image','probe','reference','embree','output']:p.add_argument('--'+key,type=Path,required=True)
p.add_argument('--count',type=int,default=1024)
a=p.parse_args();a.output.mkdir(exist_ok=False);raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
assert hashlib.sha256(a.embree.read_bytes()).hexdigest()=='8cdeabd3b0f954f527f692a15bfc73ddb473883df790781a2306f8f1df8980a3'
lib=C.CDLL(str(a.probe));probe=lib.actor_visibility_probe
probe.argtypes=[C.c_uint32,C.c_void_p,C.c_void_p,C.c_void_p,C.c_void_p,C.c_uint32];probe.restype=None
reference=C.CDLL(str(a.reference));native=reference.native_actor_visibility_reference
native.argtypes=[C.c_void_p,C.c_uint32,C.c_void_p,C.c_uint32];native.restype=None
k=C.WinDLL('kernel32',use_last_error=True);nt=C.WinDLL('ntdll')
k.VirtualAlloc.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32,C.c_uint32];k.VirtualAlloc.restype=C.c_void_p
k.VirtualProtect.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32,C.POINTER(C.c_uint32)];k.VirtualProtect.restype=C.c_int
k.VirtualFree.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32];k.VirtualFree.restype=C.c_int
image=k.VirtualAlloc(None,len(raw),0x3000,4);assert image
C.memmove(image,raw,len(raw));old=C.c_uint32();assert k.VirtualProtect(image,len(raw),2,C.byref(old))
for begin,length,permission in [(0x2000,0x1000,0x20),(0x7000,0x1000,0x20),(0x42000,0x3000,0x20),(0xf4000,0x6000,0x20),(0x2e8000,0x1000,4),(0x1f000,0x2000,0x20),(0x23000,0x1000,0x20),(0x25000,0x1000,0x20),(0x29000,0x1000,0x20),(0x30000,0x2000,0x20),(0x10b000,0x1000,4),(0x287000,0x1000,4),(0x2a4000,0x1000,4)]:
 assert k.VirtualProtect(image+begin,length,permission,C.byref(old))
def ptr(f):return C.cast(f,C.c_void_p).value
def setptr(r,v):C.memmove(image+r,struct.pack('<Q',v),8)
setptr(0x10b350,ptr(nt.RtlAcquireSRWLockShared));setptr(0x10b348,ptr(nt.RtlReleaseSRWLockShared));setptr(0x2a4988,0);setptr(0x2a4990,0)
e=C.CDLL(str(a.embree))
def api(name,args,result):
 f=getattr(e,name);f.argtypes=args;f.restype=result;return f
new_device=api('rtcNewDevice',[C.c_char_p],C.c_void_p);release_device=api('rtcReleaseDevice',[C.c_void_p],None)
new_scene=api('rtcNewScene',[C.c_void_p],C.c_void_p);commit_scene=api('rtcCommitScene',[C.c_void_p],None);release_scene=api('rtcReleaseScene',[C.c_void_p],None)
new_geometry=api('rtcNewGeometry',[C.c_void_p,C.c_uint32],C.c_void_p)
buffer=api('rtcSetNewGeometryBuffer',[C.c_void_p,C.c_uint32,C.c_uint32,C.c_uint32,C.c_size_t,C.c_size_t],C.c_void_p)
commit_geometry=api('rtcCommitGeometry',[C.c_void_p],None);attach=api('rtcAttachGeometryByID',[C.c_void_p,C.c_void_p,C.c_uint32],None);release_geometry=api('rtcReleaseGeometry',[C.c_void_p],None)
error=api('rtcGetDeviceError',[C.c_void_p],C.c_uint32)
functions=[api('rtcOccluded'+str(n),[C.c_void_p]*(3 if n==1 else 4),None) for n in [1,4,8,16]]
device=new_device(b'threads=1');assert device
scenes=[]
for i in range(2):
 scene=new_scene(device);tri=new_geometry(device,0);assert scene and tri
 vertices=buffer(tri,1,0,0x9003,12,3);indices=buffer(tri,0,0,0x5003,12,1);assert vertices and indices
 x=-6+i*12;z=2+i*3
 C.memmove(vertices,struct.pack('<9f',x-8,-8,z,x+8,-8,z,x,8,z),36);C.memmove(indices,struct.pack('<3I',0,1,2),12)
 commit_geometry(tri);attach(scene,tri,13+i);release_geometry(tri);commit_scene(scene);assert error(device)==0;scenes.append(scene)
setptr(0x2a4978,scenes[0]);setptr(0x2a4980,scenes[1])

function_array=(C.c_void_p*4)(*[ptr(f) for f in functions])
bind=reference.actor_visibility_engine_bind;bind.argtypes=[C.c_void_p];bind.restype=None;bind(function_array)
stats=reference.actor_visibility_engine_stats;stats.argtypes=[C.c_void_p];stats.restype=None
for r,f in zip([0x2875e8,0x2875f0,0x2875f8,0x287600],function_array):setptr(r,f)
def counts():
 out=(C.c_uint64*8)();stats(out);return list(out)

SIZE=0x9d0
def make(mode,n):
 rng=random.Random(0x43938000+mode*100000+n);v=bytearray(rng.randbytes(SIZE))
 def w(off,fmt,*args):struct.pack_into(fmt,v,off,*args)
 w(0x18,'<B',10 if n%31==0 else 8);w(0x1e,'<B',n%29==0);w(0x1f,'<B',n%3==0)
 w(0x254,'<B',n%7==0);w(0x1ac,'<B',n%11!=0);w(0x1dc,'<f',[.01,.1,.3,1,2,5][n%6]);w(0x250,'<f',[0,.1,1,5,10,20,40,80,200,1000][n//6%10])
 w(0x1f8,'<16f',1,0,0,0,0,1,0,0,0,0,1,0,rng.uniform(-4,4),rng.uniform(-4,4),rng.uniform(-10,20),1)
 for j in range(17):w(0x29c+j*12,'<3f',rng.uniform(-12,12),rng.uniform(-12,12),rng.uniform(-10,20))
 for j in range(19):
  w(0x37c+j*20,'<3f',rng.uniform(-12,12),rng.uniform(-12,12),rng.uniform(10,20))
  w(0x4f9+j,'<B',(n+j)%5!=0)
 w(0x688,'<3f',rng.uniform(-2,2),rng.uniform(-2,2),rng.uniform(10,15));w(0x894,'<i',n%21)
 for j in range(20):
  w(0x6a0+j*12,'<3f',math.cos(j*.314)*15,math.sin(j*.314)*15,12)
  w(0x790+j,'<B',(j+n)%3!=0)
 w(0x8b0,'<3f',rng.uniform(-4,4),rng.uniform(-4,4),-4)
 w(0x8c0,'<3f',rng.uniform(-2,2),rng.uniform(-2,2),rng.uniform(-500,500))
 v[0x8cc:0x8cf]=b'\1\1\1'
 if n%13==0:v[0x8cc+n//13%3]=0
 w(0x8d0,'<3f',1,0,0);w(0x8e0,'<3f',0,1,0)
 if n%7==0:w(0x8d0,'<3f',0,1,0);w(0x8e0,'<3f',0,0,1)
 w(0x8f0,'<3f',rng.uniform(-2,2),rng.uniform(-2,2),rng.uniform(-2,2));w(0x900,'<2f',800,600)
 w(0x910,'<16f',1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1)
 if n%3==0:w(0x910,'<16f',0,1,0,0,1,0,0,0,0,0,1,0,1,-1,2,1)
 w(0x950,'<14f',1600,1200,800,600,rng.choice([.5,1,1.5,2]),1,12,16,24,32,13,18,26,36)
 w(0x990,'<3f',rng.uniform(-20,20),rng.uniform(-10,10),rng.uniform(5,20))
 w(0x9a0,'<3f',rng.uniform(-20,20),rng.uniform(-10,10),rng.uniform(5,20))
 w(0x9c0,'<f',[.001,.1,1,2,20,100,0,-1][n%8]);w(0x9c4,'<B',n%3)
 if n%23==0:v[0x9a0:0x9ac]=v[0x990:0x99c]
 bits=[0,0x80000000,0x3f000000,0xbf000000,0x3effffff,0x3f000001,0xbeffffff,0xbf000001,0x3f800000,0xbf800000,0x3f7fffff,0xbf7fffff,0x3f800001,0xbf800001,0x00800000,0x80800000,1,0x80000001,0x7f800000,0xff800000,0x7fc12345,0xffc12345,0x7f812345,0xff812345]
 if n<len(bits):w(0x9c8,'<I',bits[n])
 elif n%3:w(0x9c8,'<f',rng.uniform(-1,1))
 else:w(0x9c8,'<I',rng.getrandbits(32))
 return v
rows=[];failures=[];totals=[0]*8;mode_counts=[0]*6;ring_counts=set();changed_edges=set();changed_ring=set();started=time.monotonic()
for mode in range(6):
 for n in range(a.count):
  data=make(mode,n);csr=[0x1f80,0x3f80,0x5f80,0x7f80,0x9fc0][n%5]
  original=C.create_string_buffer(bytes(data));counts();native(image,mode,original,csr);expected=original.raw[:SIZE];left=counts()
  recovered=C.create_string_buffer(bytes(data));probe(mode,recovered,*scenes,function_array,csr);actual=recovered.raw[:SIZE];right=counts()
  match=expected==actual and left==right;mode_counts[mode]+=1;totals=[x+y for x,y in zip(totals,left)]
  if mode in [1,4] and (data[0x254] or data[0x1ac]):ring_counts.add(struct.unpack_from('<i',expected,0x894)[0])
  if mode in [2,4]:
   for j in range(18):
    begin=0x520+j*12
    if expected[begin:begin+12]!=data[begin:begin+12]:changed_edges.add(j)
   for j in range(20):
    begin=0x7a4+j*12
    if expected[begin:begin+12]!=data[begin:begin+12]:changed_ring.add(j)
  rows.append({'mode':mode,'id':n,'match':match,'calls':left[:4],'hit_lanes':left[4:]})
  if not match:
   differences=[{'offset':hex(i),'original':expected[i:i+16].hex(),'recovered':actual[i:i+16].hex()} for i in range(0,SIZE,4) if expected[i:i+4]!=actual[i:i+4]]
   failures.append({'mode':mode,'id':n,'csr':hex(csr),'original_stats':left,'recovered_stats':right,'differences':differences})
   for name,value in [('input',data),('original',expected),('recovered',actual)]:(a.output/('failed-'+name+'.bin')).write_bytes(value)
   break
  if len(rows)%512==0:print(json.dumps({'cases':len(rows),'modes':mode_counts,'calls':totals[:4],'hit_lanes':totals[4:]}),flush=True)
 if failures:break
device_error=error(device)
for scene in scenes:release_scene(scene)
release_device(device);k.VirtualFree(image,0,0x8000)
result={'status':'PASS' if not failures and len(rows)==a.count*6 and device_error==0 and totals[4]>0 and totals[7]>0 and len(changed_edges)==18 and len(changed_ring)==20 else 'FAIL','cases':len(rows),'planned':a.count*6,'mode_counts':mode_counts,'mismatches':len(failures),'actual_engine_calls':totals[:4],'actual_hit_lanes':totals[4:],'ring_counts':sorted(ring_counts),'boundary_edges_written':sorted(changed_edges),'ring_boundaries_written':sorted(changed_ring),'embree_error':device_error,'mxcsr_flags_compared':False,'reason':'Full291C4 private inactive lanes have independently proven nondeterministic exception flags; all external bytes and actual engine call/hit counts compare exactly.','image_sha256':digest,'whole_application':False,'seconds':time.monotonic()-started,'source_identity':{name:hashlib.sha256((Path(__file__).parent/name).read_bytes()).hexdigest() for name in ['actor_visibility.hpp','actor_visibility.cpp','actor_visibility_probe.cpp','native_actor_visibility_reference.cpp','verify_actor_visibility.py']}}
for name,value in [('verification-actor-visibility.json',result),('rows.json',rows),('failures.json',failures)]:(a.output/name).write_text(json.dumps(value,indent=2)+'\n',encoding='utf-8')
print(json.dumps(result),flush=True);raise SystemExit(0 if result['status']=='PASS' else 1)
