"""Original-CPU trajectory selection, with actual original Embree occlusion."""
from pathlib import Path
import argparse,ctypes as C,hashlib,json,random,socket,struct,time
assert socket.gethostname().upper()=='PC-20260922EB2'
p=argparse.ArgumentParser()
for key in ['image','probe','embree','output']:p.add_argument('--'+key,type=Path,required=True)
p.add_argument('--count',type=int,default=4096);p.add_argument('--start',type=int,default=0)
a=p.parse_args();a.output.mkdir(exist_ok=False);raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
assert hashlib.sha256(a.embree.read_bytes()).hexdigest()=='8cdeabd3b0f954f527f692a15bfc73ddb473883df790781a2306f8f1df8980a3'
V=C.c_float*3
class Target(C.Structure):_fields_=[('first',V),('second',V),('third',V),('direction',V),('body',V*8),('body_count',C.c_int32),('padding',C.c_uint32)]
class Parameters(C.Structure):_fields_=[('mode',C.c_int32),('origin',V),('velocity',V),('targets',Target*8),('target_count',C.c_int32)]+[(x,C.c_float) for x in ['speed','gravity','duration','sphere_radius','cone_range','cone_cosine','cylinder_radius','end_radius','elasticity','friction','padding_radius']]
class Sample(C.Structure):_fields_=[('point',V),('time',C.c_float)]
class Selection(C.Structure):_fields_=[('index',C.c_int32),('point',V),('time',C.c_float)]
class Packet(C.Structure):_fields_=[('parameters',Parameters),('samples',Sample*16),('target',Target),('points',V*3),('selection',Selection),('distance',C.c_float)]+[(x,C.c_uint32) for x in ['count','skip','flags','null_samples','null_distance','result','mxcsr']]+[('origin',V)]
lib=C.CDLL(str(a.probe));assert lib.trajectory_selection_packet_size()==C.sizeof(Packet)
probe=lib.trajectory_selection_probe;probe.argtypes=[C.c_uint32,C.c_void_p,C.c_void_p,C.c_void_p,C.c_void_p,C.c_void_p,C.c_uint32];probe.restype=None
k=C.WinDLL('kernel32',use_last_error=True);nt=C.WinDLL('ntdll')
k.VirtualAlloc.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32,C.c_uint32];k.VirtualAlloc.restype=C.c_void_p
k.VirtualProtect.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32,C.POINTER(C.c_uint32)];k.VirtualProtect.restype=C.c_int
k.VirtualFree.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32];k.VirtualFree.restype=C.c_int
image=k.VirtualAlloc(None,len(raw),0x3000,4);assert image;C.memmove(image,raw,len(raw));old=C.c_uint32()
assert k.VirtualProtect(image+0x1000,0x10a000,0x20,C.byref(old))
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
error=api('rtcGetDeviceError',[C.c_void_p],C.c_uint32);occluded=api('rtcOccluded1',[C.c_void_p,C.c_void_p,C.c_void_p],None)
device=new_device(b'threads=1');assert device;scenes=[]
for i in range(2):
 scene=new_scene(device);tri=new_geometry(device,0);assert scene and tri
 vertices=buffer(tri,1,0,0x9003,12,3);indices=buffer(tri,0,0,0x5003,12,1);assert vertices and indices
 C.memmove(vertices,struct.pack('<9f',-1000,-1000,i*20,1000,-1000,i*20,0,1000,i*20),36);C.memmove(indices,struct.pack('<3I',0,1,2),12)
 commit_geometry(tri);attach(scene,tri,7+i);release_geometry(tri);commit_scene(scene);assert error(device)==0;scenes.append(scene)
setptr(0x2a4978,scenes[0]);setptr(0x2a4980,scenes[1]);setptr(0x2875e8,ptr(occluded))
edges=[0,0x80000000,1,0x80000001,0x007fffff,0x00800000,0x7f7fffff,0xff7fffff,0x7f800000,0xff800000,0x7fc12345,0x7f812345]
def make(mode,n):
 rng=random.Random(0x75a10000+mode*100000+n);v=bytearray(rng.randbytes(C.sizeof(Packet)))
 def put(off,fmt,*args):struct.pack_into(fmt,v,off,*args)
 def target(off):
  put(off,'<36f',*[rng.uniform(-220,220) for _ in range(36)])
  put(off+144,'<i',[-1,0,1,3,4,5,6,7,8,9][n%10])
 for i in range(8):target(28+i*152)
 target(Packet.target.offset)
 put(0,'<i',[-1,0,1,2,3,4,5][n%7]);put(0x4dc,'<i',[-1,0,1,2,4,8][(n//7)%6])
 put(0x4e0,'<11f',200,10,1,rng.uniform(0,400),rng.uniform(2,500),rng.uniform(-1,1),rng.uniform(0,400),rng.uniform(0,400),0.5,0.1,rng.uniform(-20,150))
 for i in range(16):put(Packet.samples.offset+i*16,'<4f',*[rng.uniform(-200,200) for _ in range(3)],i*0.2 if n%2 else rng.uniform(0,10))
 put(Packet.points.offset,'<9f',*[rng.uniform(-200,200) for _ in range(9)])
 put(Packet.count.offset,'<5I',[0xffffffff,0,1,2,16][n%5],n%3,7 if n%3 else n%8,int(n%31==0),int(n%3==0))
 put(Packet.origin.offset,'<3f',0,0,0)
 if mode==0:
  if n%4==0:v[Packet.points.offset+24:Packet.points.offset+36]=v[Packet.points.offset+12:Packet.points.offset+24]
  if n%2:put(Packet.points.offset+4*(n//2%9),'<I',edges[n//18%len(edges)])
  if n%19==0:put(Packet.points.offset,'<9I',*[rng.getrandbits(32) for _ in range(9)])
 if mode in [1,2]:
  if n%4==0:v[Packet.points.offset:Packet.points.offset+12]=v[Packet.target.offset+48:Packet.target.offset+60] if mode==1 else v[Packet.target.offset:Packet.target.offset+12]
  if n%5==0:put(Packet.points.offset+4*(n//5%3),'<I',edges[n//15%len(edges)])
 if mode==3:
  # Force reachable target/body hits, not merely all-false random records.
  for i in range(8):
   if n%3==0:v[28+i*152:28+i*152+12]=v[Packet.samples.offset+i*16:Packet.samples.offset+i*16+12]
   if n%4==0:v[28+i*152+48:28+i*152+60]=v[Packet.samples.offset+i*16:Packet.samples.offset+i*16+12]
  if n%5==0:put(Packet.samples.offset+16*(n//5%16)+12,'<I',edges[n//80%len(edges)])
  if n%11==0:put(0x4ec+4*(n//11%5),'<I',edges[n//55%len(edges)])
 return v
rows=[];failures=[];counts=[0]*4;positive=[0]*4;started=time.monotonic()
for mode in range(4):
 for n in range(a.start,a.start+a.count):
  data=make(mode,n);left=C.create_string_buffer(bytes(data));right=C.create_string_buffer(bytes(data));csr=[0x1f80,0x3f80,0x5f80,0x7f80,0x9fc0][n%5]
  probe(mode,left,image,*scenes,ptr(occluded),csr);probe(mode,right,None,*scenes,ptr(occluded),csr)
  expected,actual=left.raw[:len(data)],right.raw[:len(data)];ok=expected==actual;counts[mode]+=1
  at=Packet.selection.offset if mode==3 else Packet.result.offset
  result=struct.unpack_from('<i',expected,at)[0];positive[mode]+=result>=0 if mode==3 else result==1
  rows.append({'mode':mode,'id':n,'match':ok,'result':result,'mxcsr':struct.unpack_from('<I',expected,Packet.mxcsr.offset)[0]})
  if not ok:
   failures.append({'mode':mode,'id':n,'differences':[{'offset':hex(i),'original':expected[i:i+4].hex(),'recovered':actual[i:i+4].hex()} for i in range(0,len(data),4) if expected[i:i+4]!=actual[i:i+4]]})
   for label,content in [('input',data),('original',expected),('recovered',actual)]:(a.output/('failed-'+label+'.bin')).write_bytes(content)
   break
 if failures:break
device_error=error(device)
for s in scenes:release_scene(s)
release_device(device);k.VirtualFree(image,0,0x8000)
result={'status':'PASS' if not failures and len(rows)==a.count*4 and device_error==0 else 'FAIL','cases':len(rows),'start':a.start,'counts':counts,'positive':positive,'mismatches':len(failures),'actual_original_embree':True,'embree_error':device_error,'full_packet_and_mxcsr':True,'whole_application':False,'seconds':time.monotonic()-started,'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'source_identity':{name:hashlib.sha256((Path(__file__).parent/name).read_bytes()).hexdigest() for name in ['trajectory.hpp','trajectory_selection.cpp','trajectory_selection_probe.cpp','verify_trajectory_selection.py']}}
for name,value in [('result.json',result),('rows.json',rows),('failures.json',failures)]:(a.output/name).write_text(json.dumps(value,indent=2)+'\n',encoding='utf-8')
print(json.dumps(result));print(json.dumps(failures));raise SystemExit(result['status']!='PASS')
