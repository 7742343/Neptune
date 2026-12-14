"""EB2-only comparison of both original worker pair-read ranges.
The existing memory_batch API boundary supplies explicit bytes and failures;
this is not a VMM/DMA provider and does not run a complete geometry worker.
"""
from pathlib import Path
import argparse,ctypes as C,hashlib,json,random,socket,struct,sys,time
assert socket.gethostname().upper()=='PC-20260922EB2'
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for name in ['image','probe','output']:p.add_argument('--'+name,type=Path,required=True)
a=p.parse_args();a.output.mkdir(exist_ok=False)
raw=a.image.read_bytes();assert hashlib.sha256(raw).hexdigest()=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
B,S,T,H=0x140000000,0x7f000000000,0x7d000000000,0x7c000000000;MASK=(1<<64)-1
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
for base,size in [(B,(len(raw)+4095)&~4095),(S,0x100000),(T,4096),(H,0x10000)]:u.mem_map(base,size)
u.mem_write(B,raw);u.mem_write(T,b'\xcc'*4096)
fn=C.CDLL(str(a.probe)).geometry_body_reads_probe;fn.argtypes=[C.c_void_p]*3;fn.restype=C.c_uint32


state={};packet=None

def reg(n,v=None):
 r=getattr(X,'UC_X86_REG_'+n.upper())
 if v is None:return u.reg_read(r)
 u.reg_write(r,v&MASK)
def get(addr,fmt='<Q'):return struct.unpack(fmt,u.mem_read(addr,struct.calcsize(fmt)))[0]
def put(addr,fmt,*v):u.mem_write(addr,struct.pack(fmt,*v))
def at(off,fmt='<Q'):return struct.unpack_from(fmt,packet,off)[0]
def ret(v=0):sp=reg('rsp');reg('rip',get(sp));reg('rsp',sp+8);reg('rax',v)
def hook(emu,pc,size,user):
 if pc in [B+0x2ac8a,B+0x2e7c7,B+0x2aae6,B+0x2e62e]:state['done']=True;state['complete']=int(pc in [B+0x2ac8a,B+0x2e7c7]);emu.emu_stop();return
 if pc==T+0x100:
  address,n,data,received=reg('rdx'),reg('r8')&0xffffffff,reg('r9'),get(reg('rsp')+40);assert n in [8,112]
  state['events'] += [1,reg('rcx'),address,n,0 if n==8 else data-H];state['requests'].append((address,n,data,received))
  if at(18,'<H')&1:put(B+0x2a49c8,'<H',0x8001)
  ret();return
 if pc==T+0x110:
  state['events'] += [2,reg('rcx'),reg('rdx')&0xffffffff,0,0]
  for address,n,destination,received in state['requests']:
   if n==8:
    assert address==at(32) and state['origin_index']<20;off=4096+state['origin_index']*16;state['origin_index']+=1;count=at(off+8,'<I')
   else:
    i=(address-0x500000)//4096;assert 0<=i<at(8,'<I');count=at(64+i*4,'<I');off=256+i*112
   copied=min(n,count)
   if copied:u.mem_write(destination,bytes(packet[off:off+copied]))
   put(received,'<I',count)
  if at(18,'<H')&2:put(B+0x28f054,'<I',0xabcdef98)
  ret();return
 if pc==T+0x120:state['events'] += [3,reg('rcx'),reg('rdx')&0xffffffff,reg('r8')&0xffffffff,0];state['requests']=[];ret();return
 assert B<=pc<B+len(raw),hex(pc)
u.hook_add(U.UC_HOOK_BLOCK,hook)
for stop in [0x2ac8a,0x2e7c7,0x2aae6,0x2e62e]:u.hook_add(U.UC_HOOK_CODE,hook,begin=B+stop,end=B+stop)
def original(p,nodes):
 global packet
 packet=p;state.clear();state.update(done=False,events=[],requests=[],origin_index=0);dynamic=at(0,'<I')!=0;owner=B+(0x2a49a8 if dynamic else 0x2a4998)
 put(owner,'<QII',at(24),at(4,'<I'),at(4,'<I'));put(B+0x5e8ee0,'<I',at(4,'<I'))
 for slot,target in [(0x5eacc8,0x100),(0x5eb1f0,0x100),(0x5eace8,0x110),(0x5eb210,0x110),(0x5eacf8,0x120),(0x5eb220,0x120)]:put(B+slot,'<Q',T+target)
 put(B+0x28f054,'<I',at(12,'<I'));put(B+0x2a49c8,'<H',at(16,'<H'));put(B+0x2a49d0,'<Q',at(32));u.mem_write(H,bytes(nodes));u.mem_write(S,bytes(0x100000))
 for n in ['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:reg(n,0)
 reg('rsp',S+0x70000);reg('rbp',S+0x70100);reg('mxcsr',0x1f80);reg('eflags',0x202);put(reg('rbp')+(0x478 if dynamic else 0x458),'<Q',H)
 origin_offset=reg('rbp')+(0x28 if dynamic else 0x20);u.mem_write(origin_offset,bytes(packet[56:60]+packet[48:56]))
 u.emu_start(B+(0x2aa92 if dynamic else 0x2e5da),0,count=1000000);assert state['done'],hex(reg('rip'))
 result=bytearray(p);result[12:16]=u.mem_read(B+0x28f054,4);result[16:18]=u.mem_read(B+0x2a49c8,2);result[48:60]=u.mem_read(origin_offset+4,8)+u.mem_read(origin_offset,4);struct.pack_into('<I',result,60,state['complete'])
 return bytes(result),bytes(u.mem_read(H,len(nodes))),list(state['events'])
def make(dynamic,kind,n,mode):
 p=bytearray(4416);struct.pack_into('<IIIIHHIQ',p,0,dynamic,kind,n,0x76543210,0xfedc,3 if mode==8 else 0,mode,0 if mode==9 else 0x12345678);struct.pack_into('<Q',p,32,0 if mode==0 else 0x120000);struct.pack_into('<3f',p,48,17.,-31.,99.)
 nodes=bytearray(bytes([0xa5])*((n+1)*160))
 for i in range(n+1):
  struct.pack_into('<QQ',nodes,i*160,H+(i+1)*160 if i<n else H,H+(i-1)*160 if i else H+n*160)
  if i:
   struct.pack_into('<Q',nodes,i*160+16,0x500000+(i-1)*4096);struct.pack_into('<I',nodes,i*160+144,0x11223344);struct.pack_into('<I',p,64+(i-1)*4,[112,111,0,1,113][(i+mode)%5]);p[256+(i-1)*112:256+i*112]=bytes((j*37+i)&255 for j in range(112))
 for i in range(20):
  value=0x7fffffff80000000 if mode==7 else 0x34567890abcdef98;count=8
  if mode==2 and i<6 or mode==3 or mode==6 and i<18:value=i+1
  if mode==4 and i==0 or mode==5 and i==1:count=7
  struct.pack_into('<QII',p,4096+i*16,value,count,0)
 return p,nodes
rows=[];failures=[];compared=0;start=time.monotonic()
for dynamic in [0,1]:
 for kind in [0,1]:
  for n in [0,1,7,32]:
   for mode in range(10):
    packet,nodes=make(dynamic,kind,n,mode);expected,data,events=original(packet,nodes);pbuf=C.create_string_buffer(bytes(packet));nbuf=C.create_string_buffer(bytes(nodes));trace=(C.c_uint64*4096)();count=fn(pbuf,nbuf,trace)
    ok=expected==pbuf.raw[:len(packet)] and data==nbuf.raw[:len(nodes)] and events==list(trace[:count]);row={'dynamic':dynamic,'kind':kind,'count':n,'mode':mode,'match':ok,'origin_samples':state['origin_index'],'api_calls':len(events)//5};rows.append(row);compared+=len(nodes)
    if not ok:failures.append({**row,'events':events,'observed_events':list(trace[:count]),'expected_header':expected[:64].hex(),'observed_header':pbuf.raw[:64].hex(),'expected':data.hex(),'observed':nbuf.raw[:len(nodes)].hex()});break
   if failures:break
  if failures:break
 if failures:break
result={'status':'FAIL' if failures else 'PASS','cases':len(rows),'mismatches':len(failures),'api_calls':sum(r['api_calls'] for r in rows),'bytes_compared':compared,'seconds':time.monotonic()-start,'scope':'both original consistent body-read ranges; original scalar read and scatter dispatch; stable/unstable origin,ten-attempt cap,short origin/body inputs; not DMA/full-worker/application acceptance'}
for name,value in [('result',result),('rows',rows),('failures',failures)]: (a.output/(name+'.json')).write_text(json.dumps(value,indent=2))
print(json.dumps(result));raise SystemExit(bool(failures))
