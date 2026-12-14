"""EB2 original3126C/21E38/22238/22A44 against unchanged recovered source."""
from pathlib import Path
import argparse,ctypes as C,hashlib,json,socket,struct,sys,time
assert socket.gethostname().upper()=='PC-20260922EB2'
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for name in ['image','probe','output']:p.add_argument('--'+name,type=Path,required=True)
a=p.parse_args();assert not a.output.exists();a.output.mkdir()
raw=a.image.read_bytes();assert hashlib.sha256(raw).hexdigest()=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
B,H,P,S,T=0x140000000,0x7c000000000,0x7d000000000,0x7e000000000,0x7f000000000
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
for base,size in [(B,(len(raw)+4095)&~4095),(H,0x800000),(P,0x10000),(S,0x100000),(T,4096)]:u.mem_map(base,size)
u.mem_write(B,raw)
fn=C.CDLL(str(a.probe)).geometry_registration_probe;fn.argtypes=[C.c_uint32,C.c_uint32,C.c_uint32,C.c_float,C.c_void_p];fn.restype=C.c_uint32
state={}
def reg(name,value=None):
 r=getattr(X,'UC_X86_REG_'+name.upper())
 if value is None:return u.reg_read(r)
 u.reg_write(r,value)
def get(p,fmt='<Q'):return struct.unpack(fmt,u.mem_read(p,struct.calcsize(fmt)))[0]
def put(p,fmt,*values):u.mem_write(p,struct.pack(fmt,*values))
def ret(value=None):
 sp=reg('rsp');reg('rip',get(sp));reg('rsp',sp+8)
 if value is not None:reg('rax',value)
def hook(emu,pc,size,user):
 if pc==T:state['returned']=True;emu.emu_stop();return
 if pc in [B+0xf514c,B+0xb46f0]:
  n=reg('rcx');offset=(state['used']+15)&~15;state['used']=offset+n;assert state['used']<=0x800000
  ptr=H+offset;state['live'][ptr]=n;state['events'].append((1,offset,n));ret(ptr);return
 if pc in [B+0xf5188,B+0xb4dd4]:
  ptr=reg('rcx');assert ptr in state['live'],hex(ptr)
  state['events'].append((2,ptr-H,state['live'].pop(ptr)));ret();return
 # Execute original native CRT callees too (including FF7D0 ceil dispatch).
 # Only owned allocation boundaries above are modeled; no native return stub.
 if B+0x1000<=pc<B+0x10b000:return
 state['unexpected']=hex(pc);emu.emu_stop()
u.hook_add(U.UC_HOOK_BLOCK,hook)
def call(rva,rcx,rdx=0,r8=0,r9=0):
 for name in ['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:reg(name,0)
 for name,value in [('rcx',rcx),('rdx',rdx),('r8',r8),('r9',r9),('rsp',S+0x80008),('eflags',0x202),('mxcsr',0x1f80)]:reg(name,value)
 put(reg('rsp'),'<Q',T);state['returned']=False
 u.emu_start(B+rva,0,count=6000000)
 assert state['returned'],state.get('unexpected',hex(reg('rip')))
def original(mode,n,seed,load):
 state.clear();state.update(used=0,live={},events=[],returned=False)
 u.mem_write(H,b'\xa5'*0x800000);u.mem_write(P,b'\xa5'*0x10000);u.mem_write(S,bytes(0x100000))
 tables=[B+0x2a4ba0,B+0x2a4c60] if mode==0 else [P]
 for table in tables:
  u.mem_write(table,b'\xa5'*64);put(P+0x80,'<I',0);call(0x2371c if mode<2 else 0x2369c,table,P+0x80)
  if mode:put(table,'<f',load)
 returns=[]
 if mode==0:
  call(0x3126c,0)
  for table in tables:
   head=get(table+8);group=get(head)
   while group!=head:
    inner=group+24;sentinel=get(inner+8);chunk=get(sentinel)
    while chunk!=sentinel:put(chunk+36,'<I',0);chunk=get(chunk)
    group=get(group)
 else:
  for i in range(n):
   key=(((i-i//7)*0x9e3779b1)^seed)&0xffffffff;put(P+0x200,'<I',key)
   put(P+0x220,'<QII',0x12340000+i*32,i*3,0xbeef0000|i)
   call({1:0x21e38,2:0x22238,3:0x22a44}[mode],P,P+0x100,P+0x200,P+0x220)
   returns.append((get(P+0x100)-H,get(P+0x108,'<B')))
 out=struct.pack('<IIII',len(state['events']),len(state['live']),len(tables),len(returns))
 out+=b''.join(struct.pack('<QQQ',*e) for e in state['events'])
 out+=b''.join(bytes(u.mem_read(t,64)) for t in tables)
 out+=b''.join(struct.pack('<QQ',*r) for r in returns)
 for ptr,size in sorted(state['live'].items()):out+=struct.pack('<QQ',ptr-H,size)+bytes(u.mem_read(ptr,size))
 return out
cases=[(0,0,0,1.0)]+[(mode,n,seed,load) for mode in [1,2,3] for n in [0,1,8,9,65,600] for seed,load in [(7,1.0),(0x89abcdef,0.25),(101,2.25)]]
rows=[];failures=[];buffer=C.create_string_buffer(0x800000);start=time.monotonic()
for mode,n,seed,load in cases:
 expected=original(mode,n,seed,load);size=fn(mode,n,seed,load,buffer);actual=buffer.raw[:size]
 row={'mode':mode,'n':n,'seed':seed,'load':load,'bytes':size,'events':len(state['events']),'match':expected==actual};rows.append(row)
 if expected!=actual:
  first=next((i for i,(x,y) in enumerate(zip(expected,actual)) if x!=y),min(len(expected),len(actual)))
  failures.append({**row,'first':first,'expected':expected[first:first+64].hex(),'actual':actual[first:first+64].hex(),'sizes':[len(expected),len(actual)]})
  (a.output/'failure-original.bin').write_bytes(expected);(a.output/'failure-recovered.bin').write_bytes(actual);break
(a.output/'rows.json').write_text(json.dumps(rows,indent=2));(a.output/'failures.json').write_text(json.dumps(failures,indent=2))
result={'status':'FAIL' if failures else 'PASS','cases':len(rows),'mismatches':len(failures),'allocation_events':sum(r['events'] for r in rows),'bytes_compared':sum(r['bytes'] for r in rows),'range':'3126C,21E38,22238,22A44 including native callees','scope':'full table/list/bucket/allocation order/index bytes; only full-registration uninitialized payload tail excluded; no application/DMA acceptance','seconds':time.monotonic()-start,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest()}
(a.output/'result.json').write_text(json.dumps(result,indent=2));print(json.dumps(result));raise SystemExit(bool(failures))
