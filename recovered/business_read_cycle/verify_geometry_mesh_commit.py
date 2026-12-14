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
  head=self.get(table+8);bucket=(hpair(key) if pair else h32(key) if key32 else h64(key))&7;buckets=self.get(table+24);first=self.get(buckets+bucket*16);last=self.get(buckets+bucket*16+8)
  before=first;prev=self.get(before+8);self.put(q,'<QQ',before,prev);self.put(prev,'<Q',q);self.put(before+8,'<Q',q);self.put(table+16,'<Q',self.get(table+16)+1)
  self.put(buckets+bucket*16,'<Q',q)
  if last==head:self.put(buckets+bucket*16+8,'<Q',q)
  self.nodes[table,key]=q;return q,True

types=[C.CFUNCTYPE(P,P),C.CFUNCTYPE(None,P,I),C.CFUNCTYPE(None,P,I),C.CFUNCTYPE(P,P,I),C.CFUNCTYPE(None,P,I),C.CFUNCTYPE(None,P,I),C.CFUNCTYPE(None,P,I,I,I,P,Q,Q,Q),C.CFUNCTYPE(None,P),C.CFUNCTYPE(I,P,P),C.CFUNCTYPE(None,P),C.CFUNCTYPE(None,P,I)]
names=['rtcNewScene','rtcSetSceneFlags','rtcSetSceneBuildQuality','rtcNewGeometry','rtcSetGeometryMask','rtcSetGeometryBuildQuality','rtcSetSharedGeometryBuffer','rtcCommitGeometry','rtcAttachGeometry','rtcCommitScene','rtcDetachGeometry']
slots=[0x2874d0,0x287548,0x287540,0x287358,0x2873a0,0x2873a8,0x2873c0,0x287370,0x2874f0,0x287528,0x287500]
addresses=(P*11)();bind=probe.geometry_mesh_commit_bind;bind.argtypes=[C.c_char_p,P];bind.restype=I
assert bind(str(a.runtime).encode(),addresses)==1
for i,n in enumerate(names):assert addresses[i]==C.cast(getattr(lib,n),P).value
real=[typ(address) for typ,address in zip(types,addresses)]
lib.rtcNewDevice.argtypes=[C.c_char_p];lib.rtcNewDevice.restype=P
lib.rtcGetDeviceError.argtypes=[P];lib.rtcGetDeviceError.restype=I
for name in ['rtcReleaseDevice','rtcReleaseScene','rtcReleaseGeometry']:getattr(lib,name).argtypes=[P];getattr(lib,name).restype=None
lib.rtcSetGeometryInstancedScene.argtypes=[P,P];lib.rtcSetGeometryInstancedScene.restype=None
lib.rtcSetGeometryTransform.argtypes=[P,I,I,P];lib.rtcSetGeometryTransform.restype=None
device=lib.rtcNewDevice(None);assert device
run=probe.geometry_mesh_commit_probe;run.argtypes=[P,P,P,P,Q,P,P,P];run.restype=None
query=probe.geometry_mesh_commit_query;query.argtypes=[P,P,P,P];query.restype=None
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

def make(kind,scenario,refs,capacity):
 s=Seed()
 for i,n in enumerate([312,480,144]):s.table(H+i*64,n)
 key=0x912300;mesh,_=s.node(H,key,312);s.table(mesh+232,24)
 s.put(mesh+24,'<I',4 if scenario==5 else kind);s.put(mesh+296,'<QI',90000,7)
 oldrows,oldcols=4,6 if scenario==2 else 4;rows,cols=(6,4) if scenario==2 else ((5,5) if scenario==1 else (oldrows,oldcols))
 oldcount=4 if kind==5 else oldrows*oldcols;count=(9 if scenario==1 else 4) if kind==5 else rows*cols
 def payload(count,rows,cols,height):
  data=s.alloc(count*16+64)
  if kind==5:
   vertices=[(0,0,height),(2,0,height),(0,2,height),(2,2,height)]+[(1,1,height)]*(count-4)
  else:vertices=[(float(row),height,float(col)) for row in range(rows) for col in range(cols)]
  for i,v in enumerate(vertices):s.put(data+i*12,'<3f',*v)
  tail=data+count*12+4;grid=tail+count*4
  if kind==5:s.put(tail,'<6I',0,1,2,2,1,3)
  else:s.put(grid,'<IIHH',0,cols,cols,rows)
  return data,tail,grid
 old,oldtail,oldgrid=payload(oldcount,oldrows,oldcols,-2.)
 new,newtail,newgrid=payload(count,rows,cols,3.)
 s.put(mesh+32,'<QI',old,oldcount)
 if kind==5:s.put(mesh+168,'<QIB',oldtail,6,0)
 else:s.put(mesh+208,'<QQI',oldtail,0 if scenario==6 else oldgrid,oldcount)
 update=s.alloc(200);s.b[update-H:update-H+200]=bytes(200)
 s.put(update,'<QI',key+(1 if scenario==4 else 0),kind);s.put(update+16,'<QQI',new,new,count)
 if kind==5:s.put(update+136,'<QIB',newtail,6,0)
 else:s.put(update+176,'<QIQ',newtail,count+(1 if scenario==3 else 0),0);s.put(update+192,'<Q',newgrid)
 s.put(H+192,'<QQQ',update,update+200,update+200)
 n=capacity*16
 if n:
  raw=s.alloc(n+(39 if n>=4096 else 0));begin=((raw+39)&~31) if n>=4096 else raw
  if n>=4096:s.put(begin-8,'<Q',raw)
  s.put(H+216,'<QQQ',begin,begin+n,begin+n)
 else:s.put(H+216,'<QQQ',0,0,0)
 instances=[]
 if refs:
  for k in [0x10000,0x20000,0x30000]:s.node(mesh+232,k,24)
  shape,_=s.node(H+64,0x10000,480);s.table(shape+216,24)
  for body in [0x40000,0x50000,0x60000]:
   s.node(shape+216,body,24)
   if body!=0x60000:node,_=s.node(H+128,(body,0x10000),144,pair=True);instances.append(node)
  shape,_=s.node(H+64,0x30000,480);s.table(shape+216,24)
 return s,{'mesh':mesh,'old':old,'oldtail':oldtail,'oldgrid':oldgrid,'oldcount':oldcount,'kind':kind,'scenario':scenario,'instances':instances}
class Calls:
 def __init__(self,seed,info,native):
  self.native=native;self.info=info;self.storage=C.create_string_buffer(0x200040);self.base=(C.addressof(self.storage)+31)&~31
  C.memmove(self.base,bytes(seed.b),len(seed.b));self.used=seed.used;self.live=dict(seed.live);self.events=[];self.memory_events=[];self.handles={device:13};self.scenes=[];self.geometries=[];self.errors=[]
  if native:
   for off in range(0,seed.used-7,8):
    v=C.c_uint64.from_address(self.base+off)
    if H<=v.value<=H+seed.used:v.value=self.base+v.value-H
  self.callbacks=[typ(self.wrapper(i)) for i,typ in enumerate(types)];self.table=(P*11)(*[C.cast(f,P).value for f in self.callbacks]);self.alloc_cb=A(self.allocate);self.free_cb=F(self.release);self.memory=Memory(None,self.alloc_cb,self.free_cb)
  mesh=info['mesh'];scene=real[0](device);self.scenes.append(scene);self.handles[scene]=0x71000000001
  real[1](scene,2);real[2](scene,2 if info['kind']==5 else 0)
  geom=real[3](device,0 if info['kind']==5 else 2);self.geometries.append(geom);self.handles[geom]=0x72000000001;real[4](geom,0xffffffff)
  if info['kind']==6:real[5](geom,3)
  real[6](geom,1,0,0x9003,self.base+info['old']-H,0,12,info['oldcount'])
  real[6](geom,0 if info['kind']==5 else 8,0,0x5003 if info['kind']==5 else 0xa001,self.base+info['oldtail' if info['kind']==5 else 'oldgrid']-H,0,12,2 if info['kind']==5 else 1)
  real[7](geom);ident=real[8](scene,geom);real[9](scene)
  self.write(mesh+48,'<QQI',scene,geom,ident)
  for node in info['instances']:
   inst=real[3](device,121);lib.rtcSetGeometryInstancedScene(inst,scene);real[7](inst);self.geometries.append(inst);self.handles[inst]=0x72000000000+len(self.geometries);self.write(node+112,'<Q',inst)
  assert lib.rtcGetDeviceError(device)==0
 def write(self,p,f,*values):C.memmove(self.base+p-H,struct.pack(f,*values),struct.calcsize(f))
 def normalize(self,data):
  data=bytearray(data)
  for off in range(0,len(data)-7,8):
   v=struct.unpack_from('<Q',data,off)[0]
   if self.base<=v<self.base+0x200000:v=H+v-self.base
   v=self.handles.get(v,v);struct.pack_into('<Q',data,off,v)
  return bytes(data)
 def wrapper(self,i):return lambda *args:self.call(i,args)
 def call(self,i,args):
  args=list(args);values=[]
  for v in args:
   if v is None:v=0
   if self.base<=v<self.base+0x200000:v=H+v-self.base
   values.append(self.handles.get(v,v))
  if i==6 and not self.native:args[4]=self.base+args[4]-H
  value=real[i](*args)
  if i==3:self.geometries.append(value);self.handles[value]=0x72000000000+len(self.geometries)
  self.events.append([i,*values]);err=lib.rtcGetDeviceError(device)
  if err:self.errors.append([i,err])
  return value
 def allocate(self,user,n):
  off=(self.used+15)&~15;self.used=off+n;assert self.used<0x200000;self.live[off]=n;self.memory_events.append([1,off,n]);return (self.base if self.native else H)+off
 def release(self,user,address):
  off=address-(self.base if self.native else H);n=self.live.pop(off);self.memory_events.append([2,off,n])
 def hits(self):
  out=[];kind=self.info['kind'];changed=self.info['scenario'] not in [4,5]
  height=3. if changed else -2.
  for hit in [True,False]:
   x=.25 if hit else 50.
   start=[x,.4,10.] if kind==5 else [x,10.,.4];end=[x,.4,-10.] if kind==5 else [x,-10.,.4]
   words=(I*24)();query(self.scenes[0],(C.c_float*3)(*start),(C.c_float*3)(*end),words);out.append(list(words))
   assert (words[18]!=0xffffffff)==hit,(kind,self.info['scenario'],list(words))
   if hit:distance=struct.unpack('<f',struct.pack('<I',words[8]))[0];assert abs(distance-(10-height)/20)<1e-5,(distance,height)
  return out
 def close(self):
  for geom in reversed(self.geometries):lib.rtcReleaseGeometry(geom)
  for scene in self.scenes:lib.rtcReleaseScene(scene)
state={}
def hook(emu,pc,size,user):
 if pc in [B+0x2ceb7,B+0x309bf]:state['done']=True;emu.emu_stop();return
 calls=state['calls']
 if T<=pc<T+176:
  i=(pc-T)//16;args=[reg(n) for n in ['rcx','rdx','r8','r9']];n=len(types[i]._argtypes_)
  if n>4:args += [get(reg('rsp')+40+j*8) for j in range(n-4)]
  args=args[:n]
  for j,typ in enumerate(types[i]._argtypes_):
   if typ==I:args[j]&=0xffffffff
  ret(calls.call(i,args));return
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
for stop in [0x2ceb7,0x309bf]:u.hook_add(U.UC_HOOK_CODE,hook,begin=B+stop,end=B+stop)
def original(calls,dynamic):
 state.clear();state.update(calls=calls,done=False);u.mem_write(H,C.string_at(calls.base,0x200000));u.mem_write(S,bytes(0x100000));sp=S+0x70000;bp=sp+0x100
 locations=[0x2a4ca0,0x2a4ae0,0x2a4ce0] if dynamic else [0x2a4aa0,0x2a4b20,0x2a4c20]
 for i,loc in enumerate(locations):u.mem_write(B+loc,C.string_at(calls.base+i*64,64))
 queue=bp+(0xb0 if dynamic else 0xb8);retired=bp-(8 if dynamic else 16)
 u.mem_write(queue,C.string_at(calls.base+192,24));u.mem_write(retired,C.string_at(calls.base+216,24));put(sp+(0x50 if dynamic else 0x58),'<Q',100000)
 for i,slot in enumerate(slots):put(B+slot,'<Q',T+i*16)
 put(B+0x2a4970,'<Q',device)
 for n in ['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:reg(n,0)
 reg('rsp',sp);reg('rbp',bp);reg('mxcsr',0x1f80);reg('eflags',0x202)
 u.emu_start(B+(0x2ca70 if dynamic else 0x30578),0,count=10000000);assert state['done'],hex(reg('rip'))
 for i,loc in enumerate(locations):u.mem_write(H+i*64,bytes(u.mem_read(B+loc,64)))
 u.mem_write(H+216,bytes(u.mem_read(retired,24)))
 return calls.normalize(u.mem_read(H,calls.used))
cases=[(d,t,s,r,n) for d in [0,1] for t in [5,6] for s in [0,1,2,3,4,5,6] for r in [0,1] for n in [0,1,256]]
rows=[];failures=[];start=time.monotonic()
for dynamic,kind,scenario,refs,capacity in cases:
 seed,info=make(kind,scenario,refs,capacity);reference=Calls(seed,info,False);expected=original(reference,dynamic);expected_hits=reference.hits()
 recovered=Calls(seed,info,True);run(recovered.base,recovered.base+192,recovered.base+216,device,100000,C.byref(recovered.memory),C.byref(recovered.memory),recovered.table)
 observed=recovered.normalize(C.string_at(recovered.base,recovered.used));observed_hits=recovered.hits()
 ok=expected==observed and reference.events==recovered.events and reference.memory_events==recovered.memory_events and reference.live==recovered.live and expected_hits==observed_hits and not reference.errors and not recovered.errors
 row={'dynamic':dynamic,'type':kind,'scenario':scenario,'references':refs,'retired_capacity':capacity,'match':ok,'api_calls':len(reference.events),'memory_events':len(reference.memory_events)};rows.append(row)
 if not ok:
  failures.append({**row,'reference_api':reference.events,'source_api':recovered.events,'reference_alloc':reference.memory_events,'source_alloc':recovered.memory_events,'reference_errors':reference.errors,'source_errors':recovered.errors,'diffs':[i for i in range(min(len(expected),len(observed))) if expected[i]!=observed[i]][:32],'sizes':[len(expected),len(observed)]});(a.output/'expected.bin').write_bytes(expected);(a.output/'observed.bin').write_bytes(observed)
 reference.close();recovered.close()
 if not ok:break
assert lib.rtcGetDeviceError(device)==0;lib.rtcReleaseDevice(device)
result={'status':'FAIL' if failures else 'PASS','cases':len(rows),'planned':len(cases),'mismatches':len(failures),'api_calls':sum(r['api_calls']*2 for r in rows),'consumer_rays':len(rows)*4,'seconds':time.monotonic()-start,'scope':'both original delayed-update ranges; real unchanged Embree,triangle rebuild/grid refit+rebuild,populated ray results,nested shape/body commits,missing mesh/type mismatch,full heap+retired vector+allocator order; not full worker/application'}
for name,value in [('result',result),('rows',rows),('failures',failures)]: (a.output/(name+'.json')).write_text(json.dumps(value,indent=2))
print(json.dumps(result));raise SystemExit(bool(failures))
