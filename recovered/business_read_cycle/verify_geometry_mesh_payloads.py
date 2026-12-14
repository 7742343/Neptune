"""Both original mesh-payload read ranges with all original table helpers.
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
T=0x7d000000000
B,H,S=0x140000000,0x7c000000000,0x7f000000000;MASK=(1<<64)-1
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
for base,size in [(B,(len(raw)+4095)&~4095),(H,0x200000),(S,0x100000),(T,4096)]:u.mem_map(base,size)
u.mem_write(B,raw)
fn=C.CDLL(str(a.probe)).geometry_mesh_payloads_probe;fn.argtypes=[C.c_void_p,C.c_uint32,C.c_void_p,C.c_uint32,C.c_void_p,C.c_void_p];fn.restype=C.c_uint32
def bits(f):return struct.unpack('<I',struct.pack('<f',f))[0]
def h64(v):
 h=0xcbf29ce484222325
 for _ in range(8):h=((h^(v&255))*0x100000001b3)&MASK;v>>=8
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
 u.reg_write(r,v if n.lower().startswith('xmm') else v&MASK)
def get(p,f='<Q'):return struct.unpack(f,u.mem_read(p,struct.calcsize(f)))[0]
def put(p,f,*v):u.mem_write(p,struct.pack(f,*v))
def ret(v=0):sp=reg('rsp');reg('rip',get(sp));reg('rsp',sp+8);reg('rax',v)
def hook(emu,pc,size,user):
 if pc in [B+0x2b9ca,B+0x2f4e9]:state['done']=True;emu.emu_stop();return
 if pc==T+0x100:
  address,n,data,received=reg('rdx'),reg('r8')&0xffffffff,reg('r9'),get(reg('rsp')+40);assert n<=0x100000
  state['calls'] += [1,reg('rcx'),address,n,data-H];state['requests'].append((address,n,data,received))
  if state['cfg'][7]&1:put(B+0x2a49c8,'<H',0x8001)
  ret();return
 if pc==T+0x110:
  state['calls'] += [2,reg('rcx'),reg('rdx')&0xffffffff,0,0]
  for address,n,destination,received in state['requests']:
   mode=state['cfg'][6];count=n if mode==0 else n-1 if mode==1 else 0 if mode==2 else n+1
   if min(n,count):u.mem_write(destination,bytes(((address>>12)+i*37)&255 for i in range(min(n,count))))
   put(received,'<I',count)
  if state['cfg'][7]&2:put(B+0x28f054,'<I',0xabcdef98)
  ret();return
 if pc==T+0x120:state['calls'] += [3,reg('rcx'),reg('rdx')&0xffffffff,reg('r8')&0xffffffff,0];ret();return
 r=pc-B
 if r in [0xf514c,0xb46f0]:
  n=reg('rcx');off=(state['used']+15)&~15;state['used']=off+n;assert state['used']<=0x200000;state['live'][off]=n;state['events'] += [3 if r==0xb46f0 else 1,off,n];ret(H+off);return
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
for stop in [0x2b9ca,0x2f4e9]:u.hook_add(U.UC_HOOK_CODE,hook,begin=B+stop,end=B+stop)
def fault(emu,access,address,size,value,user):state['fault']={'pc':hex(reg('rip')),'address':hex(address),'access':access};return False
u.hook_add(U.UC_HOOK_MEM_INVALID,fault)
def make(dynamic,kind,scenario,n,mode):
 s=Seed()
 for i,sz in enumerate([480,24]):s.table(H+i*64,sz)
 for i in range(n):
  key=0x500000+i*4096;q,_=s.node(H,key,480);s.table(q+216,24)
  for j in range(i%3):s.node(q+216,0x600000+j*4096,24)
  shape_type=6 if scenario>=12 else 5
  s.put(q+32,'<B',i%2);s.put(q+152,'<I',shape_type);s.put(q+280,'<BI',0,0);s.put(q+284,'<I',96 if shape_type==5 else 136)
  s.put(q+336,'<QI',0x800000+i*4096,1)
  if shape_type==5:
   s.put(q+352,'<IIQQ',4+i,2+i,0x900000+i*4096,0xa00000+i*4096);s.put(q+388,'<3f',100.,200.,300.);s.put(q+412,'<B',2 if scenario==1 else 0)
   if scenario==2:s.put(q+280,'<B',1)
   if scenario==3:s.put(q+284,'<I',[0,95,96,97][i%4])
   if scenario==4:s.put(q+336,'<Q',[0,0x800001,0x1000,0xffff800000001000][i%4])
   if scenario==5:s.put(q+344,'<I',0)
   if scenario==6:s.put(q+360+(i%2)*8,'<Q',0)
   if scenario==7:s.put(q+352,'<I',[0,3,200001,0xffffffff][i%4])
   if scenario==8:s.put(q+356,'<I',[0,1,400001,0xffffffff][i%4])
   if scenario==9:s.put(q+388+(i%3)*4,'<I',[0x7fc12345,0x7f800000,bits(1e9),bits(-1e9)][i%4])
   if scenario==10:s.put(q+388+(i%3)*4,'<f',[50000.,50001.,-50001.,-1e8][i%4])
   if scenario==11:s.put(q+32,'<B',1);s.put(q+284,'<I',0);s.node(H+64,key,24)
  else:
   rows,cols=4+i,4;s.put(q+376,'<II',rows,cols);s.put(q+400,'<Q',0xb00000+i*4096);s.put(q+424,'<II',4,rows*cols)
   if scenario==13:s.put(q+284,'<I',[0,135,136,137][i%4])
   if scenario==14:s.put(q+336,'<Q',0)
   if scenario==15:s.put(q+344,'<I',0)
   if scenario==16:s.put(q+424,'<I',[0,1,3,5][i%4])
   if scenario==17:s.put(q+428,'<I',[0,15,1000001,0xffffffff][i%4])
   if scenario==18:s.put(q+400,'<Q',0)
   if scenario==19:s.put(q+376+(i%2)*4,'<I',[0,65536,0xffffffff][i%3])
   if scenario==20:s.put(q+428,'<I',rows*cols+1)
   if scenario==21:s.put(q+152,'<I',4)
   if scenario==22:s.put(q+280,'<B',1)
 cfg=[dynamic,0,kind,[0,0x8000,0xfedc,0xffff][mode],0x76543210,0x12345678,mode,3 if mode==3 else 0]
 return s,cfg

def original(seed,cfg):
 dynamic,_,kind,option,pid,handle,mode,mutation=cfg;state.clear();state.update(used=seed.used,live=dict(seed.live),events=[],calls=[],requests=[],cfg=cfg,done=False)
 u.mem_write(H,bytes(seed.b));u.mem_write(S,bytes([0xa5])*0x100000);sp=S+0x70000;bp=sp+0x100
 locations=[bp+(0xd0 if dynamic else 0xe0),bp+(0x3b0 if dynamic else 0x390)]
 for i,address in enumerate(locations):u.mem_write(address,bytes(seed.b[i*64:(i+1)*64]))
 owner=B+(0x2a49a8 if dynamic else 0x2a4998);put(owner,'<QII',handle,kind,kind);put(B+0x5e8ee0,'<I',kind)
 for slot,target in [(0x5eacc8,0x100),(0x5eb1f0,0x100),(0x5eace8,0x110),(0x5eb210,0x110),(0x5eacf8,0x120),(0x5eb220,0x120)]:put(B+slot,'<Q',T+target)
 put(B+0x28f054,'<I',pid);put(B+0x2a49c8,'<H',option)
 for name in ['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:reg(name,0)
 reg('rsp',sp);reg('rbp',bp);reg('rdi',owner);reg('xmm10',bits(50000.));reg('xmm12',int.from_bytes(struct.pack('<4I',*[0x7fffffff]*4),'little'));reg('xmm13',int.from_bytes(struct.pack('<4f',*[1e9]*4),'little'));reg('mxcsr',0x9fc0 if mode==3 else 0x1f80);reg('eflags',0x202)
 try:u.emu_start(B+(0x2b58d if dynamic else 0x2f0ac),0,count=20000000)
 except (U.UcError,AssertionError):
  (a.output/'oracle-fault.json').write_text(json.dumps({'cfg':cfg,'state':state},indent=2));raise
 assert state['done'],hex(reg('rip'))
 for i,address in enumerate(locations):u.mem_write(H+i*64,bytes(u.mem_read(address,64)))
 out=bytearray(struct.pack('<4I',len(state['events'])//3,len(state['live']),2,0));out+=struct.pack('<'+'Q'*len(state['events']),*state['events'])
 out+=struct.pack('<4I',len(state['calls'])//5,get(B+0x2a49c8,'<H'),get(B+0x28f054,'<I'),0)+struct.pack('<'+'Q'*len(state['calls']),*state['calls']);out+=u.mem_read(H,128)
 for off,nbytes in sorted(state['live'].items()):out+=struct.pack('<QQ',off,nbytes)+u.mem_read(H+off,nbytes)
 return bytes(out)
cases=[(d,k,s,n,m) for d in [0,1] for k in [0,1] for s in range(23) for n in [0,1,9] for m in [0,1,2,3]]
rows=[];failures=[];compared=0;api_calls=0;start=time.monotonic()
for dynamic,kind,scenario,n,mode in cases:
 seed,cfg=make(dynamic,kind,scenario,n,mode);expected=original(seed,cfg);api_calls+=len(state['calls'])//5;packed=C.create_string_buffer(bytes(seed.b[:seed.used]));live=[x for item in sorted(seed.live.items()) for x in item]
 live_arg=(C.c_uint64*len(live))(*live);cfg_arg=(C.c_uint64*len(cfg))(*cfg);out=C.create_string_buffer(0x240000)
 length=fn(packed,seed.used,live_arg,len(live)//2,cfg_arg,out);observed=out.raw[:length];ok=expected==observed;compared+=len(expected);row={'dynamic':dynamic,'kind':kind,'scenario':scenario,'shapes':n,'mode':mode,'match':ok};rows.append(row)
 if not ok:
  diffs=[{'offset':i,'expected':expected[i:i+16].hex(),'observed':observed[i:i+16].hex()} for i in range(min(len(expected),len(observed))) if expected[i]!=observed[i]]
  failures.append({**row,'expected_size':len(expected),'observed_size':len(observed),'differences':diffs[:16]});(a.output/'expected.bin').write_bytes(expected);(a.output/'observed.bin').write_bytes(observed);break
 if len(rows)%128==0:print(json.dumps({'cases':len(rows),'mismatches':0}),flush=True)
result={'status':'FAIL' if failures else 'PASS','cases':len(rows),'planned':len(cases),'mismatches':len(failures),'api_calls':api_calls,'bytes_compared':compared,'seconds':time.monotonic()-start,'scope':'both original mesh-payload read ranges; original helpers; full heap/alloc/free/API calls incl short reads; explicit inputs; not complete worker/DMA/application'}
for name,value in [('result',result),('rows',rows),('failures',failures)]: (a.output/(name+'.json')).write_text(json.dumps(value,indent=2))
print(json.dumps(result));raise SystemExit(bool(failures))
