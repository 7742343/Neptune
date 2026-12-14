"""Original5ED57..5F2C7, actual EB2 CPU, keys/driver and real Embree boundaries."""
from pathlib import Path
import argparse,ctypes as C,hashlib,json,math,random,socket,struct,time
if socket.gethostname().upper()!='PC-20260922EB2':raise SystemExit('Verified EB2 only')
p=argparse.ArgumentParser()
for name in ['image','probe','reference','embree','output']:p.add_argument('--'+name,type=Path,required=True)
p.add_argument('--count',type=int,default=128);p.add_argument('--start',type=int,default=0)
a=p.parse_args();a.output.mkdir(exist_ok=False);raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
assert hashlib.sha256(a.embree.read_bytes()).hexdigest()=='8cdeabd3b0f954f527f692a15bfc73ddb473883df790781a2306f8f1df8980a3'
lib=C.CDLL(str(a.probe));probe=lib.aim_trigger_probe;probe.argtypes=[C.c_void_p,C.c_void_p,C.c_void_p,C.c_void_p,C.c_void_p,C.c_uint];probe.restype=C.c_uint
schema=lib.aim_trigger_schema;schema.argtypes=[C.c_void_p];schema.restype=C.c_uint
triples=(C.c_uint64*1024)();number=schema(triples);fields=[tuple(triples[i*3:i*3+3]) for i in range(number)]
packet_size=max(size+off for _,size,off in fields);B,P=0x140000000,0x7e000000000
def offset(address):
 for begin,size,off in fields:
  if begin<=address<begin+size:return off+address-begin
 raise KeyError(hex(address))
def write(v,address,fmt,*args):struct.pack_into(fmt,v,offset(address),*args)
def read(v,address,fmt):return struct.unpack_from(fmt,v,offset(address))[0]
k=C.WinDLL('kernel32',use_last_error=True);nt=C.WinDLL('ntdll')
k.VirtualAlloc.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32,C.c_uint32];k.VirtualAlloc.restype=C.c_void_p
k.VirtualProtect.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32,C.POINTER(C.c_uint32)];k.VirtualProtect.restype=C.c_int
k.VirtualFree.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32];k.VirtualFree.restype=C.c_int
image=k.VirtualAlloc(B,len(raw),0x3000,4);assert image==B;C.memmove(image,raw,len(raw));C.memmove(image+0x5f2c7,b'\x48\x83\xc4\x60\xc3',5)
old=C.c_uint32();assert k.VirtualProtect(image+0x1000,0x10a000,0x20,C.byref(old))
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
device=new_device(b'threads=1');assert device;scenes=[]
for i in range(2):
 scene=new_scene(device);tri=new_geometry(device,0);assert scene and tri
 vertices=buffer(tri,1,0,0x9003,12,6);indices=buffer(tri,0,0,0x5003,12,2);assert vertices and indices
 x=-6+i*12;z=2+i*3
 C.memmove(vertices,struct.pack('<18f',x-8,-8,z,x+8,-8,z,x,8,z,500,-10,-10,500,10,-10,500,0,10),72);C.memmove(indices,struct.pack('<6I',0,1,2,3,4,5),24)
 commit_geometry(tri);attach(scene,tri,13+i);release_geometry(tri);commit_scene(scene);assert error(device)==0;scenes.append(scene)
setptr(0x2a4978,scenes[0]);setptr(0x2a4980,scenes[1])
reference=C.CDLL(str(a.reference));function_array=(C.c_void_p*4)(*[ptr(f) for f in functions])
bind=reference.actor_visibility_engine_bind;bind.argtypes=[C.c_void_p];bind.restype=None;bind(function_array)
stats=reference.actor_visibility_engine_stats;stats.argtypes=[C.c_void_p];stats.restype=None
for r,v in zip([0x2875e8,0x2875f0,0x2875f8,0x287600],function_array):setptr(r,v)
def counts():
 out=(C.c_uint64*8)();stats(out);return list(out)
special=[0,0x80000000,1,0x80000001,0x007fffff,0x807fffff,0x00800000,0x80800000,0x7f7fffff,0xff7fffff,0x7f800000,0xff800000,0x7fc12345,0xffc54321,0x7f812345,0xff812345]
def make(n):
 rng=random.Random(0x5e3e6000+n);v=bytearray(rng.randbytes(packet_size))
 def w(r,fmt,*args):write(v,B+r,fmt,*args)
 def q(r,fmt,*args):write(v,P+r,fmt,*args)
 w(0x2a6616,'<B',1);w(0x2a6618,'<i',2);w(0x2a661c,'<4f',0,800,1000,700)
 w(0x2a65ac,'<f',800);w(0x2a65ec,'<f',.016);w(0x2a65f0,'<f',1);w(0x2a65f4,'<f',1)
 w(0x2a6559,'<4B',n%19!=0,(n//3)%2,(n//5)%2,[0,1,2,5,10,12,13,255][n%8])
 w(0x20ad58,'<B',n%17!=0);w(0x28769d,'<B',n%23==0);w(0x2e8204,'<B',n%29==0);w(0x2c3e94,'<B',n%13!=0)
 w(0x2a6fe8,'<Q',0 if n%7==0 else P+0x2000);q(0x44,'<Q',P+0x1000 if n%4==0 else 0);q(0x50,'<Q',P+0x1000 if n%11==0 else 0)
 w(0x2a6760,'<3B',n%3,(n//2)%2,n%3!=0);w(0x2a66c1,'<B',0);w(0x2a66dc,'<f',[0,.5,.7,.8,1][n%5]);w(0x2a66e4,'<f',[0,1,2,-1][n%4])
 w(0x2a66fc,'<4f',*( [0,0,0,1] if n%3==0 else [2,3,4,5]));w(0x2a673c,'<3f',0,0,0)
 w(0x2a7580,'<3B',n%5==0,n%4==0,0);w(0x2a7588,'<3f',rng.uniform(-10,10),rng.uniform(-10,10),rng.uniform(50,500));w(0x2a7594,'<f',rng.choice([0,1,30,59,60,61,119,120,500]))
 if n%31==0:w(0x2a7588,'<3I',0,0,0)
 if n%31==1:w(0x2a7588,'<3I',0,0,0x80000000)
 w(0x2c3f98,'<f',rng.choice([0,30,100,1000]));w(0x20ad54,'<I',[1,4,5,16,88,89,90,101,115,116,117,128,172,173,174,178,179,180,181,0xffffffff][n%20])
 w(0x2a7583,'<B',n%3!=0);w(0x2a75bc,'<f',rng.uniform(.1,3));w(0x287682,'<B',n%9==0);w(0x2e7f70,'<I',144)
 w(0x2876a8,'<2f',.1,.1);w(0x2876ec,'<f',800);w(0x2876fc,'<f',600);w(0x287700,'<16f',1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1);w(0x287760,'<3f',0,0,1)
 w(0x2876e0,'<3f',0,0,0);w(0x2876f0,'<3f',0,0,0);w(0x2a75a8,'<3f',0,0,0);w(0x2a6764,'<f',0);w(0x2e8e68,'<14f',1600,1200,800,600,1,1,10,12,15,20,11,13,16,21)
 for r in [0x2877a8,0x28a9e8]:w(r,'<3f',rng.uniform(-10,10),rng.uniform(-10,10),rng.uniform(-10,10))
 for r in [0x2a6144,0x2a6146,0x2a6148,0x2a614a]:w(r,'<h',rng.choice([-100,0,50,100]))
 for r in [0x2a617a,0x2a617c,0x2a617e,0x2a6180,0x2a6184]:w(r,'<h',rng.choice([0,1,10,20]))
 for r in [0x2a6175,0x2a6176,0x2a6177,0x2a6178,0x2a6133,0x2a60e5]:w(r,'<B',n%3!=0)
 for r in [0x2a60fc,0x2a60fe]:w(r,'<h',rng.choice([-1,0,1,2]))
 w(0x2a618a,'<h',rng.choice([-100,0,25,50,100,200]));w(0x2a61a6,'<h',n%4);w(0x2a60e6,'<h',rng.choice([-100,0,50,100,200]));w(0x2a60fa,'<h',rng.choice([0,1,10,100]))
 now=10000+n;w(0x2876b0,'<q',now);w(0x2876c0,'<Q',now);w(0x2a7598,'<Q',now-rng.choice([0,1,10,1000]));w(0x28774c,'<f',100);w(0x2a75a0,'<f',99.99)
 for r in [0x2a78a8,0x2a78c8,0x2a78f0,0x2c3fb0,0x2c3fb8,0x2c3fc0,0x2c3fd0]:w(r,'<q',now-rng.choice([-1,0,150,300,499,500,501,1000,10000]))
 for r in [0x2a78b0,0x2a78b4,0x2a78b8,0x2a78bc,0x2a78c0,0x2a78d0,0x2a78d4,0x2a78d8,0x2a78dc,0x2a78e0,0x2a78e8,0x2a78ec,0x2a78f8,0x2a78fc,0x2a7900,0x2a7904,0x2a7908,0x2a790c]:w(r,'<f',rng.uniform(-2,2))
 for r in [0x2a75d6,0x2a75d7,0x2a7626,0x2a7627,0x2a7645,0x2a7646,0x2a7647,0x2c3fc8]:w(r,'<B',n%13==0)
 q(0x201e,'<2B',n%11==0,n%17==0);q(0x2250,'<f',rng.choice([1,10,100,1000]));q(5,'<B',0);q(8,'<I',0)
 q(0x40,'<I',n%4!=0);q(0x60,'<3B',0,0,0);q(0x84,'<4I',n%3,0,0xffffffff,0);q(0x194,'<2I',0,[0,23,24,256][n%4]);q(0x200,'<256h',*[rng.choice([-32768,0,1]) for _ in range(256)])
 w(0x2a49e0,'<3f',0,0,0);w(0x2a49c0,'<3B',n%7!=0,n%11!=0,n%13!=0)
 # Deterministic valid automatic-fire consumers, not just early-return coverage.
 if n%8==1:
  w(0x2a6559,'<3B',1,0,(n//8)%2);w(0x20ad58,'<B',1);w(0x28769d,'<B',0);w(0x2e8204,'<B',0);w(0x287682,'<B',0);w(0x2c3e94,'<B',1)
  w(0x2a6fe8,'<Q',P+0x2000);w(0x2a6760,'<3B',0,(n//8)%2,1);w(0x2a66dc,'<f',.8);w(0x2a66fc,'<4f',2,3,4,5);w(0x2a65f0,'<f',0)
  w(0x2a7588,'<3f',1000,0,0);w(0x2a7594,'<f',10);w(0x2c3f98,'<f',100);w(0x2a7583,'<B',1);w(0x2a7580,'<3B',0,0,0)
  w(0x2877a8,'<3f',0,0,0);w(0x28a9e8,'<3f',0,0,0);w(0x2a60fc,'<2h',0,0);w(0x2a618a,'<h',100);w(0x2c3fd0,'<q',now-1000);w(0x2c3fb8,'<q',now-1000)
  for r in [0x2a7626,0x2a7627,0x2a7645,0x2a7646,0x2a7647]:w(r,'<B',0)
  for r in [0x2a617a,0x2a617c,0x2a617e,0x2a6180,0x2a6184]:w(r,'<h',0)
  q(0x40,'<I',1)
 # This stage consumes actual actor bodies and its original64-entry ring.
 w(0x2a6559,'<3B',n%17!=0,n%3==0,n%3==1);q(0x9000,'<B',n%19!=0)
 w(0x2a61a6,'<h',0 if n%23==0 else 100);w(0x28769d,'<B',n%29==0);w(0x2e8204,'<B',n%31==0)
 w(0x2a6fe8,'<Q',0 if n%37==0 else P+0x2000);w(0x2a7646,'<B',n%41==0)
 w(0x2a66dc,'<f',[0,.5,.7,.8,1][n%5]);w(0x2a66e4,'<f',1);w(0x2c3f98,'<f',1000)
 w(0x2a7588,'<3f',1000,0,0);w(0x2c3fa0,'<3f',1000-rng.choice([0,0,1,10]),0,0);w(0x2a7584,'<f',0)
 w(0x2a7594,'<f',10);w(0x2a65f0,'<f',0);w(0x2877a8,'<3f',0,0,0);w(0x28a9e8,'<3f',0,0,0)
 q(0x60,'<B',n%3!=0);w(0x2a66ec,'<i',n%10);w(0x20ad80,'<i',n%10+(-1 if n%4==0 else 1));w(0x20ad88,'<q',now-[0,79,80,81,199,200,201,500][n%8])
 w(0x2a61ac,'<h',rng.choice([-100,0,10,50,100,200]));w(0x2a61ae,'<h',rng.choice([-1,0,50,100,200,500,1000]));w(0x2a61b0,'<h',rng.choice([-1,0,25,50,100,101]))
 w(0x2c43e0,'<i',n%64);w(0x2c43e4,'<i',[0,1,2,63,64][n%5])
 for j in range(64):w(0x2c3fe0+j*16,'<q',now-j*10);w(0x2c3fe8+j*16,'<B',(j+n)%3!=0)
 w(0x287770,'<3f',0,0,0);w(0x287740,'<3f',0,1,0);w(0x287700,'<16f',0,0,1,0,1,0,0,0,0,1,0,0,0,0,0,1)
 q(0x2018,'<B',10 if n%17==0 else 0);q(0x201e,'<B',n%19==0);q(0x269c,'<2B',n%7!=0,n%11!=0);q(0x2250,'<f',rng.choice([0,.1,1,10,100,1000]))
 center=[1000,rng.choice([0,0,0,5,15,100]),0]
 offsets=[(0,0,45),(0,0,15),(0,0,-20),(0,-18,35),(0,-25,10),(0,-30,-10),(0,-32,-13),(0,18,35),(0,25,10),(0,30,-10),(0,32,-13),(0,-10,-20),(0,-12,-50),(0,-12,-75),(5,-12,-80),(0,10,-20),(0,12,-50),(0,12,-75),(5,12,-80)]
 for j,delta in enumerate(offsets):
  q(0x237c+j*20,'<3f',*[center[k]+delta[k] for k in range(3)]);q(0x24f9+j,'<B',n%13!=0 and (n%13==1 or (j+n)%5!=0))
 head=[center[0],center[1],center[2]+55];q(0x2688,'<3f',*head);count=[-1,0,2,3,5,8,12,20][n%8];q(0x2894,'<i',count)
 for j in range(20):
  angle=j*2*math.pi/max(count,3);point=[head[0],head[1]+math.cos(angle)*9,head[2]+math.sin(angle)*9]
  q(0x26a0+j*12,'<3f',*point);q(0x2790+j,'<B',(j+n)%2);q(0x27a4+j*12,'<3f',*point)
 if n>=128 and n%19==0:
  r=rng.choice([0x2a66dc,0x2a66e4,0x2c3f98,0x2a7594,0x2a7588,0x2a758c,0x2a7590]);w(r,'<I',rng.choice(special))
 return v
rows=[];failures=[];totals=[0]*8;started=time.monotonic()
for n in range(a.start,a.start+a.count):
 data=make(n);left=C.create_string_buffer(bytes(data));right=C.create_string_buffer(bytes(data));csr=[0x1f80,0x3f80,0x5f80,0x7f80,0x9fc0][n%5]
 counts();lc=probe(left,image,*scenes,function_array,csr);le=counts();rc=probe(right,None,*scenes,function_array,csr);re=counts()
 expected,actual=left.raw[:packet_size],right.raw[:packet_size]
 quaternion=not read(data,B+0x287682,'<B') and read(data,B+0x2a66dc,'<f')>.7 and read(data,B+0x2a66fc,'<f')==0
 geometry=read(data,B+0x2a655a,'<B') and read(data,B+0x2a61a6,'<h')!=0 and read(data,B+0x2a6fe8,'<Q')!=0
 body_executed=expected[offset(B+0x2c43f0):offset(B+0x2c43f0)+0x1840]!=data[offset(B+0x2c43f0):offset(B+0x2c43f0)+0x1840]
 # Existing3ED60 geometry/trig ABI verifies output words, not unused SIMD flags.
 full=not body_executed;mask=0xffffffff if full else 0xffffffc0
 ok=expected==actual and (lc&mask)==(rc&mask) and le==re;totals=[x+y for x,y in zip(totals,le)]
 rows.append({'id':n,'match':ok,'original_csr':lc,'recovered_csr':rc,'full_mxcsr':full,'body_executed':body_executed,'quaternion_scalar_abi':bool(quaternion),'geometry_scalar_abi':bool(geometry),'engine':le,'controller_already_used':read(expected,P+0x60,'<B'),'history_updated':read(expected,B+0x2c43e0,'<i')!=read(data,B+0x2c43e0,'<i') and body_executed,'history_reset':read(expected,B+0x2c43e4,'<i')==0 and read(data,B+0x2c43e4,'<i')!=0,'fire_active':read(expected,B+0x2a7645,'<B'),'fire_new':not read(data,B+0x2a7645,'<B') and bool(read(expected,B+0x2a7645,'<B'))})
 if not ok:
  differences=[{'address':hex(address),'original':expected[off:off+size].hex(),'recovered':actual[off:off+size].hex()} for address,size,off in fields if expected[off:off+size]!=actual[off:off+size]]
  failures.append({'id':n,'original_csr':lc,'recovered_csr':rc,'engine':[le,re],'fields':differences})
  for name,value in [('input',data),('original',expected),('recovered',actual)]:(a.output/('failed-'+name+'.bin')).write_bytes(value)
  break
device_error=error(device)
for scene in scenes:release_scene(scene)
release_device(device);k.VirtualFree(image,0,0x8000)
result={'status':'PASS' if not failures and device_error==0 and len(rows)==a.count else 'FAIL','cases':len(rows),'start':a.start,'mismatches':len(failures),'range':'[5ED57,5F2C7)','native_original_body_and_callees':True,'test_private_exit':'5F2C7','whole_application':False,'engine_totals':totals,'engine_device_error':device_error,'full_mxcsr_cases':sum(r['full_mxcsr'] for r in rows),'body_executed':sum(r['body_executed'] for r in rows),'history_updated':sum(r['history_updated'] for r in rows),'history_reset':sum(r['history_reset'] for r in rows),'fire_new':sum(r['fire_new'] for r in rows),'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'seconds':time.monotonic()-started,'source_identity':{name:hashlib.sha256((Path(__file__).parent/name).read_bytes()).hexdigest() for name in ['aim_trigger.hpp','aim_trigger.cpp','aim_trigger_probe.cpp','verify_aim_trigger.py']}}
for name,value in [('result.json',result),('rows.json',rows),('failures.json',failures),('schema.json',fields)]:(a.output/name).write_text(json.dumps(value,indent=2)+'\n',encoding='utf-8')
print(json.dumps(result),flush=True);print(json.dumps(failures),flush=True);raise SystemExit(0 if result['status']=='PASS' else 1)
