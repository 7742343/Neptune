"""Original CPU 256CC, 258A8, 258E0, 25694, 291C4 vs recovered source.

Uses the original acquired Embree4 DLL, actual scalar/4/8/16 APIs and two
committed scenes. This file and all original-image execution are EB2-only.
"""
from pathlib import Path
import argparse,ctypes as C,datetime,hashlib,json,random,socket,struct,time
if socket.gethostname().upper()!='PC-20260922EB2':raise SystemExit('Verified EB2 only')
p=argparse.ArgumentParser()
for key in ['image','probe','reference','embree','output']:p.add_argument('--'+key,type=Path,required=True)
p.add_argument('--count',type=int,default=1024)
a=p.parse_args();a.output.mkdir(exist_ok=False);raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
assert hashlib.sha256(a.embree.read_bytes()).hexdigest()=='8cdeabd3b0f954f527f692a15bfc73ddb473883df790781a2306f8f1df8980a3'
lib=C.CDLL(str(a.probe));probe=lib.geometry_occlusion_probe
probe.argtypes=[C.c_uint32,C.c_void_p,C.c_void_p,C.c_void_p,C.c_void_p,C.c_uint32];probe.restype=None
reference=C.CDLL(str(a.reference));native=reference.native_geometry_occlusion_reference
native.argtypes=[C.c_void_p,C.c_uint32,C.c_void_p,C.c_uint32];native.restype=None
set_pattern=reference.native_geometry_occlusion_stack_pattern;set_pattern.argtypes=[C.c_uint32];set_pattern.restype=None
k=C.WinDLL('kernel32',use_last_error=True);nt=C.WinDLL('ntdll')
k.VirtualAlloc.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32,C.c_uint32];k.VirtualAlloc.restype=C.c_void_p
k.VirtualProtect.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32,C.POINTER(C.c_uint32)];k.VirtualProtect.restype=C.c_int
k.VirtualFree.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32];k.VirtualFree.restype=C.c_int
image=k.VirtualAlloc(None,len(raw),0x3000,4);assert image
C.memmove(image,raw,len(raw));old=C.c_uint32();assert k.VirtualProtect(image,len(raw),2,C.byref(old))
for begin,length,permission in [(0x1f000,0x2000,0x20),(0x23000,0x1000,0x20),(0x25000,0x1000,0x20),(0x29000,0x1000,0x20),(0x30000,0x2000,0x20),(0x10b000,0x1000,4),(0x287000,0x1000,4),(0x2a4000,0x1000,4)]:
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
for r,f in zip([0x2875e8,0x2875f0,0x2875f8,0x287600],functions):setptr(r,ptr(f))
function_array=(C.c_void_p*4)(*[ptr(f) for f in functions])
def make(mode,n):
 rng=random.Random(0x291c4000+mode*100000+n);v=bytearray(rng.randbytes(3216))
 start=[rng.uniform(-12,12),rng.uniform(-10,10),-4 if n%2 else 12]
 struct.pack_into('<3f',v,0,*start)
 for j in range(128):
  pt=[rng.uniform(-16,16),rng.uniform(-12,12),14 if n%2 else -6]
  if (n+j)%13==0:pt=start[:]
  if (n+j)%19==0:pt=[start[0]+1e-8,start[1],start[2]]
  if n%17==0:pt=[0,0,0]
  struct.pack_into('<3f',v,16+j*12,*pt)
 struct.pack_into('<3f',v,1552,rng.uniform(-2,2),rng.uniform(-2,2),rng.uniform(-500,500))
 v[1564:1567]=b'\1\1\1'
 if mode==4 and n%11==0:v[1564+n//11%3]=0
 v[1567]=n%128;struct.pack_into('<I',v,1568,n%2)
 for j in range(16):
  value=-1 if n%3 else [-1,0,1,-2][(n//3+j)%4]
  if n%23==0:value=0
  struct.pack_into('<i',v,1600+j*4,value)
 if n%29==0:
  struct.pack_into('<3f',v,0,0,0,0)
  for j in range(128):struct.pack_into('<3I',v,16+j*12,*([0,0x80000000,1] if j%2 else [0x00800000,0,0]))
 return v
stack_evidence=[]
for pattern in [0,1,0x7f800001,0x7f7fffff]:
 set_pattern(pattern);v=C.create_string_buffer(bytes(make(4,2)));native(image,4,v,0x5f80)
 stack_evidence.append({'pattern':hex(pattern),'mask':hex(struct.unpack_from('<Q',v.raw,3200)[0]),'mxcsr':hex(struct.unpack_from('<I',v.raw,3208)[0])})
set_pattern(0)
print(json.dumps({'original_inactive_stack_evidence':stack_evidence}),flush=True)
assert len({x['mask'] for x in stack_evidence})==1
assert len({x['mxcsr'] for x in stack_evidence})>1,'Uninitialized-inactive-lane MXCSR hypothesis not established'
started=time.monotonic();rows=[];failures=[];hits=[0]*5;counts=[0]*5;seen_counts=set();scene_hits=[[0,0] for _ in range(4)]
for mode in range(5):
 for n in range(a.count):
  data=make(mode,n);csr=[0x1f80,0x3f80,0x5f80,0x7f80,0x9fc0][n%5]
  original=C.create_string_buffer(bytes(data));native(image,mode,original,csr);expected=original.raw[:3216]
  recovered=C.create_string_buffer(bytes(data));probe(mode,recovered,*scenes,function_array,csr);actual=recovered.raw[:3216]
  # 291C4 does not initialize inactive packet lanes in its private stack.
  # The original-vs-original seed test above demonstrates that their MXCSR
  # flags are not stable. All external bytes and the complete mask still match.
  match=expected==actual if mode<4 else expected[:3208]==actual[:3208] and expected[3212:]==actual[3212:];counts[mode]+=1
  if mode<4:
   width=[1,4,8,16][mode];mask=0
   for j in range(width):
    if struct.unpack_from('<i',data,1600+j*4)[0]==-1 or mode==0:
     if struct.unpack_from('<I',expected,1664+(19*width+j)*4)[0]==0:mask|=1<<j
   hit=mask.bit_count();scene_hits[mode][n%2]+=hit
  else:mask=struct.unpack_from('<Q',expected,3200)[0];hit=mask.bit_count();seen_counts.add(data[1567])
  hits[mode]+=hit;rows.append({'mode':mode,'id':n,'match':match,'hits':hit,'mask':hex(mask),'count':data[1567]})
  if not match:
   differences=[{'offset':hex(i),'original':expected[i:i+16].hex(),'recovered':actual[i:i+16].hex()} for i in range(0,3216,4) if expected[i:i+4]!=actual[i:i+4]]
   failures.append({'mode':mode,'id':n,'csr':hex(csr),'differences':differences})
   for name,value in [('input',data),('original',expected),('recovered',actual)]:(a.output/('failed-'+name+'.bin')).write_bytes(value)
   break
  if len(rows)%512==0:print(json.dumps({'cases':len(rows),'hits':hits}),flush=True)
 if failures:break
device_error=error(device)
for scene in scenes:release_scene(scene)
release_device(device);k.VirtualFree(image,0,0x8000)
result={'status':'PASS' if not failures and len(rows)==a.count*5 and device_error==0 and all(hits) else 'FAIL','cases':len(rows),'planned':a.count*5,'counts':counts,'mismatches':len(failures),'actual_hit_lanes':hits,'scene_hits':scene_hits,'mask_counts':sorted(seen_counts),'embree_device_error':device_error,'ray_mxcsr_compared':True,'mask_mxcsr_compared':False,'original_inactive_stack_evidence':stack_evidence,'image_sha256':digest,'whole_application':False,'real_game_or_dma':False,'seconds':time.monotonic()-started,'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'source_identity':{name:hashlib.sha256((Path(__file__).parent/name).read_bytes()).hexdigest() for name in ['geometry_occlusion.hpp','geometry_occlusion.cpp','geometry_occlusion_probe.cpp','native_geometry_occlusion_reference.cpp','verify_geometry_occlusion.py']}}
for name,value in [('verification-geometry-occlusion.json',result),('rows.json',rows),('failures.json',failures)]:(a.output/name).write_text(json.dumps(value,indent=2)+'\n',encoding='utf-8')
print(json.dumps(result),flush=True);raise SystemExit(0 if result['status']=='PASS' else 1)
