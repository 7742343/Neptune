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



types=[C.CFUNCTYPE(None,P,P),C.CFUNCTYPE(None,P),C.CFUNCTYPE(None,P,I)]+[C.CFUNCTYPE(None,P)]*5
names=['rtcSetGeometryInstancedScene','rtcCommitGeometry','rtcDetachGeometry','rtcCommitScene','rtcReleaseGeometry','rtcReleaseScene']
slots=[0x287440,0x287370,0x287500,0x287528,0x287368,0x2874e8,0x10b338,0x10b330]
addresses=(P*8)();bind=probe.geometry_shape_update_bind;bind.argtypes=[C.c_char_p,P,P];bind.restype=I
assert bind(str(a.runtime).encode(),addresses,C.byref(addresses,16))==1
for i,name in enumerate(names):assert addresses[i]==C.cast(getattr(lib,name),P).value
real=[typ(addr) for typ,addr in zip(types,addresses)]
def function(name,args,result=None):f=getattr(lib,name);f.argtypes=args;f.restype=result;return f
new_device=function('rtcNewDevice',[C.c_char_p],P);error=function('rtcGetDeviceError',[P],I)
new_scene=function('rtcNewScene',[P],P);scene_flags=function('rtcSetSceneFlags',[P,I]);new_geometry=function('rtcNewGeometry',[P,I],P)
shared=function('rtcSetSharedGeometryBuffer',[P,I,I,I,P,Q,Q,Q]);attach=function('rtcAttachGeometry',[P,P],I)
transform=function('rtcSetGeometryTransform',[P,I,I,P]);release_device=function('rtcReleaseDevice',[P]);device=new_device(None);assert device
run=probe.geometry_shape_update_probe;run.argtypes=[P,I,P,P,P,P];run.restype=None
query=probe.geometry_shape_update_query;query.argtypes=[P,P,P,P];query.restype=None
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
def vector(s,p,n,capacity,width):
 if capacity:
  nb=capacity*width;raw=s.alloc(nb+(39 if nb>=4096 else 0));q=(raw+39)&~31 if nb>=4096 else raw
  if nb>=4096:s.put(q-8,'<Q',raw)
  s.put(p,'<QQQ',q,q+n*width,q+capacity*width)
 else:q=0;s.put(p,'<3Q',0,0,0)
 return q

def make(n,scenario,capacity):
 s=Seed();meshes={};items=[];pending=[]
 for i,size in enumerate([40,144,480,312,480,144]):s.table(H+i*64,size)
 for off,width in [(384,8),(416,288),(448,8),(480,16),(512,16)]:vector(s,H+off,0,capacity,width)
 def mesh(key,height):
  if key in meshes:return
  node,_=s.node(H+192,key,312);s.table(node+232,24);payload=s.alloc(80);s.put(payload,'<12f',0,0,height,2,0,height,0,2,height,2,2,height);s.put(payload+52,'<6I',0,1,2,2,1,3);s.put(node+24,'<I',5);s.put(node+32,'<QI',payload,4);meshes[key]={'node':node,'payload':payload,'height':height}
 for i in range(n):
  old=0x800000+(0 if scenario==3 else i)*4096
  new=old if scenario==0 else 0x900000+(0 if scenario==3 else i)*4096
  if scenario==4:new=0x800000+((i+1)%n)*4096
  if scenario!=5:mesh(old,float((i if scenario!=3 else 0)%3))
  if scenario!=2:mesh(new,5.+i%3)
  shape_key=0x500000+i*4096;q,_=s.node(H+256,shape_key,480);s.table(q+216,24);s.put(q+40,'<Q',123456789+i)
  for off in range(48,208,4):s.put(q+off,'<I',0x51300000+i*256+off)
  s.put(q+208,'<Q',new)
  cached=0
  if scenario!=7:
   cached,_=s.node(H+128,shape_key,480);s.table(cached+216,24);s.put(cached+208,'<Q',old)
  if old in meshes:s.node(meshes[old]['node']+232,shape_key,24)
  body=0
  if cached and (scenario!=6 or i%3!=0):
   key=(0x700000+i*4096,shape_key);body,_=s.node(H+64,key,144,pair=True);s.node(cached+216,key[0],24);s.put(body+60,'<12f',1,0,0,0,1,0,0,0,1,4.*i,0,0)
   if scenario==6:s.node(cached+216,key[0]+77,24)
   if i%4==0:s.node(H+320,key,144,pair=True)
  item={'body':body,'old':old,'new':new,'cached':cached,'index':i};items.append(item)
  if cached and i%3==1 and new in meshes:
   key=(0x710000+i*4096,shape_key);node,_=s.node(H+320,key,144,pair=True);s.node(cached+216,key[0],24);s.put(node+60,'<12f',1,0,0,0,1,0,0,0,1,1000.+4*i,0,0);pending.append({'node':node,'old':new,'index':i})
 # Explicit detached instances and retired buffers have no live cache owners.
 detached=vector(s,H+512,n//2,n//2,16);retired=vector(s,H+480,2 if n else 0,2 if n else 0,16);dead=[]
 for i in range(2 if n else 0):
  payload=s.alloc(80);s.put(payload,'<12f',0,0,0,2,0,0,0,2,0,2,2,0);s.put(payload+52,'<6I',0,1,2,2,1,3);s.put(retired+i*16,'<QQ',payload,0);dead.append({'record':retired+i*16,'payload':payload,'geometry':i==0})
 fallback=s.alloc(80);s.put(fallback,'<12f',0,0,-2,2,0,-2,0,2,-2,2,2,-2);s.put(fallback+52,'<6I',0,1,2,2,1,3)
 return s,{'meshes':meshes,'items':items,'pending':pending,'detached':detached,'detached_count':n//2,'dead':dead,'fallback':fallback}
class Calls:
 def __init__(self,seed,info,native):
  self.native=native;self.info=info;self.storage=C.create_string_buffer(0x200040);self.base=(C.addressof(self.storage)+31)&~31;C.memmove(self.base,bytes(seed.b),len(seed.b));self.used=seed.used;self.live=dict(seed.live);self.events=[];self.handles={device:13};self.scenes=[];self.geometries=[];self.released=set();self.errors=[]
  if native:
   for off in range(0,seed.used-7,8):
    v=Q.from_address(self.base+off)
    if H<=v.value<=H+seed.used:v.value=self.base+v.value-H
  self.callbacks=[typ(self.wrapper(i)) for i,typ in enumerate(types)];self.api=(P*8)(*[C.cast(f,P).value for f in self.callbacks]);self.alloc_cb=A(self.allocate);self.free_cb=F(self.release);self.memory=Memory(None,self.alloc_cb,self.free_cb)
  def scene():
   v=new_scene(device);self.scenes.append(v);self.handles[v]=0x71000000000+len(self.scenes);scene_flags(v,2);return v
  def geometry(kind):
   v=new_geometry(device,kind);self.geometries.append(v);self.handles[v]=0x72000000000+len(self.geometries);return v
  def triangle(payload):
   g=geometry(0);shared(g,1,0,0x9003,self.base+payload-H,0,12,4);shared(g,0,0,0x5003,self.base+payload-H+52,0,12,2);real[1](g);return g
  self.main=scene();self.meshes={}
  for key,item in info['meshes'].items():
   sc=scene();g=triangle(item['payload']);ident=attach(sc,g);real[3](sc);self.meshes[key]=sc;self.write(item['node']+48,'<QQI',sc,g,ident)
  fallback=scene();g=triangle(info['fallback']);attach(fallback,g);real[3](fallback)
  def instance(node,old,x):
   g=geometry(121);real[0](g,self.meshes.get(old,fallback));matrix=(C.c_float*12)(1,0,0,0,1,0,0,0,1,x,0,0);transform(g,0,0x9234,matrix);real[1](g);ident=attach(self.main,g)
   if node:self.write(node+112,'<QI',g,ident)
   return g,ident
  for item in info['items']:
   if item['body']:instance(item['body'],item['old'],4.*item['index'])
  for item in info['pending']:instance(item['node'],item['old'],1000.+4*item['index'])
  for i in range(info['detached_count']):
   g,ident=instance(0,0,2000.+4*i);self.write(info['detached']+16*i,'<I',ident);self.write(info['detached']+16*i+8,'<Q',g)
  for item in info['dead']:
   if item['geometry']:self.write(item['record']+8,'<Q',triangle(item['payload']))
  real[3](self.main);assert error(device)==0
 def write(self,p,f,*v):C.memmove(self.base+p-H,struct.pack(f,*v),struct.calcsize(f))
 def normalize(self,data):
  data=bytearray(data)
  for off in range(0,len(data)-7,8):
   v=struct.unpack_from('<Q',data,off)[0]
   if self.base<=v<self.base+0x200000:v=H+v-self.base
   struct.pack_into('<Q',data,off,self.handles.get(v,v))
  return bytes(data)
 def wrapper(self,i):return lambda *args:self.call(i,args)
 def call(self,i,args):
  self.events.append([i,*[self.handles.get(v,v) for v in args]]);real[i](*args)
  if i in [4,5]:self.released.add(args[0])
  err=error(device)
  if err:self.errors.append([i,err])
 def allocate(self,user,n):
  off=(self.used+15)&~15;self.used=off+n;assert self.used<0x200000;self.live[off]=n;self.events.append([8,off,n]);return (self.base if self.native else H)+off
 def release(self,user,address):
  off=address-(self.base if self.native else H);n=self.live.pop(off);self.events.append([9,off,n])
 def hits(self,phase):
  real[3](self.main);out=[]
  checks=[]
  for item in self.info['items']:
   if not item['body']:continue
   selected=item['new'] if phase>=2 and item['new'] in self.info['meshes'] else item['old'];height=self.info['meshes'].get(selected,{'height':-2.})['height'];checks.append((4.*item['index']+.25,height,True))
  for item in self.info['pending']:
   # Pending bodies are not cached yet, so shape rebind intentionally skips them.
   height=self.info['meshes'].get(item['old'],{'height':-2.})['height'];checks.append((1000.+4*item['index']+.25,height,True))
  checks +=[(2000.+4*i+.25,-2.,phase==0) for i in range(self.info['detached_count'])]
  for x,height,hit in checks:
   words=(I*24)();query(self.main,(C.c_float*3)(x,.4,10),(C.c_float*3)(x,.4,-10),words);assert (words[18]!=0xffffffff)==hit,(phase,x,list(words))
   if hit:
    distance=struct.unpack('<f',struct.pack('<I',words[8]))[0];assert abs(distance-(10.-height)/20.)<.0001,(phase,x,height,distance)
   out.append(list(words))
  return out
 def snapshot(self,read):
  out=bytearray(self.normalize(read(H,544)))
  for off,n in sorted(self.live.items()):out+=struct.pack('<QQ',off,n)+self.normalize(read(H+off,n))
  return bytes(out)
 def close(self):
  for g in reversed(self.geometries):
   if g not in self.released:real[4](g)
  for sc in self.scenes:
   if sc not in self.released:real[5](sc)
state={};stops=[0x2ca70,0x30578,0x2d17e,0x30c98,0x2d3d9,0x30ef3]
def hook(emu,pc,size,user):
 if pc-B in stops:state['done']=True;emu.emu_stop();return
 calls=state['calls']
 if T<=pc<T+128:
  i=(pc-T)//16;args=[reg('rcx')]
  if i in [0,2]:args.append(reg('rdx')&(0xffffffff if i==2 else MASK))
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
for stop in stops:u.hook_add(U.UC_HOOK_CODE,hook,begin=B+stop,end=B+stop)
def original(calls,dynamic,mode,initial):
 state.clear();state.update(calls=calls,done=False)
 if initial:u.mem_write(H,C.string_at(calls.base,0x200000))
 u.mem_write(S,bytes(0x100000));sp=S+0x70000;bp=sp+0x100
 offsets=[B+(0x2a4be0 if dynamic else 0x2a4b60),B+(0x2a4ce0 if dynamic else 0x2a4c20),B+(0x2a4ae0 if dynamic else 0x2a4b20),B+(0x2a4ca0 if dynamic else 0x2a4aa0),bp+(0xd0 if dynamic else 0xe0),bp+(0x170 if dynamic else 0x140)]
 locations=[(H+i*64,off,64) for i,off in enumerate(offsets)]
 locations +=[(H+off,bp+stack,24) for off,stack in zip([384,416,448,480,512],[-0x20,-0x50,0x10,-8,0x78] if dynamic else [-0x28,-0x58,-0x40,-0x10,0x80])]
 for src,dst,n in locations:u.mem_write(dst,bytes(u.mem_read(src,n)))
 put(B+(0x2a4980 if dynamic else 0x2a4978),'<Q',calls.main)
 for i,slot in enumerate(slots):put(B+slot,'<Q',T+i*16)
 for n in ['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:reg(n,0)
 reg('rsp',sp);reg('rbp',bp);reg('mxcsr',0x1f80);reg('eflags',0x202)
 entry=([0x2ceb7,0x2ca26,0x2d280] if dynamic else [0x309bf,0x3052b,0x30d9a])[mode]
 u.emu_start(B+entry,0,count=20000000);assert state['done'],hex(reg('rip'))
 for src,dst,n in locations:u.mem_write(src,bytes(u.mem_read(dst,n)))
 return calls.snapshot(lambda p,n:bytes(u.mem_read(p,n)))
cases=[(d,n,s,cap) for d in [0,1] for n in [0,1,3,9,17] for s in range(8) for cap in [0,20]]
rows=[];failures=[];start=time.monotonic()
for dynamic,n,scenario,capacity in cases:
 seed,info=make(n,scenario,capacity);reference=Calls(seed,info,False);recovered=Calls(seed,info,True);ok=True;rays=0
 assert reference.hits(0)==recovered.hits(0)
 for phase,mode in enumerate([1,0,2],1):
  expected=original(reference,dynamic,mode,phase==1);expected_hits=reference.hits(phase)
  run(recovered.base,mode,recovered.main,C.byref(recovered.memory),recovered.api,C.byref(recovered.api,16));observed=recovered.snapshot(lambda p,sz:C.string_at(recovered.base+p-H,sz));observed_hits=recovered.hits(phase);rays+=len(expected_hits)*2
  ok=expected==observed and reference.events==recovered.events and reference.live==recovered.live and expected_hits==observed_hits and not reference.errors and not recovered.errors
  if not ok:break
 row={'dynamic':dynamic,'count':n,'scenario':scenario,'capacity':capacity,'match':ok,'phase':phase,'events':len(reference.events)*2,'rays':rays};rows.append(row)
 if not ok:
  failures.append({**row,'reference_events':reference.events,'source_events':recovered.events,'reference_errors':reference.errors,'source_errors':recovered.errors,'diffs':[i for i in range(min(len(expected),len(observed))) if expected[i]!=observed[i]][:32],'sizes':[len(expected),len(observed)]});(a.output/'expected.bin').write_bytes(expected);(a.output/'observed.bin').write_bytes(observed)
 reference.close();recovered.close()
 if not ok:break
assert error(device)==0;release_device(device)
result={'status':'FAIL' if failures else 'PASS','cases':len(rows),'planned':len(cases),'mismatches':len(failures),'events':sum(r['events'] for r in rows),'consumer_rays':sum(r['rays'] for r in rows),'seconds':time.monotonic()-start,'scope':'both original detach,shape-update and retirement+orphan-cleanup ranges sequenced against real unchanged Embree;mesh rebind actual ray heights,shared/cyclic/missing meshes,missing cached shapes/pairs,deep-copy retired meshes,merge,full live heap+allocator/API order;not full worker/application'}
for name,value in [('result',result),('rows',rows),('failures',failures)]: (a.output/(name+'.json')).write_text(json.dumps(value,indent=2))
print(json.dumps(result));raise SystemExit(bool(failures))

