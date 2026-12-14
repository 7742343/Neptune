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
fn=C.CDLL(str(a.probe)).geometry_retirement_probe;fn.argtypes=[C.c_void_p,C.c_uint32,C.c_void_p,C.c_uint32,C.c_void_p,C.c_void_p];fn.restype=C.c_uint32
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
  head=self.get(table+8);bucket=(hpair(key) if pair else h32(key) if key32 else h64(key))&self.get(table+48);buckets=self.get(table+24);first=self.get(buckets+bucket*16);last=self.get(buckets+bucket*16+8)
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
 if pc in [B+0x1000,B+0x2c73b,B+0x3025c]:state['done']=True;emu.emu_stop();return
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
for stop in [0x1000,0x2c73b,0x3025c]:u.hook_add(U.UC_HOOK_CODE,hook,begin=B+stop,end=B+stop)
def fault(emu,access,address,size,value,user):state['fault']={'pc':hex(reg('rip')),'address':hex(address),'access':access};return False
u.hook_add(U.UC_HOOK_MEM_INVALID,fault)



def vector(s,p,n,capacity,width):
 if capacity:
  nbytes=capacity*width;raw=s.alloc(nbytes+(39 if nbytes>=4096 else 0));q=(raw+39)&~31 if nbytes>=4096 else raw
  if nbytes>=4096:s.put(q-8,'<Q',raw)
  s.put(p,'<QQQ',q,q+n*width,q+capacity*width)
 else:q=0;s.put(p,'<QQQ',0,0,0)
 return q

def make(case):
 mode,dynamic,n,scenario=case;s=Seed()
 for i,size in enumerate([40,144,480,144,24,32,312]):s.table(H+i*64,size)
 s.put(H+448,'<3Q',0,0,0);s.put(H+480,'<3Q',3,7,MASK);s.put(H+544,'<3Q',0,0,0)
 cfg=[mode,0,0,0,0,0,0,dynamic]
 if mode in [0,1]:
  vs=0 if mode==1 else n;cap=[vs,vs+3,vs][scenario%3];q=vector(s,H+448,vs,cap,16)
  for i in range(vs):s.put(q+16*i,'<IIQ',i,0xcafe0000+i,0x79000000000+i)
  count=9 if mode==0 else n;items=[]
  for i in range(count):
   key=(0x700000+i*4096,0x500000+(i%5)*4096);node,_=s.node(H+64,key,144,pair=True);shape,fresh=s.node(H+128,key[1],480)
   if fresh:s.table(shape+216,24)
   if scenario!=4 or i%2:s.node(shape+216,key[0],24)
   if scenario!=3 or i%2:s.node(H,i+1024,40,key32=True)
   s.node(H+192,key,144,pair=True)
   s.put(node+112,'<Q',0x79000000000+i);s.put(node+120,'<II',i+1024,5 if i%2==0 else 6);s.put(node+136,'<Q',124 if i%3==0 else 123)
   xy=[(13.,14.),(14.,14.),(12.,14.),(float('nan'),2.),(float('inf'),2.),(10.,10.)][i%6];s.put(node+96,'<3f',*xy,1.e20)
   if scenario in [1,2,4] and i%7==1:s.node(H+256,key[1],24)
   if scenario in [2,3,4] and i%7==2:s.node(H+320,key,32,pair=True)
   items.append((node,shape))
  if mode==0:
   node,shape=items[scenario%9];s.put(H+512,'<Q',node);cfg[1]=[0,1,2,3,255][scenario];cfg[2]=node-H;cfg[3]=shape-H
  else:
   cfg[1]=123;cfg[2]=scenario%2;cfg[3:7]=[bits(10.),bits(10.),bits(-20.),bits(25. if scenario!=4 else float('nan'))]
 elif mode in [2,3,4,5]:
  def payload(p,refs,tag):
   s.b[p-H:p-H+288]=bytes((i*13+tag)&255 for i in range(288));s.table(p+208,24)
   for i in range(refs):s.node(p+208,0x500000+i*127,24)
  source=s.alloc(288);payload(source,scenario*4,31);cfg[2]=source-H
  if mode==2:pass
  elif mode==4:
   for i in range(n):
    mesh,_=s.node(H+384,0x800000+i*4096,312);payload(mesh+24,scenario*4,41+i)
   s.put(H+512,'<Q',mesh)
  else:
   q=vector(s,H+544,n,n,288)
   for i in range(n):payload(q+i*288,(i%3)*2,7+i)
   if mode==3:
    cfg[1]=n if scenario%2==0 else n//2
    if n and scenario>=2:cfg[2]=q+(n//2)*288-H
 return s,cfg

def original(seed,cfg):
 mode,reason,source,shape,_,_,_,dynamic=cfg;state.clear();state.update(used=seed.used,live=dict(seed.live),events=[],done=False)
 u.mem_write(H,bytes(seed.b));u.mem_write(S,bytes([0xa5])*0x100000);sp=S+0x70000;bp=sp+0x100
 for name in ['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:reg(name,0)
 reg('rsp',sp);reg('rbp',bp);put(sp,'<Q',B+0x1000);reg('mxcsr',0x1f80);reg('eflags',0x202);locations=[]
 if mode==0:
  locations=[(H,B+(0x2a4be0 if dynamic else 0x2a4b60),64),(H+64,B+(0x2a4ce0 if dynamic else 0x2a4c20),64)]
  ctx=S+0x60000;put(ctx,'<7Q',H+448,H+source+32,H+shape+32,H+512,H+480,H+488,H+496);reg('rcx',ctx);reg('rdx',reason);entry=0x25458 if dynamic else 0x25514
 elif mode==1:
  locations=[(H,B+(0x2a4be0 if dynamic else 0x2a4b60),64),(H+64,B+(0x2a4ce0 if dynamic else 0x2a4c20),64),(H+128,B+(0x2a4ae0 if dynamic else 0x2a4b20),64),(H+192,bp+(0x170 if dynamic else 0x140),64),(H+256,bp+(0x3b0 if dynamic else 0x390),64),(H+320,bp+(0x740 if dynamic else 0x6a0),64),(H+448,bp+(0x78 if dynamic else 0x80),24)]
  reg('rsi',source);reg('r12',reason);reg('xmm9',cfg[6]);put(bp+(0x110 if dynamic else 0x120),'<3I',*cfg[3:6]);entry=0x2aaf0 if dynamic else 0x2e638
 elif mode==2:reg('rcx',H+1024);reg('rdx',H+source);entry=0x24174
 elif mode==3:reg('rcx',H+544);reg('rdx',get(H+544)+reason*288);reg('r8',H+source);entry=0x20920
 elif mode==4:reg('rcx',H+384);reg('rdx',get(H+512));entry=0x2704c
 else:
  for ptr in range(get(H+544),get(H+552),288):
   reg('rcx',ptr);reg('rsp',sp);put(sp,'<Q',B+0x1000);state['done']=False;u.emu_start(B+0x24b08,0,count=20000000);assert state['done']
  put(H+552,'<Q',get(H+544));entry=None
 for src,dst,size in locations:u.mem_write(dst,bytes(u.mem_read(src,size)))
 if entry is not None:
  u.emu_start(B+entry,0,count=20000000);assert state['done'],hex(reg('rip'))
 for src,dst,size in locations:u.mem_write(src,bytes(u.mem_read(dst,size)))
 if mode==1:
  offsets=[0xa78,0xa80,0xa88] if dynamic else [0xa68,0xa60,0xa58]
  put(H+480,'<3Q',*[get(bp+x) for x in offsets])
 if mode==4:put(H+512,'<Q',reg('rax'))
 out=bytearray(struct.pack('<4I',len(state['events'])//3,len(state['live']),4,0));out+=struct.pack('<'+'Q'*len(state['events']),*state['events']);out+=u.mem_read(H,1408)
 for off,n in sorted(state['live'].items()):out+=struct.pack('<QQ',off,n)+u.mem_read(H+off,n)
 return bytes(out)
cases=[(0,d,n,s) for d in [0,1] for n in [0,1,8,255,256,300] for s in range(5)]
cases +=[(1,d,n,s) for d in [0,1] for n in [0,1,8,33,257] for s in range(5)]
cases +=[(m,0,n,s) for m in [2,3,4,5] for n in ([1,9,65] if m==4 else [0,1,3,14,15]) for s in range(5)]
rows=[];failures=[];compared=0;start=time.monotonic()
for case in cases:
 seed,cfg=make(case);expected=original(seed,cfg);packed=C.create_string_buffer(bytes(seed.b[:seed.used]));live=[x for item in sorted(seed.live.items()) for x in item]
 out=C.create_string_buffer(0x240000);length=fn(packed,seed.used,(C.c_uint64*len(live))(*live),len(live)//2,(C.c_uint64*len(cfg))(*cfg),out)
 observed=out.raw[:length];ok=expected==observed;compared+=len(expected);row={'case':case,'match':ok};rows.append(row)
 if not ok:
  failures.append({**row,'expected_size':len(expected),'observed_size':len(observed),'diffs':[{'offset':i,'expected':expected[i:i+16].hex(),'observed':observed[i:i+16].hex()} for i in range(min(len(expected),len(observed))) if expected[i]!=observed[i]][:16]})
  (a.output/'expected.bin').write_bytes(expected);(a.output/'observed.bin').write_bytes(observed);break
result={'status':'FAIL' if failures else 'PASS','cases':len(rows),'planned':len(cases),'mismatches':len(failures),'bytes_compared':compared,'seconds':time.monotonic()-start,'scope':'original25458/25514 removals,whole cached selection,24174 deep copy,20920 copy/move growth+alias,2704C nested mesh erase;full live heap+allocator order;not full application'}
for name,value in [('result',result),('rows',rows),('failures',failures)]: (a.output/(name+'.json')).write_text(json.dumps(value,indent=2))
print(json.dumps(result));raise SystemExit(bool(failures))
