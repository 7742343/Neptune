"""Six original helper entries, EB2 CPU with original real Embree boundaries."""
from pathlib import Path
import argparse,ctypes as C,hashlib,json,random,socket,struct,time
if socket.gethostname().upper()!='PC-20260922EB2':raise SystemExit('Verified EB2 only')
p=argparse.ArgumentParser()
for key in ['image','probe','reference','embree','output']:p.add_argument('--'+key,type=Path,required=True)
p.add_argument('--count',type=int,default=4096);p.add_argument('--start',type=int,default=0)
a=p.parse_args();a.output.mkdir(exist_ok=False);raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
assert hashlib.sha256(a.embree.read_bytes()).hexdigest()=='8cdeabd3b0f954f527f692a15bfc73ddb473883df790781a2306f8f1df8980a3'
lib=C.CDLL(str(a.probe));probe=lib.aim_support_probe;probe.argtypes=[C.c_uint,C.c_void_p,C.c_void_p,C.c_void_p,C.c_void_p,C.c_void_p,C.c_void_p,C.c_uint,C.c_uint];probe.restype=None
schema=lib.aim_support_schema;schema.argtypes=[C.c_void_p];schema.restype=C.c_uint;values=(C.c_uint32*64)();number=schema(values)
names=['input_size','output_size','from','to','quaternion','first','second','lower','upper','count','color','callback','camera','projection','derived','metrics','geometry_origin','gates','samples','yaw','value','point','result','candidate_count','candidates','size','csr','draw'];assert number==len(names);s=dict(zip(names,values))
k=C.WinDLL('kernel32',use_last_error=True);nt=C.WinDLL('ntdll')
k.VirtualAlloc.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32,C.c_uint32];k.VirtualAlloc.restype=C.c_void_p
k.VirtualProtect.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32,C.POINTER(C.c_uint32)];k.VirtualProtect.restype=C.c_int
k.VirtualFree.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32];k.VirtualFree.restype=C.c_int
image=k.VirtualAlloc(0x140000000,len(raw),0x3000,4);assert image==0x140000000;C.memmove(image,raw,len(raw));old=C.c_uint32();assert k.VirtualProtect(image+0x1000,0x10a000,0x20,C.byref(old))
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
 vertices=buffer(tri,1,0,0x9003,12,3);indices=buffer(tri,0,0,0x5003,12,1);assert vertices and indices
 x=-6+i*12;z=2+i*3
 C.memmove(vertices,struct.pack('<9f',x-8,-8,z,x+8,-8,z,x,8,z),36);C.memmove(indices,struct.pack('<3I',0,1,2),12)
 commit_geometry(tri);attach(scene,tri,13+i);release_geometry(tri);commit_scene(scene);assert error(device)==0;scenes.append(scene)
setptr(0x2a4978,scenes[0]);setptr(0x2a4980,scenes[1])
reference=C.CDLL(str(a.reference));function_array=(C.c_void_p*4)(*[ptr(f) for f in functions])
bind=reference.actor_visibility_engine_bind;bind.argtypes=[C.c_void_p];bind.restype=None;bind(function_array)
stats=reference.actor_visibility_engine_stats;stats.argtypes=[C.c_void_p];stats.restype=None
for r,v in zip([0x2875e8,0x2875f0,0x2875f8,0x287600],function_array):setptr(r,v)
def counts():
 out=(C.c_uint64*8)();stats(out);return list(out)
special=[0,0x80000000,1,0x80000001,0x007fffff,0x807fffff,0x00800000,0x80800000,0x7f7fffff,0xff7fffff,0x7f800000,0xff800000,0x7fc12345,0xffc54321,0x7f812345,0xff812345]
def make(mode,n):
 rng=random.Random(0x38dd8000+mode*100000+n);v=bytearray(rng.randbytes(s['input_size']))
 def w(name,off,fmt,*args):struct.pack_into(fmt,v,s[name]+off,*args)
 for name in ['from','to','camera','geometry_origin']:w(name,0,'<3f',*[rng.uniform(-20,20) for _ in range(3)])
 w('quaternion',0,'<4f',*[rng.uniform(-2,2) for _ in range(4)])
 if n%4==0:w('quaternion',0,'<4f',0,0,0,1)
 if n%4==1:w('quaternion',0,'<4f',.5,.5,.5,.5)
 if n%11==0:v[s['to']:s['to']+12]=v[s['from']:s['from']+12]
 if n%11==1:v[s['to']:s['to']+8]=v[s['from']:s['from']+8]
 if mode==1:
  w('first',0,'<f',rng.choice([0,-100,.0001,10,100,1000]));w('second',0,'<f',rng.choice([0,-10,.001,1,10,100]))
 else:w('first',0,'<f',rng.choice([-100,-1,0,.0001,1,2,5,20,100,150,2000]));w('second',0,'<f',rng.uniform(-100,100))
 w('lower',0,'<f',rng.choice([-.1,0,.05,.5,1,5]));w('upper',0,'<f',rng.choice([-.1,0,.1,1,2,5]));w('count',0,'<i',[-2,0,1,2,3,5,10,16,31,32][n%10]);w('callback',0,'<I',n%5!=0)
 w('color',0,'<I',rng.getrandbits(32));w('gates',0,'<3B',1 if n%7 else 0,1 if n%11 else 0,1 if n%13 else 0)
 w('projection',0,'<18f',800,600,1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1)
 if n%3==1:w('projection',8,'<16f',0,1,0,0,1,0,0,0,0,0,1,0,1,-1,2,1)
 w('derived',28,'<3f',*[rng.uniform(-1,1) for _ in range(3)])
 if n%3==0:w('derived',28,'<3f',0,0,1)
 w('metrics',0,'<14f',1600,1200,800,600,1,1,10,12,15,20,11,13,16,21)
 base=[rng.uniform(-30,30),rng.uniform(-30,30),rng.uniform(100,200)]
 for j in range(32):w('samples',j*16,'<4f',base[0]+j*rng.choice([.01,1,2,10]),base[1]+j*.1,base[2]+j*.5,j*.05)
 if n%9==0:w('samples',n%32*16+12,'<f',-100)
 if n>=128 and n%13==0:
  name,off=rng.choice([('to',0),('to',4),('to',8),('from',4),('first',0),('second',0),('camera',0),('derived',32),('projection',0),('projection',16),('samples',n%32*16+12)])
  w(name,off,'<I',rng.choice(special))
 if n>=128 and n%19==0:w(rng.choice(['to','from','quaternion','first','second','camera']),0,'<I',rng.getrandbits(32))
 return v
rows=[];failures=[];totals=[0]*8;started=time.monotonic()
for mode in range(6):
 for n in range(a.start,a.start+a.count):
  data=make(mode,n);inp=C.create_string_buffer(bytes(data));initial=b'\xa5'*s['output_size'];left=C.create_string_buffer(initial);right=C.create_string_buffer(initial)
  csr=[0x1f80,0x3f80,0x5f80,0x7f80,0x9fc0][n%5];capacity=[0,23,24,48,8192,8192,8192,8192][n%8]
  counts();probe(mode,inp,left,image,*scenes,function_array,csr,capacity);lc=counts();probe(mode,inp,right,None,*scenes,function_array,csr,capacity);rc=counts()
  expected=bytearray(left.raw[:s['output_size']]);actual=bytearray(right.raw[:s['output_size']]);full=mode in [2,3,5]
  original_csr=struct.unpack_from('<I',expected,s['csr'])[0];recovered_csr=struct.unpack_from('<I',actual,s['csr'])[0]
  if not full:struct.pack_into('<I',expected,s['csr'],original_csr&~63);struct.pack_into('<I',actual,s['csr'],recovered_csr&~63)
  ok=expected==actual and lc==rc;totals=[x+y for x,y in zip(totals,lc)]
  rows.append({'mode':mode,'id':n,'match':ok,'result':struct.unpack_from('<I',expected,s['result'])[0],'candidates':struct.unpack_from('<I',expected,s['candidate_count'])[0],'draw_bytes':struct.unpack_from('<I',expected,s['size'])[0],'original_csr':original_csr,'recovered_csr':recovered_csr,'full_mxcsr':full,'engine':lc})
  if not ok:
   failures.append({'mode':mode,'id':n,'csr':[original_csr,recovered_csr],'engine':[lc,rc],'differences':[{'offset':hex(i),'original':expected[i:i+4].hex(),'recovered':actual[i:i+4].hex()} for i in range(0,len(expected),4) if expected[i:i+4]!=actual[i:i+4]][:64]})
   for name,value in [('input',data),('original',left.raw[:s['output_size']]),('recovered',right.raw[:s['output_size']])]:(a.output/('failed-'+name+'.bin')).write_bytes(value)
   break
 if failures:break
device_error=error(device)
for scene in scenes:release_scene(scene)
release_device(device);k.VirtualFree(image,0,0x8000)
result={'status':'PASS' if not failures and not device_error else 'FAIL','cases':len(rows),'mismatches':len(failures),'engine':totals,'device_error':device_error,'draw_bytes':sum(r['draw_bytes'] for r in rows),'candidate_calls':sum(r['candidates'] for r in rows),'full_mxcsr_cases':sum(r['full_mxcsr'] for r in rows),'native_unmodified_original':True,'real_original_embree':True,'whole_application':False,'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'start':a.start,'count':a.count,'seconds':time.monotonic()-started,'source_identity':{n:hashlib.sha256((Path(__file__).parent/n).read_bytes()).hexdigest() for n in ['aim_support.hpp','aim_support.cpp','aim_support_probe.cpp','verify_aim_support.py']}}
for name,value in [('schema.json',s),('result.json',result),('rows.json',rows),('failures.json',failures)]:(a.output/name).write_text(json.dumps(value,indent=2)+'\n',encoding='utf-8')
print(json.dumps(result),flush=True);print(json.dumps(failures),flush=True);raise SystemExit(result['status']!='PASS')
