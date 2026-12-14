"""EB2: primary-table preparation, compaction and actual task-8 initializer."""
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
lib=C.CDLL(str(a.probe));lib.read_task_tables_probe.argtypes=[C.c_uint32,C.c_void_p,C.c_void_p];lib.read_task_tables_probe.restype=C.c_uint32
lib.read_task_tables_schema.argtypes=[C.c_void_p];lib.read_task_tables_schema.restype=C.c_uint32
triples=(C.c_uint64*1024)();num=lib.read_task_tables_schema(triples)
fields=[tuple(triples[i*3:i*3+3]) for i in range(num)];packet_size=max(off+size for address,size,off in fields)
def offset(address):
    for begin,size,off in fields:
        if begin<=address<begin+size:return off+address-begin
    raise KeyError(hex(address))
def write(packet,address,fmt,*values):struct.pack_into(fmt,packet,offset(address),*values)
rvas=[0x742c0,0x740e8,0x515b4]
ends=[0x743d8,0x741b1,0x51649]
names=['prepare_primary','compact_primary','begin_primary_task8']
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
for addr,size in [(B,(len(raw)+4095)&~4095),(S,0x100000),(P,0x40000),(T,4096)]:u.mem_map(addr,size)
u.mem_write(B,raw)
def reg(r):return u.reg_read(getattr(X,'UC_X86_REG_'+r.upper()))
def setreg(r,v):u.reg_write(getattr(X,'UC_X86_REG_'+r.upper()),v&M)
def put(addr,fmt,*v):u.mem_write(addr,struct.pack(fmt,*v))
def ret(v=0):
    sp=reg('rsp');pc=struct.unpack('<Q',u.mem_read(sp,8))[0];setreg('rax',v);setreg('rsp',sp+8);setreg('rip',pc)
rows=[];failures=[];read_set=set();writes=set();start=time.monotonic();state={};events=[];allocations=0;event_count=0
def finish():
    result={'status':'FAIL' if failures else 'PASS','cases':len(rows),'mismatches':len(failures),
        'execution_vm':socket.gethostname(),'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),
        'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),
        'source_identity':{p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in pathlib.Path(__file__).parent.iterdir() if p.is_file()},
        'events':event_count,'functions':dict(zip(names,[hex(x) for x in rvas])),'seconds':time.monotonic()-start,
        'read_set':sorted(read_set),'write_set':sorted(writes),'boundaries':['allocator and reallocator with deterministic returned bytes; full event and arena comparison'],
        'actual_table_helpers':True,'all_14_tasks':False,'whole_application':False}
    for name,value in [('verification-read-task-tables.json',result),('runs.json',rows),('failures.json',failures),('schema.json',fields)]:
        (a.output/name).write_text(json.dumps(value,indent=2)+'\n',encoding='utf-8')
    print(json.dumps(result),flush=True)
def boundary(emu,pc,size,user):
    global allocations
    if pc in [B+0xb46f0,B+0xb4e5c]:
        old=reg('rcx') if pc==B+0xb4e5c else 0;size=reg('rdx') if old else reg('rcx')
        assert size<=4096 and allocations<2
        dst=P+0x1a000+0x1000*allocations;allocations+=1
        events.extend([int(bool(old)),old,size,dst])
        u.mem_write(dst,bytes(u.mem_read(old,size)) if old else b'\xcd'*size);ret(dst);return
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
    global allocations,event_count
    allocations=0;events.clear()
    state.clear();state.update(done=False,unknown=None,fault=None)
    for addr,size,off in fields:u.mem_write(addr,bytes(packet[off:off+size]))
    for i,r in enumerate(['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']):setreg(r,P+0x4000+0x100*i)
    setreg('rsp',S+0x80008);setreg('eflags',0x202);setreg('mxcsr',0x1f80);put(reg('rsp'),'<Q',T)
    error=None
    try:u.emu_start(B+rvas[op],0,timeout=1000000,count=100000)
    except U.UcError as e:error=str(e)
    if op==2:put(P+0x30000,'<B',reg('al'))
    expected=bytearray(packet)
    for addr,size,off in fields:expected[off:off+size]=u.mem_read(addr,size)
    actual=C.create_string_buffer(bytes(packet));ev=(C.c_uint64*64)();n=lib.read_task_tables_probe(op,actual,ev);ev=list(ev[:n]);actual=actual.raw[:packet_size];event_count+=len(events)//4
    ok=state['done'] and not error and expected==actual and events==ev
    rows.append({'id':label,'match':ok,'state':dict(state)})
    if not ok:
        diffs=[{'address':hex(addr),'original':expected[off:off+size].hex(),'recovered':actual[off:off+size].hex()}
            for addr,size,off in fields if expected[off:off+size]!=actual[off:off+size]]
        failures.append({'id':label,'input':packet.hex(),'state':dict(state),'error':error,'fields':diffs,'original_events':events[:],'recovered_events':ev});finish();raise SystemExit(1)
    if len(rows)%512==0:print(json.dumps({'completed':len(rows),'mismatches':len(failures)}),flush=True)
    return bytearray(actual)
rng=random.Random(0x742c0)
def new(n):
    data=bytearray(rng.randbytes(packet_size))
    def w(r,fmt,*v):write(data,B+r,fmt,*v)
    t=[0,1,2000,2001,(1<<63)-1,1<<63,M][n%7];w(0x2876b0,'<Q',t)
    generation=[0,1,2,3,0xfffffffe,0xffffffff][n%6];w(0x2876c8,'<I',generation)
    w(0x2a7944,'<I',generation if n%3==0 else (generation-1)&0xffffffff)
    w(0x2a6e70,'<Q',P)
    for r,o in [(0x2a6e78,0x18000),(0x2a6e98,0x19000)]:w(r,'<Q',0 if n%5==0 else P+o)
    for r in [0x2a6e80,0x2a6ea0]:w(r,'<i',0 if n%5==0 else [-1,0,1,64,192,512][n//3%6])
    # 64 inline buckets, up to two actual collision nodes per bucket.
    for i in range(192):
        a=P+i*0x160;index=i%64;layer=i//64
        address=[0,1,M][(n//7+i)%3] if n%11 else 1
        gen=[generation,(generation-1)&0xffffffff,(generation-2)&0xffffffff,0xffffffff][(i+n//5)%4]
        ready=[0,1,2,255][(i+n)%4]
        previous=(t-[0,1,999,1000,2000,2001,M,1<<63][(i+n//3)%8])&M
        period=[0,1000,2000,M,1<<63][(i+n//4)%5]
        following=P+(i+64)*0x160 if layer<2 and (n%3==0 or index%2==0) else 0
        if n%13==0:gen=generation;ready=0
        if n%17==0:gen=(generation-2)&0xffffffff;ready=1
        write(data,a,'<Q',address);write(data,a+0xc,'<I',gen);write(data,a+0x15,'<B',ready)
        write(data,a+0x68,'<QQ',previous,period);write(data,a+0x158,'<Q',following)
    return data
for op in range(3):
    for n in range(320):test(op,new(n),f'{names[op]}-{n}')
for n in range(64):
    d=new(n)
    for op in [0,1,2]:d=test(op,d,f'sequence-{n}-{names[op]}')
finish()
