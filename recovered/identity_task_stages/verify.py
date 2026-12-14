"""EB2: spatial table, true reference insertion and original grid-key Shell sort."""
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
lib=C.CDLL(str(a.probe));lib.identity_task_stages_probe.argtypes=[C.c_uint32,C.c_void_p,C.c_void_p];lib.identity_task_stages_probe.restype=C.c_uint32
lib.identity_task_stages_schema.argtypes=[C.c_void_p];lib.identity_task_stages_schema.restype=C.c_uint32
triples=(C.c_uint64*1024)();num=lib.identity_task_stages_schema(triples)
fields=[tuple(triples[i*3:i*3+3]) for i in range(num)];packet_size=max(off+size for address,size,off in fields)
def offset(address):
    for begin,size,off in fields:
        if begin<=address<begin+size:return off+address-begin
    raise KeyError(hex(address))
def write(packet,address,fmt,*values):struct.pack_into(fmt,packet,offset(address),*values)
rvas=[0x50474,0x50930,0x6a6a8,0x6a868,0xe7968]
ends=[0x5092e,0x50f7b,0x6a6f8,0x6a922,0xe79a8]
names=['prepare_identity_task6','consume_identity_task6','lookup_identity','insert_identity','memory_prepare']
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
for addr,size in [(B,(len(raw)+4095)&~4095),(S,0x100000),(P,0xa0000),(T,4096)]:u.mem_map(addr,size)
u.mem_write(B,raw)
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
        'events':event_count,'functions':dict(zip(names,[hex(x) for x in rvas])),'seconds':time.monotonic()-start,
        'read_set':sorted(read_set),'write_set':sorted(writes),'boundaries':['allocator/reallocator with deterministic bytes','scatter ABI: exact order/address/size/output/count','memcmp','diagnostic text identity, pointer, length, first unit and retained arena'],
        'actual_table_helpers':True,'all_14_tasks':False,'whole_application':False}
    for name,value in [('verification-identity-task-stages.json',result),('runs.json',rows),('failures.json',failures),('schema.json',fields)]:
        (a.output/name).write_text(json.dumps(value,indent=2)+'\n',encoding='utf-8')
    print(json.dumps(result),flush=True)
def boundary(emu,pc,size,user):
    global heap
    if pc in [B+0xb46f0,B+0xb4e5c]:
        old=reg('rcx') if pc==B+0xb4e5c else 0;size=reg('rdx') if old else reg('rcx')
        assert size<=0x10000 and heap+size<=P+0x80000
        dst=heap;heap+=(size+15)&~15
        events.extend([int(bool(old)),old,size,dst,0,0,0,0])
        u.mem_write(dst,bytes(u.mem_read(old,size)) if old else b'\xcd'*size);ret(dst);return
    if pc==T+0x100:
        sp=reg('rsp');events.extend([2,reg('rcx'),reg('rdx'),reg('r8'),reg('r9'),struct.unpack('<Q',u.mem_read(sp+40,8))[0],struct.unpack('<I',u.mem_read(B+0x287698,4))[0],0]);ret(1);return
    if pc==T:state['done']=True;emu.emu_stop();return
    if pc==B+0x1099c0:
        x,y=bytes(u.mem_read(reg('rcx'),reg('r8'))),bytes(u.mem_read(reg('rdx'),reg('r8')));ret(0 if x==y else (1 if x>y else -1));return
    if pc==B+0xa77a0:
        ptr=reg('rdx');n=0
        while bytes(u.mem_read(ptr+n*2,2))!=b'\0\0':n+=1
        first=struct.unpack('<H',u.mem_read(ptr,2))[0];events.extend([3,reg('rcx'),ptr,n,first,0,0,0]);ret();return
    if pc==B+0x109620:u.mem_write(reg('rcx'),bytes([reg('rdx')&255])*reg('r8'));ret(reg('rcx'));return
    if any(B+lo<=pc<B+hi for lo,hi in zip(rvas,ends)):return
    state['unknown']=hex(pc);emu.emu_stop()
def read(emu,access,addr,size,value,user):read_set.add(f'{addr-B:x}:{size}')
def changed(emu,access,addr,size,value,user):writes.add(f'{addr-B:x}:{size}')
def fault(emu,access,addr,size,value,user):state['fault']={'pc':hex(reg('rip')),'address':hex(addr),'access':access,'size':size};return False
for addr in [0x5eacc8,0x5eb1f0]:put(B+addr,'<Q',T+0x100)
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
    if op>=2:setreg('rcx',struct.unpack('<Q',u.mem_read(P+0x90010,8))[0])
    error=None
    try:u.emu_start(B+rvas[op],0,timeout=1000000,count=100000)
    except U.UcError as e:error=str(e)
    if op>=2:put(P+0x90000,'<Q',reg('rax'))
    expected=bytearray(packet)
    for addr,size,off in fields:expected[off:off+size]=u.mem_read(addr,size)
    actual=C.create_string_buffer(bytes(packet));ev=(C.c_uint64*4096)();n=lib.identity_task_stages_probe(op,actual,ev);ev=list(ev[:n]);actual=actual.raw[:packet_size];event_count+=len(events)//8
    ok=state['done'] and not error and expected==actual and events==ev
    rows.append({'id':label,'match':ok,'state':dict(state)})
    if not ok:
        diffs=[{'address':hex(addr),'original':expected[off:off+size].hex(),'recovered':actual[off:off+size].hex()}
            for addr,size,off in fields if expected[off:off+size]!=actual[off:off+size]]
        failures.append({'id':label,'input':packet.hex(),'state':dict(state),'error':error,'fields':diffs,'original_events':events[:],'recovered_events':ev});finish();raise SystemExit(1)
    if len(rows)%512==0:print(json.dumps({'completed':len(rows),'mismatches':len(failures)}),flush=True)
    return bytearray(actual)
rng=random.Random(0x50930)
keys=[]
for i in range(144):
    value=0x10000+(0x100000 if i>=128 else 0)
    while ((((value>>3)*0x397f4a7c15)&M)>>32)&127!=i%128:value+=8
    keys.append(value)
ptrs=[0,1,0xfff8,0x10000,0x10008,0x7ffffffffff8,0x800000000000,M]
types=['trainingroom','ugchub','tutorial','airoyale','custom','event','arcade','official','competitive','unknown','bad-prefix']
def new(n):
    data=bytearray(rng.randbytes(packet_size))
    def w(r,fmt,*v):write(data,B+r,fmt,*v)
    phase=n%5;generation=[0,1,2,10,0xfffffffe,0xffffffff][n//5%6]
    w(0x2a5338,'<Q',ptrs[n//4%8]);w(0x2a5d80,'<Q',P+0x20000);w(0x2a5d08,'<I',generation);w(0x2a542c,'<B',phase)
    w(0x2a5cd8,'<Q',0 if phase==0 and n%3==0 else P+0x10000);w(0x2a5ce4,'<I',[0,65,100,189,0xffffffff][n//9%5])
    w(0x2a5cc8,'<Q',ptrs[n//2%8]);count=([-1,0,1,2,8,16,1000,1001] if phase==0 else [-1,0,1,2,8,16])[n//3%(8 if phase==0 else 6)];w(0x2a5cd0,'<i',count)
    w(0x2a5cf8,'<Q',0 if phase==0 and n%4==0 else P);w(0x2a5d04,'<i',[-1,0,1,8,1000][n//8%5]);w(0x2a5d6c,'<i',n%16)
    for i in range(16):write(data,P+i*8,'<Q',keys[(n+i)%144] if (n+i)%3 else ptrs[(n+i)%8])
    w(0x2a5ce8,'<Q',ptrs[n//4%8]);text_count=[0,64,65,66,189,190][n//6%6] if phase==0 else [0,65,100,189][n//7%4];w(0x2a5cf0,'<i',text_count)
    chosen=types[n//5%len(types)];text=('match.bro.'+chosen+'.A.b.123456789abc') if chosen!='bad-prefix' else 'other-text'
    text=(text+'x'*256)[:max(0,text_count-1)]+('Q' if n//11%3==0 else '\0')
    encoded=text.encode('utf-16-le');base=offset(P+0x10000);data[base:base+len(encoded)]=encoded
    for i in range(144):
        node=P+0x20000+i*0x1a0;seen=[generation,(generation-1)&0xffffffff,(generation-2)&0xffffffff,0xffffffff][(n+i)%4]
        following=P+0x20000+(128+i)*0x1a0 if i<16 else 0
        write(data,node,'<QIB',keys[i] if (n+i)%7 else 0,seen,[0,1,2,255][(n+i)%4]);write(data,node+0x198,'<Q',following)
    w(0x2a60d0,'<Q',P+0x20000+(n%144)*0x1a0);w(0x2a60d8,'<Q',P+0x30000)
    for i,(r,limit,dst) in enumerate([(0x2a5d10,33,0x4c),(0x2a5d20,12,0xb8),(0x2a5d30,41,0xd0)]):
        number=([-1,0,1,2,limit,limit+1] if phase!=3 else [1,2,limit])[n//(i+2)%(6 if phase!=3 else 3)]
        w(r,'<Q',ptrs[(n//3+i)%8]);w(r+8,'<i',number)
        for j in range(limit):write(data,P+0x30000+dst+j*2,'<H',[0,31,32,65,126,127,0x4e00,0xffff][(n+j)%8])
        if phase==3:write(data,P+0x30000+dst+(number-1)*2,'<H',0 if n//4%2 else 1)
    w(0x28eff1,'<B',[0,1,255][n//8%3]);w(0x291b96,'<B',[0,1,255][n//13%3])
    w(0x287688,'<QII',0 if n%9==0 else 0x12345,n%2,n%2);w(0x287698,'<I',[0,1,0xfffffffe,0xffffffff][n%4]);write(data,P+0x90008,'<I',0x1f80);write(data,P+0x90010,'<Q',keys[n%144] if n%2 else ptrs[n//2%8])
    return data
for op in range(4):
    for n in range(512 if op<2 else 256):test(op,new(n),f'{names[op]}-{n}')
finish()
