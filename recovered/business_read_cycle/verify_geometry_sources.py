"""EB2 native worker source-query ranges and actual original scatter dispatch.
Reuses memory_batch's explicit API-input boundary. Not a VMM/DMA backend.
"""
from pathlib import Path
import argparse,ctypes as C,hashlib,json,socket,struct,sys,time
assert socket.gethostname().upper()=='PC-20260922EB2'
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for name in ['image','probe','output']:p.add_argument('--'+name,type=Path,required=True)
a=p.parse_args();a.output.mkdir(exist_ok=False)
raw=a.image.read_bytes();assert hashlib.sha256(raw).hexdigest()=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
B,S,T=0x140000000,0x7f000000000,0x7d000000000;MASK=(1<<64)-1
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
for base,size in [(B,(len(raw)+4095)&~4095),(S,0x100000),(T,4096)]:u.mem_map(base,size)
u.mem_write(B,raw);u.mem_write(T,b'\xcc'*4096)
fn=C.CDLL(str(a.probe)).geometry_sources_probe;fn.argtypes=[C.c_void_p,C.c_void_p];fn.restype=C.c_uint32
def reg(n,v=None):
 r=getattr(X,'UC_X86_REG_'+n.upper())
 if v is None:return u.reg_read(r)
 u.reg_write(r,v&MASK)
def get(addr,fmt='<Q'):return struct.unpack(fmt,u.mem_read(addr,struct.calcsize(fmt)))[0]
def put(addr,fmt,*v):u.mem_write(addr,struct.pack(fmt,*v))
def at(off,fmt='<Q'):return struct.unpack_from(fmt,packet,off)[0]
def ret(v=0):
 sp=reg('rsp');reg('rip',get(sp));reg('rsp',sp+8);reg('rax',v)
state={};packet=None
def hook(emu,pc,size,user):
 if pc in [B+0x2a142,B+0x2aaf0,B+0x2dc42,B+0x2e638]:state['done']=True;emu.emu_stop();return
 if pc==T+0x100:
  state['events'].extend([1,reg('rcx'),reg('rdx'),reg('r8')&0xffffffff])
  state['request']=(reg('rdx'),reg('r8')&0xffffffff,reg('r9'),get(reg('rsp')+40));ret();return
 if pc==T+0x110:
  state['events'].extend([2,reg('rcx'),reg('rdx')&0xffffffff,0]);address,n,destination,received=state['request']
  expected=[((at(32+i*8)+at(4,'<i')+(48 if at(0,'<I') else 0))&MASK) if n==48 else at(88+i*48)+416 for i in range(2)]
  assert address in expected,(hex(address),n,expected);i=expected.index(address)
  count=at((72 if n==48 else 80)+i*4,'<I');off=88+i*48 if n==48 else 184+i*24
  if min(n,count):u.mem_write(destination,bytes(packet[off:off+min(n,count)]))
  if received:put(received,'<I',count)
  ret();return
 if pc==T+0x120:state['events'].extend([3,reg('rcx'),reg('rdx')&0xffffffff,reg('r8')&0xffffffff]);ret();return
 assert B<=pc<B+len(raw),hex(pc)
u.hook_add(U.UC_HOOK_BLOCK,hook)
def original(data):
 global packet
 packet=data;state.clear();state.update(done=False,events=[])
 dynamic=at(0,'<I')!=0;owner=B+(0x2a49a8 if dynamic else 0x2a4998);out=B+(0x2a4a80 if dynamic else 0x2a4a68)
 put(owner,'<QII',at(24),at(20,'<I'),at(20,'<I'));put(B+0x5e8ee0,'<I',at(20,'<I'))
 for slot,target in [(0x5eacc8,0x100),(0x5eb1f0,0x100),(0x5eace8,0x110),(0x5eb210,0x110),(0x5eacf8,0x120),(0x5eb220,0x120)]:put(B+slot,'<Q',T+target)
 put(B+0x28f054,'<I',at(12,'<I'));put(B+0x2a49c8,'<H',at(16,'<H'));put(B+0x2a4940,'<i',at(4,'<i'));put(B+0x2a4a60,'<i',at(8,'<i'))
 u.mem_write(B+0x2a4a40,bytes(packet[32:48]));u.mem_write(out,bytes(packet[48:72]));u.mem_write(S,bytes(0x100000))
 for n in ['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:reg(n,0)
 reg('rsp',S+0x70000);reg('rbp',S+0x70100);reg('xmm0',0);reg('mxcsr',0x1f80);reg('eflags',0x202)
 u.emu_start(B+(0x2a050 if dynamic else 0x2db60),0,count=100000);assert state['done'],hex(reg('rip'))
 result=bytearray(packet);result[48:72]=u.mem_read(out,24);struct.pack_into('<I',result,232,reg('edi'))
 return bytes(result),list(state['events'])
def make(dynamic,kind,n):
 b=bytearray(240);struct.pack_into('<IiiIHHIQ',b,0,dynamic,[0x2450,-32,0x7fffffff,-0x80000000][n%4],[0,1,-1][n] if n<3 else 2,0x76543210,0xfedc,0,kind,0 if n==3 else 0x12345678)
 struct.pack_into('<QQQQII',b,32,0x70000000,0x71000000,0xffff,0x123456,0xfeed,0xbeef)
 for i in range(2):
  struct.pack_into('<I',b,72+i*4,48);struct.pack_into('<I',b,80+i*4,24)
  struct.pack_into('<Q',b,88+i*48,0x100000+i*0x100000);struct.pack_into('<II',b,128+i*48,1,1)
  struct.pack_into('<IIQQ',b,184+i*24,1+i,3,0x400000+i*0x10000,0x500000+i*0x10000)
 i=n%2;d=88+i*48;l=184+i*24
 if n==4:struct.pack_into('<I',b,72+i*4,47)
 if n==5:struct.pack_into('<I',b,80+i*4,23)
 if n in [6,7,8,9]:struct.pack_into('<Q',b,d,[0,0xffff800000100000,0x100001,0x1000][n-6])
 if n==10:struct.pack_into('<I',b,d+40,0)
 if n==11:struct.pack_into('<I',b,d+44,0)
 if n in [12,13,14,15]:struct.pack_into('<II',b,l,[0,1000000,1000001,0xffffffff][n-12],0xffffffff)
 if n==16:struct.pack_into('<II',b,l,2,1)
 if n in [17,18,19]:struct.pack_into('<Q',b,l+8,[0,0x400001,0xffff800000400000][n-17])
 if n in [20,21,22]:struct.pack_into('<Q',b,l+16,[0,0x500001,0xffff800000500000][n-20])
 if n==23:struct.pack_into('<I',b,80+i*4,0)
 return b
rows=[];failures=[];start=time.monotonic()
for dynamic in [0,1]:
 for kind in [0,1]:
  for n in range(24):
   data=make(dynamic,kind,n);expected,events=original(data);candidate=C.create_string_buffer(bytes(data));trace=(C.c_uint64*256)();count=fn(candidate,trace)
   actual=candidate.raw[:len(data)];observed=list(trace[:count]);ok=expected==actual and events==observed
   row={'dynamic':dynamic,'kind':kind,'case':n,'match':ok,'api_calls':len(events)//4};rows.append(row)
   if not ok:failures.append({**row,'expected':expected.hex(),'actual':actual.hex(),'events':events,'observed':observed});break
  if failures:break
 if failures:break
result={'status':'FAIL' if failures else 'PASS','cases':len(rows),'mismatches':len(failures),'api_calls':sum(r['api_calls'] for r in rows),'seconds':time.monotonic()-start,'scope':'two native worker source-query ranges, original23428/2347C and original scatter dispatch; explicit byte-input APIs, not DMA/populated worker/application acceptance'}
for name,value in [('result',result),('rows',rows),('failures',failures)]: (a.output/(name+'.json')).write_text(json.dumps(value,indent=2))
print(json.dumps(result));raise SystemExit(bool(failures))
