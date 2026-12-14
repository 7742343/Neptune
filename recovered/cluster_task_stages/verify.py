"""EB2 only: real catalog tree, cache, name-pool and ASCII reader versus C++."""
from pathlib import Path
import argparse,ctypes as C,datetime,hashlib,json,random,socket,struct,sys,time
assert socket.gethostname().upper()=='PC-20260922EB2'
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for n in ['image','probe','output']:p.add_argument('--'+n,type=Path,required=True)
a=p.parse_args();a.output.mkdir(exist_ok=False);raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
lib=C.CDLL(str(a.probe));lib.catalog_descriptor.argtypes=[C.c_uint32,C.c_void_p];lib.catalog_descriptor.restype=None
lib.cluster_task_stages_schema.argtypes=[C.c_void_p];lib.cluster_task_stages_schema.restype=C.c_uint32
lib.cluster_task_stages_probe.argtypes=[C.c_uint32,C.c_void_p,C.c_void_p];lib.cluster_task_stages_probe.restype=C.c_uint32
triples=(C.c_uint64*512)();num=lib.cluster_task_stages_schema(triples);fields=[tuple(triples[i*3:i*3+3]) for i in range(num)];packet_size=max(off+size for address,size,off in fields)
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
state={};events=[];calls=0;heap=P+0xa0000;rows=[];failures=[];request_count=0;scatter_count=0;allocator_count=0;start=time.monotonic()
rvas=[0x4b2d4,0x4b5e0]
names=['prepare_cluster_task11','consume_cluster_task11']
ranges=[(0x4b2d4,0x4c05c),(0xe7968,0xe79a8),(0x6a31c,0x6a40d),(0x69a24,0x69abf),(0x496ac,0x4977b),(0x49088,0x491fe),(0x5488c,0x54a25),(0x743d8,0x744ca),(0x48184,0x48296),(0x375a4,0x377d5),(0x6b210,0x72bdb),(0x46f4c,0x471ca),(0x40f4,0x41fe),(0x73e84,0x73eb8)]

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
        events.extend([4,old,size,out,0,0,0,0]);u.mem_write(out,b'\xcd'*size)
        if old:
            cap=next(get(P+0x30000+i*0xc8+0xbc,'<I') for i in range(8) if get(P+0x30000+i*0xc8+0x50,'<Q')==old)
            old_size=layout(cap)[2];u.mem_write(out,bytes(u.mem_read(old,min(size,old_size))))
        ret(out);return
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
    result={'status':'FAIL' if failures else 'PASS','cases':len(rows),'mismatches':len(failures),'direct_read_requests':request_count,'scatter_requests':scatter_count,'allocator_events':allocator_count,
        'execution_vm':socket.gethostname(),'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'seconds':time.monotonic()-start,
        'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'source_identity':{p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in Path(__file__).parent.iterdir() if p.is_file()},
        'original_functions':[hex(v) for v in rvas],'real_catalog_dependency':True,
        'boundaries':['real VMM read ABI modeled with explicit target bytes and failures','allocator/reallocator copying the actual prior allocation size','memset','original overlap-safe CRT copy','scatter ABI request observation'],'whole_application':False,'real_vmm_io':False,'full_table_fail_fast_tested':False}
    for name,value in [('verification-cluster-task-stages.json',result),('runs.json',rows),('failures.json',failures),('schema.json',fields)]:
        (a.output/name).write_text(json.dumps(value,indent=2)+'\n',encoding='utf-8')
    print(json.dumps(result),flush=True)
def test(op,packet,label):
    global calls,heap,request_count,allocator_count,scatter_count
    state.clear();state.update(done=False);calls=0;heap=P+0xa0000;events.clear()
    for address,size,off in fields:u.mem_write(address,bytes(packet[off:off+size]))
    for n in ['rax','rbx','rcx','rdx','rdi','rsi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:setreg(n,0)
    setreg('rsp',S+0x80008);setreg('eflags',0x202);put(reg('rsp'),'<Q',T);setreg('rcx',get(P+0x1f0018,'<Q'));setreg('rdx',get(P+0x1f0014,'<I'));setreg('r8',get(P+0x1f0000,'<I'))
    setreg('mxcsr',get(P+0x1f0030,'<I'))
    error=None
    try:u.emu_start(B+rvas[op],0,count=250000)
    except U.UcError as e:error=str(e)
    expected=bytearray(packet)
    for address,size,off in fields:expected[off:off+size]=u.mem_read(address,size)
    data=C.create_string_buffer(bytes(packet));ev=(C.c_uint64*32768)();n=lib.cluster_task_stages_probe(op,data,ev);actual=data.raw[:packet_size];actual_events=list(ev[:n])
    match=state['done'] and not error and expected==actual and events==actual_events;request_count+=calls;scatter_count+=sum(events[i]==3 for i in range(0,len(events),8));allocator_count+=sum(events[i]==2 for i in range(0,len(events),8))
    rows.append({'id':label,'match':match})
    if not match:
        diffs=[]
        for address,size,off in fields:
            x,y=expected[off:off+size],actual[off:off+size]
            if x!=y:
                offsets=[i for i,(a,b) in enumerate(zip(x,y)) if a!=b];diffs.append({'address':hex(address),'differences':len(offsets),'first':[{'offset':hex(i),'original':x[i:i+16].hex(),'recovered':y[i:i+16].hex()} for i in offsets[:20]]})
        failures.append({'id':label,'state':dict(state),'error':error,'fields':diffs,'original_events':events[:],'recovered_events':actual_events});(a.output/'failed-input.bin').write_bytes(packet);finish();raise SystemExit(1)
    if len(rows)%512==0:print(json.dumps({'completed':len(rows),'mismatches':len(failures)}),flush=True)

rng=random.Random(0x4b5e0);MASK=(1<<64)-1
def layout(cap):
    history=(cap*13+7)&~7;destinations=(history+cap*14+7)&~7
    return history,destinations,destinations+(cap-1)*28
def linear(x):return (((x>>15)|(x<<17)) ^ ((x&0xffff8000)<<1))&0xffffffff
basis={}
for i in range(32):
    value=linear(1<<i);source=1<<i
    while value:
        bit=value.bit_length()-1
        if bit not in basis:basis[bit]=(value,source);break
        b,v=basis[bit];value^=b;source^=v
assert len(basis)==32
def encode(value):
    value^=0xa7c3c78b;source=0
    while value:
        b,v=basis[value.bit_length()-1];value^=b;source^=v
    return source^0xf6a4e94c
def new(n):
    data=bytearray(rng.randbytes(packet_size));phase=n%6;q=n//6
    def w(r,fmt,*v):write(data,B+r,fmt,*v)
    def a(off,fmt,*v):write(data,P+off,fmt,*v)
    w(0x2a6480,'<Q',R);w(0x2a6f00,'<Q',P+0x10000);w(0x2a6f08,'<Q',P+0x11000);w(0x2a7538,'<Q',P)
    w(0x28eff4,'<i',n%2);w(0x28f038,'<Q',0x12345);w(0x28f054,'<I',789)
    for i in range(1040):a(i*0x30,'<IBB',i,1,i%40);a(i*0x30+0x28,'<Q',0)
    for i in range(120):a(0x10000+i*8,'<Q',R+0x1000)
    for i in range(1024):a(0x11000+i*16,'<QQ',0,0)
    for rva,off in [(0x2a6db0,0x20000),(0x2a6788,0x24000),(0x2a6f88,0x26000),(0x2a7000,0x30000),(0x2a6f48,0x40000),(0x2a6e70,0x44000)]:w(rva,'<Q',P+off)
    w(0x2876b0,'<q',[-1,0,1,1000,0x7fffffffffffffff,-0x8000000000000000][q%6]);w(0x2a64b0,'<II',[0,1,0xffffffff,0x7fffffff,0x80000000,16777217][q%6],[0,0xffffffff,1,16777217,0x80000000,0x7fffffff][q%6])
    w(0x2a71a8,'<I',phase);w(0x2a7108,'<Q',P+0x58000);w(0x2a7114,'<i',q%9);w(0x2a7118,'<I',q//2%9);w(0x2a711c,'<i',q//3%9);w(0x2a7120,'<I',[0,1,4,8,0x7fffffff,0xffffffff][q%6])
    w(0x2a7148,'<Q',P+0x59000);w(0x2a7150,'<i',q%33);w(0x2a7158,'<I',q//2%33);w(0x2a715c,'<i',q//3%33);w(0x2a7160,'<i',[0,1,4,32,0x7fffffff,-1][q%6])
    w(0x2a7168,'<I',q%33);w(0x2a7170,'<Q',P+0x59800);w(0x2a7180,'<Q',P+0x59a00);w(0x2a7188,'<Q',P+0x59c00);w(0x2a7190,'<i',q//2%33);w(0x2a7194,'<i',q//3%33);w(0x2a7198,'<i',[0,1,4,32,0x7fffffff,-1][q%6])
    ptrs=[0,1,0xfff8,0x10000,0x10008,0x7ffffffffff8,0x800000000000,0xffffffffffffffff,0x100010008,0x100000008]
    coords=[(0,0,0),(1,2,3),(0x80000000,0,0),(1,0,0),(0x7fc00000,0,0),(0x7f800000,0,0),(0x4e6e6b28,0,0),(0x4e6e6b27,0,0),(0xce6e6b27,0,0),(0x3f800000,0x40000000,0x40400000)]
    for i in range(32):
        a(0x59000+i*24,'<QQQ',0x12340000+i*16,P+0x5a000+i*4,P+0x5a100+i)
        a(0x5a000+i*4,'<I',0 if (q+i)%7==0 else encode((q*7+i)%1024));a(0x5a100+i,'<B',0xa5)
        a(0x59800+i*8,'<Q',ptrs[(q+i)%len(ptrs)]);a(0x59a00+i*8,'<Q',P+0x5b000+i*8);a(0x59c00+i*8,'<Q',P+0x5c000+i*12)
        a(0x5b000+i*8,'<Q',ptrs[(q+i)%len(ptrs)]);a(0x5c000+i*12,'<III',*coords[(q+i//3)%len(coords)])
    for i in range(8):
        node=0x30000+i*0xc8;base=0x60000+i*0x2000;a(0x58000+i*8,'<Q',P+node)
        # phase0 exercises count/capacity validation and both allocation routes;
        # later phases use structurally valid extents but diverse entry values.
        if phase==0:
            number=[-1,0,1,2,4,8,1000,1001][(q+i)%8];cap=[0,1,2,4,8,16,32][(q+i)%7]
            if i!=0 and number==1000:number=16
            old_count=min(cap,[0,1,2,4,8][(q+i)%5])
        else:
            number=1+(q+i)%16;cap=32;old_count=[0,1,number,max(1,number-2),min(32,number+3)][(q+i)%5]
        h,d,sz=layout(max(1,cap));capacity=[number,number-1,1000000000][(q+i)%3] if phase==0 else [number,32,1000000000][(q+i)%3]
        address=ptrs[(q+i)%len(ptrs)] if phase==0 else 0x12340000+i*0x1000
        a(node,'<Q',0x23450000+i*0x1000);a(node+0xc,'<BBBBB',1,0,(q+i)%3,(q+i)%2,(q+i//2)%2)
        a(node+0x20,'<Q',[0,1,2,3][(q+i)%4]);a(node+0x28,'<Qii',address,number,capacity);a(node+0x38,'<Qi',address if (q+i)%2 else address+16,old_count)
        for off,value in [(0x50,base),(0x58,base+max(1,cap)*8),(0x60,base+max(1,cap)*12),(0x68,base+d),(0x70,base+d+(max(1,cap)-1)*8),(0x78,base+d+(max(1,cap)-1)*16),(0x98,base+h),(0xa0,base+h+max(1,cap)*8),(0xa8,base+h+max(1,cap)*12),(0xb0,base+h+max(1,cap)*13)]:a(node+off,'<Q',P+value)
        a(node+0x80,'<B',(q+i)%3);a(node+0xbc,'<i',cap);a(node+0xc0,'<Q',0)
        for j in range(max(1,cap)):
            prior=0x34560000+j*0x10
            value=[prior,prior+16,prior-16,ptrs[(q+i+j)%len(ptrs)],0x45670000+j*0x10][(q+i+j)%5]
            if j==0:value=0x34560000 if (q+i)%4 else ptrs[(q+i)%len(ptrs)]
            ident=(q*11+i*40+j)%1024
            if j==0 and (q+i)%3==0:ident=2+40*((q+i)%20)
            a(base+j*8,'<Q',value);a(base+max(1,cap)*8+j*4,'<I',0 if (q+i+j)%7==0 else encode(ident));a(base+max(1,cap)*12+j,'<B',0x5a)
            a(base+h+j*8,'<Q',prior);a(base+h+max(1,cap)*8+j*4,'<I',ident);a(base+h+max(1,cap)*12+j,'<B',ident%40);a(base+h+max(1,cap)*13+j,'<B',(q+i+j)%2)
        first=struct.unpack_from('<Q',data,offset(P+base))[0];a(node+0x88,'<Q',first if(q+i)%3 else first+8);a(node+0x90,'<IB',2+40*((q+i)%20),2)
    w(0x287688,'<QII',0 if q%9==0 else 0x12345,q%2,q%2);w(0x287698,'<I',[0,1,0xfffffffe,0xffffffff][q%4])
    write(data,P+0x1f0000,'<IIQiIQII',0,0,0,0,0,0,0,1);a(0x1f0030,'<I',[0x1f80,0x9fc0,0x3f80,0x5f80,0x7f80][q%5])
    return data
for op in range(2):
    for n in range(768):test(op,new(n),f'{names[op]}-{n}')
finish()
