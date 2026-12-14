"""EB2-only local initialization/queue/UI-event differential, not application acceptance."""
import argparse,hashlib,json,pathlib,socket,struct,subprocess,sys
assert socket.gethostname().upper()=='PC-20260922EB2'
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser();p.add_argument('image',type=pathlib.Path);p.add_argument('native',type=pathlib.Path);p.add_argument('output',type=pathlib.Path);a=p.parse_args()
raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
native=subprocess.run([str(a.native)],capture_output=True,text=True,timeout=30)
assert native.returncode==0,(native.returncode,native.stdout,native.stderr)
actual=json.loads(native.stdout);assert actual['pass']
B,S,H,A,T=0x140000000,0x700000000,0x710000000,0x720000000,0x730000000
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
for address,size in [(B,(len(raw)+4095)&~4095),(S,0x10000),(H,0x200000),(A,0x1000),(T,0x1000)]:u.mem_map(address,size)
u.mem_write(B,raw);u.mem_write(A,b'\xcc'*0x1000);u.mem_write(T,b'\xcc'*0x1000)
def w(address,fmt,*values):u.mem_write(address,struct.pack(fmt,*values))
def r(address,fmt):return struct.unpack(fmt,u.mem_read(address,struct.calcsize(fmt)))[0]
def reg(n):return u.reg_read(getattr(X,'UC_X86_REG_'+n.upper()))
def setreg(n,value):u.reg_write(getattr(X,'UC_X86_REG_'+n.upper()),value)
def ret(value=1):
    sp=reg('rsp');pc=r(sp,'<Q');setreg('rsp',sp+8);setreg('rax',value);setreg('rip',pc)
# Exact import slots observed in the mapped image. Only the ABI is modeled.
for slot,offset in [(0x10b1a8,0),(0x10b198,0x10),(0x10b1a0,0x20),(0x10b400,0x30)]:w(B+slot,'<Q',A+offset)
events=[];heap=H;stop=None
def hook(uc,pc,size,_):
    global heap,stop
    if pc in (T,B+0xa46ea,B+0xa5e9e):stop=pc;uc.emu_stop();return
    if pc==A:
        events.append(['set_event',reg('rcx')]);ret();return
    if pc in (A+0x10,A+0x20):
        events.append(['enter' if pc==A+0x10 else 'leave',reg('rcx')-B]);ret();return
    if pc==A+0x30:
        events.append(['initialize_lock',reg('rcx')-B,reg('rdx'),reg('r8')]);ret();return
    if pc==B+0xb46f0:
        n=reg('rcx');value=heap;heap+=(n+15)&~15;assert heap<=H+0x200000
        uc.mem_write(value,b'\xa5'*n);events.append(['allocate',n]);ret(value);return
    if pc==B+0x109620:
        n=reg('r8');uc.mem_write(reg('rcx'),bytes([reg('rdx')&255])*n);events.append(['memset',n]);ret(reg('rcx'));return
u.hook_add(U.UC_HOOK_CODE,hook)
def call(rva,rcx=0,rdx=0):
    global stop
    stop=None;setreg('rsp',S+0x8008);w(S+0x8008,'<Q',T);setreg('rcx',rcx);setreg('rdx',rdx)
    u.emu_start(B+rva,T+1,count=100000);assert stop is not None,hex(reg('rip'))
call(0x1a38c);call(0x1c63c)
original_init=list(events)
assert original_init==[['allocate',0x180000],['memset',0x180000],['initialize_lock',0x28f0e0,0xffffff,0x1000000],['initialize_lock',0x28f0b0,0xffffff,0x1000000]],original_init
assert bytes(u.mem_read(r(B+0x28f0d8,'<Q'),0x180000))==bytes(0x180000)
assert actual['identity_zeroed'] and r(B+0x28f0a0,'<Q')==0 and r(B+0x28f0a8,'<Q')==0
for identifier,operation in [(0xaabbccdd,2),(0,255),(0x12345678,6)]:call(0x1c5c0,identifier,operation)
original_queue=[];q=r(B+0x28f0a0,'<Q')
while q:original_queue.append([r(q,'<I'),r(q+4,'<B')]);last=q;q=r(q+8,'<Q')
assert last==r(B+0x28f0a8,'<Q') and original_queue==actual['queue_cases']
assert [e[0] for e in events[4:]]==['allocate','enter','leave']*3
differences=[];event_value=0x12345678
for row in actual['transition_cases']:
    ready,blocked,shown,*reconstructed=row
    w(B+0x2e81f1,'<B',ready);w(B+0x2e8200,'<B',blocked);w(B+0x2e8204,'<B',shown);w(B+0x2e81f0,'<B',1)
    w(B+0x2e81e8,'<Q',event_value);setreg('r12',1);setreg('r13',0);events.clear();call(0xa564e)
    original=[int(stop==B+0xa46ea),r(B+0x2e8204,'<B'),r(B+0x2e81f0,'<B'),int(events==[['set_event',event_value]])]
    if original!=reconstructed:differences.append({'input':row[:3],'original':original,'reconstructed':reconstructed})
out={'scope':'local 1A38C/1C63C/1C5C0 and A564E event transition; explicit OS ABI model versus real Windows owner probe; no DMA/application acceptance',
     'image_sha256':digest,'owner_checks':actual['checks'],'original_initialization':original_init,'queue':original_queue,
     'transition_cases':len(actual['transition_cases']),'differences':differences,'pass':not differences,'native':actual}
a.output.write_text(json.dumps(out,indent=2)+'\n',encoding='utf-8');print(json.dumps({k:v for k,v in out.items() if k!='native'}));assert not differences
