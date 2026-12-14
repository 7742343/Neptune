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



types=[C.CFUNCTYPE(P,P,I),C.CFUNCTYPE(None,P,I),C.CFUNCTYPE(None,P,P),C.CFUNCTYPE(None,P,I,I,P),C.CFUNCTYPE(None,P)]
names=['rtcNewGeometry','rtcSetGeometryMask','rtcSetGeometryInstancedScene','rtcSetGeometryTransform','rtcCommitGeometry'];slots=[0x287358,0x2873a0,0x287440,0x287450,0x287370]
addresses=(P*5)();bind=probe.geometry_instance_prepare_bind;bind.argtypes=[C.c_char_p,P];bind.restype=I
assert bind(str(a.runtime).encode(),addresses)==1
for i,name in enumerate(names):assert addresses[i]==C.cast(getattr(lib,name),P).value
real=[typ(addr) for typ,addr in zip(types,addresses)]
def function(name,args,result=None):f=getattr(lib,name);f.argtypes=args;f.restype=result;return f
new_device=function('rtcNewDevice',[C.c_char_p],P);error=function('rtcGetDeviceError',[P],I)
new_scene=function('rtcNewScene',[P],P);scene_flags=function('rtcSetSceneFlags',[P,I]);new_geometry=function('rtcNewGeometry',[P,I],P)
shared=function('rtcSetSharedGeometryBuffer',[P,I,I,I,P,Q,Q,Q]);instance_scene=function('rtcSetGeometryInstancedScene',[P,P]);release_device=function('rtcReleaseDevice',[P]);release_scene=function('rtcReleaseScene',[P]);release_geometry=function('rtcReleaseGeometry',[P]);attach=function('rtcAttachGeometry',[P,P],I);commit_scene=function('rtcCommitScene',[P]);device=new_device(None);assert device
run=probe.geometry_instance_prepare_probe;run.argtypes=[P,P,P,P];run.restype=None
query=probe.geometry_instance_prepare_query;query.argtypes=[P,P,P,P];query.restype=None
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

def make(kind,n,scenario):
 s=Seed();nodes=[]
 for i,size in enumerate([144,480,480,312,24,32]):s.table(H+i*64,size)
 meshes=[];payloads=[]
 count=4 if kind==5 else 16
 for j in range(2):
  mesh,_=s.node(H+192,0x912300+j,312);s.table(mesh+232,24);meshes.append(mesh);data=s.alloc(count*16+64);payloads.append(data)
  vertices=[(0,0,j*3.),(2,0,j*3.),(0,2,j*3.),(2,2,j*3.)] if kind==5 else [(float(r),j*3.,float(c)) for r in range(4) for c in range(4)]
  for k,v in enumerate(vertices):s.put(data+k*12,'<3f',*v)
  if kind==5:s.put(data+count*12+4,'<6I',0,1,2,2,1,3)
  else:s.put(data+count*16+4,'<IIHH',0,4,4,4)
 for i in range(n):
  shape_key=0x500000+(0 if scenario==8 else i)*4096;key=(0x700000+i*4096,shape_key);q,_=s.node(H,key,144,pair=True);existing=i%3==2
  s.put(q+128,'<B',existing);s.put(q+60,'<12f',1,0,0,0,1,0,0,0,1,float(i*4),0,0)
  cached=scenario!=1 and scenario!=3;pending=scenario in [1,2,7]
  if cached:
   shape,new=s.node(H+64,shape_key,480)
   if new:s.table(shape+216,24)
   s.put(shape+152,'<I',kind);s.put(shape+208,'<Q',0x999999 if scenario==5 else 0x912300)
   if scenario==8 and i%2==0:s.node(shape+216,key[0],24)
  if pending:
   shape,new=s.node(H+128,shape_key,480)
   if new:s.table(shape+216,24)
   s.put(shape+152,'<I',kind);s.put(shape+208,'<Q',0x999999 if scenario==7 and i%2 else 0x912301)
  if scenario==4:s.node(H+256,shape_key,24)
  if scenario==6:s.node(H+320,key,32,pair=True)
  valid=not existing and scenario not in [3,4,5] and not (scenario==7 and i%2)
  nodes.append({'node':q,'index':i,'expected':valid,'height':3. if pending else 0.})
 return s,{'nodes':nodes,'meshes':meshes,'payloads':payloads,'count':count,'kind':kind}
class Calls:
 def __init__(self,seed,info,native):
  self.native=native;self.info=info;self.storage=C.create_string_buffer(0x200040);self.base=(C.addressof(self.storage)+31)&~31;C.memmove(self.base,bytes(seed.b),len(seed.b));self.used=seed.used;self.live=dict(seed.live);self.events=[];self.handles={device:13};self.scenes=[];self.geometries=[];self.errors=[]
  if native:
   for off in range(0,seed.used-7,8):
    v=Q.from_address(self.base+off)
    if H<=v.value<=H+seed.used:v.value=self.base+v.value-H
  self.callbacks=[typ(self.wrapper(i)) for i,typ in enumerate(types)];self.api=(P*5)(*[C.cast(f,P).value for f in self.callbacks]);self.alloc_cb=A(self.allocate);self.free_cb=F(self.release);self.memory=Memory(None,self.alloc_cb,self.free_cb)
  def scene():
   v=new_scene(device);self.scenes.append(v);self.handles[v]=0x71000000000+len(self.scenes);scene_flags(v,2);return v
  def geometry(kind):
   v=new_geometry(device,kind);self.geometries.append(v);self.handles[v]=0x72000000000+len(self.geometries);return v
  self.main=scene()
  for j,node in enumerate(info['meshes']):
   sc=scene();g=geometry(0 if info['kind']==5 else 2);p=self.base+info['payloads'][j]-H;count=info['count']
   shared(g,1,0,0x9003,p,0,12,count)
   shared(g,0 if info['kind']==5 else 8,0,0x5003 if info['kind']==5 else 0xa001,p+count*(12 if info['kind']==5 else 16)+4,0,12,2 if info['kind']==5 else 1)
   real[4](g);ident=attach(sc,g);commit_scene(sc);self.write(node+48,'<QQI',sc,g,ident)
  commit_scene(self.main);assert error(device)==0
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
  args=list(args);values=[]
  for v in args:
   if self.base<=v<self.base+0x200000:v=H+v-self.base
   values.append(self.handles.get(v,v))
  if i==3 and not self.native:
   source=args[3];C.memmove(self.base+source-H,bytes(u.mem_read(source,48)),48);args[3]=self.base+source-H
  self.events.append([i,*values]);value=real[i](*args)
  if i==0:self.geometries.append(value);self.handles[value]=0x72000000000+len(self.geometries)
  err=error(device)
  if err:self.errors.append([i,err])
  return value
 def allocate(self,user,n):
  off=(self.used+15)&~15;self.used=off+n;assert self.used<0x200000;self.live[off]=n;self.events.append([5,off,n]);return (self.base if self.native else H)+off
 def release(self,user,address):
  off=address-(self.base if self.native else H);n=self.live.pop(off);self.events.append([6,off,n])
 def consume(self,read):
  def word(p):return struct.unpack('<Q',read(p,8))[0]
  def canonical(p):return H+p-self.base if self.base<=p<self.base+0x200000 else p
  head=canonical(word(H+8));node=canonical(word(head));created=[]
  while node!=head:
   if read(node+128,1)==bytes([0]):
    geometry=word(node+112);assert geometry;attach(self.main,geometry);created.append(node)
   node=canonical(word(node))
  assert set(created)=={item['node'] for item in self.info['nodes'] if item['expected']},(created,self.info)
  commit_scene(self.main);out=[]
  for item in self.info['nodes']:
   x=4*item['index']+.25;kind=self.info['kind'];start=[x,.4,10] if kind==5 else [x,10,.4];end=[x,.4,-10] if kind==5 else [x,-10,.4]
   words=(I*24)();query(self.main,(C.c_float*3)(*start),(C.c_float*3)(*end),words);assert (words[18]!=0xffffffff)==item['expected'],(item,list(words));out.append(list(words))
   if item['expected']:
    distance=struct.unpack('<f',struct.pack('<I',words[8]))[0];assert abs(distance-(10-item['height'])/20)<1e-5
  return out
 def snapshot(self,read):
  out=bytearray(self.normalize(read(H,384)))
  for off,n in sorted(self.live.items()):out+=struct.pack('<QQ',off,n)+self.normalize(read(H+off,n))
  return bytes(out)
 def close(self):
  for g in reversed(self.geometries):release_geometry(g)
  for s in self.scenes:release_scene(s)
state={}
def hook(emu,pc,size,user):
 if pc in [B+0x2c9cf,B+0x304d4]:state['done']=True;emu.emu_stop();return
 calls=state['calls']
 if T<=pc<T+80:
  i=(pc-T)//16;args=[reg(n) for n in ['rcx','rdx','r8','r9']][:len(types[i]._argtypes_)]
  for j,t in enumerate(types[i]._argtypes_):
   if t==I:args[j]&=0xffffffff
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
for stop in [0x2c9cf,0x304d4]:u.hook_add(U.UC_HOOK_CODE,hook,begin=B+stop,end=B+stop)

def original(calls,dynamic):
 state.clear();state.update(calls=calls,done=False);u.mem_write(H,C.string_at(calls.base,0x200000));u.mem_write(S,bytes(0x100000));sp=S+0x70000;bp=sp+0x100
 locations=[bp+0x170,B+0x2a4ae0,bp+0xd0,B+0x2a4ca0,bp+0x3b0,bp+0x740] if dynamic else [bp+0x140,B+0x2a4b20,bp+0xe0,B+0x2a4aa0,bp+0x390,bp+0x6a0]
 for i,loc in enumerate(locations):u.mem_write(loc,C.string_at(calls.base+i*64,64))
 put(B+0x2a4970,'<Q',device)
 for i,slot in enumerate(slots):put(B+slot,'<Q',T+i*16)
 for n in ['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:reg(n,0)
 reg('rsp',sp);reg('rbp',bp);reg('mxcsr',0x1f80);reg('eflags',0x202)
 u.emu_start(B+(0x2c73b if dynamic else 0x3025c),0,count=20000000);assert state['done'],hex(reg('rip'))
 for i,loc in enumerate(locations):u.mem_write(H+i*64,bytes(u.mem_read(loc,64)))
 return calls.snapshot(lambda p,n:bytes(u.mem_read(p,n)))
cases=[(d,k,n,s) for d in [0,1] for k in [5,6] for n in [0,1,9,33] for s in range(9)]
rows=[];failures=[];start=time.monotonic()
for dynamic,kind,n,scenario in cases:
 seed,info=make(kind,n,scenario);reference=Calls(seed,info,False);expected=original(reference,dynamic);expected_hits=reference.consume(lambda p,n:bytes(u.mem_read(p,n)))
 recovered=Calls(seed,info,True);run(recovered.base,device,C.byref(recovered.memory),recovered.api)
 observed=recovered.snapshot(lambda p,n:C.string_at(recovered.base+p-H,n));observed_hits=recovered.consume(lambda p,n:C.string_at(recovered.base+p-H,n))
 ok=expected==observed and reference.events==recovered.events and reference.live==recovered.live and expected_hits==observed_hits and not reference.errors and not recovered.errors
 row={'dynamic':dynamic,'type':kind,'count':n,'scenario':scenario,'match':ok,'events':len(reference.events),'rays':len(expected_hits)*2};rows.append(row)
 if not ok:
  failures.append({**row,'reference_events':reference.events,'source_events':recovered.events,'reference_errors':reference.errors,'source_errors':recovered.errors,'diffs':[i for i in range(min(len(expected),len(observed))) if expected[i]!=observed[i]][:32],'sizes':[len(expected),len(observed)]});(a.output/'expected.bin').write_bytes(expected);(a.output/'observed.bin').write_bytes(observed)
 reference.close();recovered.close()
 if not ok:break
assert error(device)==0;release_device(device)
result={'status':'FAIL' if failures else 'PASS','cases':len(rows),'planned':len(cases),'mismatches':len(failures),'events':sum(r['events']*2 for r in rows),'consumer_rays':sum(r['rays'] for r in rows),'seconds':time.monotonic()-start,'scope':'both original instance-geometry preparation ranges;real original Embree+subsequent scene consumer;cached/pending precedence,missing shape/mesh,invalid shape,removed pair,nested refs dedup/growth;full live heap+interleaved API allocator order;not complete worker/application'}
for name,value in [('result',result),('rows',rows),('failures',failures)]: (a.output/(name+'.json')).write_text(json.dumps(value,indent=2))
print(json.dumps(result));raise SystemExit(bool(failures))
