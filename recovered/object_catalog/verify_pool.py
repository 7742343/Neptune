"""EB2 only: exact 6B1D4/72EEC bytes versus recovered C++ cache resets."""
from pathlib import Path
import argparse,ctypes as C,hashlib,json,random,socket,struct,sys
assert socket.gethostname().upper()=='PC-20260922EB2'
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for n in ('image','probe','output'):p.add_argument('--'+n,type=Path,required=True)
a=p.parse_args();raw=a.image.read_bytes()
assert hashlib.sha256(raw).hexdigest()=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
lib=C.CDLL(str(a.probe));fn=lib.catalog_pool_reset_probe
fn.argtypes=[C.c_uint,C.POINTER(C.c_uint64),C.c_void_p,C.POINTER(C.c_uint64)];fn.restype=C.c_uint
B,P,S,T=0x140000000,0x7e000000000,0x7f000000000,0x7d000000000
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
for addr,size in ((B,(len(raw)+4095)&~4095),(P,0x20000),(S,0x10000),(T,4096)):u.mem_map(addr,size)
u.mem_write(B,raw);events=[];heap=0;finished=False
def reg(n):return u.reg_read(getattr(X,'UC_X86_REG_'+n.upper()))
def put(addr,fmt,*values):u.mem_write(addr,struct.pack(fmt,*values))
def get(addr,fmt):return struct.unpack(fmt,u.mem_read(addr,struct.calcsize(fmt)))[0]
def ret(value=0):
 sp=reg('rsp');u.reg_write(X.UC_X86_REG_RIP,get(sp,'<Q'));u.reg_write(X.UC_X86_REG_RSP,sp+8);u.reg_write(X.UC_X86_REG_RAX,value)
def hook(uc,pc,size,user):
 global heap,finished
 if pc==T:finished=True;uc.emu_stop();return
 if pc==B+0xb46f0:
  count=reg('rcx');assert heap+count<=0x20000
  out=P+heap;heap+=(count+15)&~15;uc.mem_write(out,b'\xcd'*count);events.extend((1,count,out));ret(out);return
 if pc==B+0xb4dd4:events.extend((2,reg('rcx'),0));ret();return
 if pc==B+0x109620:uc.mem_write(reg('rcx'),bytes([reg('rdx')&255])*reg('r8'));ret(reg('rcx'));return
 assert B+0x6b1d4<=pc<B+0x6b20e or B+0x72eec<=pc<B+0x72f71,hex(pc)
u.hook_add(U.UC_HOOK_BLOCK,hook)
rng=random.Random(92);rows=[];mismatches=[];free_calls=0
for op in (0,1):
 for case in range(32):
  arena=bytearray(rng.randbytes(0x20000));state=[rng.getrandbits(64),P+0x1000 if case&1 else 0,P+0x3000 if case&2 else 0,0x18000]
  for i in range(1024):
   address=rng.getrandbits(64) if (i+case)%3 else 0
   entry=P+0x8000+i*16 if (case%4==3 or (i+case)%17==0) else 0
   struct.pack_into('<QQ',arena,0x3000+i*16,address,entry)
  u.mem_write(P,bytes(arena));put(B+0x2a6480,'<Q',state[0]);put(B+0x2a6f00,'<QQ',*state[1:3])
  heap=state[3];events.clear();finished=False;sp=S+0x8008;put(sp,'<Q',T);u.reg_write(X.UC_X86_REG_RSP,sp)
  u.emu_start(B+(0x6b1d4 if op==0 else 0x72eec),T+1,count=200000)
  assert finished
  expected=[get(B+0x2a6480,'<Q'),get(B+0x2a6f00,'<Q'),get(B+0x2a6f08,'<Q'),heap]
  expected_arena=bytes(u.mem_read(P,0x20000))
  native_state=(C.c_uint64*4)(*state);native_arena=(C.c_ubyte*len(arena)).from_buffer_copy(arena);native_events=(C.c_uint64*4096)()
  count=fn(op,native_state,native_arena,native_events)
  ok=list(native_state)==expected and bytes(native_arena)==expected_arena and list(native_events[:count])==events
  if not ok:mismatches.append({'operation':op,'case':case,'state':list(native_state),'expected':expected,'arena_equal':bytes(native_arena)==expected_arena,'events_equal':list(native_events[:count])==events})
  free_calls+=sum(events[i]==2 for i in range(0,len(events),3));rows.append({'operation':op,'case':case,'pass':ok,'events':len(events)//3})
result={'status':'FAIL' if mismatches else 'PASS','functions':['6B1D4','72EEC'],'cases':len(rows),'mismatches':mismatches,'release_events':free_calls,'full_state_and_arena_equal':not mismatches,'allocator_trace_equal':not mismatches,'input':'explicit function input, no DMA/game','whole_application':False,'rows':rows}
a.output.parent.mkdir(parents=True,exist_ok=True);a.output.write_text(json.dumps(result,indent=2),encoding='utf-8')
print(json.dumps({k:v for k,v in result.items() if k!='rows'}));sys.exit(bool(mismatches))
