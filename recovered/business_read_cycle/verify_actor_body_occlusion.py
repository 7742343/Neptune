"""Actual EB2 CPU complete3ED60 body occlusion differential with original Embree4."""
from pathlib import Path
import argparse,ctypes as C,hashlib,json,math,random,socket,struct,time
if socket.gethostname().upper()!='PC-20260922EB2':raise SystemExit('Verified EB2 only')
p=argparse.ArgumentParser()
for key in ['image','probe','reference','embree','output']:p.add_argument('--'+key,type=Path,required=True)
p.add_argument('--count',type=int,default=1024);p.add_argument('--start',type=int,default=0)
a=p.parse_args();a.output.mkdir(exist_ok=False);raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
assert hashlib.sha256(a.embree.read_bytes()).hexdigest()=='8cdeabd3b0f954f527f692a15bfc73ddb473883df790781a2306f8f1df8980a3'
lib=C.CDLL(str(a.probe));probe=lib.actor_body_occlusion_probe
probe.argtypes=[C.c_void_p,C.c_void_p,C.c_void_p,C.c_void_p,C.c_void_p,C.c_void_p,C.c_uint32];probe.restype=None
reference=C.CDLL(str(a.reference));native=reference.native_actor_visibility_reference
native.argtypes=[C.c_void_p,C.c_uint32,C.c_void_p,C.c_uint32];native.restype=None
k=C.WinDLL('kernel32',use_last_error=True);nt=C.WinDLL('ntdll')
k.VirtualAlloc.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32,C.c_uint32];k.VirtualAlloc.restype=C.c_void_p
k.VirtualProtect.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32,C.POINTER(C.c_uint32)];k.VirtualProtect.restype=C.c_int
k.VirtualFree.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32];k.VirtualFree.restype=C.c_int
image=k.VirtualAlloc(0x140000000,len(raw),0x3000,4);assert image==0x140000000
C.memmove(image,raw,len(raw));old=C.c_uint32();assert k.VirtualProtect(image+0x1000,0x10a000,0x20,C.byref(old))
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


schema=lib.actor_body_primitives_schema;schema.argtypes=[C.c_void_p];schema.restype=C.c_uint;values=(C.c_uint32*64)();size=schema(values)
names=['input_size','output_size','actor','polygon','a','b','right','translation','major','minor','count','colors','camera','projection','metrics','vector','points','result','size','csr','draw'];assert size==len(names);s=dict(zip(names,values))
schema=lib.actor_body_samples_schema;schema.argtypes=[C.c_void_p];schema.restype=C.c_uint;size=schema(values)
names=['input_size','output_size','base','observer','origin','scene_origin','world','screen','projected','visible','count','tolerance','gates','samples','polygon','csr'];assert size==len(names);g=dict(zip(names,values));(a.output/'schema.json').write_text(json.dumps({'base':s,'samples':g},indent=2))
special=[0,0x80000000,0x7f800000,0xff800000,0x7fc12345,0x7f812345,1,0x80000001,0x7f7fffff,0xff7fffff,0x3f800000,0xbf800000]

OUT=0x1840
def make(n):
 rng=random.Random(0x3ed60000+n);v=bytearray(rng.randbytes(g['input_size']))
 def w(name,off,fmt,*values):struct.pack_into(fmt,v,s[name]+off,*values)
 def x(name,off,fmt,*values):struct.pack_into(fmt,v,g[name]+off,*values)
 moved=n%3!=0
 translation=[rng.uniform(-8,8),rng.uniform(-4,4),rng.uniform(-10,20)] if moved else [0.,0.,0.]
 w('translation',0,'<3f',*translation);w('right',0,'<3f',1.,0.,0.)
 if n%17==1:w('right',0,'<3f',*[rng.uniform(-2,2) for _ in range(3)])
 w('major',0,'<f',[0.,.01,.5,1.,5.,20.,100.,-1.,1e10][n%9])
 w('camera',0,'<3f',rng.uniform(-5,5),rng.uniform(-5,5),rng.uniform(-5,5))
 w('projection',0,'<18f',800,600,1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1)
 w('metrics',0,'<14f',1600,1200,800,600,1,1,10,12,15,20,11,13,16,21)
 if n%5==2:w('metrics',20,'<f',rng.uniform(.1,3))
 w('actor',0x18,'<B',10 if n%19==0 else 0);w('actor',0x1e,'<B',n%23==0)
 w('actor',0x69c,'<2B',n%7!=0,n%11!=0)
 # Nineteen original world joints, with their original independent validity bytes.
 center=[rng.uniform(-15,15),rng.uniform(-15,15),rng.choice([-30.,0.,4.,10.,30.,100.])]
 offsets=[(0,45,0),(0,15,0),(0,-20,0),(-18,35,0),(-25,10,0),(-30,-10,0),(-32,-13,0),(18,35,0),(25,10,0),(30,-10,0),(32,-13,0),(-10,-20,0),(-12,-50,0),(-12,-75,0),(-12,-80,5),(10,-20,0),(12,-50,0),(12,-75,0),(12,-80,5)]
 for i,delta in enumerate(offsets):
  point=[center[j]+delta[j]+rng.uniform(-3,3) for j in range(3)]
  if n%29==0:point=center
  w('actor',0x37c+i*20,'<3f',*point)
  valid=0 if n%13==0 else 1 if n%13==1 else int((n+i)%5!=0)
  w('actor',0x4f9+i,'<B',valid)
 head=[center[0],center[1]+55,center[2]];w('actor',0x688,'<3f',*head)
 count=[-1,0,1,2,3,5,6,8,10,12,14,16,18,20][n%14]
 if moved and n%31==1:count=24
 w('actor',0x894,'<i',count)
 for i in range(20):
  angle=i*2*math.pi/max(count,3)
  point=[head[0]+math.cos(angle)*9,head[1]+math.sin(angle)*9,head[2]]
  w('actor',0x6a0+i*12,'<3f',*point)
  visible=0 if n%7==1 else 1 if n%7==2 else (i+n)%2
  w('actor',0x790+i,'<B',visible)
  w('actor',0x7a4+i*12,'<3f',point[0]+rng.uniform(-2,2),point[1]+rng.uniform(-2,2),point[2] if n%9 else -30.)
 x('observer',0,'<3f',rng.uniform(-4,4),rng.uniform(-3,3),-4.)
 x('origin',0,'<3f',rng.uniform(-4,4),rng.uniform(-3,3),-4.)
 x('scene_origin',0,'<3f',0,0,0);x('gates',0,'<3B',1,1,1)
 if n%17==0:x('gates',n//17%3,'<B',0)
 if n%37==0:
  name,off=[('major',0),('right',0),('translation',8),('metrics',20),('actor',0x37c),('actor',0x40c)][n//37%6]
  w(name,off,'<I',special[n//222%len(special)])
 return v
rows=[];failures=[];totals=[0]*8;nonempty=[0]*16;mixed=[0]*16;counts_seen={}
for n in range(a.start,a.start+a.count):
 data=make(n);incoming=C.create_string_buffer(bytes(data));initial=random.Random(0x3ed6+n).randbytes(OUT)
 original=C.create_string_buffer(initial);recovered=C.create_string_buffer(initial);csr=[0x1f80,0x3f80,0x5f80,0x7f80,0x9fc0][n%5]
 problem=None;counts()
 try:probe(incoming,original,image,*scenes,function_array,csr)
 except Exception as exc:problem=repr(exc)
 left=counts()
 if not problem:
  try:probe(incoming,recovered,None,*scenes,function_array,csr)
  except Exception as exc:problem=repr(exc)
 right=counts();expected=original.raw[:OUT];actual=recovered.raw[:OUT];ok=not problem and expected==actual and left==right
 totals=[x+y for x,y in zip(totals,left)]
 for i in range(16):
  off=i*0x184+0x180;nonempty[i]+=int(0<expected[off]<=24 or 0<expected[off+1]<=24);mixed[i]+=int(expected[off+2:off+4]==b'\0\0')
 ring=struct.unpack_from('<i',data,s['actor']+0x894)[0];counts_seen[ring]=counts_seen.get(ring,0)+1
 rows.append({'id':n,'match':bool(ok),'engine':left,'ring':ring})
 if not ok:
  failures.append({'id':n,'problem':problem,'csr':csr,'original_engine':left,'recovered_engine':right,'differences':[{'polygon':i//0x184,'offset':hex(i),'original':expected[i:i+16].hex(),'recovered':actual[i:i+16].hex()} for i in range(0,OUT,4) if expected[i:i+4]!=actual[i:i+4]][:100]})
  for name,b in [('input',data),('original',expected),('recovered',actual)]:(a.output/('failed-'+name+'.bin')).write_bytes(b)
  break
device_error=error(device)
for scene in scenes:release_scene(scene)
release_device(device);k.VirtualFree(image,0,0x8000)
report={'status':'FAIL' if failures or device_error else 'PASS','cases':len(rows),'nonempty':nonempty,'mixed':mixed,'ring_counts':counts_seen,'engine_calls':totals[:4],'engine_hits':totals[4:],'device_error':device_error,'mismatches':len(failures),'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'start':a.start,'failures':failures}
(a.output/'result.json').write_text(json.dumps(report,indent=2));(a.output/'rows.json').write_text(json.dumps(rows));print(json.dumps(report),flush=True)
raise SystemExit(bool(failures or device_error))
