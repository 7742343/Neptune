"""63E40..65B5C continuous landing flow, original Embree and bounded cases, EB2 only."""
from pathlib import Path
import argparse,ctypes as C,hashlib,json,random,socket,struct,time
assert socket.gethostname().upper()=='PC-20260922EB2'
p=argparse.ArgumentParser()
for name in ['image','probe','embree','output']:p.add_argument('--'+name,type=Path,required=True)
p.add_argument('--count',type=int,default=128);p.add_argument('--start',type=int,default=0)
a=p.parse_args();a.output.mkdir(exist_ok=False);raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
assert hashlib.sha256(a.embree.read_bytes()).hexdigest()=='8cdeabd3b0f954f527f692a15bfc73ddb473883df790781a2306f8f1df8980a3'
lib=C.CDLL(str(a.probe));probe=lib.landing_flow_probe;probe.argtypes=[C.c_void_p]*10+[C.c_uint,C.c_uint];probe.restype=C.c_uint
schema=lib.landing_flow_schema;schema.argtypes=[C.c_void_p];schema.restype=C.c_uint
values=(C.c_uint64*256)();number=schema(values);fields=[tuple(values[i*3:i*3+3]) for i in range(number)]
packet_size=max(off+size for _,size,off in fields);B,P=0x140000000,0x7e000000000
def offset(address):
 for begin,size,off in fields:
  if begin<=address<begin+size:return off+address-begin
 raise KeyError(hex(address))
def write(v,address,fmt,*values):struct.pack_into(fmt,v,offset(address),*values)
def read(v,address,fmt):return struct.unpack_from(fmt,v,offset(address))[0]
k=C.WinDLL('kernel32',use_last_error=True);nt=C.WinDLL('ntdll')
k.VirtualAlloc.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32,C.c_uint32];k.VirtualAlloc.restype=C.c_void_p
k.VirtualProtect.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32,C.POINTER(C.c_uint32)];k.VirtualProtect.restype=C.c_int
k.VirtualFree.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32];k.VirtualFree.restype=C.c_int
image=k.VirtualAlloc(B,len(raw),0x3000,4);assert image==B;C.memmove(image,raw,len(raw))
# The two actual original branches run continuously, including text/font calls.
code=bytes.fromhex('48 83 c4 40 c3');C.memmove(B+0x65b5c,code,len(code))
old=C.c_uint32();assert k.VirtualProtect(B+0x1000,0x10a000,0x20,C.byref(old))
def ptr(f):return C.cast(f,C.c_void_p).value
def setptr(r,v):C.memmove(image+r,struct.pack('<Q',v),8)
setptr(0x10b350,ptr(nt.RtlAcquireSRWLockShared));setptr(0x10b348,ptr(nt.RtlReleaseSRWLockShared))
setptr(0x2a4988,0);setptr(0x2a4990,0)
e=C.CDLL(str(a.embree))
def api(name,args,result):
 f=getattr(e,name);f.argtypes=args;f.restype=result;return f
new_device=api('rtcNewDevice',[C.c_char_p],C.c_void_p);release_device=api('rtcReleaseDevice',[C.c_void_p],None)
new_scene=api('rtcNewScene',[C.c_void_p],C.c_void_p);commit_scene=api('rtcCommitScene',[C.c_void_p],None);release_scene=api('rtcReleaseScene',[C.c_void_p],None)
new_geometry=api('rtcNewGeometry',[C.c_void_p,C.c_uint32],C.c_void_p);buffer=api('rtcSetNewGeometryBuffer',[C.c_void_p,C.c_uint32,C.c_uint32,C.c_uint32,C.c_size_t,C.c_size_t],C.c_void_p)
commit_geometry=api('rtcCommitGeometry',[C.c_void_p],None);attach=api('rtcAttachGeometryByID',[C.c_void_p,C.c_void_p,C.c_uint32],None);release_geometry=api('rtcReleaseGeometry',[C.c_void_p],None)
error=api('rtcGetDeviceError',[C.c_void_p],C.c_uint32);intersect=api('rtcIntersect1',[C.c_void_p,C.c_void_p,C.c_void_p],None)
queries=[api('rtcOccluded'+str(n),[C.c_void_p]*(3 if n==1 else 4),None) for n in [1,4,8,16]]
set_scene=api('rtcSetGeometryInstancedScene',[C.c_void_p,C.c_void_p],None);set_transform=api('rtcSetGeometryTransform',[C.c_void_p,C.c_uint32,C.c_uint32,C.c_void_p],None)
transform=api('rtcGetGeometryTransformFromScene',[C.c_void_p,C.c_uint32,C.c_float,C.c_uint32,C.c_void_p],None)
device=new_device(b'threads=1');assert device;scenes=[];children=[]
for i in range(2):
 child=new_scene(device);tri=new_geometry(device,0);assert child and tri
 vertices=buffer(tri,1,0,0x9003,12,6);indices=buffer(tri,0,0,0x5003,12,2);assert vertices and indices
 # Real triangles: ground and a tall wall; no mocked collision return values.
 coordinates=(-200000,-200000,0,200000,-200000,0,0,200000,0,18000,-200000,0,18000,200000,0,18000,0,100000)
 C.memmove(vertices,struct.pack('<18f',*coordinates),72);C.memmove(indices,struct.pack('<6I',0,1,2,3,4,5),24)
 commit_geometry(tri);attach(child,tri,7);release_geometry(tri);commit_scene(child)
 scene=new_scene(device);inst=new_geometry(device,121);assert scene and inst;set_scene(inst,child)
 matrix=(C.c_float*12)(1,0,0,0,1,0,0,0,1,0,0,-100*i)
 set_transform(inst,0,0x9234,matrix);commit_geometry(inst);attach(scene,inst,13+i);release_geometry(inst);commit_scene(scene)
 assert error(device)==0;scenes.append(scene);children.append(child)
for r,f in zip([0x287588,0x287520,0x2875e8,0x2875f0,0x2875f8,0x287600],[intersect,transform,*queries]):setptr(r,ptr(f))
setptr(0x2a4978,scenes[0]);setptr(0x2a4980,scenes[1])
def make(n):
 rng=random.Random(0x63fcf000+n);v=bytearray(rng.randbytes(packet_size))
 origin=[rng.uniform(-2000,2000),rng.uniform(-2000,2000),rng.choice([0,100,1000,10000])]
 target=[rng.uniform(12000,75000),rng.uniform(-15000,15000),rng.choice([-100,0,500,5000])]
 if n%17==0:target=origin[:]
 write(v,P,'<3f',*target);write(v,P+0x10,'<2f',rng.choice([0,100,1500,20000,200000]),6.2831855)
 radians=struct.unpack('<f',struct.pack('<I',0x3c8efa35))[0]
 write(v,P+0x100,'<11f',*origin,.25,.5,1,radians,rng.choice([0,1,10]),180,150,25)
 write(v,P+0x20,'<4f',1,.8,.25,1e6);write(v,P+0x30,'<f',-1e6)
 write(v,P+0x200,'<I',7 if n%5 else n%8);write(v,P+0x204,'<3f',0,0,rng.choice([0,1000,-1000]))
 write(v,P+0x210,'<3f',target[0],target[1],target[2]+30)
 for i in range(101):
  point=[target[0]+rng.uniform(-1500,1500),target[1]+rng.uniform(-1500,1500),target[2]]
  if n%17==0:point=origin[:]
  if n%19==0:point=[origin[0]+i*1e-9,origin[1],origin[2]+(i-50)*100]
  write(v,B+0x2c8830+i*12,'<3f',*point)
 width,height=rng.choice([(1280,720),(1600,1200),(1920,1080),(2560,1440)])
 write(v,B+0x2e8e68,'<14f',width,height,width*.5,height*.5,height/1080,1,10,12,15,20,11,13,16,21)
 write(v,B+0x2876e0,'<3f',0,0,0);write(v,B+0x2876ec,'<f',800);write(v,B+0x2876fc,'<f',600)
 write(v,B+0x287700,'<16f',1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1)
 write(v,B+0x2a542e,'<2B',int(n%3!=0),int(n%5!=0));write(v,B+0x20adb0,'<b',[-1,0,1,2,3][n%5])
 write(v,B+0x2a619a,'<B',n%2);write(v,B+0x28eff4,'<I',(n//2)%2)
 write(v,P+0x300,'<2I',n%3,0xff3f951d if n%3==0 else 0xff4513d7)
 write(v,P+0x30,'<f',-1)
 return v
rows=[];failures=[];started=time.monotonic();valid=collisions=viable=full_csr=draw_bytes=0
calls=[*scenes,ptr(intersect),ptr(transform),*[ptr(q) for q in queries]]
for n in range(a.start,a.start+a.count):
 data=make(n);left=C.create_string_buffer(bytes(data));right=C.create_string_buffer(bytes(data));csr=[0x1f80,0x3f80,0x5f80,0x7f80,0x9fc0][n%5]
 capacity=[0,27,64,300,4096,8192][(n//7)%6]
 lc=probe(left,image,*calls,csr,capacity);rc=probe(right,None,*calls,csr,capacity);expected,actual=left.raw[:packet_size],right.raw[:packet_size]
 # Reuse the frozen2B6C helper contract: all data and MXCSR control bits.
 # Its original private packed-lane math can set unused-lane exception flags.
 # Keep both actual CSR words; the first strict failure is retained separately.
 ok=expected==actual and (lc&0xffc0)==(rc&0xffc0);full_csr+=lc==rc
 counts=[sum(expected[offset(B+r):offset(B+r)+101]) for r in [0x2c8cf0,0x2c8d60,0x2c9b20]]
 if read(data,B+0x2a619a,"<B"):valid+=counts[0];collisions+=counts[1];viable+=counts[2]
 draw_bytes+=read(expected,P+0x308,"<I")
 rows.append({'id':n,'match':ok,'csr':[lc,rc],'valid':counts[0],'collided':counts[1],'viable':counts[2]})
 if not ok:
  failures.append({'id':n,'csr':[lc,rc],'fields':[{'address':hex(addr),'size':size,'differences':[{'offset':i,'original':expected[off+i:off+min(size,i+4)].hex(),'recovered':actual[off+i:off+min(size,i+4)].hex()} for i in range(0,size,4) if expected[off+i:off+min(size,i+4)]!=actual[off+i:off+min(size,i+4)]][:10]} for addr,size,off in fields if expected[off:off+size]!=actual[off:off+size]]})
  for label,value in [('input',data),('original',expected),('recovered',actual)]:(a.output/('failed-'+label+'.bin')).write_bytes(value)
  break
device_error=error(device)
for s in scenes+children:release_scene(s)
release_device(device);k.VirtualFree(image,0,0x8000)
result={'status':'PASS' if not failures and len(rows)==a.count and not device_error else 'FAIL','cases':len(rows),'start':a.start,'draw_bytes':draw_bytes,'mismatches':len(failures),'valid_candidates':valid,'collisions':collisions,'viable':viable,'actual_original_embree':True,'embree_error':device_error,'full_packet':True,'full_packet_and_mxcsr':full_csr==len(rows),'full_mxcsr_cases':full_csr,'mxcsr_policy':'control bits; frozen2B6C packed-lane ABI; actual full words retained in rows','original_range':'63E40..65B5C','whole_application':False,'seconds':time.monotonic()-started,'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'source_identity':{name:hashlib.sha256((Path(__file__).parent/name).read_bytes()).hexdigest() for name in ['landing_flow.hpp','landing_flow.cpp','landing_flow_probe.cpp','verify_landing_flow.py','landing_stage.cpp','landing_evaluation.cpp','landing_candidates.cpp','landing_chart.cpp','landing_labels.cpp','landing_simple.cpp','landing_help.cpp']}}
for name,value in [('result.json',result),('rows.json',rows),('failures.json',failures),('schema.json',fields)]:(a.output/name).write_text(json.dumps(value,indent=2)+'\n',encoding='utf-8')
print(json.dumps(result),flush=True);print(json.dumps(failures),flush=True);raise SystemExit(result['status']!='PASS')
