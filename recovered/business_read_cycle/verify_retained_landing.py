"""Continuous original 62ED1..65F9C versus recovered source, verified EB2 only."""
from pathlib import Path
import argparse,ctypes as C,hashlib,json,random,socket,struct,time
assert socket.gethostname().upper()=='PC-20260922EB2'
p=argparse.ArgumentParser()
for name in ['image','probe','embree','output']:p.add_argument('--'+name,type=Path,required=True)
p.add_argument('--count',type=int,default=4096);p.add_argument('--start',type=int,default=0);p.add_argument('--trace',action='store_true')
a=p.parse_args();a.output.mkdir(exist_ok=False);raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
lib=C.CDLL(str(a.probe));probe=lib.retained_landing_probe;probe.argtypes=[C.c_void_p]*11+[C.c_uint,C.c_uint];probe.restype=C.c_uint
schema=lib.retained_landing_schema;schema.argtypes=[C.c_void_p];schema.restype=C.c_uint
values=(C.c_uint64*512)();number=schema(values);fields=[tuple(values[i*3:i*3+3]) for i in range(number)]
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
code=bytes.fromhex('48 83 c4 40 c3');C.memmove(B+0x65f9c,code,len(code))
old=C.c_uint32();assert k.VirtualProtect(B+0x1000,0x10a000,0x20,C.byref(old))
assert hashlib.sha256(a.embree.read_bytes()).hexdigest()=='8cdeabd3b0f954f527f692a15bfc73ddb473883df790781a2306f8f1df8980a3'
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
 coordinates=(-200000,-200000,0,200000,-200000,0,0,200000,0,18000,-200000,0,18000,200000,0,18000,0,5000)
 C.memmove(vertices,struct.pack('<18f',*coordinates),72);C.memmove(indices,struct.pack('<6I',0,1,2,3,4,5),24)
 commit_geometry(tri);attach(child,tri,7);release_geometry(tri);commit_scene(child)
 scene=new_scene(device);inst=new_geometry(device,121);assert scene and inst;set_scene(inst,child)
 matrix=(C.c_float*12)(1,0,0,0,1,0,0,0,1,0,0,-100*i)
 set_transform(inst,0,0x9234,matrix);commit_geometry(inst);attach(scene,inst,13+i);release_geometry(inst);commit_scene(scene)
 assert error(device)==0;scenes.append(scene);children.append(child)
for r,f in zip([0x287588,0x287520,0x2875e8,0x2875f0,0x2875f8,0x287600],[intersect,transform,*queries]):setptr(r,ptr(f))
setptr(0x2a4978,scenes[0]);setptr(0x2a4980,scenes[1])
edges=[0,0x80000000,1,0x80000001,0x7fffff,0x800000,0x7f7fffff,0xff7fffff,0x7f800000,0xff800000,0x7fc12345,0x7f812345]
def make(n):
 rng=random.Random(0x62ed163e+n);v=bytearray(rng.randbytes(packet_size))
 def w(r,fmt,*vals):write(v,B+r,fmt,*vals)
 w(0x20adb0,'<b',[-1,0,1,2,3][n%5]);w(0x2c77f8,'<Q',P+(n%16)*0x1000);w(0x2c7800,'<Q',P+0x10000+(n%8)*0x1000)
 w(0x2c7814,'<B',n%110);w(0x2c7815,'<B',int(n%7==0));w(0x2c7816,'<B',int(n%11==0))
 for r,value in [(0x291b97,n%37==0),(0x2a542d,n%41!=0),(0x28769d,n%43==0),(0x2e8204,n%47==0)]:w(r,'<B',value)
 for r in [0x2a542e,0x2a542f]:w(r,'<B',rng.choice([0,1,255]))
 w(0x296840,'<Q',int(n%13!=0));w(0x28eff4,'<I',n%3)
 for i,r in enumerate([0x2a6198,0x2a619c,0x2a619e]):w(r,'<h',i+1)
 w(0x5eafd0,'<192s',bytes(192));w(0x5eb0d0,'<64s',bytes(64));asyncs=[0]*256
 for i in [1,2,3,0x51,0x45]:asyncs[i]=-32768 if n%4==0 or rng.randrange(2) else 0
 write(v,P+0x21000,'<256h',*asyncs)
 write(v,P+0x20000,'<8f',rng.choice([0,.5,1000]),rng.choice([0,5000]),rng.choice([.15,.5,1]),rng.choice([0,10,100]),rng.choice([.1,1,2]),rng.choice([0,1,10]),800,600)
 write(v,P+0x20030,'<Q',P+0x10000+((n+1)%8)*0x1000 if n%7 else 0);write(v,P+0x20038,'<f',rng.uniform(0,1))
 w(0x2a6fe8,'<Q',P+((n+1)%16)*0x1000 if n%11 else 0);w(0x2c3e34,'<f',rng.uniform(0,1))
 w(0x2a64b0,'<I',rng.choice([0,0,100]));w(0x2a64b4,'<I',rng.choice([0,0,100]));w(0x2a7aa8,'<3f',0,0,0)
 w(0x2876e0,'<3f',0,0,0);w(0x2876ec,'<f',800);w(0x2876fc,'<f',600)
 w(0x287700,'<16f',1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1)
 w(0x2e8e68,'<14f',1600,1200,800,600,1,1,10,12,15,20,11,13,16,21)
 for i in range(16):
  ptr=P+i*0x1000;write(v,ptr,'<B',1);write(v,ptr+0x8a0,'<Q',0)
  write(v,ptr+0x89,'<B',int(n%13!=0));write(v,ptr+0x255,'<B',int(n%17==0))
  write(v,ptr+0x368,'<3f',-15000+i*2000,10000,5000 if n%23 else -1)
 w(0x2a6e68,'<i',[0,1,8][n%3])
 for i in range(8):
  ptr=P+0x10000+i*0x1000;write(v,ptr+0x14,'<B',rng.choice([0x20,0x21,0x22,0,255]));write(v,ptr+0x15,'<B',1)
  write(v,ptr+0x28,'<3f',-12000+i*3000,10000,5000)
 w(0x2c1df0,'<i',[0,1,2,5,110][n%5])
 for i in range(110):w(0x2c1710+i*16,'<B',i);w(0x2c1714+i*16,'<3f',-14000+i*260,10000,5000)
 for base in [0x2c3e08,0x2c3e20]:w(base,'<3f',rng.uniform(-15000,15000),10000,5000)
 for r in [0x2c3e14,0x2c3e2c]:w(r,'<f',rng.uniform(0,1))
 w(0x2c3e18,'<B',n%110);w(0x2c3e19,'<B',int(n%11!=0));w(0x2c3e30,'<B',int(n%7!=0));w(0x2c7808,'<3f',0,10000,5000)
 w(0x2c8820,'<i',rng.choice([0,1,128]))
 if n>=128 and n%4==0:
  address=rng.choice([P+0x368+(n%16)*0x1000,P+0x10028+(n%8)*0x1000,B+0x2c1714+(n%110)*16,B+0x2c3e20,B+0x2a7aa8,B+0x2876ec,P+0x20000,P+0x20004,P+0x20008,P+0x2000c])
  write(v,address,'<I',rng.choice(edges))
 now=10000+n
 w(0x2876b0,'<q',now);w(0x2876c0,'<Q',now)
 w(0x2a7598,'<Q',now-rng.choice([0,1,10,100,1000]));w(0x2ca4d0,'<Q',now-rng.choice([0,1,10,100,1000]))
 w(0x2ca4d8,'<q',now-rng.choice([-10,0,1,20,100,1000]))
 w(0x2ca4e0,'<B',rng.choice([0,1,9,10,11,254,255]));w(0x2ca4e4,'<f',rng.choice([0,.25,.5,10,80]));w(0x2ca4e8,'<B',n%3)
 w(0x2a60fa,'<h',rng.choice([0,1,10,100]));w(0x2e7f70,'<I',rng.choice([0,60,144,240,1000]))
 w(0x2a6192,'<B',n%3);w(0x2a6194,'<h',4);w(0x2a6196,'<h',rng.choice([-100,0,1,50,100,500]));w(0x2a619a,'<B',(n//3)%2)
 w(0x2a6798,'<2f',rng.choice([45,60,85]),rng.uniform(-180,180));w(0x2876a8,'<2f',rng.choice([.01,.1,.5,1]),.1)
 w(0x28774c,'<f',100);w(0x2a75a0,'<f',rng.choice([100,99.99,99.9,100.01]))
 w(0x2876f0,'<3f',0,rng.choice([0,.01,1]),0);w(0x2a75a8,'<3f',0,0,0)
 w(0x2a75b4,'<2i',rng.randrange(-10,11),rng.randrange(-10,11))
 write(v,P+0x20000,'<5f',struct.unpack('<f',struct.pack('<I',0x7f7fffff))[0],5000,.15,30,1.2)
 write(v,P+0x25000,'<fB',-1,(n//7)%2);write(v,P+0x25008,'<2I',n%3,7 if n%5 else n%8)
 write(v,P+0x25010,'<3f',0,0,0);write(v,P+0x25020,'<4I',n%3,0,0xffffffff,0)
 return v
calls=[*scenes,ptr(intersect),ptr(transform),*[ptr(q) for q in queries]]
rows=[];failures=[];routes={};started=time.monotonic();full_csr=operations=driver_calls=pending_updates=0
for n in range(a.start,a.start+a.count):
 data=make(n);left=C.create_string_buffer(bytes(data));right=C.create_string_buffer(bytes(data));le=(C.c_int32*32)();re=(C.c_int32*32)()
 csr=[0x1f80,0x3f80,0x5f80,0x7f80,0x9fc0][n%5];capacity=[0,27,64,300,4096][(n//8)%5]
 if a.trace:print('original',n,flush=True);(a.output/'last-input.bin').write_bytes(data)
 lc=probe(left,le,image,*calls,csr,capacity)
 if a.trace:print('recovered',n,flush=True)
 rc=probe(right,re,None,*calls,csr,capacity);expected,actual=left.raw[:packet_size],right.raw[:packet_size];lk,rk=list(le[1:1+le[0]]),list(re[1:1+re[0]])
 ok=expected==actual and (lc&0xffc0)==(rc&0xffc0) and lk==rk;full_csr+=lc==rc
 operations+=read(expected,P+0x2502c,'<I');driver_calls+=read(expected,P+0x25024,'<I');pending_updates+=read(data,B+0x2a75b4,'<i')!=read(expected,B+0x2a75b4,'<i')
 route=read(expected,P+0x22010,'<I');routes[route]=routes.get(route,0)+1
 rows.append({'id':n,'match':ok,'route':route,'kind':read(expected,B+0x20adb0,'<b'),'csr':[lc,rc],'keys':lk,'bytes':read(expected,P+0x22014,'<I'),'count':read(expected,B+0x2c8820,'<i')})
 if not ok:
  failures.append({'id':n,'csr':[lc,rc],'keys':[lk,rk],'fields':[{'address':hex(addr),'size':size,'original':expected[off:off+min(size,80)].hex(),'recovered':actual[off:off+min(size,80)].hex()} for addr,size,off in fields if expected[off:off+size]!=actual[off:off+size]]})
  for name,value in [('input',data),('original',expected),('recovered',actual)]:(a.output/('failed-'+name+'.bin')).write_bytes(value)
  break
final_error=error(device)
for scene in scenes+children:release_scene(scene)
release_device(device)
k.VirtualFree(image,0,0x8000)
result={'status':'PASS' if not failures and len(rows)==a.count else 'FAIL','cases':len(rows),'start':a.start,'mismatches':len(failures),'routes':routes,'full_packet':True,'full_packet_and_mxcsr':full_csr==len(rows),'full_mxcsr_cases':full_csr,'mxcsr_policy':'control bits; frozen2B6C packed-lane ABI; full words retained','driver_calls':driver_calls,'operations':operations,'pending_updates':pending_updates,'actual_original_embree':True,'embree_error':final_error,'key_calls':sum(len(r['keys']) for r in rows),'draw_bytes':sum(r['bytes'] for r in rows),'original_range':'62ED1..65F9C continuous including disabled cleanup','boundary_model':'GetAsyncKeyState and device driver callbacks only; original native internal calls, original Embree','whole_application':False,'seconds':time.monotonic()-started,'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'source_identity':{name:hashlib.sha256((Path(__file__).parent/name).read_bytes()).hexdigest() for name in ['retained_landing.hpp','retained_landing.cpp','retained_stage.hpp','retained_stage.cpp','retained_target.cpp','retained_cycle.cpp','retained_draw.cpp','landing_flow.cpp','landing_control.cpp','retained_landing_probe.cpp','verify_retained_landing.py']}}
for name,value in [('result.json',result),('rows.json',rows),('failures.json',failures),('schema.json',fields)]:(a.output/name).write_text(json.dumps(value,indent=2)+'\n',encoding='utf-8')
print(json.dumps(result),flush=True);print(json.dumps(failures),flush=True);raise SystemExit(result['status']!='PASS')
