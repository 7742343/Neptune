"""EB2 only: real catalog tree, cache, name-pool and ASCII reader versus C++."""
from pathlib import Path
import argparse,ctypes as C,datetime,hashlib,json,random,socket,struct,sys,time
assert socket.gethostname().upper()=='PC-20260922EB2'
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for n in ['image','probe','catalog','output']:p.add_argument('--'+n,type=Path,required=True)
a=p.parse_args();a.output.mkdir(exist_ok=False);raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
catalog=json.loads(a.catalog.read_text());by_hash={r['hash']:r['args'][1:] for r in catalog['records']}
lib=C.CDLL(str(a.probe));lib.catalog_descriptor.argtypes=[C.c_uint32,C.c_void_p];lib.catalog_descriptor.restype=None
lib.basic_task_stages_schema.argtypes=[C.c_void_p];lib.basic_task_stages_schema.restype=C.c_uint32
lib.basic_task_stages_probe.argtypes=[C.c_uint32,C.c_void_p,C.c_void_p];lib.basic_task_stages_probe.restype=C.c_uint32
triples=(C.c_uint64*512)();num=lib.basic_task_stages_schema(triples);fields=[tuple(triples[i*3:i*3+3]) for i in range(num)];packet_size=max(off+size for address,size,off in fields)
B,P,S,T,R=0x140000000,0x7e000000000,0x7f000000000,0x7d000000000,0x50000000
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
for addr,size in [(B,(len(raw)+4095)&~4095),(P,0x200000),(S,0x100000),(T,4096)]:u.mem_map(addr,size)
u.mem_write(B,raw)
def offset(address):
    for begin,size,off in fields:
        if begin<=address<begin+size:return off+address-begin
    raise KeyError(hex(address))
def write(packet,address,fmt,*v):struct.pack_into(fmt,packet,offset(address),*v)
def reg(n):return u.reg_read(getattr(X,'UC_X86_REG_'+n.upper()))
def setreg(n,v):u.reg_write(getattr(X,'UC_X86_REG_'+n.upper()),v&((1<<64)-1))
def put(address,fmt,*v):u.mem_write(address,struct.pack(fmt,*v))
def get(address,fmt):return struct.unpack(fmt,u.mem_read(address,struct.calcsize(fmt)))[0]
def ret(value=0):
    sp=reg('rsp');setreg('rip',get(sp,'<Q'));setreg('rsp',sp+8);setreg('rax',value)
state={};events=[];calls=0;heap=P+0x80000;rows=[];failures=[];request_count=0;allocator_count=0;start=time.monotonic()
rvas=[0x4e1a8,0x4e230,0x4f148,0x4f1f8,0x53ba0,0x53cbc]
names=['prepare_world','consume_world','prepare_controls','consume_controls','prepare_reference','consume_reference']
ranges=[(0x4e1a8,0x4e3dc),(0x4f148,0x4f346),(0x53ba0,0x53dc9),(0xe7968,0xe79a8),(0x6b210,0x72bdb),(0x46f4c,0x471ca),(0x40f4,0x41fe),(0x73e84,0x73eb8)]
def hook(emu,pc,size,user):
    global calls,heap
    if pc==T:state['done']=True;emu.emu_stop();return
    if pc==B+0xb46f0:
        size=reg('rcx');assert heap+size<=P+0x100000
        out=heap;heap+=(size+15)&~15;u.mem_write(out,b'\xcd'*size);events.extend([2,size,out,0,0,0,0,0]);ret(out);return
    if pc==B+0x109620:u.mem_write(reg('rcx'),bytes([reg('rdx')&255])*reg('r8'));ret(reg('rcx'));return
    if pc==B+0x108f80:
        u.mem_write(reg('rcx'),bytes(u.mem_read(reg('rdx'),reg('r8'))));ret(reg('rcx'));return
    if pc==B+0xb4e5c:
        old,size=reg('rcx'),reg('rdx');out=heap;heap+=(size+15)&~15;assert heap<=P+0x100000
        events.extend([4,old,size,out,0,0,0,0]);u.mem_write(out,bytes(u.mem_read(old,size)) if old else b'\xcd'*size);ret(out);return
    if pc==B+0xa77a0:
        events.extend([5,reg('rcx'),reg('edx'),0,0,0,0,0]);ret();return
    if pc==T+0x200:
        events.extend([3,reg('rcx'),reg('rdx'),reg('r8'),reg('r9'),get(reg('rsp')+40,'<Q'),get(B+0x287698,'<I'),0]);ret(get(P+0x1f0024,'<I'));return
    if pc==T+0x100:
        calls+=1;sp=reg('rsp');vmm,pid,addr,out=reg('rcx'),reg('edx'),reg('r8'),reg('r9');size=get(sp+0x28,'<I');flags=get(sp+0x38,'<Q');assert get(sp+0x30,'<Q')==0
        destination=out if P<=out<P+0x200000 or B<=out<B+0x2700000 else 0
        events.extend([1,vmm,pid,addr,destination,size,flags,calls]);fail=get(P+0x1f0020,'<I');api=get(P+0x1f0024,'<I')
        if calls==fail or not api or addr<R or addr-R+size>0x40000:ret(0);return
        if size:u.mem_write(out,bytes(u.mem_read(P+0x110000+addr-R,size)))
        ret(api);return
    if not any(B+lo<=pc<B+hi for lo,hi in ranges):state['unknown']=hex(pc);emu.emu_stop()
u.hook_add(U.UC_HOOK_BLOCK,hook);put(B+0x5eac98,'<Q',T+0x100)
for addr in [0x5eacc8,0x5eb1f0]:put(B+addr,'<Q',T+0x200)
def finish():
    result={'status':'FAIL' if failures else 'PASS','cases':len(rows),'mismatches':len(failures),'requests':request_count,'allocator_events':allocator_count,
        'execution_vm':socket.gethostname(),'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'seconds':time.monotonic()-start,
        'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'source_identity':{p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in Path(__file__).parent.iterdir() if p.is_file()},
        'original_functions':[hex(v) for v in rvas],'real_catalog_dependency':True,
        'boundaries':['real VMM read ABI modeled with explicit target bytes and failures','allocator with deterministic fresh storage','memset'],'whole_application':False,'real_vmm_io':False,'full_table_fail_fast_tested':False}
    for name,value in [('verification-basic-task-stages.json',result),('runs.json',rows),('failures.json',failures),('schema.json',fields)]:
        (a.output/name).write_text(json.dumps(value,indent=2)+'\n',encoding='utf-8')
    print(json.dumps(result),flush=True)
def test(op,packet,label):
    global calls,heap,request_count,allocator_count
    state.clear();state.update(done=False);calls=0;heap=P+0x80000;events.clear()
    for address,size,off in fields:u.mem_write(address,bytes(packet[off:off+size]))
    for n in ['rax','rbx','rcx','rdx','rdi','rsi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:setreg(n,0)
    setreg('rsp',S+0x80008);setreg('eflags',0x202);put(reg('rsp'),'<Q',T);setreg('rcx',get(P+0x1f0000,'<I'))
    error=None
    try:u.emu_start(B+rvas[op],0,count=100000)
    except U.UcError as e:error=str(e)
    expected=bytearray(packet)
    for address,size,off in fields:expected[off:off+size]=u.mem_read(address,size)
    data=C.create_string_buffer(bytes(packet));ev=(C.c_uint64*4096)();n=lib.basic_task_stages_probe(op,data,ev);actual=data.raw[:packet_size];actual_events=list(ev[:n])
    match=state['done'] and not error and expected==actual and events==actual_events;request_count+=calls;allocator_count+=sum(events[i]==2 for i in range(0,len(events),8))
    rows.append({'id':label,'match':match})
    if not match:
        diffs=[]
        for address,size,off in fields:
            x,y=expected[off:off+size],actual[off:off+size]
            if x!=y:
                offsets=[i for i,(a,b) in enumerate(zip(x,y)) if a!=b];diffs.append({'address':hex(address),'differences':len(offsets),'first':[{'offset':hex(i),'original':x[i:i+16].hex(),'recovered':y[i:i+16].hex()} for i in offsets[:20]]})
        failures.append({'id':label,'state':dict(state),'error':error,'fields':diffs,'original_events':events[:],'recovered_events':actual_events});(a.output/'failed-input.bin').write_bytes(packet);finish();raise SystemExit(1)
    if len(rows)%512==0:print(json.dumps({'completed':len(rows),'mismatches':len(failures)}),flush=True)
rng=random.Random(0x53cbc)
def new(n):
    data=bytearray(rng.randbytes(packet_size))
    def w(r,fmt,*v):write(data,B+r,fmt,*v)
    w(0x2a6480,'<Q',R);w(0x2a6f00,'<Q',P+0x10000);w(0x2a6f08,'<Q',P+0x11000);w(0x2a7538,'<Q',P)
    w(0x28eff4,'<i',n%2);w(0x28f038,'<Q',0x12345);w(0x28f054,'<I',789)
    for i in range(1040):write(data,P+i*0x30,'<IBB',i,1,[0,1,0x28,0x29,0xff][i%5]);write(data,P+i*0x30+0x28,'<Q',0)
    for i in range(120):write(data,P+0x10000+i*8,'<Q',R+0x1000)
    for i in range(1024):write(data,P+0x11000+i*16,'<QQ',0,0)
    write(data,P+0x111000,'<16772Q',*([R+0x30000]*16772))
    write(data,P+0x140010,'<7s',b'MouseX\0')
    ptrs=[0,1,0xfff8,0x10000,0x10008,0x7ffffffffff8,0x800000000000,0xffffffffffffffff]
    w(0x2a52ee,'<BB',n%4,0x55);w(0x2a52fc,'<BB',n%3,0x66)
    w(0x28f060,'<Q',ptrs[n%8]);w(0x2a4a10,'<Q',ptrs[n//3%8]);w(0x2a4a08,'<Q',ptrs[n//7%8]);w(0x28eff1,'<B',n%2)
    number=[-1,0,1,2,3,99,100,101][n//4%8];number=min(number,2) if n%4==2 else number
    w(0x2a4a30,'<Qii',ptrs[n//5%8],number,[0,1,2,100,101][n//2%5])
    w(0x2a4a20,'<Qii',ptrs[n//6%8],n%3,2);w(0x2a4a60,'<I',n%3)
    w(0x2a4a40,'<QQ',ptrs[n//9%8],ptrs[n//11%8]);w(0x2a4a50,'<QQ',ptrs[n//13%8],ptrs[n//17%8])
    w(0x2a64d0,'<Q',ptrs[n%8]);w(0x2a5378,'<Q',ptrs[n//2%8]);w(0x2a5380,'<i',[-1,0,1,2,3,16,1000,1001][n//3%8])
    w(0x2a5388,'<Q',0 if n%3==0 and n%7==0 else P+0x55000);w(0x2a5390,'<i',[-1,0,1,16,1000,1001][n%6])
    if n%3==1:w(0x2a5380,'<i',[-1,0,1,2,8,16][n%6]);w(0x2a5388,'<Q',P+0x55000)
    for i in range(1001):write(data,P+0x55000+i*4,'<I',(i+n)%1024)
    w(0x2a6f18,'<Q',P+0x60000);w(0x2a5476,'<B',[0,1,2,255][n%4]);w(0x2a6f34,'<I',n//4%3)
    w(0x2a6f24,'<I',n%17);w(0x2a6f28,'<I',n//5%17);w(0x2a6f2c,'<I',[0,1,2,16,0x7fffffff,0xffffffff][n//3%6]);w(0x2a6f20,'<i',n//7%17)
    for i in range(16):
        node=P+0x61000+i*0x30;write(data,P+0x60000+i*8,'<Q',node);write(data,node,'<QQI',ptrs[(n+i)%8],ptrs[(n//2+i)%8],(n+i)%1024)
    w(0x287688,'<QII',0 if n%9==0 else 0x12345,n%2,n%2);w(0x287698,'<I',[0,1,0xfffffffe,0xffffffff][n%4])
    write(data,P+0x1f0000,'<IIQiIQII',1,0,0,0,64,R+0x30010,0,1)
    return data
for op in range(6):
    for n in range(256):test(op,new(n),f'{names[op]}-{n}')
finish()
