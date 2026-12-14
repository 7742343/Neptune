"""Both original mesh-update scheduling ranges and the original200-byte vector.
Explicit caller-owned tables only. EB2; not DMA, complete worker or application.
"""
from pathlib import Path
import argparse,ctypes as C,hashlib,json,socket,struct,sys,time
assert socket.gethostname().upper()=='PC-20260922EB2'
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for n in ['image','probe','output']:p.add_argument('--'+n,type=Path,required=True)
a=p.parse_args();a.output.mkdir(exist_ok=False);raw=a.image.read_bytes()
assert hashlib.sha256(raw).hexdigest()=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
B,H,S=0x140000000,0x7c000000000,0x7f000000000;MASK=(1<<64)-1
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
for base,size in [(B,(len(raw)+4095)&~4095),(H,0x200000),(S,0x100000)]:u.mem_map(base,size)
u.mem_write(B,raw)
fn=C.CDLL(str(a.probe)).geometry_mesh_updates_probe;fn.argtypes=[C.c_void_p,C.c_uint32,C.c_void_p,C.c_uint32,C.c_void_p,C.c_void_p];fn.restype=C.c_uint32
def bits(f):return struct.unpack('<I',struct.pack('<f',f))[0]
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
state={}
def reg(n,v=None):
 r=getattr(X,'UC_X86_REG_'+n.upper())
 if v is None:return u.reg_read(r)
 u.reg_write(r,v if n.lower().startswith('xmm') else v&MASK)
def get(p,f='<Q'):return struct.unpack(f,u.mem_read(p,struct.calcsize(f)))[0]
def put(p,f,*v):u.mem_write(p,struct.pack(f,*v))
def ret(v=0):sp=reg('rsp');reg('rip',get(sp));reg('rsp',sp+8);reg('rax',v)
def hook(emu,pc,size,user):
 if pc in [B+0x1000,B+0x2bff2,B+0x2bff5,B+0x2fb11,B+0x2fb14]:state['done']=True;emu.emu_stop();return
 r=pc-B
 if r==0xb4e5c:
  old=reg('rcx');n=reg('rdx');size=state['live'].pop(old-H);off=(state['used']+15)&~15;state['used']=off+n;assert state['used']<=0x200000
  u.mem_write(H+off,bytes(u.mem_read(old,min(size,n))));state['live'][off]=n;state['events'] += [4,old-H,n];ret(H+off);return
 if r==0xf514c:
  n=reg('rcx');off=(state['used']+15)&~15;state['used']=off+n;assert state['used']<=0x200000;state['live'][off]=n;state['events'] += [1,off,n];ret(H+off);return
 if r in [0xf5188,0x1027d0,0xf4f40,0xb4dd4]:
  off=reg('rcx')-H;assert off in state['live'],(hex(pc),hex(reg('rcx')));n=state['live'].pop(off);state['events'] += [2,off,n];ret();return
 if r==0x1099c0:
  x=bytes(u.mem_read(reg('rcx'),reg('r8')));y=bytes(u.mem_read(reg('rdx'),reg('r8')));ret((x>y)-(x<y));return
 if r==0x109620:
  if reg('r8'):u.mem_write(reg('rcx'),bytes([reg('rdx')&255])*reg('r8'))
  ret(reg('rcx'));return
 if r==0x108f80:
  if reg('r8'):u.mem_write(reg('rcx'),bytes(u.mem_read(reg('rdx'),reg('r8'))))
  ret(reg('rcx'));return
 assert B<=pc<B+len(raw),hex(pc)
u.hook_add(U.UC_HOOK_BLOCK,hook)
for stop in [0x1000,0x2bff2,0x2bff5,0x2fb11,0x2fb14]:u.hook_add(U.UC_HOOK_CODE,hook,begin=B+stop,end=B+stop)
def fault(emu,access,address,size,value,user):state['fault']={'pc':hex(reg('rip')),'address':hex(address),'access':access};return False
u.hook_add(U.UC_HOOK_MEM_INVALID,fault)

def vector(s,count,capacity):
 n=capacity*200
 if n:
  raw=s.alloc(n+(39 if n>=4096 else 0));data=((raw+39)&~31) if n>=4096 else raw
  if n>=4096:s.put(data-8,'<Q',raw)
  for i in range(count):s.b[data-H+i*200:data-H+(i+1)*200]=bytes([(i+17)&255])*200
  s.put(H+64,'<QQQ',data,data+count*200,data+n)
 else:data=0;s.put(H+64,'<QQQ',0,0,0)
 return data

def make(mode,kind,step,age,scenario):
 s=Seed();s.table(H,24);s.b[0x1000:0x1138]=bytes(312);s.b[0x1200:0x13e0]=bytes(480)
 if mode==2:
  data=vector(s,kind,step);ref=s.alloc(200);s.b[ref-H:ref-H+200]=bytes(range(200))
  if scenario and kind:ref=data+(0 if scenario==1 else kind-1)*200
  return s,[2,ref-H,0,0]
 vector(s,21 if scenario==6 else 0,21 if scenario==6 else 0)
 key=0x912300;now=100000;mesh=H+0x1000;shape=H+0x1200;count=16;index_count=18
 buf=s.alloc(16*count+index_count*4+32);old=s.alloc(16*count+index_count*4+32)
 for base in [buf,old]:
  for j in range(3*count):s.put(base+j*4,'<f',float(j)/4)
  s.put(base+count*12+4,'<18I',*[j%count for j in range(18)])
 s.put(shape+296,'<QQI',buf,buf,count);s.put(mesh+32,'<QI',old,count);s.put(mesh+296,'<QI',(now-age)&MASK,step)
 s.put(shape+152,'<I',kind);s.put(mesh+24,'<I',kind)
 # Headers have distinguishable byte values, but no accidental pointer words.
 s.b[0x1200+320:0x1200+456]=bytes(range(136))
 if kind==5:
  s.put(shape+416,'<QIB',buf+count*12+4,index_count,1);s.put(mesh+168,'<QI',old+count*12+4,index_count)
 else:
  s.put(shape+456,'<QQ',buf+count*12+4,buf+count*16+4);s.put(shape+428,'<I',count)
  s.put(mesh+208,'<QQI',old+count*12+4,old+count*16+4,count)
 if scenario==1:s.put(buf,'<f',-5.)
 if scenario==2:s.put(buf+count*12+4,'<I',12)
 if scenario==3:s.put(mesh+(40 if kind==5 else 224),'<I',count+1)
 if scenario==4:s.put(mesh+176,'<I',index_count+3)
 if scenario==5:s.node(H,key,24)
 return s,[mode,kind,key,now]

def original(seed,cfg):
 mode,kind,key,now=cfg;state.clear();state.update(used=seed.used,live=dict(seed.live),events=[],done=False)
 u.mem_write(H,bytes(seed.b));u.mem_write(S,bytes([0xa5])*0x100000);sp=S+0x70000;bp=sp+0x100
 for name in ['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:reg(name,0)
 reg('rsp',sp);reg('rbp',bp);reg('mxcsr',0x1f80);reg('eflags',0x202)
 if mode==2:
  reg('rcx',H+64);reg('rdx',H+kind);put(sp,'<Q',B+0x1000);entry=0x20310
 else:
  table=bp+(0x700 if mode else 0x920);queue=bp+(0xb0 if mode else 0xb8)
  u.mem_write(table,bytes(seed.b[:64]));u.mem_write(queue,bytes(seed.b[64:88]));put(bp-(0x68 if mode else 0x70),'<Q',key)
  reg('r14',H+0x1000);reg('rsi',H+0x1210);reg('r15',kind);reg('r12',now);entry=0x2be78 if mode else 0x2f997
 try:u.emu_start(B+entry,0,count=10000000)
 except (U.UcError,AssertionError):
  (a.output/'oracle-fault.json').write_text(json.dumps({'cfg':cfg,'state':state},indent=2));raise
 assert state['done'],hex(reg('rip'))
 if mode!=2:u.mem_write(H,bytes(u.mem_read(table,64)));u.mem_write(H+64,bytes(u.mem_read(queue,24)))
 out=bytearray(struct.pack('<4I',len(state['events'])//3,len(state['live']),0,0));out+=struct.pack('<'+'Q'*len(state['events']),*state['events']);out+=u.mem_read(H,88);out+=u.mem_read(H+0x1000,312);out+=u.mem_read(H+0x1200,480)
 for off,nbytes in sorted(state['live'].items()):out+=struct.pack('<QQ',off,nbytes)+u.mem_read(H+off,nbytes)
 return bytes(out)
cases=[(d,t,step,age,scenario) for d in [0,1] for t in [5,6] for step in [0,1,2,3,4,0xffffffff] for age in [999,1000,5000,40000,-1] for scenario in range(7)]
cases += [(2,n,capacity,0,alias) for n in [0,1,2,3,19,20,21,31,128] for capacity in [n,n+1,n+13] for alias in [0,1,2]]
rows=[];failures=[];compared=0;start=time.monotonic()
for case in cases:
 seed,cfg=make(*case);expected=original(seed,cfg);packed=C.create_string_buffer(bytes(seed.b[:seed.used]));live=[x for item in sorted(seed.live.items()) for x in item]
 out=C.create_string_buffer(0x240000);length=fn(packed,seed.used,(C.c_uint64*len(live))(*live),len(live)//2,(C.c_uint64*len(cfg))(*cfg),out)
 observed=out.raw[:length];ok=expected==observed;compared+=len(expected);row={'case':case,'match':ok};rows.append(row)
 if not ok:
  failures.append({**row,'expected_size':len(expected),'observed_size':len(observed),'diffs':[{'offset':i,'expected':expected[i:i+16].hex(),'observed':observed[i:i+16].hex()} for i in range(min(len(expected),len(observed))) if expected[i]!=observed[i]][:16]})
  (a.output/'expected.bin').write_bytes(expected);(a.output/'observed.bin').write_bytes(observed);break
 if len(rows)%256==0:print(json.dumps({'cases':len(rows),'mismatches':0}),flush=True)
result={'status':'FAIL' if failures else 'PASS','cases':len(rows),'planned':len(cases),'mismatches':len(failures),'bytes_compared':compared,'seconds':time.monotonic()-start,'scope':'both original existing-mesh scheduling branches and full200-byte vector incl grow/alias/aligned buffers; full heap,capacity,ownership and allocator order; not complete worker/application'}
for name,value in [('result',result),('rows',rows),('failures',failures)]: (a.output/(name+'.json')).write_text(json.dumps(value,indent=2))
print(json.dumps(result));raise SystemExit(bool(failures))
