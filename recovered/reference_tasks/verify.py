"""EB2: 2048-bucket reference table and task-12 initializer."""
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
lib=C.CDLL(str(a.probe));lib.reference_tasks_probe.argtypes=[C.c_uint32,C.c_void_p,C.c_void_p];lib.reference_tasks_probe.restype=C.c_uint32
lib.reference_tasks_schema.argtypes=[C.c_void_p];lib.reference_tasks_schema.restype=C.c_uint32
triples=(C.c_uint64*1024)();num=lib.reference_tasks_schema(triples)
fields=[tuple(triples[i*3:i*3+3]) for i in range(num)];packet_size=max(off+size for address,size,off in fields)
def offset(address):
    for begin,size,off in fields:
        if begin<=address<begin+size:return off+address-begin
    raise KeyError(hex(address))
def write(packet,address,fmt,*values):struct.pack_into(fmt,packet,offset(address),*values)
rvas=[0x746c8,0x7489c,0x53dcc,0x747d4]
ends=[0x747d2,0x748d6,0x53e5a,0x74899]
names=['prepare_reference','count_reference','begin_reference_task12','insert_reference']
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
for addr,size in [(B,(len(raw)+4095)&~4095),(S,0x100000),(P,0x80000),(T,4096)]:u.mem_map(addr,size)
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
    for name,value in [('verification-reference-tasks.json',result),('runs.json',rows),('failures.json',failures),('schema.json',fields)]:
        (a.output/name).write_text(json.dumps(value,indent=2)+'\n',encoding='utf-8')
    print(json.dumps(result),flush=True)
def boundary(emu,pc,size,user):
    global allocations
    if pc in [B+0xb46f0,B+0xb4e5c]:
        old=reg('rcx') if pc==B+0xb4e5c else 0;size=reg('rdx') if old else reg('rcx')
        assert size<=0x10000 and allocations<2
        dst=P+0x40000+0x10000*allocations;allocations+=1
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
    if op==3:
        setreg('rcx',struct.unpack('<Q',u.mem_read(P+0x70008,8))[0]);setreg('rdx',struct.unpack('<Q',u.mem_read(P+0x70010,8))[0])
    error=None
    try:u.emu_start(B+rvas[op],0,timeout=1000000,count=100000)
    except U.UcError as e:error=str(e)
    if op==2:put(P+0x70000,'<B',reg('al'))
    expected=bytearray(packet)
    for addr,size,off in fields:expected[off:off+size]=u.mem_read(addr,size)
    actual=C.create_string_buffer(bytes(packet));ev=(C.c_uint64*64)();n=lib.reference_tasks_probe(op,actual,ev);ev=list(ev[:n]);actual=actual.raw[:packet_size];event_count+=len(events)//4
    ok=state['done'] and not error and expected==actual and events==ev
    rows.append({'id':label,'match':ok,'state':dict(state)})
    if not ok:
        diffs=[{'address':hex(addr),'original':expected[off:off+size].hex(),'recovered':actual[off:off+size].hex()}
            for addr,size,off in fields if expected[off:off+size]!=actual[off:off+size]]
        failures.append({'id':label,'input':packet.hex(),'state':dict(state),'error':error,'fields':diffs,'original_events':events[:],'recovered_events':ev});finish();raise SystemExit(1)
    if len(rows)%512==0:print(json.dumps({'completed':len(rows),'mismatches':len(failures)}),flush=True)
    return bytearray(actual)
rng=random.Random(0x746c8)
def new(n):
    data=bytearray(rng.randbytes(packet_size))
    def w(r,fmt,*v):write(data,B+r,fmt,*v)
    generation=[0,1,2,3,0xfffffffe,0xffffffff][n%6];w(0x2876c8,'<I',generation)
    w(0x2a7948,'<I',generation if n%3==0 else (generation-1)&0xffffffff)
    w(0x2a6f10,'<Q',P);w(0x2a6f18,'<Q',0 if n%5==0 else P+0x30000)
    w(0x2a6eb8,'<i',0 if n%5==0 else [-1,0,1,64,2112,8192][n//3%6])
    for i in range(2112):
        a=P+i*0x30
        address=[0,1,M][(n//7+i)%3] if n%11 else 1
        gen=[generation,(generation-1)&0xffffffff,0xffffffff][(i+n//5)%3]
        result=[0,0,1,0xffffffff][(i+n)%4]
        following=P+(2048+i)*0x30 if i<64 and n%2==0 else 0
        if n%13==0:gen=generation;result=0
        if n%17==0:gen=(generation-1)&0xffffffff;result=1
        write(data,a,'<Q',address);write(data,a+0x10,'<IIQ',result,gen,P+0x20000+i*4)
        write(data,P+0x20000+i*4,'<I',generation);write(data,a+0x28,'<Q',following)
    return data
for op in range(3):
    for n in range(128):test(op,new(n),f'{names[op]}-{n}')
for n in range(32):
    d=new(n)
    for op in [0,1,2]:d=test(op,d,f'sequence-{n}-{names[op]}')
for n in range(256):
    d=new(n);key=(0x10000+n*8) if n<200 else (M-(n-200)*0x1000)
    bucket=(((key>>3)*0x1b97f4a7c15)&M)>>32&0x7ff;head=P+bucket*0x30;b=P+2048*0x30;z=P+2049*0x30
    ref=P+0x20000+2111*4;write(d,P+0x70008,'<QQ',key,ref);write(d,ref,'<I',(n+0x1234)&0xffffffff)
    mode=n%8
    write(d,head,'<Q',0 if mode in [0,6] else key if mode==2 else key^8)
    write(d,head+0x28,'<Q',0 if mode in [0,1,2] else b)
    write(d,b,'<Q',key if mode in [3,6] else 0 if mode==4 else key^16)
    write(d,b+0x28,'<Q',z if mode==7 else 0);write(d,z,'<Q',0);write(d,z+0x28,'<Q',0)
    for node in [head,b,z]:
        oldref=struct.unpack_from('<Q',d,offset(node+0x18))[0];old=struct.unpack_from('<I',d,offset(oldref))[0]
        write(d,node+0x14,'<I',(old+[-1,0,1,0x7fffffff][n//8%4])&0xffffffff)
        write(d,node+0x10,'<I',0x11223344)
    test(3,d,f'insert-{n}-mode-{mode}')
finish()
