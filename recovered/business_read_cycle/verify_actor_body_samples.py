"""Actual EB2 CPU body sampling/visibility polygon differential with original Embree4."""
from pathlib import Path
import argparse,ctypes as C,hashlib,json,math,random,socket,struct,time
if socket.gethostname().upper()!='PC-20260922EB2':raise SystemExit('Verified EB2 only')
p=argparse.ArgumentParser()
for key in ['image','probe','reference','embree','output']:p.add_argument('--'+key,type=Path,required=True)
p.add_argument('--count',type=int,default=1024);p.add_argument('--start',type=int,default=0)
a=p.parse_args();a.output.mkdir(exist_ok=False);raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
assert hashlib.sha256(a.embree.read_bytes()).hexdigest()=='8cdeabd3b0f954f527f692a15bfc73ddb473883df790781a2306f8f1df8980a3'
lib=C.CDLL(str(a.probe));probe=lib.actor_body_samples_probe
probe.argtypes=[C.c_uint32,C.c_void_p,C.c_void_p,C.c_void_p,C.c_void_p,C.c_void_p,C.c_void_p,C.c_uint32];probe.restype=None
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
def make_base(mode,n):
 rng=random.Random(0x3e4b4000+mode*100000+n);v=bytearray(rng.randbytes(s['input_size']))
 def w(name,off,fmt,*values):struct.pack_into(fmt,v,s[name]+off,*values)
 for name in ['a','b','right','translation']:w(name,0,'<3f',*[rng.uniform(-20,20) for _ in range(3)])
 w('major',0,'<ff',rng.choice([0,.001,.1,1,-1,10,1e10]),rng.choice([0,1,5,-1,1e10]))
 for i in range(3):w('colors',i*4,'<I',0 if (n>>i)&1 else rng.getrandbits(32))
 w('count',0,'<i',[-2,-1,0,1,2,3,4,6,12,24][n%10]);w('polygon',0x180,'<4B',n%25,(n*7)%25,0,0)
 for i in range(48):w('polygon',i*8,'<ff',rng.uniform(-1000,1000),rng.uniform(-1000,1000))
 if mode==2:
  if n%9==0:w('b',0,'<2f',*struct.unpack_from('<2f',v,s['a']))
  elif n%9==1:w('a',0,'<2f',0,0);w('b',0,'<2f',.5,0)
  elif n%9==2:w('a',0,'<2f',0,0);w('b',0,'<2f',.4999999,0)
 for flag in [0x4fc,0x500,0x504,0x508]:w('actor',flag,'<B',0 if (n+flag)%7==0 else 1)
 for off in [0x3b8,0x408,0x458,0x4a8]:w('actor',off,'<3f',*[rng.uniform(-30,30) for _ in range(3)])
 if n%11==0:
  for off in [0x3b8,0x408,0x458,0x4a8]:w('actor',off,'<3f',0,0,0)
 if n%11==1:w('a',0,'<3f',1,0,0);w('b',0,'<3f',0,0,1);w('right',0,'<3f',1,1,0)
 if n%11==2:w('a',0,'<3f',1,0,0);w('b',0,'<3f',1,0,0)
 if n%11==3:w('a',0,'<3f',1,0,0);w('b',0,'<3f',0,0,0)
 if n%11==4:w('right',0,'<3f',0,0,0)
 if mode<7 and n%4==1:
  options=[('a',0),('a',4),('b',4),('right',8),('major',0),('actor',0x40c),('actor',0x4ac)]
  name,off=options[(n//4)%len(options)];w(name,off,'<I',special[(n//28)%len(special)])
 if mode<7 and n%13==0:
  name,off=[('a',4),('b',0),('right',0),('actor',0x3bc),('actor',0x45c)][(n//13)%5];w(name,off,'<I',rng.getrandbits(32))
 w('camera',0,'<3f',rng.uniform(-5,5),rng.uniform(-5,5),rng.uniform(-5,5))
 w('projection',0,'<18f',800,600,1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1)
 w('metrics',0,'<14f',1600,1200,800,600,1,1,10,12,15,20,11,13,16,21)
 if mode==7:
  base=[rng.uniform(-250,250),rng.uniform(-100,100),rng.choice([-100,0,1,30,100,1000])]
  for off,y in [(0x37c,40),(0x390,10),(0x3a4,-20)]:w('actor',off,'<3f',base[0],base[1]+y,base[2])
  for off,x,y in [(0x3b8,-15,35),(0x408,15,35),(0x458,-10,-25),(0x4a8,10,-25)]:w('actor',off,'<3f',base[0]+x,base[1]+y,base[2])
  if n%13==0:
   name,off=[('actor',0x37c),('actor',0x40c),('right',0),('translation',0),('projection',4)][n//13%5];w(name,off,'<I',special[n//65%len(special)])
 return v

def make(mode,n):
 rng=random.Random(0x3e220000+n+mode*100000);v=bytearray(rng.randbytes(g['input_size']));base=make_base(mode,n);v[:len(base)]=base
 def w(name,off,fmt,*values):struct.pack_into(fmt,v,g[name]+off,*values)
 w('observer',0,'<3f',rng.uniform(-4,4),rng.uniform(-3,3),-4);w('origin',0,'<3f',rng.uniform(-4,4),rng.uniform(-3,3),-4)
 w('scene_origin',0,'<3f',0,0,0);w('gates',0,'<3B',1,1,1)
 if n%17==0:w('gates',n//17%3,'<B',0)
 w('count',0,'<i',([-1,0,1,2,3,4,5,6,7,8] if mode==3 else [-1,0,1,2,3,4,8,16,20,24])[n%10]);w('tolerance',0,'<f',[.001,.1,1,2,20,100,0,-1][n%8])
 for j in range(24):
  angle=j*math.pi/12;w('world',j*12,'<3f',math.cos(angle)*rng.choice([2,10,20]),math.sin(angle)*rng.choice([2,8,20]),rng.choice([1,10,15,30]))
  w('screen',j*8,'<2f',rng.uniform(-50,1600),rng.uniform(-50,1200));w('projected',j,'<B',0 if (n+j)%5==0 or n%13==0 else 1)
  w('visible',j,'<B',0 if n%7==0 else 1 if n%7==1 else (j+n)%2)
 if mode==0:
  if n%11==5:
   struct.pack_into('<3f',v,s['a'],0,0,10);struct.pack_into('<3f',v,s['b'],0,0,10)
  if n%11==6:
   struct.pack_into('<3f',v,s['a'],0,0,10);struct.pack_into('<3f',v,s['b'],20,20,10);w('observer',0,'<3f',10,10,10)
  if n%11==7:
   struct.pack_into('<3f',v,s['a'],0,0,10);struct.pack_into('<3f',v,s['b'],1,1,10);w('observer',0,'<3f',-20,-20,10)
 return v
rows=[];failures=[];totals=[0]*8;modes=[0]*4;projected=0;mixed=0
for mode in range(4):
 for n in range(a.start,a.start+a.count):
  data=make(mode,n);incoming=C.create_string_buffer(bytes(data));initial=bytes([0xa5])*g['output_size'];original=C.create_string_buffer(initial);recovered=C.create_string_buffer(initial);csr=[0x1f80,0x3f80,0x5f80,0x7f80,0x9fc0][n%5]
  problem=None;counts()
  try:probe(mode,incoming,original,image,*scenes,function_array,csr)
  except Exception as exc:problem=repr(exc)
  left=counts()
  if not problem:
   try:probe(mode,incoming,recovered,None,*scenes,function_array,csr)
   except Exception as exc:problem=repr(exc)
  right=counts();expected=original.raw[:g['output_size']];actual=recovered.raw[:g['output_size']];ok=not problem and expected==actual and left==right
  totals=[x+y for x,y in zip(totals,left)];modes[mode]+=1
  if mode<2:projected+=sum(expected[160:168])
  elif expected[g['polygon']+0x182:g['polygon']+0x184]==b'\0\0':mixed+=1
  rows.append({'mode':mode,'id':n,'match':bool(ok),'engine':left})
  if not ok:
   failures.append({'mode':mode,'id':n,'problem':problem,'csr':csr,'original_engine':left,'recovered_engine':right,'differences':[{'offset':hex(i),'original':expected[i:i+16].hex(),'recovered':actual[i:i+16].hex()} for i in range(0,len(expected),4) if expected[i:i+4]!=actual[i:i+4]][:100]})
   for name,b in [('input',data),('original',expected),('recovered',actual)]:(a.output/('failed-'+name+'.bin')).write_bytes(b)
   break
 if failures:break
device_error=error(device)
for scene in scenes:release_scene(scene)
release_device(device);k.VirtualFree(image,0,0x8000)
report={'status':'FAIL' if failures or device_error else 'PASS','cases':len(rows),'modes':modes,'projected_points':projected,'mixed_polygons':mixed,'engine_calls':totals[:4],'engine_hits':totals[4:],'device_error':device_error,'mismatches':len(failures),'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'start':a.start,'failures':failures}
(a.output/'result.json').write_text(json.dumps(report,indent=2));(a.output/'rows.json').write_text(json.dumps(rows));print(json.dumps(report),flush=True)
raise SystemExit(bool(failures or device_error))
