"""EB2: secondary table, true reference insertion and ntdll qsort with original comparator."""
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
lib=C.CDLL(str(a.probe));lib.secondary_tasks_probe.argtypes=[C.c_uint32,C.c_void_p,C.c_void_p];lib.secondary_tasks_probe.restype=C.c_uint32
lib.secondary_tasks_schema.argtypes=[C.c_void_p];lib.secondary_tasks_schema.restype=C.c_uint32
triples=(C.c_uint64*1024)();num=lib.secondary_tasks_schema(triples)
fields=[tuple(triples[i*3:i*3+3]) for i in range(num)];packet_size=max(off+size for address,size,off in fields)
def offset(address):
    for begin,size,off in fields:
        if begin<=address<begin+size:return off+address-begin
    raise KeyError(hex(address))
def write(packet,address,fmt,*values):struct.pack_into(fmt,packet,offset(address),*values)
rvas=[0x54770,0x54498,0x4d8cc,0x32f38,0x747d4]
ends=[0x5488c,0x54654,0x4d961,0x32fb7,0x74899]
names=['prepare_secondary','compact_secondary','begin_secondary_task9','compare_secondary','insert_reference']
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
for addr,size in [(B,(len(raw)+4095)&~4095),(S,0x100000),(P,0xa0000),(T,4096)]:u.mem_map(addr,size)
u.mem_write(B,raw)
qsort_pointer=struct.unpack_from("<Q",raw,0x5eab70)[0];u.mem_map(qsort_pointer&~4095,4096)
def reg(r):return u.reg_read(getattr(X,'UC_X86_REG_'+r.upper()))
def setreg(r,v):u.reg_write(getattr(X,'UC_X86_REG_'+r.upper()),v&M)
def put(addr,fmt,*v):u.mem_write(addr,struct.pack(fmt,*v))
def ret(v=0):
    sp=reg('rsp');pc=struct.unpack('<Q',u.mem_read(sp,8))[0];setreg('rax',v);setreg('rsp',sp+8);setreg('rip',pc)
rows=[];failures=[];read_set=set();writes=set();start=time.monotonic();state={};events=[];heap=P+0x40000;event_count=0
def finish():
    result={'status':'FAIL' if failures else 'PASS','cases':len(rows),'mismatches':len(failures),
        'execution_vm':socket.gethostname(),'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),
        'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),
        'source_identity':{p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in pathlib.Path(__file__).parent.iterdir() if p.is_file()},
        'events':event_count,'native_sort_calls':sort_calls,'original_comparator_calls':comparisons,'functions':dict(zip(names,[hex(x) for x in rvas])),'seconds':time.monotonic()-start,
        'read_set':sorted(read_set),'write_set':sorted(writes),'boundaries':['allocator and reallocator with deterministic returned bytes; full event and arena comparison'],
        'actual_table_helpers':True,'all_14_tasks':False,'whole_application':False}
    for name,value in [('verification-secondary-tasks.json',result),('runs.json',rows),('failures.json',failures),('schema.json',fields)]:
        (a.output/name).write_text(json.dumps(value,indent=2)+'\n',encoding='utf-8')
    print(json.dumps(result),flush=True)

# 5EAB70 was resolved from the capture's export inventory to ntdll!qsort,
# RVA 0x90CE0. Use that real Windows API, not a made-up sorting callback.
qsort_pointer=struct.unpack_from('<Q',raw,0x5eab70)[0]
ntdll=C.WinDLL('ntdll.dll');callback_type=C.CFUNCTYPE(C.c_int,C.c_void_p,C.c_void_p)
native_sort=ntdll.qsort;native_sort.argtypes=[C.c_void_p,C.c_size_t,C.c_size_t,callback_type];native_sort.restype=None
cmpu=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
for addr,size in [(B+0x32000,0x2000),(S,0x10000),(P,0xa0000),(T,4096)]:cmpu.mem_map(addr,size)
cmpu.mem_write(B+0x32000,raw[0x32000:0x34000]);sort_calls=0;comparisons=0;callback_error=None
@callback_type
def original_compare(pa,pb):
    global comparisons,callback_error
    try:
        aa=C.c_uint64.from_address(pa).value;bb=C.c_uint64.from_address(pb).value
        cmpu.mem_write(P+0x90010,struct.pack('<QQ',aa,bb));cmpu.mem_write(S+0x8008,struct.pack('<Q',T))
        for name,value in [('RSP',S+0x8008),('RCX',P+0x90010),('RDX',P+0x90018),('EFLAGS',0x202),('MXCSR',reg('mxcsr'))]:cmpu.reg_write(getattr(X,'UC_X86_REG_'+name),value)
        cmpu.emu_start(B+0x32f38,T,count=1000)
        assert cmpu.reg_read(X.UC_X86_REG_RIP)==T
        comparisons+=1;return C.c_int32(cmpu.reg_read(X.UC_X86_REG_EAX)).value
    except Exception as e:callback_error=repr(e);return 0
def original_sort():
    global sort_calls,callback_error
    address,count,width=reg('rcx'),reg('rdx'),reg('r8');assert width==8 and count<=96 and reg('r9')==B+0x32f38
    array=(C.c_uint64*count).from_buffer_copy(bytes(u.mem_read(address,count*8)))
    cmpu.mem_write(P,bytes(u.mem_read(P,0x80000)));callback_error=None
    native_sort(array,count,width,original_compare)
    assert callback_error is None,callback_error
    if count:u.mem_write(address,bytes(array))
    sort_calls+=1;ret()

def boundary(emu,pc,size,user):
    if pc==qsort_pointer:original_sort();return
    global heap
    if pc in [B+0xb46f0,B+0xb4e5c]:
        old=reg('rcx') if pc==B+0xb4e5c else 0;size=reg('rdx') if old else reg('rcx')
        assert size<=0x10000 and heap+size<=P+0x80000
        dst=heap;heap+=(size+15)&~15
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
    global heap,event_count
    heap=P+0x40000;events.clear()
    state.clear();state.update(done=False,unknown=None,fault=None)
    for addr,size,off in fields:u.mem_write(addr,bytes(packet[off:off+size]))
    for i,r in enumerate(['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']):setreg(r,P+0x4000+0x100*i)
    setreg('rsp',S+0x80008);setreg('eflags',0x202);setreg('mxcsr',struct.unpack('<I',u.mem_read(P+0x90008,4))[0]);put(reg('rsp'),'<Q',T)
    if op==3:setreg('rcx',P+0x38000);setreg('rdx',P+0x38008)
    error=None
    try:u.emu_start(B+rvas[op],0,timeout=1000000,count=100000)
    except U.UcError as e:error=str(e)
    if op==2:put(P+0x90000,'<i',reg('al'))
    if op==3:put(P+0x90000,'<I',reg('eax'))
    expected=bytearray(packet)
    for addr,size,off in fields:expected[off:off+size]=u.mem_read(addr,size)
    actual=C.create_string_buffer(bytes(packet));ev=(C.c_uint64*4096)();n=lib.secondary_tasks_probe(op,actual,ev);ev=list(ev[:n]);actual=actual.raw[:packet_size];event_count+=len(events)//4
    ok=state['done'] and not error and expected==actual and events==ev
    rows.append({'id':label,'match':ok,'state':dict(state)})
    if not ok:
        diffs=[{'address':hex(addr),'original':expected[off:off+size].hex(),'recovered':actual[off:off+size].hex()}
            for addr,size,off in fields if expected[off:off+size]!=actual[off:off+size]]
        failures.append({'id':label,'input':packet.hex(),'state':dict(state),'error':error,'fields':diffs,'original_events':events[:],'recovered_events':ev});finish();raise SystemExit(1)
    if len(rows)%512==0:print(json.dumps({'completed':len(rows),'mismatches':len(failures)}),flush=True)
    return bytearray(actual)
rng=random.Random(0x54498)
def new(n):
    data=bytearray(rng.randbytes(packet_size))
    def w(r,fmt,*v):write(data,B+r,fmt,*v)
    t=[0,1,2000,2001,(1<<63)-1,1<<63,M][n%7];w(0x2876b0,'<Q',t)
    gen=[0,1,2,3,0xfffffffe,0xffffffff][n%6];w(0x2876c8,'<I',gen);w(0x2a794c,'<I',gen if n%3==0 else (gen-1)&0xffffffff)
    w(0x2a6f48,'<Q',P);w(0x2a6f10,'<Q',P+0x10000);w(0x2a6f38,'<I',[0,1,0xffffffff][n%3])
    for r,o in [(0x2a6f50,0x28000),(0x2a6f70,0x2c000)]:w(r,'<Q',0 if n%5==0 else P+o)
    for r in [0x2a6f58,0x2a6f78]:w(r,'<i',0 if n%5==0 else [-1,0,1,64,192,512][n//3%6])
    values=[0,0x80000000,1,0x80000001,0x3f800000,0xbf800000,0x43960000,0xc3960000,0x7f800000,0xff800000,0x7fc12345,0x7f812345,0x7f7fffff]
    for i in range(96):
        node=P+i*0x90;idx=i%32;layer=i//32
        address=0 if (n+i)%4==0 else 0x10000+((i*13+n)%96)*8
        generation=[gen,(gen-1)&0xffffffff,(gen-2)&0xffffffff,0xffffffff][(i+n//5)%4]
        time=(t-[0,1999,2000,2001,1<<63][(i+n//3)%5])&M
        following=P+(i+32)*0x90 if layer<2 and (n%3==0 or idx%2==0) else 0
        write(data,node,'<QI',address,generation);write(data,node+0xc,'<BBB',[0,1,0x1d,255][(i+n//7)%4],[0,1,2,255][(i+n)%4],0x55)
        write(data,node+0x18,'<Q',time)
        for k in range(3):write(data,node+0x50+k*4,'<I',values[(i+k+n)%len(values)] if n%2 else rng.getrandbits(32))
        write(data,node+0x78,'<Qi',P+0x30000+i*32,[-1,0,1,2,3,4][(i+n)%6]);write(data,node+0x88,'<Q',following)
        for k in range(4):write(data,P+0x30000+i*32+k*8,'<Q',0x100000+((i*7+k)%97)*8)
    for i in range(2048):
        node=P+0x10000+i*0x30;write(data,node,'<Q',0);write(data,node+0x18,'<Q',P+0x38020);write(data,node+0x28,'<Q',0)
    write(data,P+0x38020,'<I',0x11223344);write(data,P+0x38000,'<QQ',P+(n%96)*0x90,P+((n*7)%96)*0x90)
    write(data,P+0x90008,'<I',[0x1f80,0x9fc0,0x3f80,0x5f80,0x7f80][n%5])
    return data
for op in range(4):
    for n in range(160):test(op,new(n),f'{names[op]}-{n}')
for n in range(32):
    d=new(n)
    for op in [0,1,2]:d=test(op,d,f'sequence-{n}-{names[op]}')
finish()
