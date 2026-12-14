"""EB2 original delayed mesh commit vs source; unchanged real Embree on both sides."""
from pathlib import Path
import argparse,ctypes as C,hashlib,json,os,socket,struct,sys,time
assert socket.gethostname().upper()=='PC-20260922EB2'
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for n in ['image','probe','runtime','output']:p.add_argument('--'+n,type=Path,required=True)
a=p.parse_args();a.output.mkdir(exist_ok=False);raw=a.image.read_bytes()
assert hashlib.sha256(raw).hexdigest()=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
assert hashlib.sha256((a.runtime/'embree4.dll').read_bytes()).hexdigest()=='8cdeabd3b0f954f527f692a15bfc73ddb473883df790781a2306f8f1df8980a3'
dll_dir=os.add_dll_directory(str(a.runtime));probe=C.CDLL(str(a.probe));lib=C.CDLL(str(a.runtime/'embree4.dll'))
P=C.c_void_p;I=C.c_uint32;Q=C.c_uint64
B,H,S,T=0x140000000,0x7c000000000,0x7f000000000,0x7d000000000;MASK=(1<<64)-1
def h64(v):
 h=0xcbf29ce484222325
 for _ in range(8):h=((h^(v&255))*0x100000001b3)&MASK;v>>=8
 return h
def h32(v):
 h=0xcbf29ce484222325
 for _ in range(4):h=((h^(v&255))*0x100000001b3)&MASK;v>>=8
 return h
def hpair(k):return ((h64(k[1])<<16)^h64(k[0]))&MASK
class Seed:
 def __init__(self):self.b=bytearray(bytes([0xa5])*0x200000);self.used=0x4000;self.live={};self.nodes={}
 def put(self,p,f,*v):struct.pack_into(f,self.b,p-H,*v)
 def get(self,p,f='<Q'):return struct.unpack_from(f,self.b,p-H)[0]
 def alloc(self,n):
  off=(self.used+15)&~15;self.used=off+n;self.live[off]=n;return H+off
 def table(self,p,n):
  head=self.alloc(n);buckets=self.alloc(128);self.put(head,'<QQ',head,head);self.put(buckets,'<16Q',*[head]*16);self.put(p,'<fIQQQQQQQ',1.,0xa5a5a5a5,head,0,buckets,buckets+128,buckets+128,7,8)
 def node(self,table,key,n,pair=False,key32=False):
  if (table,key) in self.nodes:return self.nodes[table,key],False
  q=self.alloc(n);self.put(q+16,'<QQ' if pair else '<I' if key32 else '<Q',*(key if pair else (key,)))
  if n>32:self.b[q-H+32:q-H+n]=bytes(n-32)
  head=self.get(table+8);bucket=(hpair(key) if pair else h32(key) if key32 else h64(key))&self.get(table+48);buckets=self.get(table+24);first=self.get(buckets+bucket*16);last=self.get(buckets+bucket*16+8)
  before=first;prev=self.get(before+8);self.put(q,'<QQ',before,prev);self.put(prev,'<Q',q);self.put(before+8,'<Q',q);self.put(table+16,'<Q',self.get(table+16)+1)
  self.put(buckets+bucket*16,'<Q',q)
  if last==head:self.put(buckets+bucket*16+8,'<Q',q)
  self.nodes[table,key]=q;return q,True


types=[C.CFUNCTYPE(None,P,I)]+[C.CFUNCTYPE(None,P)]*5
names=['rtcDetachGeometry','rtcCommitScene','rtcReleaseGeometry','rtcReleaseScene']
slots=[0x287500,0x287528,0x287368,0x2874e8,0x10b338,0x10b330]
addresses=(P*6)();bind=probe.geometry_worker_cleanup_bind;bind.argtypes=[C.c_char_p,P];bind.restype=I
assert bind(str(a.runtime).encode(),addresses)==1
for i,name in enumerate(names):assert addresses[i]==C.cast(getattr(lib,name),P).value
real=[typ(addr) for typ,addr in zip(types,addresses)]
def function(name,args,result=None):f=getattr(lib,name);f.argtypes=args;f.restype=result;return f
new_device=function('rtcNewDevice',[C.c_char_p],P);error=function('rtcGetDeviceError',[P],I)
new_scene=function('rtcNewScene',[P],P);scene_flags=function('rtcSetSceneFlags',[P,I]);new_geometry=function('rtcNewGeometry',[P,I],P)
shared=function('rtcSetSharedGeometryBuffer',[P,I,I,I,P,Q,Q,Q]);commit_geometry=function('rtcCommitGeometry',[P]);attach=function('rtcAttachGeometry',[P,P],I)
instance_scene=function('rtcSetGeometryInstancedScene',[P,P]);release_device=function('rtcReleaseDevice',[P]);device=new_device(None);assert device
run=probe.geometry_worker_cleanup_probe;run.argtypes=[P,P,P,P,P,P,P];run.restype=None
query=probe.geometry_worker_cleanup_query;query.argtypes=[P,P,P,P];query.restype=None
A=C.CFUNCTYPE(P,P,Q);F=C.CFUNCTYPE(None,P,P)
class Memory(C.Structure):_fields_=[('user',P),('allocate',A),('release',F)]
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
for base,size in [(B,(len(raw)+4095)&~4095),(H,0x200000),(S,0x100000),(T,4096)]:u.mem_map(base,size)
u.mem_write(B,raw)
def reg(n,v=None):
 r=getattr(X,'UC_X86_REG_'+n.upper())
 if v is None:return u.reg_read(r)
 u.reg_write(r,v&MASK)
def get(p,f='<Q'):return struct.unpack(f,u.mem_read(p,struct.calcsize(f)))[0]
def put(p,f,*v):u.mem_write(p,struct.pack(f,*v))
def ret(v=0):sp=reg('rsp');reg('rip',get(sp));reg('rsp',sp+8);reg('rax',v or 0)
def table(s,p,n,count):
 head=s.alloc(n);size=count*16;raw=s.alloc(size+(39 if size>=4096 else 0));buckets=((raw+39)&~31) if size>=4096 else raw
 if size>=4096:s.put(buckets-8,'<Q',raw)
 s.put(head,'<QQ',head,head);s.put(buckets,'<'+'Q'*(count*2),*[head]*(count*2));s.put(p,'<fIQQQQQQQ',.75,0xa5a5a5a5,head,0,buckets,buckets+size,buckets+size,count-1,count)
def make(mask,count,buckets):
 s=Seed();groups=[]
 for i,size in enumerate([40,144,480,312,32,56]):
  table(s,H+i*64,size,buckets);group=[]
  for j in range(count if mask&(1<<i) else 0):
   pair=i in [1,5];key=(0x700000+j*4096,0x500000+j*4096) if pair else 0x900000+j*4096
   q,_=s.node(H+i*64,key,size,pair=pair,key32=i==0);group.append(q)
   if i in [2,3]:
    offset=216 if i==2 else 232;s.table(q+offset,24)
    for k in range(j%3+1):s.node(q+offset,0x500000+k*4096,24)
  groups.append(group)
 payloads=[]
 for j in range(max(len(groups[3]),1)):
  data=s.alloc(80);s.put(data,'<12f',0,0,0,2,0,0,0,2,0,2,2,0);s.put(data+52,'<6I',0,1,2,2,1,3);payloads.append(data)
  if groups[3]:s.put(groups[3][j]+32,'<QI',data,4)
 return s,{'groups':groups,'payloads':payloads}
class Calls:
 def __init__(self,seed,info,native):
  self.native=native;self.info=info;self.storage=C.create_string_buffer(0x200040);self.base=(C.addressof(self.storage)+31)&~31;C.memmove(self.base,bytes(seed.b),len(seed.b));self.used=seed.used;self.live=dict(seed.live);self.events=[];self.handles={device:13};self.scenes=[];self.geometries=[];self.released=set();self.errors=[];self.lock=Q(0);self.handles[C.addressof(self.lock)]=14
  if native:
   for off in range(0,seed.used-7,8):
    v=Q.from_address(self.base+off)
    if H<=v.value<=H+seed.used:v.value=self.base+v.value-H
  self.callbacks=[typ(self.wrapper(i)) for i,typ in enumerate(types)];self.api=(P*6)(*[C.cast(f,P).value for f in self.callbacks]);self.alloc_cb=A(self.allocate);self.free_cb=F(self.release);self.memory=Memory(None,self.alloc_cb,self.free_cb)
  def scene():
   v=new_scene(device);self.scenes.append(v);self.handles[v]=0x71000000000+len(self.scenes);scene_flags(v,2);return v
  def geometry(kind):
   v=new_geometry(device,kind);self.geometries.append(v);self.handles[v]=0x72000000000+len(self.geometries);return v
  self.main=scene();meshes=[]
  for j,payload in enumerate(info['payloads']):
   sc=scene();g=geometry(0);shared(g,1,0,0x9003,self.base+payload-H,0,12,4);shared(g,0,0,0x5003,self.base+payload-H+52,0,12,2);commit_geometry(g);ident=attach(sc,g);real[1](sc);meshes.append(sc)
   if info['groups'][3]:self.write(info['groups'][3][j]+48,'<QQI',sc,g,ident)
  for j,node in enumerate(info['groups'][1]):
   g=geometry(121);instance_scene(g,meshes[j%len(meshes)]);commit_geometry(g);ident=attach(self.main,g);self.write(node+112,'<QI',g,ident)
  real[1](self.main);assert error(device)==0
 def write(self,p,f,*values):C.memmove(self.base+p-H,struct.pack(f,*values),struct.calcsize(f))
 def normalize(self,data):
  data=bytearray(data)
  for off in range(0,len(data)-7,8):
   v=struct.unpack_from('<Q',data,off)[0]
   if self.base<=v<self.base+0x200000:v=H+v-self.base
   struct.pack_into('<Q',data,off,self.handles.get(v,v))
  return bytes(data)
 def wrapper(self,i):return lambda *args:self.call(i,args)
 def call(self,i,args):
  args=list(args)
  if i>=4 and not self.native:args[0]=C.addressof(self.lock)
  self.events.append([i,*[self.handles.get(v,v) for v in args]]);real[i](*args)
  if i in [2,3]:self.released.add(args[0])
  err=error(device)
  if err:self.errors.append([i,err])
 def allocate(self,user,n):
  off=(self.used+15)&~15;self.used=off+n;assert self.used<0x200000;self.live[off]=n;self.events.append([6,off,n]);return (self.base if self.native else H)+off
 def release(self,user,address):
  off=address-(self.base if self.native else H);n=self.live.pop(off);self.events.append([7,off,n])
 def hit(self,expected):
  words=(I*24)();query(self.main,(C.c_float*3)(.25,.4,10),(C.c_float*3)(.25,.4,-10),words);assert (words[18]!=0xffffffff)==expected,list(words);return list(words)
 def snapshot(self,read):
  out=bytearray(self.normalize(read(H,384)))
  for off,n in sorted(self.live.items()):out+=struct.pack('<QQ',off,n)+self.normalize(read(H+off,n))
  return bytes(out)
 def close(self):
  for g in reversed(self.geometries):
   if g not in self.released:real[2](g)
  for s in self.scenes:
   if s not in self.released:real[3](s)
state={}
def hook(emu,pc,size,user):
 if pc==B+0x1000:state['done']=True;emu.emu_stop();return
 calls=state['calls']
 if T<=pc<T+96:
  i=(pc-T)//16;args=[reg('rcx')]
  if i==0:args.append(reg('rdx')&0xffffffff)
  calls.call(i,args);ret();return
 r=pc-B
 if r==0xf514c:ret(calls.allocate(None,reg('rcx')));return
 if r in [0xf5188,0x1027d0,0xf4f40,0xb4dd4]:calls.release(None,reg('rcx'));ret();return
 if r==0x109620:
  if reg('r8'):u.mem_write(reg('rcx'),bytes([reg('rdx')&255])*reg('r8'))
  ret(reg('rcx'));return
 if r==0x108f80:
  if reg('r8'):u.mem_write(reg('rcx'),bytes(u.mem_read(reg('rdx'),reg('r8'))))
  ret(reg('rcx'));return
 assert B<=pc<B+len(raw),hex(pc)
u.hook_add(U.UC_HOOK_BLOCK,hook)
u.hook_add(U.UC_HOOK_CODE,hook,begin=B+0x1000,end=B+0x1000)
def original(calls,dynamic):
 state.clear();state.update(calls=calls,done=False);u.mem_write(H,C.string_at(calls.base,0x200000));u.mem_write(S,bytes(0x100000));sp=S+0x70000
 locations=[0x2a4be0,0x2a4ce0,0x2a4ae0,0x2a4ca0] if dynamic else [0x2a4b60,0x2a4c20,0x2a4b20,0x2a4aa0]
 for i,loc in enumerate(locations):u.mem_write(B+loc,C.string_at(calls.base+i*64,64))
 put(B+(0x2a4980 if dynamic else 0x2a4978),'<Q',calls.main);put(B+(0x2a4990 if dynamic else 0x2a4988),'<Q',0);put(H+400,'<QQ',H+256,H+320)
 for i,slot in enumerate(slots):put(B+slot,'<Q',T+i*16)
 for n in ['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:reg(n,0)
 reg('rsp',sp);put(sp,'<Q',B+0x1000);reg('rcx',H+400);reg('mxcsr',0x1f80);reg('eflags',0x202)
 u.emu_start(B+(0x24c50 if dynamic else 0x24fb0),0,count=20000000);assert state['done'],hex(reg('rip'))
 for i,loc in enumerate(locations):u.mem_write(H+i*64,bytes(u.mem_read(B+loc,64)))
 return calls.snapshot(lambda p,n:bytes(u.mem_read(p,n)))
cases=[(d,m,n,b) for d in [0,1] for m in range(64) for n in [1,3] for b in [8,512]]
rows=[];failures=[];start=time.monotonic()
for dynamic,mask,count,buckets in cases:
 seed,info=make(mask,count,buckets);reference=Calls(seed,info,False);reference.hit(bool(mask&2));expected=original(reference,dynamic);expected_hit=reference.hit(False)
 recovered=Calls(seed,info,True);recovered.hit(bool(mask&2));run(recovered.base,recovered.base+256,recovered.main,C.byref(recovered.lock),C.byref(recovered.memory),C.byref(recovered.memory),recovered.api)
 observed=recovered.snapshot(lambda p,n:C.string_at(recovered.base+p-H,n));observed_hit=recovered.hit(False)
 ok=expected==observed and reference.events==recovered.events and reference.live==recovered.live and expected_hit==observed_hit and not reference.errors and not recovered.errors and reference.lock.value==recovered.lock.value==0
 row={'dynamic':dynamic,'table_mask':mask,'count':count,'buckets':buckets,'match':ok,'events':len(reference.events)};rows.append(row)
 if not ok:
  failures.append({**row,'reference_events':reference.events,'source_events':recovered.events,'reference_errors':reference.errors,'source_errors':recovered.errors,'diffs':[i for i in range(min(len(expected),len(observed))) if expected[i]!=observed[i]][:32],'sizes':[len(expected),len(observed)]});(a.output/'expected.bin').write_bytes(expected);(a.output/'observed.bin').write_bytes(observed)
 reference.close();recovered.close()
 if not ok:break
 if len(rows)%128==0:print(json.dumps({'cases':len(rows),'mismatches':0}),flush=True)
assert error(device)==0;release_device(device)
result={'status':'FAIL' if failures else 'PASS','cases':len(rows),'planned':len(cases),'mismatches':len(failures),'events':sum(r['events']*2 for r in rows),'consumer_rays':len(rows)*4,'seconds':time.monotonic()-start,'scope':'full native24C50/24FB0 and original helpers; real unchanged Embree/Windows SRW locks; before populated+after empty scene rays;all64 table-presence masks,sparse+dense+large buckets,nested references,interleaved API+allocator release order and full live heap;not complete worker/application'}
for name,value in [('result',result),('rows',rows),('failures',failures)]: (a.output/(name+'.json')).write_text(json.dumps(value,indent=2))
print(json.dumps(result));raise SystemExit(bool(failures))
