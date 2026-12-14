"""EB2: seven full initializers and their two real expiration bodies."""
import argparse,ctypes as C,datetime,hashlib,json,pathlib,random,socket,struct,sys,time
assert socket.gethostname().upper()=='PC-20260922EB2'
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for n in ['image','probe','output']:p.add_argument('--'+n,type=pathlib.Path,required=True)
a=p.parse_args();a.output.mkdir(exist_ok=False);raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
B,S,P,T=0x140000000,0x7f000000000,0x7e000000000,0x7d000000000;M=(1<<64)-1
lib=C.CDLL(str(a.probe));lib.read_tasks_probe.argtypes=[C.c_uint32,C.c_void_p];lib.read_tasks_probe.restype=None
lib.read_tasks_schema.argtypes=[C.c_void_p];lib.read_tasks_schema.restype=C.c_uint32
triples=(C.c_uint64*1024)();num=lib.read_tasks_schema(triples)
fields=[tuple(triples[i*3:i*3+3]) for i in range(num)];packet_size=max(off+size for address,size,off in fields)
def offset(address):
    for begin,size,off in fields:
        if begin<=address<begin+size:return off+address-begin
    raise KeyError(hex(address))
def write(packet,address,fmt,*values):struct.pack_into(fmt,packet,offset(address),*values)
rvas=[0x4d254,0x4e3dc,0x4f348,0x4e088,0x53a0c,0x52cb8,0x4ac0c,0x4db78,0x51a64]
ends=[0x4d265,0x4e437,0x4f393,0x4e0b9,0x53b3f,0x52d05,0x4ac74,0x4dbbd,0x51b21]
names=['primary','world','controls','entity','object','selected','split','expire_entity','expire_selected']
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
for addr,size in [(B,(len(raw)+4095)&~4095),(S,0x100000),(P,0x10000),(T,4096)]:u.mem_map(addr,size)
u.mem_write(B,raw)
def reg(r):return u.reg_read(getattr(X,'UC_X86_REG_'+r.upper()))
def setreg(r,v):u.reg_write(getattr(X,'UC_X86_REG_'+r.upper()),v&M)
def put(addr,fmt,*v):u.mem_write(addr,struct.pack(fmt,*v))
def ret(v=0):
    sp=reg('rsp');pc=struct.unpack('<Q',u.mem_read(sp,8))[0];setreg('rax',v);setreg('rsp',sp+8);setreg('rip',pc)
rows=[];failures=[];read_set=set();writes=set();start=time.monotonic();state={}
def finish():
    result={'status':'FAIL' if failures else 'PASS','cases':len(rows),'mismatches':len(failures),
        'execution_vm':socket.gethostname(),'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),
        'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),
        'source_identity':{p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in pathlib.Path(__file__).parent.iterdir() if p.is_file()},
        'functions':dict(zip(names,[hex(x) for x in rvas])),'seconds':time.monotonic()-start,
        'read_set':sorted(read_set),'write_set':sorted(writes),'boundaries':['standard memset'],
        'actual_expiration_helpers':True,'all_14_tasks':False,'whole_application':False}
    for name,value in [('verification-read-tasks.json',result),('runs.json',rows),('failures.json',failures),('schema.json',fields)]:
        (a.output/name).write_text(json.dumps(value,indent=2)+'\n',encoding='utf-8')
    print(json.dumps(result),flush=True)
def boundary(emu,pc,size,user):
    if pc==T:state['done']=True;emu.emu_stop();return
    if pc==B+0x109620:u.mem_write(reg('rcx'),bytes([reg('rdx')&255])*reg('r8'));ret(reg('rcx'));return
    if any(B+lo<=pc<B+hi for lo,hi in zip(rvas,ends)):return
    state['unknown']=hex(pc);emu.emu_stop()
def read(emu,access,addr,size,value,user):read_set.add(f'{addr-B:x}:{size}')
def changed(emu,access,addr,size,value,user):writes.add(f'{addr-B:x}:{size}')
def fault(emu,access,addr,size,value,user):state['fault']={'pc':hex(reg('rip')),'address':hex(addr),'access':access,'size':size};return False
u.hook_add(U.UC_HOOK_BLOCK,boundary)
u.hook_add(U.UC_HOOK_MEM_READ,read,begin=B+0x10b000,end=B+0x614fff)
u.hook_add(U.UC_HOOK_MEM_WRITE,changed,begin=B+0x10b000,end=B+0x614fff)
u.hook_add(U.UC_HOOK_MEM_INVALID,fault)
def test(op,packet,label):
    state.clear();state.update(done=False,unknown=None,fault=None)
    for addr,size,off in fields:u.mem_write(addr,bytes(packet[off:off+size]))
    for i,r in enumerate(['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']):setreg(r,P+0x4000+0x100*i)
    setreg('rsp',S+0x80008);setreg('eflags',0x202);setreg('mxcsr',0x1f80);put(reg('rsp'),'<Q',T)
    error=None
    try:u.emu_start(B+rvas[op],0,timeout=1000000,count=100000)
    except U.UcError as e:error=str(e)
    if op<7:put(P,'<B',reg('al'))
    expected=bytearray(packet)
    for addr,size,off in fields:expected[off:off+size]=u.mem_read(addr,size)
    actual=C.create_string_buffer(bytes(packet));lib.read_tasks_probe(op,actual);actual=actual.raw[:packet_size]
    ok=state['done'] and not error and expected==actual
    rows.append({'id':label,'match':ok,'state':dict(state)})
    if not ok:
        diffs=[{'address':hex(addr),'original':expected[off:off+size].hex(),'recovered':actual[off:off+size].hex()}
            for addr,size,off in fields if expected[off:off+size]!=actual[off:off+size]]
        failures.append({'id':label,'input':packet.hex(),'state':dict(state),'error':error,'fields':diffs});finish();raise SystemExit(1)
    if len(rows)%512==0:print(json.dumps({'completed':len(rows),'mismatches':len(failures)}),flush=True)
    return bytearray(actual)
rng=random.Random(0x4d254)
def new(n):
    data=bytearray(rng.randbytes(packet_size))
    def w(r,fmt,*v):write(data,B+r,fmt,*v)
    t=[0,1,1999,2000,2001,(1<<63)-1,1<<63,M][n%8];w(0x2876b0,'<Q',t)
    for i,r in enumerate([0x2a75e0,0x2a75e8,0x2a75f0,0x2a7600,0x2a7608,0x2a7610]):
        w(r,'<Q',(t-[0,1,1999,2000,2001,2002,M][(n//2+i)%7])&M)
    for i,r in enumerate([0x2a6488,0x2a64d0,0x2a64c8,0x2a5338,0x2a6498]):w(r,'<Q',[0,0,1,0x10000,M][(n//2+i)%5])
    obj=struct.unpack_from('<Q',data,offset(B+0x2a5338))[0]
    w(0x2a7938,'<Q',obj if n%2 else 0);w(0x20ad40,'<B',[0,0,1,255][n//3%4])
    w(0x2a5d0f,'<B',[0,1,2,255][n%4]);w(0x2a5438,'<Q',[0,1,M][n//4%3]);w(0x2a5444,'<I',[0,6,7,8,0xffffffff][n//6%5])
    for r in [0x2a5410,0x2a5d88,0x2a6bc4,0x2a71b0]:w(r,'<I',[0,1,0xffffffff][n%3])
    w(0x2a6fe0,'<Q',0 if n%3==0 else P+0x100);write(data,P+0x108,'<Q',[0,1,M][n//4%3])
    w(0x2a71ac,'<I',[0,0,1,0xffffffff][n//3%4]);w(0x2a71e4,'<I',[0,1,9,10,19,20,21,29,30,39,40,0x7fffffff,0x80000000,0xffffffff][n%14])
    return data
for op in range(9):
    for n in range(384):test(op,new(n),f'{names[op]}-{n}')
for n in range(64):
    d=new(n)
    for op in [0,1,2,3,4,5,6,7,8]:d=test(op,d,f'sequence-{n}-{names[op]}')
finish()
