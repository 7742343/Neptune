"""EB2-only original25310 differential; declared owned heap, no business stubs."""
from pathlib import Path
import argparse,ctypes as C,hashlib,json,socket,struct,sys,time
assert socket.gethostname().upper()=='PC-20260922EB2'
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for n in ['image','probe','output']:p.add_argument('--'+n,type=Path,required=True)
a=p.parse_args();assert not a.output.exists();a.output.mkdir()
raw=a.image.read_bytes();assert hashlib.sha256(raw).hexdigest()=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
B,H,P,S,T=0x140000000,0x7c000000000,0x7d000000000,0x7e000000000,0x7f000000000
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
for base,size in [(B,(len(raw)+4095)&~4095),(H,0x200000),(P,0x10000),(S,0x100000),(T,4096)]:u.mem_map(base,size)
u.mem_write(B,raw)
lib=C.CDLL(str(a.probe));fn=lib.geometry_transfer_reset_probe
fn.argtypes=[C.c_uint32,C.c_uint32,C.c_uint32,C.c_uint32,C.c_void_p];fn.restype=C.c_uint32
state={}
def reg(n,v=None):
 r=getattr(X,'UC_X86_REG_'+n.upper())
 if v is None:return u.reg_read(r)
 u.reg_write(r,v)
def get(p,f='<Q'):return struct.unpack(f,u.mem_read(p,struct.calcsize(f)))[0]
def put(p,f,*v):u.mem_write(p,struct.pack(f,*v))
def alloc(n):
 off=(state['used']+15)&~15;state['used']=off+n;assert state['used']<=0x200000
 out=H+off;state['live'][out]=n;state['events'].append((1,off,n));return out
def free(v):
 assert v in state['live'],hex(v);state['events'].append((2,v-H,state['live'].pop(v)))
def ret(v=None):
 sp=reg('rsp');reg('rip',get(sp));reg('rsp',sp+8)
 if v is not None:reg('rax',v)
def hook(emu,pc,size,user):
 if pc==T:state['returned']=True;emu.emu_stop();return
 if pc==B+0xf514c:ret(alloc(reg('rcx')));return
 if pc in [B+0xf5188,B+0xb4dd4]:free(reg('rcx'));ret();return
 if B+0x20d88<=pc<B+0x3126a:return
 state['unexpected']=hex(pc);emu.emu_stop()
u.hook_add(U.UC_HOOK_BLOCK,hook)
def hash32(v):
 h=0xcbf29ce484222325
 for i in range(4):h=((h^((v>>(i*8))&255))*0x100000001b3)&0xffffffffffffffff
 return h
def init(p,node_size,count):
 head=alloc(node_size);put(head,'<QQ',head,head)
 n=count*16;raw=alloc(n+(0x27 if n>=0x1000 else 0));buckets=(raw+0x27)&~31 if n>=0x1000 else raw
 if n>=0x1000:put(buckets-8,'<Q',raw)
 put(p,'<fIQQQQQQQ',2.25,0xa5a5a5a5,head,0,buckets,buckets+n,buckets+n,count-1,count)
 u.mem_write(buckets,struct.pack('<'+'Q'*(count*2),*[head]*(count*2)))
def append(p,node,key):
 head=get(p+8);prev=get(head+8);put(node,'<QQ',head,prev);put(prev,'<Q',node);put(head+8,'<Q',node);put(p+16,'<Q',get(p+16)+1)
 bucket=get(p+24)+(hash32(key)&get(p+48))*16
 if get(bucket)==head:put(bucket,'<Q',node)
 put(bucket+8,'<Q',node)
def original(groups,chunks,buckets,seed):
 state.clear();state.update(used=0,live={},events=[],returned=False)
 u.mem_write(H,b'\xa5'*0x200000);u.mem_write(P,b'\xa5'*0x10000);init(P,88,8)
 for i in range(groups):
  node=alloc(88);put(node+16,'<I',i);init(node+24,40,buckets);append(P,node,i)
  keys=sorted([(seed*31+j*7)&0xffffffff for j in range(chunks)],key=lambda k:hash32(k)&(buckets-1))
  for j,key in enumerate(keys):
   chunk=alloc(40);put(chunk+16,'<I',key);put(chunk+24,'<Q',alloc((j%4+1)*7) if j%3 else 0);append(node+24,chunk,key)
 state['events'].clear()
 for n in ['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:reg(n,0)
 reg('rcx',P+0x100);reg('rdx',P);reg('rsp',S+0x80008);put(reg('rsp'),'<Q',T);reg('eflags',0x202);reg('mxcsr',0x1f80)
 u.emu_start(B+0x25310,0,count=1000000);assert state['returned'],state.get('unexpected')
 result=struct.pack('<II',len(state['events']),len(state['live']))+b''.join(struct.pack('<QQQ',*e) for e in state['events'])
 return result+bytes(u.mem_read(P,64))+bytes(u.mem_read(get(P+8),16))+bytes(u.mem_read(get(P+24),128))
rows=[];failures=[];start=time.monotonic();output=C.create_string_buffer(0x20000)
for groups in [0,1,3,7]:
 for chunks in [0,1,2,7,9,17]:
  for buckets in [8,128,512]:
   seed=len(rows)+1;expected=original(groups,chunks,buckets,seed)
   size=fn(groups,chunks,buckets,seed,output);actual=output.raw[:size]
   ok=expected==actual;row={'groups':groups,'chunks':chunks,'buckets':buckets,'match':ok,'events':len(state['events'])};rows.append(row)
   if not ok:
    first=next((i for i,(x,y) in enumerate(zip(expected,actual)) if x!=y),min(len(expected),len(actual)))
    failures.append({**row,'first':first,'expected':expected[first:first+64].hex(),'actual':actual[first:first+64].hex(),'sizes':[len(expected),len(actual)]})
    (a.output/'failure-original.bin').write_bytes(expected);(a.output/'failure-recovered.bin').write_bytes(actual);break
  if failures:break
 if failures:break
(a.output/'rows.json').write_text(json.dumps(rows,indent=2));(a.output/'failures.json').write_text(json.dumps(failures,indent=2))
result={'status':'FAIL' if failures else 'PASS','cases':len(rows),'mismatches':len(failures),'allocation_events':sum(r['events'] for r in rows),'range':'25310 + actual native callees','scope':'nested transfer registry reset; full allocation/free order and live resulting table; no application/DMA acceptance','seconds':time.monotonic()-start,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest()}
(a.output/'result.json').write_text(json.dumps(result,indent=2));print(json.dumps(result));raise SystemExit(bool(failures))
