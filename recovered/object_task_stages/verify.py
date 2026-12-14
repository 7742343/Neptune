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
lib=C.CDLL(str(a.probe));lib.object_task_stages_probe.argtypes=[C.c_uint32,C.c_void_p,C.c_void_p];lib.object_task_stages_probe.restype=C.c_uint32
lib.object_task_stages_schema.argtypes=[C.c_void_p];lib.object_task_stages_schema.restype=C.c_uint32
triples=(C.c_uint64*1024)();num=lib.object_task_stages_schema(triples)
fields=[tuple(triples[i*3:i*3+3]) for i in range(num)];packet_size=max(off+size for address,size,off in fields)
def offset(address):
    for begin,size,off in fields:
        if begin<=address<begin+size:return off+address-begin
    raise KeyError(hex(address))
def write(packet,address,fmt,*values):struct.pack_into(fmt,packet,offset(address),*values)
rvas=[0x534d8,0x53744,0x37b78,0xe7968]
ends=[0x53742,0x53a0b,0x37c1c,0xe79a8]
names=['prepare_object_task4','consume_object_task4','valid_circle','memory_prepare']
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
        'read_set':sorted(read_set),'write_set':sorted(writes),'boundaries':['scatter prepare ABI with exact requests and completion pointers','memcpy with exact bytes'],
        'actual_table_helpers':True,'all_14_tasks':False,'whole_application':False}
    for name,value in [('verification-object-task-stages.json',result),('runs.json',rows),('failures.json',failures),('schema.json',fields)]:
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
    if pc==B+0x108f80:u.mem_write(reg('rcx'),bytes(u.mem_read(reg('rdx'),reg('r8'))));ret(reg('rcx'));return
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
    if op==2:setreg('rdx',B+0x2a5478);setreg('xmm2',struct.unpack('<I',u.mem_read(B+0x2a5480,4))[0])
    error=None
    try:u.emu_start(B+rvas[op],0,timeout=1000000,count=100000)
    except U.UcError as e:error=str(e)
    if op==2:put(P+0x90000,'<B',reg('al'))
    expected=bytearray(packet)
    for addr,size,off in fields:expected[off:off+size]=u.mem_read(addr,size)
    actual=C.create_string_buffer(bytes(packet));ev=(C.c_uint64*4096)();n=lib.object_task_stages_probe(op,actual,ev);ev=list(ev[:n]);actual=actual.raw[:packet_size];event_count+=len(events)//8
    ok=state['done'] and not error and expected==actual and events==ev
    rows.append({'id':label,'match':ok,'state':dict(state)})
    if not ok:
        diffs=[{'address':hex(addr),'original':expected[off:off+size].hex(),'recovered':actual[off:off+size].hex()}
            for addr,size,off in fields if expected[off:off+size]!=actual[off:off+size]]
        failures.append({'id':label,'input':packet.hex(),'state':dict(state),'error':error,'fields':diffs,'original_events':events[:],'recovered_events':ev});finish();raise SystemExit(1)
    if len(rows)%512==0:print(json.dumps({'completed':len(rows),'mismatches':len(failures)}),flush=True)
    return bytearray(actual)
rng=random.Random(0x53744)
ptrs=[0,1,0xfff8,0x10000,0x10008,0x7ffffffffff8,0x800000000000,M]
floats=[0,0x80000000,0x3f800000,0x437f0000,0x4e6e6b28,0x4e6e6b27,0x7f800000,0xff800000,0x7fc00001,0x7f800001,0x80000001,1,0xff7fffff,0x3f6353f8]
def new(n):
    data=bytearray(rng.randbytes(packet_size))
    def w(r,fmt,*v):write(data,B+r,fmt,*v)
    phase=n%4;w(0x2a5397,'<B',phase);w(0x2a5338,'<Q',ptrs[n//4%8]);w(0x2a5438,'<Q',ptrs[n//7%8])
    w(0x2a53b4,'<BB',n%256,[0,1,2,255][n//4%4]);w(0x2a53b6,'<B',[0,1,255][n//5%3]);w(0x2a53b7,'<B',n%256)
    w(0x2a5414,'<B',[0,1,2,3,255][n//5%5]);w(0x2a5387,'<B',[0,1,2,3,255][n//7%5]);w(0x2a5494,'<B',n%256)
    w(0x2a5448,'<I',[0,1,199,200,201,0xffffffff][n//4%6]);w(0x2a5450,'<Q',ptrs[n//3%8]);w(0x2a5458,'<i',[-1,0,1,2,3,999,1000,1001][n//5%8]);w(0x2a5460,'<Q',ptrs[n//3%8])
    w(0x2a5488,'<Q',ptrs[n//4%8]);count=([-1,0,1,2,16,255,256,257] if phase==0 else [-1,0,1,2,16,64,255,256])[n//6%8];w(0x2a5490,'<i',count)
    w(0x2a5ca0,'<I',(max(0,count*4)+(n//16%3)-1)&0xffffffff)
    values=([1]*256 if n%3==0 else [0]*256)
    if n%3==2:values[n%max(1,min(256,count))]=[200,201,0xffffffff,0x80000000][n//3%4]
    write(data,B+0x2a58a0,'<256I',*values)
    w(0x2a5ca8,'<Q',ptrs[n//5%8]);w(0x2a5cb0,'<4I',[0,1,0xffffffff][n//5%3],[0,100,101,0xffffffff][n//7%4],[0,99,100,101,0xffffffff][n//11%5],[0,1,2,0xffffffff][n//9%4]);w(0x2a5cc0,'<I',[0,15,16,17][n//13%4])
    w(0x2a7570,'<Q',P+0x20000);write(data,P+0x20008,'<I',[0,1,255,10000,0xffffffff][n//7%5])
    for j,r in enumerate([0x2a5468,0x2a546c,0x2a5470,0x2a5478,0x2a547c,0x2a5480]):w(r,'<I',floats[(n//4+j)%len(floats)] if n%5 else 0x3f800000)
    w(0x287688,'<QII',0 if n%9==0 else 0x12345,n%2,n%2);w(0x287698,'<I',[0,1,0xfffffffe,0xffffffff][n%4]);write(data,P+0x90008,'<I',[0x1f80,0x9fc0][n%2])
    return data
for op in range(3):
    for n in range(512 if op!=2 else 256):test(op,new(n),f'{names[op]}-{n}')
finish()
