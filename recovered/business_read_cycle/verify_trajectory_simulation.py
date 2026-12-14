"""75DC8/75E4C CPU comparison with original Embree scene/instance queries."""
from pathlib import Path
import argparse,ctypes as C,hashlib,json,random,socket,struct,time
assert socket.gethostname().upper()=='PC-20260922EB2'
p=argparse.ArgumentParser()
for name in ['image','probe','embree','output']:p.add_argument('--'+name,type=Path,required=True)
p.add_argument('--count',type=int,default=4096);p.add_argument('--start',type=int,default=0)
p.add_argument('--mode',choices=['simulation','reaches'],default='simulation')
a=p.parse_args();a.output.mkdir(exist_ok=False);raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
assert hashlib.sha256(a.embree.read_bytes()).hexdigest()=='8cdeabd3b0f954f527f692a15bfc73ddb473883df790781a2306f8f1df8980a3'
V=C.c_float*3
class Target(C.Structure):_fields_=[('first',V),('second',V),('third',V),('direction',V),('body',V*8),('body_count',C.c_int32),('padding',C.c_uint32)]
class Parameters(C.Structure):_fields_=[('mode',C.c_int32),('origin',V),('velocity',V),('targets',Target*8),('target_count',C.c_int32)]+[(x,C.c_float) for x in ['speed','gravity','duration','sphere_radius','cone_range','cone_cosine','cylinder_radius','end_radius','elasticity','friction','padding_radius']]
class Sample(C.Structure):_fields_=[('point',V),('time',C.c_float)]
class Packet(C.Structure):_fields_=[('parameters',Parameters),('target',Target),('pitch',C.c_float),('yaw',C.c_float),('endpoint',V),('samples',Sample*384),('sample_count',C.c_int32),('time',C.c_float),('hit_points',V*8),('hit_normals',V*8),('hit_count',C.c_int32),('hit_times',C.c_float*8),('first',V*8),('second',V*8)]+[(x,C.c_uint32) for x in ['mask','skip','trace_only','flags','result','mxcsr']]+[('origin',V)]
lib=C.CDLL(str(a.probe));assert lib.trajectory_simulation_packet_size()==C.sizeof(Packet)
probe=getattr(lib,'trajectory_'+a.mode+'_probe');probe.argtypes=[C.c_void_p]*7+[C.c_uint32];probe.restype=None
k=C.WinDLL('kernel32',use_last_error=True);nt=C.WinDLL('ntdll')
k.VirtualAlloc.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32,C.c_uint32];k.VirtualAlloc.restype=C.c_void_p
k.VirtualProtect.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32,C.POINTER(C.c_uint32)];k.VirtualProtect.restype=C.c_int
k.VirtualFree.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32];k.VirtualFree.restype=C.c_int
image=k.VirtualAlloc(None,len(raw),0x3000,4);assert image;C.memmove(image,raw,len(raw));old=C.c_uint32();assert k.VirtualProtect(image+0x1000,0x10a000,0x20,C.byref(old))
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
edges=[0,0x80000000,1,0x80000001,0x007fffff,0x00800000,0x7f800000,0xff800000,0x7fc12345,0x7f812345]
def make(n):
 rng=random.Random(0x75e4c000+n);v=bytearray(rng.randbytes(C.sizeof(Packet)))
 def put(off,fmt,*args):struct.pack_into(fmt,v,off,*args)
 put(0,'<i',[-1,0,1,2,3,4,5][n%7]);put(4,'<6f',rng.uniform(-100,100),rng.uniform(-100,100),rng.uniform(2,100),rng.uniform(-30,30),rng.uniform(-30,30),rng.uniform(-30,30));put(0x4dc,'<i',0)
 put(0x4e0,'<11f',rng.uniform(0,500),rng.uniform(0,1000),[-1,0,0.001,0.016,0.032,0.5,2,7][(n//7)%8],rng.uniform(0,300),rng.uniform(2,500),rng.uniform(-1,1),rng.uniform(0,300),rng.uniform(0,300),rng.uniform(0,1),rng.uniform(0,1),rng.choice([0,0.1,1,10]))
 put(Packet.target.offset,'<36f',*[rng.uniform(-150,150) for _ in range(36)]);put(Packet.target.offset+144,'<i',[-1,0,3,4,6,8][n%6])
 put(Packet.pitch.offset,'<2f',rng.uniform(-3.14,3.14),rng.uniform(-3.14,3.14))
 put(Packet.mask.offset,'<4I',1023 if n%3 else rng.randrange(1024),n%3,int(n%4==0),7 if n%5 else n%8)
 put(Packet.origin.offset,'<3f',0,0,0)
 if n%11==0:
  put(4,'<6f',0,0,20,0,0,0);put(0x4e0,'<3f',0,100,2);put(Packet.pitch.offset,'<2f',0,0)
 if n%17==0:
  put(0x4e0,'<3f',100,0,7);put(Packet.pitch.offset,'<2f',0,0);put(Packet.flags.offset,'<I',0)
 if n%13==0:put(Packet.target.offset,'<3f',0,0,0)
 if n%19==0:put(0x4e8,'<I',edges[n//19%len(edges)])
 # Infinite duration is bounded by8 slow steps, or disabled for this oracle run.
 if struct.unpack_from('<I',v,0x4e8)[0]==0x7f800000:put(0x4e8,'<f',7)
 return v
rows=[];failures=[];positive=0;collisions=0;max_samples=0;started=time.monotonic()
for n in range(a.start,a.start+a.count):
 data=make(n);left=C.create_string_buffer(bytes(data));right=C.create_string_buffer(bytes(data));csr=[0x1f80,0x3f80,0x5f80,0x7f80,0x9fc0][n%5]
 probe(left,image,*scenes,ptr(intersect),ptr(transform),ptr(occluded),csr);probe(right,None,*scenes,ptr(intersect),ptr(transform),ptr(occluded),csr)
 expected,actual=left.raw[:len(data)],right.raw[:len(data)];ok=expected==actual
 mask=struct.unpack_from('<I',data,Packet.mask.offset)[0]
 result=struct.unpack_from('<I',expected,Packet.result.offset)[0];positive+=bool(result)
 hits=struct.unpack_from('<i',expected,Packet.hit_count.offset)[0] if mask&64 and a.mode=='simulation' else None
 count=struct.unpack_from('<i',expected,Packet.sample_count.offset)[0] if mask&4 and a.mode=='simulation' else None
 if hits is not None:collisions+=hits;assert 0<=hits<=8
 if count is not None:max_samples=max(max_samples,count);assert 0<=count<=384
 rows.append({'id':n,'match':ok,'result':result,'count':count,'hits':hits,'mxcsr':struct.unpack_from('<I',expected,Packet.mxcsr.offset)[0]})
 if not ok:
  failures.append({'id':n,'differences':[{'offset':hex(i),'original':expected[i:i+4].hex(),'recovered':actual[i:i+4].hex()} for i in range(0,len(data),4) if expected[i:i+4]!=actual[i:i+4]]})
  for label,content in [('input',data),('original',expected),('recovered',actual)]:(a.output/('failed-'+label+'.bin')).write_bytes(content)
  break
device_error=error(device)
for s in scenes+children:release_scene(s)
release_device(device);k.VirtualFree(image,0,0x8000)
result={'status':'PASS' if not failures and len(rows)==a.count and device_error==0 else 'FAIL','mode':a.mode,'cases':len(rows),'start':a.start,'positive':positive,'recorded_hits':collisions,'max_samples':max_samples,'mismatches':len(failures),'actual_original_embree':True,'embree_error':device_error,'full_packet_and_mxcsr':True,'whole_application':False,'seconds':time.monotonic()-started,'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'source_identity':{name:hashlib.sha256((Path(__file__).parent/name).read_bytes()).hexdigest() for name in ['trajectory.hpp','trajectory_selection.cpp','trajectory_simulation.cpp','trajectory_simulation_probe.cpp','verify_trajectory_simulation.py']}}
for name,value in [('result.json',result),('rows.json',rows),('failures.json',failures)]:(a.output/name).write_text(json.dumps(value,indent=2)+'\n',encoding='utf-8')
print(json.dumps(result));print(json.dumps(failures));raise SystemExit(result['status']!='PASS')
