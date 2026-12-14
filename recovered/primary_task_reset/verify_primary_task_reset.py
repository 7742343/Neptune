"""EB2 only: bounded original-instruction/reset-source differential.

The original server-ranking thread is NOT run. Its six-argument creation and
CloseHandle calls are recorded at the external ABI. Local mode is expected to
omit exactly those two events, while matching reset memory and memory events.
"""
import argparse,ctypes as C,datetime,hashlib,json,pathlib,random,socket,struct,sys,time
assert socket.gethostname().upper()=='PC-20260922EB2', 'Run only inside verified EB2'
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for name in ['image','probe','output']:p.add_argument('--'+name,type=pathlib.Path,required=True)
p.add_argument('--cases-per-function',type=int,default=32)
a=p.parse_args();assert 2<=a.cases_per_function<=256;a.output.mkdir(exist_ok=False)
raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
B,S,A,T=0x140000000,0x7f000000000,0x7e000000000,0x7d000000000
ARENA=0x180000;MASK=(1<<64)-1
lib=C.CDLL(str(a.probe))
lib.primary_task_reset_schema.argtypes=[C.c_void_p];lib.primary_task_reset_schema.restype=C.c_uint32
lib.primary_task_reset_probe.argtypes=[C.c_uint32,C.c_uint32,C.c_void_p,C.c_void_p]
lib.primary_task_reset_probe.restype=C.c_uint32
triples=(C.c_uint64*2048)();num=lib.primary_task_reset_schema(triples)
fields=[tuple(triples[i*3:i*3+3]) for i in range(num)];packet_size=max(off+size for address,size,off in fields)
for i,(begin,size,_) in enumerate(fields):
    assert not any(max(begin,b)<min(begin+size,b+n) for b,n,_ in fields[i+1:]),hex(begin)
def offset(address):
    for begin,size,off in fields:
        if begin<=address<begin+size:return off+address-begin
    raise KeyError(hex(address))
def write(packet,address,fmt,*values):struct.pack_into(fmt,packet,offset(address),*values)
def put(address,fmt,*values):u.mem_write(address,struct.pack(fmt,*values))
def reg(name):return u.reg_read(getattr(X,'UC_X86_REG_'+name.upper()))
def setreg(name,value):u.reg_write(getattr(X,'UC_X86_REG_'+name.upper()),value&MASK)
rvas=[0x48318,0x69978,0x54654,0x494c0,0x48b3c,0x74610,0x5418c,0x6a12c,0x6a6f8,0x741f8,0x74ab4,0x72fac,0x540e8,0x5437c,0x73058]
ends=[0x483bb,0x69a21,0x54770,0x49573,0x48c91,0x746c7,0x54261,0x6a1e8,0x6a867,0x742bd,0x74b6b,0x73057,0x54127,0x54407,0x730c0]
names=['split','address','secondary','spatial','cluster','reference','selected','auxiliary','object','primary','entity','tracked','all_caches','full_reset','tracked_counts']
ranges=list(zip(rvas,ends))+[(0x6a580,0x6a61a),(0x53fc0,0x54068),(0x32fd0,0x32ffa)]
# owner RVA, old-table base, bucket count, stride, next, optional attachment/capacity
tables=[
    (0x2a7218,0,4096,0x20,0x18,0,0),(0x2a6788,0x21000,16,0x18,0x10,0,0),
    (0x2a6f48,0x22000,32,0x90,0x88,0x78,0x84),(0x2a6f88,0x24000,64,0x48,0x40,0,0),
    (0x2a7000,0x26000,256,0xc8,0xc0,0x50,0xbc),(0x2a6f10,0x33000,2048,0x30,0x28,0,0),
    (0x2a6d88,0x4c000,128,0x20,0x18,0,0),(0x2a70f8,0x4e000,256,0xb0,0xa8,0,0),
    (0x2a6db0,0x5a000,64,0x80,0x78,0,0),(0x2a5d80,0x5d000,128,0x1a0,0x198,0,0),
    (0x2a5d78,0x6b000,128,0x18,0x10,0,0),(0x2a5d70,0x6c000,256,0x18,0x10,0,0),
    (0x2a6e70,0x6e000,64,0x160,0x158,0,0),(0x2a5418,0x74000,128,0x20,0x18,0,0)]
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
for address,size in [(B,(len(raw)+4095)&~4095),(S,0x100000),(A,ARENA+4096),(T,4096)]:u.mem_map(address,size)
u.mem_write(B,raw);put(B+0x10b1f0,'<Q',T+0x100)
rows=[];failures=[];read_set=set();write_set=set();start=time.monotonic()
events=[];state={};cursor=0x80000;memory_calls=0;memory_events=0;thread_events=0;removed_events=0
def finish():
    result={'status':'FAIL' if failures else 'PASS','cases':len(rows),'mismatches':len(failures),
        'execution_vm':socket.gethostname(),'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),
        'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),
        'source_identity':{f.name:hashlib.sha256(f.read_bytes()).hexdigest() for f in pathlib.Path(__file__).parent.iterdir() if f.is_file()},
        'functions':dict(zip(names,[hex(r) for r in rvas])),'memory_events':memory_events,
        'original_thread_events':thread_events,'local_intentionally_removed_thread_events':removed_events,
        'read_set':sorted(read_set),'write_set':sorted(write_set),'seconds':time.monotonic()-start,
        'local_policy':'No server-ranking thread; same synchronous reset memory; no invented rank/query-success state',
        'boundaries':['real original reset instructions and all nested reset helpers','full 1.5 MiB arena and owner fields',
            'external allocation/free ABI; deterministic fresh bytes and ordered callback mutations',
            'original thread creation and CloseHandle ABI recorded but dispatcher/workers not executed',
            'local policy omits exactly original create/close events; not claimed whole-program equivalence'],
        'original_reset_adapters':True,'local_reset_policy':True,'server_worker_executed':False,'all_14_tasks':False,'whole_application':False}
    for name,value in [('verification-primary-task-reset.json',result),('runs.json',rows),('failures.json',failures),('schema.json',fields)]:
        (a.output/name).write_text(json.dumps(value,indent=2)+'\n',encoding='utf-8')
    print(json.dumps(result),flush=True)
def ret(value=0):
    sp=reg('rsp');pc=struct.unpack('<Q',u.mem_read(sp,8))[0];setreg('rax',value);setreg('rsp',sp+8);setreg('rip',pc)
def event(values):
    global memory_calls
    events.append(list(values))
    if values[0] not in [1,2]:return
    memory_calls+=1
    address,value,at,size,handle=struct.unpack('<QQIIQ',u.mem_read(A+ARENA,32))
    if memory_calls==at and size:u.mem_write(address,struct.pack('<Q',value)[:size])
def boundary(emu,pc,size,user):
    global cursor
    if pc==B+0xb46f0:
        n=reg('rcx');dst=A+cursor;cursor=(cursor+n+15)&~15
        assert cursor<=0x100000
        u.mem_write(dst,b'\xcd'*n);event([1,dst,n,0,0,0,0,0]);ret(dst);return
    if pc==B+0xb4dd4:event([2,reg('rcx'),0,0,0,0,0,0]);ret();return
    if pc==B+0x109620:u.mem_write(reg('rcx'),bytes([reg('rdx')&255])*reg('r8'));ret(reg('rcx'));return
    if pc==B+0xb2308:
        flags=struct.unpack('<I',u.mem_read(reg('rsp')+0x28,4))[0]
        thread_id=struct.unpack('<Q',u.mem_read(reg('rsp')+0x30,8))[0]
        handle=struct.unpack('<Q',u.mem_read(A+ARENA+24,8))[0]
        event([3,reg('rcx'),reg('rdx'),reg('r8'),reg('r9'),flags,thread_id,handle]);ret(handle);return
    if pc==T+0x100:event([4,reg('rcx'),0,0,0,0,0,0]);ret();return
    if pc==T:state['done']=True;emu.emu_stop();return
    if any(B+lo<=pc<B+hi for lo,hi in ranges):return
    state['unknown']=hex(pc);emu.emu_stop()
def read(emu,access,address,size,value,user):read_set.add(f'{address-B:x}:{size}')
def changed(emu,access,address,size,value,user):write_set.add(f'{address-B:x}:{size}')
def fault(emu,access,address,size,value,user):state['fault']={'pc':hex(reg('rip')),'address':hex(address),'access':access,'size':size};return False
u.hook_add(U.UC_HOOK_BLOCK,boundary)
u.hook_add(U.UC_HOOK_MEM_READ,read,begin=B+0x20ad00,end=B+0x2d2400)
u.hook_add(U.UC_HOOK_MEM_WRITE,changed,begin=B+0x20ad00,end=B+0x2d2400)
u.hook_add(U.UC_HOOK_MEM_INVALID,fault)
def test(op,packet,label,original=False):
    global cursor,memory_calls,memory_events,thread_events,removed_events
    cursor=0x80000;memory_calls=0;events.clear();state.clear();state.update(done=False,unknown=None,fault=None)
    for address,size,off in fields:u.mem_write(address,bytes(packet[off:off+size]))
    for i,r in enumerate(['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']):setreg(r,A+0x7c000+0x100*i)
    if op==14:
        setreg('rcx',B+0x32fd0)
        for r in [0x2d23b0,0x2d23b4,0x2d23b8]:put(B+r,'<I',0)
    setreg('rsp',S+0x80008);setreg('eflags',0x202);setreg('mxcsr',0x1f80);put(reg('rsp'),'<Q',T)
    error=None
    try:u.emu_start(B+rvas[op],0,timeout=2000000,count=500000)
    except U.UcError as e:error=str(e)
    expected=bytearray(packet)
    for address,size,off in fields:expected[off:off+size]=u.mem_read(address,size)
    actual=C.create_string_buffer(bytes(packet));out=(C.c_uint64*32768)()
    n=lib.primary_task_reset_probe(op,int(original),actual,out);actual=actual.raw[:packet_size]
    actual_events=[list(out[i:i+8]) for i in range(0,n,8)]
    expected_events=events[:] if original else [e for e in events if e[0] not in [3,4]]
    memory_events+=sum(e[0] in [1,2] for e in events);thread_events+=sum(e[0] in [3,4] for e in events)
    if not original:removed_events+=sum(e[0] in [3,4] for e in events)
    ok=state['done'] and not error and actual==expected and actual_events==expected_events
    rows.append({'id':label,'original_adapter':original,'match':ok,'state':dict(state),'memory_calls':memory_calls,
                 'original_thread_events':sum(e[0] in [3,4] for e in events),'expected_event_difference':not original and events!=expected_events})
    if not ok:
        diffs=[]
        for address,size,off in fields:
            if expected[off:off+size]==actual[off:off+size]:continue
            differing=[i for i in range(size) if expected[off+i]!=actual[off+i]]
            diffs.append({'address':hex(address),'size':size,'different_bytes':len(differing),
                'first_differences':[{'address':hex(address+i),'original':expected[off+i],'recovered':actual[off+i]} for i in differing[:64]]})
        (a.output/'failure-input.bin').write_bytes(packet)
        failures.append({'id':label,'state':dict(state),'error':error,'fields':diffs,'original_events':events[:],
                         'expected_events':expected_events,'recovered_events':actual_events});finish();raise SystemExit(1)
    if len(rows)%64==0:print(json.dumps({'completed':len(rows),'mismatches':len(failures)}),flush=True)
    return bytearray(actual)
rng=random.Random(0x5437c)
def new(n):
    data=bytearray(rng.randbytes(packet_size));mask=0 if n==0 else (1<<len(tables))-1 if n==1 else (n*0x9e37)&((1<<len(tables))-1)
    for index,(rva,base,count,stride,link,attached,capacity) in enumerate(tables):
        write(data,B+rva,'<Q',0 if mask&(1<<index) else A+base)
        for shift in [0,0x100000]:
            for i in range(count+4):
                following=0
                if n%4!=1:
                    if i==0:following=count
                    elif i==count:following=count+1
                    elif i==count//2:following=count+2
                    elif i==count+2:following=count+3
                write(data,A+shift+base+i*stride+link,'<Q',A+shift+base+following*stride if following else 0)
                if attached:
                    attach_base=0x77000+(0 if index==2 else 0x500)+i*0x20
                    write(data,A+shift+base+i*stride+attached,'<Q',0 if (i+n)%7==0 else A+shift+attach_base)
                    write(data,A+shift+base+i*stride+capacity,'<I',[0,0,1,0xffffffff][(i+n)%4])
                if rva==0x2a70f8:
                    for j,field in enumerate([0x20,0x21,0x22,0x23,0x24,0x25,0x3a]):
                        write(data,A+shift+base+i*stride+field,'<B',[0,1,2,255][(i+n+j)%4])
    write(data,B+0x2a5cd8,'<Q',A+0x76000);write(data,B+0x2a5ce4,'<I',[116,0,1,0xffffffff][n%4])
    write(data,A+ARENA,'<QQIIQ',0,0,0,0,[0,1,0x123456789abc][n%3])
    return data
for op in range(15):
    for n in range(a.cases_per_function):
        data=new(n)
        if op==14:write(data,B+0x2a70f8,'<Q',A+0x4e000)
        test(op,data,f'{names[op]}-{n}-local')
        if op in [7,11,12,13]:test(op,data,f'{names[op]}-{n}-original',True)
# Repeat resets against the state produced by the previous call. Allocator
# outputs are no longer dereferenced after release; a second reset must not
# recreate the remote dispatcher once the tracked owner exists.
for n in range(8):
    data=new(n)
    for op in [12,13,14]:data=test(op,data,f'sequence-{n}-{names[op]}')
# Re-read shared owner after an allocator/free callback; existing per-node
# references and next pointers must remain captured at the original points.
for op,index in [(0,0),(1,1),(2,2),(3,3),(4,4),(5,5),(6,6),(7,8),(8,9),(9,12),(10,13)]:
    rva,base,*_=tables[index]
    data=new(0);write(data,A+ARENA,'<QQIIQ',B+rva,A+0x100000+base,1,8,0)
    test(op,data,f'owner-reread-{names[op]}')
for op in [2,4,12,13]:
    for at in [1,3,7]:
        for address,value,size in [(B+0x2a5ce4,0,4),(B+0x2a5338,MASK,8),
                                   (A+0x22000+0x84,5,4),(A+0x26000+0xbc,9,4)]:
            data=new(0);write(data,A+ARENA,'<QQIIQ',address,value,at,size,1)
            test(op,data,f'mutation-{op}-{at}-{address:x}')
finish()
