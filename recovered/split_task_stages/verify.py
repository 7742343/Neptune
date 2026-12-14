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
lib.split_task_stages_schema.argtypes=[C.c_void_p];lib.split_task_stages_schema.restype=C.c_uint32
lib.split_task_stages_probe.argtypes=[C.c_uint32,C.c_void_p,C.c_void_p];lib.split_task_stages_probe.restype=C.c_uint32
triples=(C.c_uint64*512)();num=lib.split_task_stages_schema(triples);fields=[tuple(triples[i*3:i*3+3]) for i in range(num)];packet_size=max(off+size for address,size,off in fields)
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
rvas=[0x4a86c,0x4a9b4,0x48298,0x483bc]
names=['prepare_split_task13','consume_split_task13','split_cache_lookup','split_cache_insert']
ranges=[(0x4a86c,0x4ac0a),(0x48298,0x48318),(0x483bc,0x48456),(0xe7968,0xe79a8),(0x6a31c,0x6a40d),(0x69a24,0x69abf),(0x496ac,0x4977b),(0x49088,0x491fe),(0x5488c,0x54a25),(0x743d8,0x744ca),(0x48184,0x48296),(0x375a4,0x377d5),(0x6b210,0x72bdb),(0x46f4c,0x471ca),(0x40f4,0x41fe),(0x73e84,0x73eb8)]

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
    result={'status':'FAIL' if failures else 'PASS','cases':len(rows),'mismatches':len(failures),'direct_read_requests':request_count,'scatter_requests':scatter_count,'allocator_events':allocator_count,
        'execution_vm':socket.gethostname(),'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'seconds':time.monotonic()-start,
        'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'source_identity':{p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in Path(__file__).parent.iterdir() if p.is_file()},
        'original_functions':[hex(v) for v in rvas],'real_catalog_dependency':True,
        'boundaries':['real VMM read ABI modeled with explicit target bytes and failures','allocator with deterministic fresh storage','memset'],'whole_application':False,'real_vmm_io':False,'full_table_fail_fast_tested':False}
    for name,value in [('verification-split-task-stages.json',result),('runs.json',rows),('failures.json',failures),('schema.json',fields)]:
        (a.output/name).write_text(json.dumps(value,indent=2)+'\n',encoding='utf-8')
    print(json.dumps(result),flush=True)
def test(op,packet,label):
    global calls,heap,request_count,allocator_count,scatter_count
    state.clear();state.update(done=False);calls=0;heap=P+0xa0000;events.clear()
    for address,size,off in fields:u.mem_write(address,bytes(packet[off:off+size]))
    for n in ['rax','rbx','rcx','rdx','rdi','rsi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:setreg(n,0)
    u.mem_write(S+0x7ff00,b'\0'*0x200);setreg('rsp',S+0x80008);setreg('eflags',0x202);put(reg('rsp'),'<Q',T);setreg('rcx',get(P+0x1f0018,'<Q'));setreg('rdx',get(P+0x1f0014,'<I'));setreg('r8',get(P+0x1f0000,'<I'))
    if op==3:setreg('rdx',get(P+0x1f0008,'<Q'))
    error=None
    try:u.emu_start(B+rvas[op],0,count=100000)
    except U.UcError as e:error=str(e)
    if op==2:put(P+0x1f0008,'<Q',reg('rax'))
    expected=bytearray(packet)
    for address,size,off in fields:expected[off:off+size]=u.mem_read(address,size)
    data=C.create_string_buffer(bytes(packet));ev=(C.c_uint64*4096)();n=lib.split_task_stages_probe(op,data,ev);actual=data.raw[:packet_size];actual_events=list(ev[:n])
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
rng=random.Random(0x48184);MASK=(1<<64)-1
tables=[(0x2a6db0,0x20000,64,0x80,8,0xfffffff97f4a7c15),(0x2a6788,0x24000,16,0x18,8,0xfffffff97f4a7c15),(0x2a6f88,0x26000,64,0x48,8,0xfffffff97f4a7c15),(0x2a7000,0x30000,256,0xc8,8,0xffffffb97f4a7c15),(0x2a6f48,0x40000,32,0x90,8,0xfffffff97f4a7c15),(0x2a6e70,0x44000,64,0x160,12,0xfffffff97f4a7c15)]
keys={}
for _,base,count,stride,go,factor in tables:
    values=[]
    for i in range(count+4):
        value=0x10000+(0x100000 if i>=count else 0)
        while (((value>>3)*factor&MASK)>>32)&(count-1)!=i%count:value+=8
        values.append(value)
    keys[base]=values
def new(n):
    data=bytearray(rng.randbytes(packet_size))
    def w(r,fmt,*v):write(data,B+r,fmt,*v)
    w(0x2a6480,'<Q',R);w(0x2a6f00,'<Q',P+0x10000);w(0x2a6f08,'<Q',P+0x11000);w(0x2a7538,'<Q',P)
    w(0x28eff4,'<i',n%2);w(0x28f038,'<Q',0x12345);w(0x28f054,'<I',789)
    for i in range(1040):write(data,P+i*0x30,'<IBB',i,1,i%40);write(data,P+i*0x30+0x28,'<Q',0)
    for i in range(120):write(data,P+0x10000+i*8,'<Q',R+0x1000)
    for i in range(1024):write(data,P+0x11000+i*16,'<QQ',0,0)
    generation=[0,1,2,10,0xfffffffe,0xffffffff][n//4%6];w(0x2876c8,'<I',generation)
    query=[0,0x10000,0x10008,0x12345678,0x7ffffffffff8,0xffffffffffffffff][n//3%6]
    kind=n%40;identifier=(n*7)%1024
    for rva,base,count,stride,go,factor in tables:
        w(rva,'<Q',P+base);slot=(((query>>3)*factor&MASK)>>32)&(count-1)
        for i in range(count+4):
            node=P+base+i*stride;key=keys[base][i] if (n+i)%5 else 0
            age=[generation,(generation-1)&0xffffffff,(generation-2)&0xffffffff,0xffffffff][(n+i)%4]
            write(data,node,'<Q',key);write(data,node+go,'<I',age);write(data,node+stride-8,'<Q',0)
            if stride==0xc8:write(data,node+0xb0,'<Q',P+0x52000+i*32 if i%3 else 0);write(data,node+0xbc,'<i',[0,1,8,32][(n+i)%4])
            if stride==0x80:write(data,node+0xc,'<IB',identifier if n%2 else (identifier+1)%1024,kind if n%2 else (kind+1)%40)
            if stride==0x160:write(data,node+8,'<I',identifier if n%2 else (identifier+1)%1024);write(data,node+0x14,'<B',kind if n%2 else (kind+1)%40)
            if stride==0x90:write(data,node+12,'<B',kind if n%2 else (kind+1)%40)
        if n%3==0:write(data,P+base+slot*stride,'<Q',query)
        elif n%3==1:
            write(data,P+base+slot*stride+stride-8,'<Q',P+base+count*stride);write(data,P+base+count*stride,'<Q',query)
    write(data,P+0x1f0000,'<IIQiIQII',identifier,0,0,0,kind,query,0,1)
    return data

# Invert only the test input codec. The reference still executes original
# decoding instructions, while the source uses the recovered arithmetic.
def linear(x):return ((x>>15)|(x<<17))&0xffffffff ^ ((x&0xffff8000)<<1)&0xffffffff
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
original_new=new
def new(n):
    data=original_new(n)
    def w(r,fmt,*v):write(data,B+r,fmt,*v)
    phase=n%4;generation=[0,1,2,10,0xfffffffe,0xffffffff][n//4%6];splitgen=[0,1,10,0xffffffff][n//5%4]
    w(0x2a6498,'<Q',0x12345678+n*8);w(0x2a5498,'<B',n%256);w(0x2a71ac,'<I',[0,1,2,0x7fffffff,0xffffffff][n//5%5]);w(0x2a71b0,'<I',splitgen);w(0x2a71b4,'<I',[0,1,3,0x7fffffff,0xffffffff][n//6%5]);w(0x2a71e8,'<I',n%8);w(0x2a7220,'<I',phase)
    w(0x2a71b8,'<Q',[0,1,0xfff8,0x10000,0x10008,0x7ffffffffff8,0x800000000000,0xffffffffffffffff][n//3%8]);number=[-1,0,1,2,1000,99999,100000,100001][n//7%8];w(0x2a71c0,'<i',number)
    w(0x2a71c8,'<Q',0 if phase==0 and n%3==0 else P+0x56000);w(0x2a71d0,'<Q',P+0x58000);w(0x2a71d8,'<Q',P+0x59000);w(0x2a71e0,'<i',100000 if number>1000 else [0,1,1000,100000][n//9%4])
    w(0x2a71f0,'<Q',0x12345000+[0,1,7,8,0x100,0xff8,0xfff][n//4%7]);w(0x2a71f8,'<i',[-1,0,1,2,16,512,1000][n//5%7]);w(0x2a71fc,'<i',[-1,0,1,2,8,16][n//6%6]);w(0x2a7200,'<Q',P+0x5a000)
    w(0x2a7208,'<i',n//7%17);w(0x2a720c,'<i',n//5%17);w(0x2a7210,'<i',n//3%17);w(0x209010,'<q',[1,33333,100000,5000000,5000001,10000000,-10000000][n//7%7]);w(0x2a7218,'<Q',P+0x60000)
    for i in range(4100):write(data,P+0x60000+i*32,'<QIIQQ',0,generation,splitgen,0,0)
    candidates=[0,1,0xfff8,0x10000,0x10008,0x7ffffffffff8,0x800000000000,0xffffffffffffffff]
    for i in range(32):
        key=0x10000+i*8;identifier=(i*7+n)%1024;kind=identifier%40
        write(data,P+0x56000+i*8,'<Q',key);write(data,P+0x58000+i*4,'<I',0 if (n+i)%7==0 else encode(identifier));write(data,P+0x59000+i*4,'<i',(31-i)%32)
        if i<16:write(data,P+0x5a000+i*8,'<Q',key if(n+i)%3 else candidates[(n+i)%8])
        slot=(((key>>3)*0xfffff9b97f4a7c15&MASK)>>32)&4095
        value=identifier|(kind<<32)|(0x5a55aa<<40)
        age=[generation,(generation-1)&0xffffffff,(generation-2)&0xffffffff][(n+i)%3]
        write(data,P+0x60000+slot*32,'<QIIQQ',value if (n+i)%5 else 0,age,splitgen if (n+i)%2 else (splitgen-1)&0xffffffff,key,0)
    query=0x10000+(n%32)*8;write(data,P+0x1f0018,'<Q',query);write(data,P+0x1f0008,'<Q',(n*7%1024)|((n%40)<<32)|(0xa5cc11<<40))
    w(0x287688,'<QII',0 if n%9==0 else 0x12345,n%2,n%2);w(0x287698,'<I',[0,1,0xfffffffe,0xffffffff][n%4])
    return data
for op in range(4):
    for n in range(384):test(op,new(n),f'{names[op]}-{n}')
finish()
