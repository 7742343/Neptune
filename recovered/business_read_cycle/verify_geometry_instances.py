"""Both original instance-preparation ranges, original math/PRNG/table helpers.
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
fn=C.CDLL(str(a.probe)).geometry_instances_probe;fn.argtypes=[C.c_void_p,C.c_uint32,C.c_void_p,C.c_uint32,C.c_void_p,C.c_void_p];fn.restype=C.c_uint32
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
 if pc in [B+0x2b27d,B+0x2ed99]:state['done']=True;emu.emu_stop();return
 r=pc-B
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
for stop in [0x2b27d,0x2ed99]:u.hook_add(U.UC_HOOK_CODE,hook,begin=B+stop,end=B+stop)
def fault(emu,access,address,size,value,user):state['fault']={'pc':hex(reg('rip')),'address':hex(address),'access':access};return False
u.hook_add(U.UC_HOOK_MEM_INVALID,fault)
def make(dynamic,shifted,scenario,n,csr):
 s=Seed();origin=[100.,-200.,0.];radius=1e8;now=100000
 for i,sz in enumerate([160,48,208,144,480,144,56,32]):s.table(H+i*64,sz)
 for i in range(n):
  body=0x700000+i*4096;b,_=s.node(H,body,160);s.put(b+32,'<Q',0x900000+i*4096);s.put(b+144,'<I',112)
  pos=[float(2+i),float(3+i),float(4+i)];s.put(b+80,'<7f',0.,0.,0.,1.,*pos);s.put(b+112,'<7f',0.,0.,0.,1.,0.,0.,0.)
  group,_=s.node(H+64,body,48);count=0 if scenario==3 else 1+i%4;data=s.alloc(count*8) if count else 0;s.put(group+24,'<QQQ',data,data+count*8,data+count*8)
  if scenario==2:s.put(b+144,'<I',[0,111,112,113][i%4])
  if scenario==4:s.put(b+32,'<Q',[0,0x900001,0xffff800000100000,0x1000][i%4])
  if scenario==5:s.put(b+80+(i%7)*4,'<I',[0x7fc12345,0x7f800000,0x4e6e6b28,0xce6e6b28][i%4])
  if scenario==6:s.put(b+96,'<3I',0,0,0)
  if scenario==7:s.put(b+96,'<3I',0x80000000,0,0)
  if scenario in [8,17]:s.put(b+80,'<4f',.25,-.5,.125,.75);s.put(b+112,'<7f',.125,.25,-.5,.875,4.,-3.,2.)
  for j in range(count):
   key=0x500000+(i*4+j)*4096
   if scenario==16 and j%2:key-=4096
   s.put(data+j*8,'<Q',0 if scenario==9 else key)
   if scenario==18:continue
   q,_=s.node(H+128,key,208);s.put(q+32,'<BBBBI',1,0,0,0,160);s.put(q+112,'<7f',0.,0.,0.,1.,0.,0.,0.)
   kind=6 if scenario==1 or (scenario==17 and j%2) else 5
   if scenario==19:kind=4
   s.put(q+152,'<I',kind);s.put(q+156,'<7f',1.,2.,3.,1.,10.,50.,1.)
   if scenario==8:s.put(q+112,'<7f',-.25,.5,.125,.875,5.,-6.,7.)
   if scenario in [10,11,12,13,15,16]:
    s.put(q+33,'<BB',1,0 if scenario==11 else 1)
    old,new=s.node(H+256,key,480)
    if new:s.table(old+216,24)
    s.b[old-H+48:old-H+208]=s.b[q-H+48:q-H+208]
    cached,_=s.node(H+192,(body,key),144,True);s.put(cached+32,'<7f',0.,0.,0.,1.,*[pos[k]+(origin[k] if shifted else 0.) for k in range(3)])
    if scenario in [12,13]:s.put(cached+48,'<f',-999.)
    if scenario==15:s.put(b+32,'<Q',0)
    if scenario==16:
     s.put(b+32,'<Q',0);s.node(H+448,(body,key),32,True)
   if scenario==17:
    prev,_=s.node(H+320,(body,key),144,True);s.b[prev-H+32:prev-H+144]=bytes([0x5a])*112
 if scenario in [13,14]:radius=1.
 if scenario==20:radius=float('nan')
 if scenario==21:radius=float('inf')
 if scenario==22:radius=13.
 cfg=[dynamic,shifted,now,bits(0.),bits(0.),bits(radius),0x34567890,*map(bits,origin),csr]
 return s,cfg
def original(seed,cfg):
 dynamic,shifted,now,x,y,radius,seed_value,ox,oy,oz,csr=cfg;state.clear();state.update(used=seed.used,live=dict(seed.live),events=[],done=False)
 u.mem_write(H,bytes(seed.b));u.mem_write(S,bytes([0xa5])*0x100000);sp=S+0x70000;bp=sp+0x100
 locations=([bp+0x470,bp+0x3f0,bp+0x330,B+0x2a4ce0,B+0x2a4ae0,bp+0x170,bp+0x6c0,bp+0x740] if dynamic else
 [bp+0x450,bp+0x3d0,bp+0x260,B+0x2a4c20,B+0x2a4b20,bp+0x140,bp+0x660,bp+0x6a0])
 for i,address in enumerate(locations):u.mem_write(address,bytes(seed.b[i*64:(i+1)*64]))
 for name in ['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:reg(name,0)
 reg('rsp',sp);reg('rbp',bp);reg('r15',shifted);reg('xmm6',x);reg('xmm7',y);reg('xmm8',radius);reg('xmm12',int.from_bytes(struct.pack('<4I',*[0x7fffffff]*4),'little'));reg('xmm13',int.from_bytes(struct.pack('<4f',*[1e9]*4),'little'));reg('mxcsr',csr);reg('eflags',0x202)
 put(sp+0x40,'<B',shifted);put(sp+(0x50 if dynamic else 0x58),'<Q',now);put(bp+(0x28 if dynamic else 0x20),'<III',oz,ox,oy);put(B+0x5ea9e0,'<I',seed_value)
 try:u.emu_start(B+(0x2ac94 if dynamic else 0x2e7d1),0,count=20000000)
 except (U.UcError,AssertionError):
  (a.output/'oracle-fault.json').write_text(json.dumps({'cfg':cfg,'state':state},indent=2));raise
 assert state['done'],hex(reg('rip'))
 for i,address in enumerate(locations):u.mem_write(H+i*64,bytes(u.mem_read(address,64)))
 head=get(H+6*64+8);node=get(head)
 while node!=head:put(node+52,'<I',0);node=get(node)
 out=bytearray(struct.pack('<4I',len(state['events'])//3,len(state['live']),8,get(B+0x5ea9e0,'<I')));out+=struct.pack('<'+'Q'*len(state['events']),*state['events']);out+=u.mem_read(H,512)
 for off,nbytes in sorted(state['live'].items()):out+=struct.pack('<QQ',off,nbytes)+u.mem_read(H+off,nbytes)
 return bytes(out)
cases=[(d,sh,s,n,csr) for d in [0,1] for sh in [0,1] for s in range(23) for n in [0,1,9,65] for csr in [0x1f80,0x9fc0]]
rows=[];failures=[];compared=0;start=time.monotonic()
for dynamic,shifted,scenario,n,csr in cases:
 seed,cfg=make(dynamic,shifted,scenario,n,csr);expected=original(seed,cfg);packed=C.create_string_buffer(bytes(seed.b[:seed.used]));live=[x for item in sorted(seed.live.items()) for x in item]
 live_arg=(C.c_uint64*len(live))(*live);cfg_arg=(C.c_uint64*len(cfg))(*cfg);out=C.create_string_buffer(0x240000)
 length=fn(packed,seed.used,live_arg,len(live)//2,cfg_arg,out);observed=out.raw[:length];ok=expected==observed;compared+=len(expected);row={'dynamic':dynamic,'shifted':shifted,'scenario':scenario,'bodies':n,'mxcsr':csr,'match':ok};rows.append(row)
 if not ok:
  diffs=[{'offset':i,'expected':expected[i:i+16].hex(),'observed':observed[i:i+16].hex()} for i in range(min(len(expected),len(observed))) if expected[i]!=observed[i]]
  failures.append({**row,'expected_size':len(expected),'observed_size':len(observed),'differences':diffs[:16]});(a.output/'expected.bin').write_bytes(expected);(a.output/'observed.bin').write_bytes(observed);break
 if len(rows)%128==0:print(json.dumps({'cases':len(rows),'mismatches':0}),flush=True)
result={'status':'FAIL' if failures else 'PASS','cases':len(rows),'planned':len(cases),'mismatches':len(failures),'bytes_compared':compared,'seconds':time.monotonic()-start,'scope':'both original instance-preparation ranges; original math,PRNG,table helpers; full heap/alloc/free order except proven expiry padding52..55; explicit input graphs; not complete worker/DMA/application'}
for name,value in [('result',result),('rows',rows),('failures',failures)]: (a.output/(name+'.json')).write_text(json.dumps(value,indent=2))
print(json.dumps(result));raise SystemExit(bool(failures))
