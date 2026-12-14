"""Original-CPU 8084/75168/294BC differential, including real Embree instances."""
from pathlib import Path
import argparse,ctypes as C,datetime,hashlib,json,random,socket,struct,time
if socket.gethostname().upper()!='PC-20260922EB2':raise SystemExit('Verified EB2 only')
p=argparse.ArgumentParser()
for key in ['image','probe','reference','embree','output']:p.add_argument('--'+key,type=Path,required=True)
p.add_argument('--count',type=int,default=4096)
a=p.parse_args();a.output.mkdir(exist_ok=False);raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
assert hashlib.sha256(a.embree.read_bytes()).hexdigest()=='8cdeabd3b0f954f527f692a15bfc73ddb473883df790781a2306f8f1df8980a3'
lib=C.CDLL(str(a.probe));probe=lib.projectile_geometry_probe;probe.argtypes=[C.c_uint32,C.c_void_p,C.c_void_p,C.c_void_p,C.c_void_p,C.c_void_p,C.c_uint32];probe.restype=None
native=C.CDLL(str(a.reference)).native_projectile_geometry_reference;native.argtypes=[C.c_void_p,C.c_uint32,C.c_void_p,C.c_uint32];native.restype=None
k=C.WinDLL('kernel32',use_last_error=True);nt=C.WinDLL('ntdll')
k.VirtualAlloc.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32,C.c_uint32];k.VirtualAlloc.restype=C.c_void_p
k.VirtualProtect.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32,C.POINTER(C.c_uint32)];k.VirtualProtect.restype=C.c_int
k.VirtualFree.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32];k.VirtualFree.restype=C.c_int
image=k.VirtualAlloc(None,len(raw),0x3000,4);assert image
C.memmove(image,raw,len(raw));old=C.c_uint32();assert k.VirtualProtect(image,len(raw),2,C.byref(old))
for begin,length,permission in [(0x2000,0x2000,0x20),(0x8000,0x1000,0x20),(0x29000,0x1000,0x20),(0x75000,0x1000,0x20),(0x10b000,0x1000,4),(0x287000,0x1000,4),(0x2a4000,0x1000,4),(0x2e8000,0x1000,4)]:assert k.VirtualProtect(image+begin,length,permission,C.byref(old))
def ptr(f):return C.cast(f,C.c_void_p).value
def setptr(r,v):C.memmove(image+r,struct.pack('<Q',v),8)
setptr(0x10b350,ptr(nt.RtlAcquireSRWLockShared));setptr(0x10b348,ptr(nt.RtlReleaseSRWLockShared));setptr(0x2a4988,0);setptr(0x2a4990,0)
e=C.CDLL(str(a.embree))
def api(name,args,result):
 f=getattr(e,name);f.argtypes=args;f.restype=result;return f
new_device=api('rtcNewDevice',[C.c_char_p],C.c_void_p);release_device=api('rtcReleaseDevice',[C.c_void_p],None)
new_scene=api('rtcNewScene',[C.c_void_p],C.c_void_p);commit_scene=api('rtcCommitScene',[C.c_void_p],None);release_scene=api('rtcReleaseScene',[C.c_void_p],None)
new_geometry=api('rtcNewGeometry',[C.c_void_p,C.c_uint32],C.c_void_p);buffer=api('rtcSetNewGeometryBuffer',[C.c_void_p,C.c_uint32,C.c_uint32,C.c_uint32,C.c_size_t,C.c_size_t],C.c_void_p)
commit_geometry=api('rtcCommitGeometry',[C.c_void_p],None);attach=api('rtcAttachGeometryByID',[C.c_void_p,C.c_void_p,C.c_uint32],None);release_geometry=api('rtcReleaseGeometry',[C.c_void_p],None)
error=api('rtcGetDeviceError',[C.c_void_p],C.c_uint32);intersect=api('rtcIntersect1',[C.c_void_p,C.c_void_p,C.c_void_p],None)
set_scene=api('rtcSetGeometryInstancedScene',[C.c_void_p,C.c_void_p],None);set_transform=api('rtcSetGeometryTransform',[C.c_void_p,C.c_uint32,C.c_uint32,C.c_void_p],None)
transform=api('rtcGetGeometryTransformFromScene',[C.c_void_p,C.c_uint32,C.c_float,C.c_uint32,C.c_void_p],None)
device=new_device(b'threads=1');assert device
scenes=[];children=[]
for i in range(2):
 child=new_scene(device);tri=new_geometry(device,0);assert child and tri
 vertices=buffer(tri,1,0,0x9003,12,3);indices=buffer(tri,0,0,0x5003,12,1);assert vertices and indices
 C.memmove(vertices,struct.pack('<9f',-10,-10,0,10,-10,0,0,10,0),36);C.memmove(indices,struct.pack('<3I',0,1,2),12)
 commit_geometry(tri);attach(child,tri,7);release_geometry(tri);commit_scene(child)
 scene=new_scene(device);inst=new_geometry(device,121);assert scene and inst;set_scene(inst,child)
 matrix=(C.c_float*12)(1,0,0.2,0.1,1,0.1,0,0,1.2,-4+8*i,0,3+i)
 set_transform(inst,0,0x9234,matrix);commit_geometry(inst);attach(scene,inst,13+2*i);release_geometry(inst);commit_scene(scene)
 assert error(device)==0;scenes.append(scene);children.append(child)
setptr(0x2a4978,scenes[0]);setptr(0x2a4980,scenes[1]);setptr(0x287588,ptr(intersect));setptr(0x287520,ptr(transform))
edges=[0,0x80000000,1,0x80000001,0x007fffff,0x807fffff,0x00800000,0x80800000,0x7f7fffff,0xff7fffff,0x7f800000,0xff800000,0x7fc00000,0xffc00000,0x7f812345,0xff812345]
def make(mode,n):
 rng=random.Random(0x294bc000+mode*10000+n);v=bytearray(rng.randbytes(236))
 struct.pack_into('<6f',v,0,*[rng.uniform(-200,200) for _ in range(6)])
 struct.pack_into('<3f',v,48,rng.uniform(-2,2),rng.uniform(-2,2),rng.uniform(-100,100))
 struct.pack_into('<3f',v,64,*[rng.uniform(-10,10) for _ in range(3)]);struct.pack_into('<I',v,76,7 if n%3 else n%8)
 struct.pack_into('<18f',v,80,800,600,1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1)
 struct.pack_into('<14f',v,152,1600,1200,800,600,1,1,12,16,24,32,13,18,26,36);struct.pack_into('<I',v,224,n%8)
 if mode==0:
  struct.pack_into('<3f',v,0,*[rng.uniform(-1,1) for _ in range(3)])
  if n%2==0:struct.pack_into('<I',v,(n//2%3)*4,edges[n//6%len(edges)])
  if n%11==0:v[:12]=rng.randbytes(12)
 if mode==1:
  if n%2==0:struct.pack_into('<I',v,(n//2%6)*4,edges[n//12%len(edges)])
  if n%13==0:struct.pack_into('<3f',v,64,0,0,0);struct.pack_into('<6f',v,0,0,0,1e-7,0,0,1e-5)
  if n%17==0:struct.pack_into('<3f',v,64,0,0,0);struct.pack_into('<6f',v,0,-1000,0,100,1000,0,100)
 if mode==2:
  x,y=rng.uniform(-14,14),rng.uniform(-12,12);start,end=(-8,12) if n%2 else (12,-8)
  struct.pack_into('<6f',v,0,x,y,start,x,y,end)
  if n%19==0:v[12:24]=v[:12]
  if n%23==0:struct.pack_into('<6f',v,0,0,0,0,0,0,1)
 return v
start=time.monotonic();rows=[];failures=[];counts=[0,0,0];hits=0;planned=a.count*2+2048
for mode in range(3):
 for n in range(2048 if mode==2 else a.count):
  packet=make(mode,n);csr=[0x1f80,0x3f80,0x5f80,0x7f80,0x9fc0][n%5]
  original=C.create_string_buffer(bytes(packet));native(image,mode,original,csr);expected=original.raw[:236]
  recovered=C.create_string_buffer(bytes(packet));probe(mode,recovered,*scenes,ptr(intersect),ptr(transform),csr);actual=recovered.raw[:236]
  match=actual==expected;counts[mode]+=1;rows.append({'mode':mode,'id':n,'match':match})
  if mode==2:hits+=struct.unpack_from('<I',expected,228)[0]!=0
  if not match:
   diffs=[{'offset':hex(i),'original':expected[i:i+16].hex(),'recovered':actual[i:i+16].hex()} for i in range(0,236,4) if expected[i:i+4]!=actual[i:i+4]]
   failures.append({'mode':mode,'id':n,'mxcsr':hex(csr),'differences':diffs});(a.output/'failed-input.bin').write_bytes(packet);(a.output/'failed-original.bin').write_bytes(expected);(a.output/'failed-recovered.bin').write_bytes(actual);break
  if len(rows)%1024==0:print(json.dumps({'completed':len(rows),'mismatches':len(failures),'actual_hits':hits}),flush=True)
 if failures:break
device_error=error(device)
for s in scenes+children:release_scene(s)
release_device(device);k.VirtualFree(image,0,0x8000)
result={'status':'PASS' if not failures and len(rows)==planned and device_error==0 and hits else 'FAIL','cases':len(rows),'planned':planned,'mismatches':len(failures),'counts':dict(zip(['75168_basis','8084_segment_projection','294BC_actual_embree_instances'],counts)),'actual_hits':hits,'embree_device_error':device_error,'seconds':time.monotonic()-start,'image_sha256':digest,'mxcsr_compared':True,'whole_application':False,'real_game_or_dma':False,'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'source_identity':{name:hashlib.sha256((Path(__file__).parent/name).read_bytes()).hexdigest() for name in ['projectile_geometry.hpp','projectile_geometry.cpp','projectile_geometry_probe.hpp','projectile_geometry_probe.cpp','native_projectile_geometry_reference.cpp','verify_projectile_geometry.py']}}
for name,value in [('verification-projectile-geometry.json',result),('runs.json',rows),('failures.json',failures)]:
 (a.output/name).write_text(json.dumps(value,indent=2)+'\n',encoding='utf-8')
print(json.dumps(result),flush=True);raise SystemExit(0 if result['status']=='PASS' else 1)
