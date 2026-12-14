"""EB2 CPU differential and real original Embree 4.3.3 triangle consumers."""
from pathlib import Path
import argparse,ctypes as C,datetime,hashlib,json,random,socket,struct,time
if socket.gethostname().upper()!='PC-20260922EB2':raise SystemExit('Verified EB2 only')
p=argparse.ArgumentParser()
for name in ['image','probe','reference','embree','output']:p.add_argument('--'+name,type=Path,required=True)
p.add_argument('--count',type=int,default=4096)
a=p.parse_args();a.output.mkdir(exist_ok=False);raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
embree_digest=hashlib.sha256(a.embree.read_bytes()).hexdigest();assert embree_digest=='8cdeabd3b0f954f527f692a15bfc73ddb473883df790781a2306f8f1df8980a3'
lib=C.CDLL(str(a.probe));probe=lib.geometry_ray_probe;probe.argtypes=[C.c_uint32,C.c_void_p,C.c_void_p,C.c_void_p,C.c_void_p,C.c_uint32];probe.restype=None
native=C.CDLL(str(a.reference)).native_geometry_ray_reference;native.argtypes=[C.c_void_p,C.c_uint32,C.c_void_p,C.c_uint32];native.restype=None
k=C.WinDLL('kernel32',use_last_error=True);nt=C.WinDLL('ntdll',use_last_error=True)
k.VirtualAlloc.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32,C.c_uint32];k.VirtualAlloc.restype=C.c_void_p
k.VirtualProtect.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32,C.POINTER(C.c_uint32)];k.VirtualProtect.restype=C.c_int
k.VirtualFree.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32];k.VirtualFree.restype=C.c_int
image=k.VirtualAlloc(None,len(raw),0x3000,4)
if not image:raise C.WinError(C.get_last_error())
C.memmove(image,raw,len(raw));old=C.c_uint32()
if not k.VirtualProtect(image,len(raw),2,C.byref(old)):raise C.WinError(C.get_last_error())
for begin,length,permission in [(0x23000,0x1000,0x20),(0x25000,0x1000,0x20),(0x30000,0x2000,0x20),(0x10b000,0x1000,4),(0x287000,0x1000,4),(0x2a4000,0x1000,4)]:
    if not k.VirtualProtect(image+begin,length,permission,C.byref(old)):raise C.WinError(C.get_last_error())
def ptr(f):return C.cast(f,C.c_void_p).value
def setptr(rva,value):C.memmove(image+rva,struct.pack('<Q',value),8)
setptr(0x10b350,ptr(nt.RtlAcquireSRWLockShared));setptr(0x10b348,ptr(nt.RtlReleaseSRWLockShared))
embree=C.CDLL(str(a.embree))
def api(name,args,result):
    f=getattr(embree,name);f.argtypes=args;f.restype=result;return f
new_device=api('rtcNewDevice',[C.c_char_p],C.c_void_p);release_device=api('rtcReleaseDevice',[C.c_void_p],None)
new_scene=api('rtcNewScene',[C.c_void_p],C.c_void_p);commit_scene=api('rtcCommitScene',[C.c_void_p],None);release_scene=api('rtcReleaseScene',[C.c_void_p],None)
new_geometry=api('rtcNewGeometry',[C.c_void_p,C.c_uint32],C.c_void_p);buffer=api('rtcSetNewGeometryBuffer',[C.c_void_p,C.c_uint32,C.c_uint32,C.c_uint32,C.c_size_t,C.c_size_t],C.c_void_p)
commit_geometry=api('rtcCommitGeometry',[C.c_void_p],None);attach=api('rtcAttachGeometryByID',[C.c_void_p,C.c_void_p,C.c_uint32],None);release_geometry=api('rtcReleaseGeometry',[C.c_void_p],None)
error=api('rtcGetDeviceError',[C.c_void_p],C.c_uint32);intersect=api('rtcIntersect1',[C.c_void_p,C.c_void_p,C.c_void_p],None)
device=new_device(b'threads=1');assert device
scenes=[]
for i in range(2):
    scene=new_scene(device);geometry=new_geometry(device,0);assert scene and geometry
    vertices=buffer(geometry,1,0,0x9003,12,3);indices=buffer(geometry,0,0,0x5003,12,1);assert vertices and indices
    C.memmove(vertices,struct.pack('<9f',-5,-5,2+i,5,-5,2+i,0,5,2+i),36);C.memmove(indices,struct.pack('<3I',0,1,2),12)
    commit_geometry(geometry);attach(scene,geometry,7+i*2);release_geometry(geometry);commit_scene(scene);assert error(device)==0
    scenes.append(scene)
setptr(0x2a4978,scenes[0]);setptr(0x2a4980,scenes[1]);setptr(0x2a4988,0);setptr(0x2a4990,0);setptr(0x287588,ptr(intersect))
edges=[0,0x80000000,1,0x80000001,0x007fffff,0x807fffff,0x00800000,0x80800000,0x7f7fffff,0xff7fffff,0x7f800000,0xff800000,0x7fc00000,0xffc00000,0x7f812345,0xff812345]
def fb(f):return struct.unpack('<I',struct.pack('<f',f))[0]
for val in [1e-6,1e-7,1e-8,1,5,10000]:
    for delta in [-1,0,1]:edges.append((fb(val)+delta)&0xffffffff)
def make(mode,n):
    rng=random.Random(0x30fdc+mode*10000+n);packet=bytearray(rng.randbytes(4252))
    struct.pack_into('<9f',packet,0,*[rng.uniform(-10,10) for _ in range(6)],rng.uniform(-3,3),rng.uniform(-3,3),rng.uniform(-100,100))
    struct.pack_into('<III',packet,4240,[0,1,15,16,17,31,32,33,1024,rng.randrange(1025)][n%10],0x12345678,n%3)
    if mode==0:
        if n%2==0:struct.pack_into('<I',packet,(n//2%9)*4,edges[n//18%len(edges)])
        if n%11==0:
            packet[0:12]=struct.pack('<3f',0,0,0);packet[12:24]=struct.pack('<3f',0,0,0)
            struct.pack_into('<I',packet,12,edges[n//11%len(edges)])
        if n%17==0:packet[:36]=rng.randbytes(36)
    if mode==1:
        x,y=rng.uniform(-7,7),rng.uniform(-7,7);origin=[rng.uniform(-2,2),rng.uniform(-2,2),rng.uniform(-100,100)]
        struct.pack_into('<9f',packet,0,x,y,0,x,y,4,*origin)
        if n%13==0:packet[12:24]=packet[:12]
        if n%19==0:struct.pack_into('<f',packet,20,1)
        if n%23==0:struct.pack_into('<9f',packet,0,0,0,0,0,0,4,0,0,999)
    return packet
start=time.monotonic();rows=[];failures=[];counts=[0,0,0];hits=[0,0];planned=a.count*2+1024
for mode in range(3):
    for index in range(1024 if mode==1 else a.count):
        packet=make(mode,index);mxcsr=[0x1f80,0x3f80,0x5f80,0x7f80,0x9fc0][index%5]
        original=C.create_string_buffer(bytes(packet));native(image,mode,original,mxcsr);expected=original.raw[:len(packet)]
        actual=C.create_string_buffer(bytes(packet));probe(mode,actual,*scenes,ptr(intersect),mxcsr);observed=actual.raw[:len(packet)]
        match=expected==observed;rows.append({'mode':mode,'id':index,'match':match});counts[mode]+=1
        if mode==1 and struct.unpack_from('<I',expected,48+0x48)[0]!=0xffffffff:hits[index%3!=0]+=1
        if not match:
            differences=[{'offset':hex(i),'original':expected[i:i+16].hex(),'recovered':observed[i:i+16].hex()} for i,(x,y) in enumerate(zip(expected,observed)) if x!=y]
            failures.append({'mode':mode,'id':index,'mxcsr':hex(mxcsr),'differences':differences[:30]});(a.output/'failed-input.bin').write_bytes(packet);break
        if len(rows)%1024==0:print(json.dumps({'completed':len(rows),'mismatches':len(failures),'actual_embree_hits':hits}),flush=True)
    if failures:break
device_error=error(device)
for scene in scenes:release_scene(scene)
release_device(device);k.VirtualFree(image,0,0x8000)
result={'status':'PASS' if not failures and len(rows)==planned and device_error==0 and all(hits) else 'FAIL','cases':len(rows),'planned':planned,'mismatches':len(failures),'counts':dict(zip(['prepare_ray','actual_embree_raycast','sample_indices'],counts)),
        'actual_embree_hits':hits,'embree_device_error':device_error,'embree_sha256':embree_digest,'embree_version':'4.3.3','oracle':'actual EB2 CPU original functions and original Embree DLL on real triangle scenes',
        'vm':socket.gethostname(),'seconds':time.monotonic()-start,'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'reference_sha256':hashlib.sha256(a.reference.read_bytes()).hexdigest(),
        'source_identity':{name:hashlib.sha256((Path(__file__).parent/name).read_bytes()).hexdigest() for name in ['geometry_ray.hpp','geometry_ray.cpp','geometry_ray_probe.cpp','native_geometry_ray_reference.cpp','verify_geometry_ray.py']},
        'whole_28588':False,'whole_54a28':False,'real_game_or_dma':False,'mxcsr_flags_compared':False,'utc':datetime.datetime.now(datetime.timezone.utc).isoformat()}
for name,value in [('verification-geometry-ray.json',result),('runs.json',rows),('failures.json',failures)]:
    (a.output/name).write_text(json.dumps(value,indent=2)+'\n',encoding='utf-8')
print(json.dumps(result),flush=True);raise SystemExit(0 if result['status']=='PASS' else 1)
