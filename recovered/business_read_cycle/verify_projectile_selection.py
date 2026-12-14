"""Composed EB2 original [59A43,59C76), actual CPU projection and occlusion."""
from pathlib import Path
import argparse,ctypes as C,hashlib,json,random,socket,struct,sys,time
if socket.gethostname().upper()!='PC-20260922EB2':raise SystemExit('Verified EB2 only')
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for name in ['image','probe','reference','embree','output']:p.add_argument('--'+name,type=Path,required=True)
p.add_argument('--count',type=int,default=2048)
a=p.parse_args();a.output.mkdir(exist_ok=False);raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
B,P,S,T=0x140000000,0x7e000000000,0x7f000000000,0x7d000000000
lib=C.CDLL(str(a.probe));schema=lib.projectile_selection_schema;schema.argtypes=[C.c_void_p];schema.restype=C.c_uint32
probe=lib.projectile_selection_probe;probe.argtypes=[C.c_void_p]*4;probe.restype=None
ref=C.CDLL(str(a.reference));projection=ref.native_projectile_selection_projection
projection.argtypes=[C.c_void_p,C.c_uint32,C.c_void_p,C.c_void_p];projection.restype=C.c_uint32
occlusion=ref.native_projectile_selection_occlusion;occlusion.argtypes=[C.c_void_p]*3;occlusion.restype=C.c_uint64
triples=(C.c_uint64*512)();number=schema(triples);fields=[tuple(triples[i*3:i*3+3]) for i in range(number)];packet_size=max(size+off for _,size,off in fields)
def offset(address):
 for begin,size,off in fields:
  if begin<=address<begin+size:return off+address-begin
 raise KeyError(hex(address))
def write(packet,address,fmt,*values):struct.pack_into(fmt,packet,offset(address),*values)
def fill(packet,address,value):i=offset(address);packet[i:i+len(value)]=value
k=C.WinDLL('kernel32',use_last_error=True);nt=C.WinDLL('ntdll')
k.VirtualAlloc.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32,C.c_uint32];k.VirtualAlloc.restype=C.c_void_p
k.VirtualProtect.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32,C.POINTER(C.c_uint32)];k.VirtualProtect.restype=C.c_int
k.VirtualFree.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32];k.VirtualFree.restype=C.c_int
image=k.VirtualAlloc(None,len(raw),0x3000,4);assert image;C.memmove(image,raw,len(raw));old=C.c_uint32();assert k.VirtualProtect(image,len(raw),2,C.byref(old))
for begin,length,permission in [(0x2000,0x3000,0x20),(0x7000,0x2000,0x20),(0x1f000,0x2000,0x20),(0x23000,0x1000,0x20),(0x25000,0x1000,0x20),(0x29000,0x1000,0x20),(0x30000,0x2000,0x20),(0x10b000,0x1000,4),(0x287000,0x1000,4),(0x2a4000,0x1000,4),(0x2e8000,0x1000,4)]:assert k.VirtualProtect(image+begin,length,permission,C.byref(old))
def ptr(f):return C.cast(f,C.c_void_p).value
def setptr(r,v):C.memmove(image+r,struct.pack('<Q',v),8)
setptr(0x10b350,ptr(nt.RtlAcquireSRWLockShared));setptr(0x10b348,ptr(nt.RtlReleaseSRWLockShared));setptr(0x2a4988,0);setptr(0x2a4990,0)
assert hashlib.sha256(a.embree.read_bytes()).hexdigest()=='8cdeabd3b0f954f527f692a15bfc73ddb473883df790781a2306f8f1df8980a3'
e=C.CDLL(str(a.embree))
def api(name,args,result):
 f=getattr(e,name);f.argtypes=args;f.restype=result;return f
new_device=api('rtcNewDevice',[C.c_char_p],C.c_void_p);release_device=api('rtcReleaseDevice',[C.c_void_p],None)
new_scene=api('rtcNewScene',[C.c_void_p],C.c_void_p);commit_scene=api('rtcCommitScene',[C.c_void_p],None);release_scene=api('rtcReleaseScene',[C.c_void_p],None)
new_geometry=api('rtcNewGeometry',[C.c_void_p,C.c_uint32],C.c_void_p);buffer=api('rtcSetNewGeometryBuffer',[C.c_void_p,C.c_uint32,C.c_uint32,C.c_uint32,C.c_size_t,C.c_size_t],C.c_void_p)
commit_geometry=api('rtcCommitGeometry',[C.c_void_p],None);attach=api('rtcAttachGeometryByID',[C.c_void_p,C.c_void_p,C.c_uint32],None);release_geometry=api('rtcReleaseGeometry',[C.c_void_p],None)
error=api('rtcGetDeviceError',[C.c_void_p],C.c_uint32);functions=[api('rtcOccluded'+str(n),[C.c_void_p]*(3 if n==1 else 4),None) for n in [1,4,8,16]]
device=new_device(b'threads=1');assert device;scenes=[]
for i in range(2):
 scene=new_scene(device);tri=new_geometry(device,0);vertices=buffer(tri,1,0,0x9003,12,3);indices=buffer(tri,0,0,0x5003,12,1)
 x=-300+i*600;z=400+i*300;C.memmove(vertices,struct.pack('<9f',x-300,-500,z,x+300,-500,z,x,500,z),36);C.memmove(indices,struct.pack('<3I',0,1,2),12)
 commit_geometry(tri);attach(scene,tri,13+i);release_geometry(tri);commit_scene(scene);assert error(device)==0;scenes.append(scene)
setptr(0x2a4978,scenes[0]);setptr(0x2a4980,scenes[1])
for r,f in zip([0x2875e8,0x2875f0,0x2875f8,0x287600],functions):setptr(r,ptr(f))
function_array=(C.c_void_p*4)(*[ptr(f) for f in functions])
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
for address,size in [(B,(len(raw)+4095)&~4095),(P,0x4000),(S,0x100000),(T,4096)]:u.mem_map(address,size)
u.mem_write(B,raw)
def reg(name,value=None):
 rid=getattr(X,'UC_X86_REG_'+name.upper())
 if value is None:return u.reg_read(rid)
 u.reg_write(rid,value&((1<<128)-1))
def get(address,fmt):return struct.unpack(fmt,u.mem_read(address,struct.calcsize(fmt)))[0]
def put(address,fmt,*values):u.mem_write(address,struct.pack(fmt,*values))
def ret(value=0):sp=reg('rsp');reg('rip',get(sp,'<Q'));reg('rsp',sp+8);reg('rax',value)
def fb(v):return struct.unpack('<I',struct.pack('<f',v))[0]
state={};visited=set();vectors=[C.create_string_buffer(16) for _ in range(3)]
def hook(emu,pc,size,user):
 r=pc-B
 if r==0x59c76:
  state['route']=r;put(P+0x3000,'<Q',get(reg('rbp')+0x10,'<Q'));put(P+0x3008,'<I',get(reg('rbp')+0x1e0,'<I'));emu.emu_stop();return
 if r in [0x7e84,0x42b8,0x291c4]:state['calls'][hex(r)]=state['calls'].get(hex(r),0)+1
 if r in [0x7e84,0x42b8]:
  C.memmove(vectors[0],bytes(u.mem_read(reg('rcx'),12)),12)
  if r==0x7e84:
   out=reg('rdx');C.memmove(vectors[1],bytes(u.mem_read(out,8)),8);value=projection(image,0,vectors[0],vectors[1]);u.mem_write(out,vectors[1].raw[:8]);ret(value)
  else:reg('xmm0',projection(image,1,vectors[0],vectors[1]));ret()
  return
 if r==0x291c4:
  assert reg('r8')&255==1
  for i,name in enumerate(['rcx','rdx']):C.memmove(vectors[i],bytes(u.mem_read(reg(name),12)),12)
  value=occlusion(image,vectors[0],vectors[1]);state['occluded']+=bool(value);ret(value);return
 if 0x59a43<=r<0x59c76:visited.add(r);return
 state['unknown']=hex(pc);emu.emu_stop()
def fault(emu,access,address,size,value,user):state['fault']={'pc':hex(reg('rip')),'address':hex(address),'access':access};return False
u.hook_add(U.UC_HOOK_BLOCK,hook);u.hook_add(U.UC_HOOK_MEM_INVALID,fault);u.hook_add(U.UC_HOOK_CODE,hook,begin=B+0x59c76,end=B+0x59c76)
def make(n):
 rng=random.Random(0x59a43000+n);v=bytearray(rng.randbytes(packet_size))
 def w(r,fmt,*values):write(v,B+r,fmt,*values)
 def q(r,fmt,*values):write(v,P+r,fmt,*values)
 w(0x2a60f8,'<B',n%11!=0);w(0x2a64f8,'<B',n%13==0);w(0x2a66c0,'<B',n%17!=0);w(0x2a6559,'<B',n%19!=0)
 w(0x2a6e68,'<i',[-1,0,1,16,16,16,16,16][n%8]);w(0x2a6e98,'<Q',P+0x2000)
 ix,iy=rng.choice([0,1000,100000,-100000]),rng.choice([0,2000,100000,-100000]);w(0x2a64b0,'<ii',ix,iy)
 w(0x2876e0,'<3f',0,0,0);w(0x2876ec,'<f',800);w(0x2876fc,'<f',600);w(0x287700,'<16f',1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1)
 w(0x2e8e68,'<14f',1600,1200,800,600,1,1,12,16,24,32,13,18,26,36);w(0x2876a0,'<ff',800,600)
 w(0x2a7aa8,'<3f',0,0,0);w(0x2a7b50,'<f',rng.choice([0,10,50,100,500,1000]));w(0x287770,'<3f',0,0,0)
 w(0x2a49c0,'<BBB',n%5!=0,n%7!=0,n%9!=0);w(0x2a49e0,'<3f',rng.uniform(-100,100),rng.uniform(-100,100),rng.uniform(-100,100))
 for i in range(16):
  q(0x2000+i*8,'<Q',P+i*0x160);q(i*0x160+0x14,'<B',37 if (n+i)%5 else 33);q(i*0x160+0x19,'<B',(n+i)%7!=0);q(i*0x160+0x1b,'<B',(n+i)%9!=0)
  q(i*0x160+0x28,'<3f',ix+rng.uniform(-1200,1200),iy+rng.uniform(-1200,1200),rng.choice([-100,10,500,2000,5000,7999,8000,8100]))
 if n>=512:
  w(0x2876e0,'<3f',rng.uniform(-500,500),rng.uniform(-500,500),rng.uniform(-1000,1000));w(0x2a7aa8,'<3f',rng.uniform(-1500,1500),rng.uniform(-1500,1500),rng.uniform(-1000,1000))
  w(0x2876a0,'<ff',rng.uniform(400,1200),rng.uniform(300,900));w(0x287770,'<3f',rng.uniform(-300,300),rng.uniform(-300,300),rng.uniform(-50,1000))
  if n%3==0:w(0x287700,'<16f',0,1,0,0,1,0,0,0,0,0,1,0,10,-20,30,1)
 if n%23==0:w(0x2a7b50,'<I',[0,0x80000000,0x7fc12345,0x7f800000,0xff800000][n//23%5])
 return v
rows=[];failures=[];calls={};chosen=0;hits=0;started=time.monotonic()
for n in range(a.count):
 data=make(n);state.clear();state.update(calls={},occluded=0)
 for address,size,off in fields:
  u.mem_write(address,bytes(data[off:off+size]))
  if address-B in [0x2876e0,0x2876ec,0x2876fc,0x287700,0x2e8e68,0x2a49c0,0x2a49c1,0x2a49c2,0x2a49e0]:C.memmove(image+address-B,bytes(data[off:off+size]),size)
 for name in ['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:reg(name,0)
 for i in range(16):reg('xmm'+str(i),0)
 reg('rsp',S+0x80008);reg('rbp',S+0x60000);reg('r12',1);reg('xmm13',0x7f7fffff);reg('xmm11',fb(1));reg('eflags',0x202);reg('mxcsr',0x1f80);put(reg('rsp'),'<Q',T)
 put(reg('rbp')-0x80,'<f',100);put(reg('rbp')+0x66a8,'<f',12)
 problem=None
 try:u.emu_start(B+0x59a43,T,count=100000)
 except U.UcError as exc:problem=str(exc)
 expected=bytearray(data)
 for address,size,off in fields:expected[off:off+size]=u.mem_read(address,size)
 recovered=C.create_string_buffer(bytes(data));probe(recovered,*scenes,function_array);actual=recovered.raw[:packet_size]
 match=expected==actual and not problem and state.get('route')==0x59c76
 selected=get(P+0x3000,'<Q');chosen+=bool(selected);hits+=state['occluded'];rows.append({'id':n,'match':match,'selected':hex(selected),'occluded':state['occluded'],'calls':dict(state['calls'])})
 for key,value in state['calls'].items():calls[key]=calls.get(key,0)+value
 if not match:
  diffs=[]
  for address,size,off in fields:
   left,right=expected[off:off+size],actual[off:off+size]
   if left!=right:diffs.append({'address':hex(address),'original':left.hex(),'recovered':right.hex()})
  failures.append({'id':n,'state':dict(state),'error':problem,'fields':diffs})
  for name,value in [('input',data),('original',expected),('recovered',actual)]:(a.output/('failed-'+name+'.bin')).write_bytes(value)
  break
 if len(rows)%256==0:print(json.dumps({'cases':len(rows),'selected':chosen,'occluded':hits}),flush=True)
device_error=error(device)
for scene in scenes:release_scene(scene)
release_device(device);k.VirtualFree(image,0,0x8000)
result={'status':'PASS' if not failures and len(rows)==a.count and device_error==0 and hits and chosen else 'FAIL','cases':len(rows),'planned':a.count,'mismatches':len(failures),'calls':calls,'selected':chosen,'occluded':hits,'embree_device_error':device_error,'seconds':time.monotonic()-started,'image_sha256':digest,'whole_application':False,'source_identity':{name:hashlib.sha256((Path(__file__).parent/name).read_bytes()).hexdigest() for name in ['projectile_selection.hpp','projectile_selection.cpp','projectile_selection_probe.cpp','native_projectile_selection_reference.cpp','verify_projectile_selection.py']},'visited_blocks':sorted(map(hex,visited))}
for name,value in [('verification-projectile-selection.json',result),('rows.json',rows),('failures.json',failures),('schema.json',fields)]:(a.output/name).write_text(json.dumps(value,indent=2)+'\n',encoding='utf-8')
print(json.dumps({k:v for k,v in result.items() if k!='visited_blocks'}),flush=True);raise SystemExit(0 if result['status']=='PASS' else 1)
