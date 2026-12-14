"""EB2: both original populated pair-selection ranges and all native helpers.
Input is an explicit owned table/heap graph, not a DMA/game simulation.
"""
from pathlib import Path
import argparse,ctypes as C,hashlib,json,math,socket,struct,sys,time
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
fn=C.CDLL(str(a.probe)).geometry_body_stage_probe;fn.argtypes=[C.c_void_p,C.c_uint32,C.c_void_p,C.c_uint32,C.c_void_p,C.c_void_p];fn.restype=C.c_uint32
def bits(f):return struct.unpack('<I',struct.pack('<f',f))[0]
def h64(v):
 h=0xcbf29ce484222325
 for _ in range(8):h=((h^(v&255))*0x100000001b3)&MASK;v>>=8
 return h
def hpair(k):return ((h64(k[1])<<16)^h64(k[0]))&MASK
class Seed:
 def __init__(self):self.b=bytearray(b'\xa5'*0x200000);self.used=0x4000;self.live={};self.nodes={}
 def put(self,p,f,*v):struct.pack_into(f,self.b,p-H,*v)
 def get(self,p,f='<Q'):return struct.unpack_from(f,self.b,p-H)[0]
 def alloc(self,n):
  off=(self.used+15)&~15;self.used=off+n;self.live[off]=n;return H+off
 def table(self,p,n):
  head=self.alloc(n);buckets=self.alloc(128);self.put(head,'<QQ',head,head);self.put(buckets,'<16Q',*[head]*16);self.put(p,'<fIQQQQQQQ',1.,0xa5a5a5a5,head,0,buckets,buckets+128,buckets+128,7,8)
 def node(self,table,key,n,pair=False):
  if (table,key) in self.nodes:return self.nodes[table,key],False
  q=self.alloc(n);self.put(q+16,'<QQ' if pair else '<Q',*(key if pair else (key,)))
  if n>32:self.b[q-H+32:q-H+n]=bytes(n-32)
  head=self.get(table+8);bucket=(hpair(key) if pair else h64(key))&7;buckets=self.get(table+24);first=self.get(buckets+bucket*16);last=self.get(buckets+bucket*16+8)
  before=first;prev=self.get(before+8);self.put(q,'<QQ',before,prev);self.put(prev,'<Q',q);self.put(before+8,'<Q',q);self.put(table+16,'<Q',self.get(table+16)+1)
  self.put(buckets+bucket*16,'<Q',q)
  if last==head:self.put(buckets+bucket*16+8,'<Q',q)
  self.nodes[table,key]=q;return q,True
state={}
def reg(n,v=None):
 r=getattr(X,'UC_X86_REG_'+n.upper())
 if v is None:return u.reg_read(r)
 u.reg_write(r,v&MASK)
def get(p,f='<Q'):return struct.unpack(f,u.mem_read(p,struct.calcsize(f)))[0]
def put(p,f,*v):u.mem_write(p,struct.pack(f,*v))
def ret(v=0):sp=reg('rsp');reg('rip',get(sp));reg('rsp',sp+8);reg('rax',v)
def hook(emu,pc,size,user):
 if pc in [B+0x2aa7f,B+0x2e5c7]:state['done']=True;emu.emu_stop();return
 r=pc-B
 if r==0xf514c:
  n=reg('rcx');off=(state['used']+15)&~15;state['used']=off+n;assert state['used']<=0x200000;state['live'][off]=n;state['events'] += [1,off,n];ret(H+off);return
 if r in [0xf5188,0x1027d0,0xf4f40,0xb4dd4]:
  off=reg('rcx')-H;assert off in state['live'],(hex(pc),hex(reg('rcx')));n=state['live'].pop(off);state['events'] += [2,off,n];ret();return
 if r==0x109620:
  if reg('r8'):u.mem_write(reg('rcx'),bytes([reg('rdx')&255])*reg('r8'))
  ret(reg('rcx'));return
 if r==0x108f80:
  if reg('r8'):u.mem_write(reg('rcx'),bytes(u.mem_read(reg('rdx'),reg('r8'))))
  ret(reg('rcx'));return
 assert B<=pc<B+len(raw),hex(pc)
u.hook_add(U.UC_HOOK_BLOCK,hook)
for stop in [0x2aa7f,0x2e5c7]:u.hook_add(U.UC_HOOK_CODE,hook,begin=B+stop,end=B+stop)
def fault(emu,access,address,size,value,user):state['fault']={'pc':hex(reg('rip')),'address':hex(address),'access':access};return False
u.hook_add(U.UC_HOOK_MEM_INVALID,fault)

def make(dynamic,scenario,n,load):
 s=Seed()
 for i,sz in enumerate([208,48,32,56,160,480]):s.table(H+i*64,sz)
 s.put(H+256,'<f',load);s.put(H,'<f',load)
 for i in range(n):
  body=0x700000+i*4096;group,_=s.node(H+64,body,48);count=0 if scenario==0 else 1+i%9;data=s.alloc(count*8) if count else 0;s.put(group+24,'<QQQ',data,data+count*8,data+count*8)
  for j in range(count):
   key=0 if scenario==1 and j%3==0 else 0x500000+(i*9+j)*4096;s.put(data+j*8,'<Q',key)
   if scenario!=2 or j%3:
    q,_=s.node(H,key,208);s.put(q+32,'<B',0 if scenario==3 else 1 if scenario==4 else (i+j)%2)
  if scenario==5 and i%3==0:
   q,_=s.node(H+256,body,160);s.b[q-H+32:q-H+160]=bytes((j*13+i)&255 for j in range(128))
 return s,[dynamic,n,0,bits(load)]
def original(seed,cfg):
 dynamic=cfg[0];state.clear();state.update(used=seed.used,live=dict(seed.live),events=[],done=False);u.mem_write(H,bytes(seed.b));u.mem_write(S,bytes([0xa5])*0x100000);sp=S+0x70000;bp=S+0x70100
 locations=[bp+(0x330 if dynamic else 0x260),bp+(0x3f0 if dynamic else 0x3d0),H+128,H+192,bp+(0x470 if dynamic else 0x450),H+320]
 for i,address in enumerate(locations):u.mem_write(address,bytes(seed.b[i*64:(i+1)*64]))
 for name in ['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:reg(name,0)
 reg('rsp',sp);reg('rbp',bp);reg('mxcsr',0x1f80);reg('eflags',0x202)
 try:u.emu_start(B+(0x2a9c5 if dynamic else 0x2e50e),0,count=20000000)
 except (U.UcError,AssertionError):
  (a.output/'oracle-fault.json').write_text(json.dumps({'cfg':cfg,'state':state},indent=2));raise
 assert state['done'],hex(reg('rip'))
 for i,address in enumerate(locations):u.mem_write(H+i*64,bytes(u.mem_read(address,64)))
 out=bytearray(struct.pack('<4I',len(state['events'])//3,len(state['live']),6,0));out+=struct.pack('<'+'Q'*len(state['events']),*state['events']);out+=u.mem_read(H,384)
 for off,nbytes in sorted(state['live'].items()):out+=struct.pack('<QQ',off,nbytes)+u.mem_read(H+off,nbytes)
 return bytes(out)
cases=[(d,s,n,load) for d in [0,1] for s in range(6) for n in [0,1,8,9,65,129] for load in [0.5,1.,2.]]
rows=[];failures=[];compared=0;start=time.monotonic()
for dynamic,scenario,n,load in cases:
 seed,cfg=make(dynamic,scenario,n,load);expected=original(seed,cfg);packed=C.create_string_buffer(bytes(seed.b[:seed.used]));live=[x for item in sorted(seed.live.items()) for x in item]
 live_arg=(C.c_uint64*len(live))(*live);cfg_arg=(C.c_uint64*len(cfg))(*cfg);out=C.create_string_buffer(0x240000)
 length=fn(packed,seed.used,live_arg,len(live)//2,cfg_arg,out);observed=out.raw[:length];ok=expected==observed;compared+=len(expected);row={'dynamic':dynamic,'scenario':scenario,'groups':n,'load':load,'match':ok};rows.append(row)
 if not ok:
  diffs=[{'offset':i,'expected':expected[i:i+16].hex(),'observed':observed[i:i+16].hex()} for i in range(min(len(expected),len(observed))) if expected[i]!=observed[i]]
  failures.append({**row,'expected_size':len(expected),'observed_size':len(observed),'differences':diffs[:16]});(a.output/'expected.bin').write_bytes(expected);(a.output/'observed.bin').write_bytes(observed);break
 if len(rows)%64==0:print(json.dumps({'cases':len(rows),'mismatches':0}),flush=True)
result={'status':'FAIL' if failures else 'PASS','cases':len(rows),'mismatches':len(failures),'bytes_compared':compared,'seconds':time.monotonic()-start,'scope':'both native body-request planning ranges; original reserve/rehash, insert and vector reference mutations; full heap and allocation order; CRT allocation and byte APIs only; not full worker/DMA/application acceptance'}
for name,value in [('result',result),('rows',rows),('failures',failures)]: (a.output/(name+'.json')).write_text(json.dumps(value,indent=2))
print(json.dumps(result));raise SystemExit(bool(failures))
