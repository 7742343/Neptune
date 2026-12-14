"""EB2: object-task reset, actual nested cache resets, expiration and task-6 initializer."""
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
lib=C.CDLL(str(a.probe));lib.object_task_reset_probe.argtypes=[C.c_uint32,C.c_void_p,C.c_void_p];lib.object_task_reset_probe.restype=C.c_uint32
lib.object_task_reset_schema.argtypes=[C.c_void_p];lib.object_task_reset_schema.restype=C.c_uint32
triples=(C.c_uint64*1024)();num=lib.object_task_reset_schema(triples)
fields=[tuple(triples[i*3:i*3+3]) for i in range(num)];packet_size=max(off+size for address,size,off in fields)
def offset(address):
    for begin,size,off in fields:
        if begin<=address<begin+size:return off+address-begin
    raise KeyError(hex(address))
def write(packet,address,fmt,*values):struct.pack_into(fmt,packet,offset(address),*values)
rvas=[0x6a580,0x53fc0,0x6a6f8,0x50408,0x50f7c]
ends=[0x6a619,0x54067,0x6a867,0x50471,0x50faf]
names=['reset_first','reset_second','reset_object','expire_object','begin_object_task6']
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
for addr,size in [(B,(len(raw)+4095)&~4095),(S,0x100000),(P,0x60000),(T,4096)]:u.mem_map(addr,size)
u.mem_write(B,raw)
def reg(r):return u.reg_read(getattr(X,'UC_X86_REG_'+r.upper()))
def setreg(r,v):u.reg_write(getattr(X,'UC_X86_REG_'+r.upper()),v&M)
def put(addr,fmt,*v):u.mem_write(addr,struct.pack(fmt,*v))
def ret(v=0):
    sp=reg('rsp');pc=struct.unpack('<Q',u.mem_read(sp,8))[0];setreg('rax',v);setreg('rsp',sp+8);setreg('rip',pc)
rows=[];failures=[];read_set=set();writes=set();start=time.monotonic();state={};events=[];event_count=0;calls=0
def finish():
    result={'status':'FAIL' if failures else 'PASS','cases':len(rows),'mismatches':len(failures),
        'execution_vm':socket.gethostname(),'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),
        'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),
        'source_identity':{p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in pathlib.Path(__file__).parent.iterdir() if p.is_file()},
        'events':event_count,'functions':dict(zip(names,[hex(x) for x in rvas])),'seconds':time.monotonic()-start,
        'read_set':sorted(read_set),'write_set':sorted(writes),'boundaries':['allocator/free with deterministic bytes, event order, callback mutations and full arena comparison'],
        'actual_table_helpers':True,'all_14_tasks':False,'whole_application':False}
    for name,value in [('verification-object-task-reset.json',result),('runs.json',rows),('failures.json',failures),('schema.json',fields)]:
        (a.output/name).write_text(json.dumps(value,indent=2)+'\n',encoding='utf-8')
    print(json.dumps(result),flush=True)
def event(kind,address,size):
    global calls
    events.extend([kind,address,size]);calls+=1
    mutation,value,at,n=struct.unpack('<QQII',u.mem_read(P+0x50000,24))
    if at==calls and n:u.mem_write(mutation,struct.pack('<Q',value)[:n])
def boundary(emu,pc,size,user):
    if pc==B+0xb46f0:
        size=reg('rcx');dst=P+{0xd000:0x20000,0xc00:0x30000,0x1800:0x32000,0xe8:0x34000}[size]
        u.mem_write(dst,b'\xcd'*size);event(1,dst,size);ret(dst);return
    if pc==B+0xb4dd4:event(2,reg('rcx'),0);ret();return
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
    global calls,event_count
    calls=0;events.clear()
    state.clear();state.update(done=False,unknown=None,fault=None)
    for addr,size,off in fields:u.mem_write(addr,bytes(packet[off:off+size]))
    for i,r in enumerate(['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']):setreg(r,P+0x4000+0x100*i)
    setreg('rsp',S+0x80008);setreg('eflags',0x202);setreg('mxcsr',0x1f80);put(reg('rsp'),'<Q',T)
    error=None
    try:u.emu_start(B+rvas[op],0,timeout=1000000,count=100000)
    except U.UcError as e:error=str(e)
    if op==4:put(P+0x50040,'<B',reg('al'))
    expected=bytearray(packet)
    for addr,size,off in fields:expected[off:off+size]=u.mem_read(addr,size)
    actual=C.create_string_buffer(bytes(packet));ev=(C.c_uint64*512)();n=lib.object_task_reset_probe(op,actual,ev);ev=list(ev[:n]);actual=actual.raw[:packet_size];event_count+=len(events)//3
    ok=state['done'] and not error and expected==actual and events==ev
    rows.append({'id':label,'match':ok,'state':dict(state)})
    if not ok:
        diffs=[{'address':hex(addr),'original':expected[off:off+size].hex(),'recovered':actual[off:off+size].hex()}
            for addr,size,off in fields if expected[off:off+size]!=actual[off:off+size]]
        failures.append({'id':label,'input':packet.hex(),'state':dict(state),'error':error,'fields':diffs,'original_events':events[:],'recovered_events':ev});finish();raise SystemExit(1)
    if len(rows)%512==0:print(json.dumps({'completed':len(rows),'mismatches':len(failures)}),flush=True)
    return bytearray(actual)
rng=random.Random(0x6a6f8)
def new(n):
    data=bytearray(rng.randbytes(packet_size))
    def w(r,fmt,*v):write(data,B+r,fmt,*v)
    time=[0,1,2000,2001,(1<<63)-1,1<<63,M][n%7];w(0x2876b0,'<Q',time)
    w(0x2a75f8,'<Q',(time-[0,1999,2000,2001,M,1<<63][n//2%6])&M)
    for i,(r,base) in enumerate([(0x2a5d80,0),(0x2a5d78,0x12000),(0x2a5d70,0x14000)]):w(r,'<Q',0 if (n>>i)&1 else P+base)
    w(0x2a5cd8,'<Q',P+0x18000);w(0x2a5ce4,'<I',[0,1,116,0xffffffff][n%4])
    w(0x2a5338,'<Q',[0,1,M][n%3]);w(0x20ad40,'<B',[0,0,1,255][n//3%4]);w(0x2a5d08,'<I',[0,1,0xffffffff][n%3])
    for base,count,stride,link in [(0,128,0x1a0,0x198),(0x12000,128,0x18,0x10),(0x14000,256,0x18,0x10)]:
        for i in range(count+4):
            following=P+base+(count+i)*stride if i<4 and n%3 else 0
            write(data,P+base+i*stride+link,'<Q',following)
    write(data,P+0x50000,'<QQII',0,0,0,0)
    return data
for op in range(5):
    for n in range(160):test(op,new(n),f'{names[op]}-{n}')
for n in range(32):
    d=new(n)
    for op in [0,1,2,3,4]:d=test(op,d,f'sequence-{n}-{names[op]}')
for op in [2,3,4]:
    for at in [1,2,3,4,8]:
        for r,size,value in [(0x2876b0,8,M),(0x2876b0,8,999999),(0x2a5ce4,4,0),(0x2a5ce4,4,116),(0x2a75f8,8,M)]:
            d=new(1);write(d,B+0x2a5338,'<Q',0);write(d,B+0x2876b0,'<Q',3000);write(d,B+0x2a75f8,'<Q',0)
            write(d,P+0x50000,'<QQII',B+r,value,at,size);test(op,d,f'mutate-{op}-{at}-{r:x}-{value}')
finish()
