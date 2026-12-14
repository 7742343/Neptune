"""EB2 original native new-mesh branches vs recovered C++; real Embree calls
and populated-scene recovered raycast consumers on both paths. No API success stubs.
"""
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
dll_dir=os.add_dll_directory(str(a.runtime));probe=C.CDLL(str(a.probe));library=C.CDLL(str(a.runtime/'embree4.dll'))
P=C.c_void_p;I=C.c_uint32;Q=C.c_uint64
types=[C.CFUNCTYPE(P,P),C.CFUNCTYPE(None,P,I),C.CFUNCTYPE(None,P,I),C.CFUNCTYPE(P,P,I),C.CFUNCTYPE(None,P,I),C.CFUNCTYPE(None,P,I),C.CFUNCTYPE(None,P,I,I,I,P,Q,Q,Q),C.CFUNCTYPE(None,P),C.CFUNCTYPE(I,P,P),C.CFUNCTYPE(None,P)]
names=['rtcNewScene','rtcSetSceneFlags','rtcSetSceneBuildQuality','rtcNewGeometry','rtcSetGeometryMask','rtcSetGeometryBuildQuality','rtcSetSharedGeometryBuffer','rtcCommitGeometry','rtcAttachGeometry','rtcCommitScene']
slots=[0x2874d0,0x287548,0x287540,0x287358,0x2873a0,0x2873a8,0x2873c0,0x287370,0x2874f0,0x287528]
addresses=(P*10)();bind=probe.geometry_mesh_build_bind;bind.argtypes=[C.c_char_p,P];bind.restype=I
assert bind(str(a.runtime).encode(),addresses)==1
for i,n in enumerate(names):assert addresses[i]==C.cast(getattr(library,n),P).value
real=[typ(address) for typ,address in zip(types,addresses)]
library.rtcNewDevice.argtypes=[C.c_char_p];library.rtcNewDevice.restype=P
library.rtcGetDeviceError.argtypes=[P];library.rtcGetDeviceError.restype=I
for name in ['rtcReleaseDevice','rtcReleaseScene','rtcReleaseGeometry']:
 getattr(library,name).argtypes=[P];getattr(library,name).restype=None
device=library.rtcNewDevice(None);assert device
run=probe.geometry_mesh_build_probe;run.argtypes=[P,P,I,P,Q,P];run.restype=None
query=probe.geometry_mesh_query_probe;query.argtypes=[P,P,P,P];query.restype=None
B,H,S,T=0x140000000,0x7c000000000,0x7f000000000,0x7d000000000
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
for base,size in [(B,(len(raw)+4095)&~4095),(H,0x10000),(S,0x100000),(T,4096)]:u.mem_map(base,size)
u.mem_write(B,raw)
def reg(n,v=None):
 r=getattr(X,'UC_X86_REG_'+n.upper())
 if v is None:return u.reg_read(r)
 u.reg_write(r,v)
def get(p,f='<Q'):return struct.unpack(f,u.mem_read(p,struct.calcsize(f)))[0]
def put(p,f,*v):u.mem_write(p,struct.pack(f,*v))
def ret(value=0):sp=reg('rsp');reg('rip',get(sp));reg('rsp',sp+8);reg('rax',value or 0)
class Calls:
 def __init__(self,seed,native):
  self.native=native;self.buffer=C.create_string_buffer(seed);self.base=C.addressof(self.buffer);self.events=[];self.scene=0;self.geometry=0;self.errors=[]
  self.callbacks=[typ(self.wrapper(i)) for i,typ in enumerate(types)];self.table=(P*10)(*[C.cast(f,P).value for f in self.callbacks])
 def wrapper(self,index):return lambda *args:self.call(index,args)
 def call(self,index,args):
  args=list(args);values=list(args)
  if index in [0,3]:values[0]=13
  else:values[0]=17 if index in [1,2,8,9] else 34
  if index==8:values[1]=34
  if index==6:
   address=args[4];off=address-(self.base if self.native else H);assert 0<=off<0x10000
   values[4]=H+off;args[4]=self.base+off
  value=real[index](*args)
  if index==0:self.scene=value
  if index==3:self.geometry=value
  self.events.append([index,*values])
  error=library.rtcGetDeviceError(device)
  if error:self.errors.append({'call':index,'error':error})
  return value
 def hits(self,kind,height):
  result=[]
  for hit in [True,False]:
   if kind==5:from_=[.25 if hit else 10.,.4,height+10];to=[from_[0],from_[1],height-10]
   else:from_=[.25 if hit else 10.,height+10,.4];to=[from_[0],height-10,.4]
   output=(I*24)();query(self.scene,(C.c_float*3)(*from_),(C.c_float*3)(*to),output)
   result.append(list(output));assert (output[18]!=0xffffffff)==hit,(kind,hit,list(output))
  return result
 def close(self):
  if self.scene:library.rtcReleaseScene(self.scene)
  if self.geometry:library.rtcReleaseGeometry(self.geometry)
def normalize(data,calls):
 data=bytearray(data)
 for off in range(0,len(data)-7,8):
  value=struct.unpack_from('<Q',data,off)[0]
  if calls.base<=value<calls.base+0x10000:value=H+value-calls.base
  if value==calls.scene:value=17
  if value==calls.geometry:value=34
  struct.pack_into('<Q',data,off,value)
 return bytes(data)
state={}
def hook(emu,pc,size,user):
 if pc in [B+0x2c509,B+0x30028]:state['done']=True;emu.emu_stop();return
 if T<=pc<T+160:
  index=(pc-T)//16;args=[reg(n) for n in ['rcx','rdx','r8','r9']];n=len(types[index]._argtypes_)
  if n>4:args += [get(reg('rsp')+40+i*8) for i in range(n-4)]
  args=args[:n]
  for i,typ in enumerate(types[index]._argtypes_):
   if typ==I:args[i]&=0xffffffff
  value=state['calls'].call(index,args);ret(value);return
 assert B<=pc<B+len(raw),hex(pc)
u.hook_add(U.UC_HOOK_BLOCK,hook)
for stop in [0x2c509,0x30028]:u.hook_add(U.UC_HOOK_CODE,hook,begin=B+stop,end=B+stop)
def make(kind,height,width):
 data=bytearray(bytes([0xa5])*0x10000);data[24:312]=bytes(288);data[0x200+32:0x200+480]=bytes(448)
 def put_(p,f,*v):struct.pack_into(f,data,p,*v)
 shape=0x200;buffer=0x1000
 if kind==5:
  verts=[(0,0,height),(width,0,height),(0,width,height),(width,width,height)];indices=[0,1,2,2,1,3]
  put_(buffer,'<12f',*[v for pos in verts for v in pos]);index_data=buffer+52;put_(index_data,'<6I',*indices);put_(shape+416,'<QIB',H+index_data,6,0)
  put_(shape+352,'<II',4,2);count=4
 else:
  rows=cols=int(width)+2;count=rows*cols;verts=[(float(row),height,float(col)) for row in range(rows) for col in range(cols)]
  put_(buffer,'<'+'f'*(count*3),*[v for pos in verts for v in pos]);heights=buffer+count*12+4;dim=heights+count*4
  put_(dim,'<IIHH',0,cols,cols,rows);put_(shape+376,'<II',rows,cols);put_(shape+456,'<QQ',H+heights,H+dim);put_(shape+428,'<I',count)
 put_(shape+296,'<QQI',H+buffer,H+buffer,count)
 return bytes(data)
rows=[];failures=[];start=time.monotonic()
for dynamic in [0,1]:
 for kind in [5,6]:
  for height in [-3.,0.,10.]:
   for width in [1.,2.,4.]:
    seed=make(kind,height,width);original=Calls(seed,False);state.clear();state.update(calls=original,done=False);u.mem_write(H,seed);u.mem_write(S,bytes(0x100000))
    for i,slot in enumerate(slots):put(B+slot,'<Q',T+i*16)
    put(B+0x2a4970,'<Q',device)
    for n in ['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:reg(n,0)
    reg('rsp',S+0x70000);reg('rbp',S+0x70100);reg('r14',H);reg('rsi',H+0x210);reg('r15',kind);reg('r12',100000);reg('mxcsr',0x1f80);reg('eflags',0x202)
    u.emu_start(B+(0x2c237 if dynamic else 0x2fd56),0,count=100000);assert state['done']
    expected=normalize(u.mem_read(H,0x10000),original);expected_hits=original.hits(kind,height)
    recovered=Calls(seed,True)
    for off in range(0,0x10000-7,8):
     v=C.c_uint64.from_address(recovered.base+off)
     if H<=v.value<H+0x10000:v.value=recovered.base+v.value-H
    run(recovered.base,recovered.base+0x200,kind,device,100000,recovered.table)
    observed=normalize(recovered.buffer.raw[:0x10000],recovered);observed_hits=recovered.hits(kind,height)
    ok=expected==observed and original.events==recovered.events and expected_hits==observed_hits and not original.errors and not recovered.errors
    row={'dynamic':dynamic,'type':kind,'height':height,'width':width,'match':ok,'api_calls':len(original.events),'hit_and_miss_checked':True};rows.append(row)
    if not ok:
     failures.append({**row,'original_calls':original.events,'recovered_calls':recovered.events,'original_errors':original.errors,'recovered_errors':recovered.errors,'differences':[i for i in range(len(expected)) if expected[i]!=observed[i]][:20]})
    original.close();recovered.close()
assert library.rtcGetDeviceError(device)==0;library.rtcReleaseDevice(device)
result={'status':'FAIL' if failures else 'PASS','cases':len(rows),'mismatches':len(failures),'api_calls':sum(r['api_calls']*2 for r in rows),'consumer_rays':len(rows)*4,'seconds':time.monotonic()-start,'scope':'both original new-mesh branches and recovered C++; unchanged original Embree real API on both; full ownership bytes,API order and recovered populated triangle/grid raycast hit/miss; not full worker/DMA/application'}
for name,value in [('result',result),('rows',rows),('failures',failures)]: (a.output/(name+'.json')).write_text(json.dumps(value,indent=2))
print(json.dumps(result));raise SystemExit(bool(failures))
