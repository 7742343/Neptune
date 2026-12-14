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
fn=C.CDLL(str(a.probe)).geometry_pairs_probe;fn.argtypes=[C.c_void_p]*3;fn.restype=C.c_uint32
state={};packet=None;out_address=None
def reg(n,v=None):
 r=getattr(X,'UC_X86_REG_'+n.upper())
 if v is None:return u.reg_read(r)
 u.reg_write(r,v&MASK)
def get(addr,fmt='<Q'):return struct.unpack(fmt,u.mem_read(addr,struct.calcsize(fmt)))[0]
def put(addr,fmt,*v):u.mem_write(addr,struct.pack(fmt,*v))
def at(off,fmt='<Q'):return struct.unpack_from(fmt,packet,off)[0]
def ret(v=0):
 sp=reg('rsp');reg('rip',get(sp));reg('rsp',sp+8);reg('rax',v)
def hook(emu,pc,size,user):
 if pc in [B+0x2a264,B+0x2dd67]:state['done']=True;emu.emu_stop();return
 if pc==B+0xb46f0:
  n=reg('rcx');assert n<=8192;state['allocated']=n;state['events'] += [4,0,n,0,0];ret(H);return
 if pc==B+0x109620:
  destination,n=reg('rcx'),reg('r8');assert H<=destination<=H+state['allocated'] and destination+n<=H+state['allocated']
  u.mem_write(destination,bytes([reg('rdx')&255])*n);ret(destination);return
 if pc==T+0x100:
  address,n,data,received=reg('rdx'),reg('r8')&0xffffffff,reg('r9'),get(reg('rsp')+40)
  state['events'] += [1,reg('rcx'),address,n,data-H];state['requests'].append((address,n,data,received))
  if at(18,'<H')&1:put(B+0x2a49c8,'<H',at(76,'<H'))
  if at(18,'<H')&4:
   i=[at(32),at(40)].index(address);put(out_address+16+i*4,'<I',at(84+i*4,'<I'))
  ret(at(64,'<I'));return
 if pc==T+0x110:
  state['events'] += [2,reg('rcx'),reg('rdx')&0xffffffff,0,0]
  for address,n,destination,received in state['requests']:
   i=[at(32),at(40)].index(address);count=at(56+i*4,'<I');copied=min(n,count)
   assert copied<=4096 and H<=destination and destination+copied<=H+state['allocated']
   if copied:u.mem_write(destination,bytes(packet[96+i*4096:96+i*4096+copied]))
   if received:put(received,'<I',count)
  if at(18,'<H')&2:put(B+0x28f054,'<I',at(80,'<I'))
  ret(at(68,'<I'));return
 if pc==T+0x120:state['events'] += [3,reg('rcx'),reg('rdx')&0xffffffff,reg('r8')&0xffffffff,0];ret(at(72,'<I'));return
 assert B<=pc<B+len(raw),hex(pc)
u.hook_add(U.UC_HOOK_BLOCK,hook)
for stop in [0x2a264,0x2dd67]:u.hook_add(U.UC_HOOK_CODE,hook,begin=B+stop,end=B+stop)
def fault(emu,access,address,size,value,user):
 state['fault']={'pc':hex(reg('rip')),'access':access,'address':hex(address),'size':size,'rsp':hex(reg('rsp'))};return False
u.hook_add(U.UC_HOOK_MEM_INVALID,fault)
def original(data):
 global packet,out_address
 packet=data;state.clear();state.update(done=False,events=[],requests=[],allocated=None)
 dynamic=at(0,'<I')!=0;owner=B+(0x2a49a8 if dynamic else 0x2a4998);out_address=B+(0x2a4a80 if dynamic else 0x2a4a68)
 put(owner,'<QII',at(24),at(4,'<I'),at(4,'<I'));put(B+0x5e8ee0,'<I',at(4,'<I'))
 for slot,target in [(0x5eacc8,0x100),(0x5eb1f0,0x100),(0x5eace8,0x110),(0x5eb210,0x110),(0x5eacf8,0x120),(0x5eb220,0x120)]:put(B+slot,'<Q',T+target)
 put(B+0x28f054,'<I',at(12,'<I'));put(B+0x2a49c8,'<H',at(16,'<H'));u.mem_write(out_address,bytes(data[32:56]))
 u.mem_write(S,bytes(0x100000));u.mem_write(H,b'\xa5'*0x10000)
 for n in ['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:reg(n,0)
 reg('rsp',S+0x70000);reg('rbp',S+0x70100);reg('rdi',at(8,'<I'));reg('mxcsr',0x1f80);reg('eflags',0x202)
 try:u.emu_start(B+(0x2a154 if dynamic else 0x2dc59),0,count=100000)
 except U.UcError:
  (a.output/'oracle-fault.json').write_text(json.dumps({'packet':data[:96].hex(),'state':state},indent=2));raise
 assert state['done'],hex(reg('rip'))
 result=bytearray(data);result[12:16]=u.mem_read(B+0x28f054,4);result[16:18]=u.mem_read(B+0x2a49c8,2);result[48:56]=u.mem_read(out_address+16,8)
 struct.pack_into('<I',result,20,state['allocated']);struct.pack_into('<I',result,92,reg('edi'))
 return bytes(result),bytes(u.mem_read(H,state['allocated'])),list(state['events'])
def make(dynamic,kind,active,n):
 b=bytearray(8288);counts=[1+n%31,2+(n*7)%63];total=sum(counts[i] for i in range(2) if active&(1<<i))
 struct.pack_into('<IIIIHHIQ',b,0,dynamic,kind,total,0x76543210,[0,1,0x7fff,0x8000,0xfedc,0xffff][n%6],0,0,0 if n==9 else 0x12345678)
 struct.pack_into('<QQII',b,32,0x500000 if active&1 else 0,0x600000 if active&2 else 0,*counts)
 for i,count in enumerate(counts):
  size=count*16;received=[0,1,15,16,size-1,size,size+1,size//2,size,0][n%10]
  struct.pack_into('<I',b,56+i*4,received);b[96+i*4096:96+(i+1)*4096]=bytes((j*37+i*71+n)&255 for j in range(4096))
 struct.pack_into('<iiiH',b,64,[0,1,-1][n%3],[0,-1,1][n%3],[-1,0,1][n%3],0x8001)
 struct.pack_into('<III',b,80,0xabcdef98,max(1,counts[0]-1),max(1,counts[1]-1))
 return b
cases=[]
for dynamic in [0,1]:
 for kind in [0,1]:
  for active in [1,2,3]:
   for n in range(20):cases.append(({'dynamic':dynamic,'kind':kind,'active':active,'case':n},make(dynamic,kind,active,n)))
   for mutation in [1,2,3,4,7]:
    data=make(dynamic,kind,active,18);struct.pack_into('<H',data,18,mutation);cases.append(({'dynamic':dynamic,'kind':kind,'active':active,'mutation':mutation},data))
rows=[];failures=[];compared=0;start=time.monotonic()
for label,data in cases:
 expected,memory,events=original(data);candidate=C.create_string_buffer(bytes(data));out=(C.c_uint8*8192)();trace=(C.c_uint64*256)();count=fn(candidate,out,trace)
 actual=candidate.raw[:len(data)];observed=list(trace[:count]);observed_memory=bytes(out[:len(memory)])
 ok=expected==actual and events==observed and memory==observed_memory;rows.append({**label,'match':ok,'api_calls':sum(events[i] in [1,2,3] for i in range(0,len(events),5))});compared+=len(memory)
 if not ok:
  failures.append({**label,'expected_packet':expected[:96].hex(),'actual_packet':actual[:96].hex(),'expected_bytes':memory.hex(),'actual_bytes':observed_memory.hex(),'events':events,'observed':observed});break
result={'status':'FAIL' if failures else 'PASS','cases':len(rows),'mismatches':len(failures),'api_calls':sum(r['api_calls'] for r in rows),'pair_bytes_compared':compared,'seconds':time.monotonic()-start,'scope':'both native pair-read ranges; allocator, memset, explicit scatter API-input boundaries; not DMA/populated worker/application acceptance'}
for name,value in [('result',result),('rows',rows),('failures',failures)]: (a.output/(name+'.json')).write_text(json.dumps(value,indent=2))
print(json.dumps(result));raise SystemExit(bool(failures))
