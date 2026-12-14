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
lib.classification_tables_schema.argtypes=[C.c_void_p];lib.classification_tables_schema.restype=C.c_uint32
lib.classification_tables_probe.argtypes=[C.c_uint32,C.c_void_p,C.c_void_p];lib.classification_tables_probe.restype=C.c_uint32
triples=(C.c_uint64*512)();num=lib.classification_tables_schema(triples);fields=[tuple(triples[i*3:i*3+3]) for i in range(num)];packet_size=max(off+size for address,size,off in fields)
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
rvas=[0x6a31c,0x69a24,0x496ac,0x49088,0x5488c,0x743d8,0x48184]
names=['auxiliary_insert','address_insert','spatial_insert','cluster_insert','secondary_insert','primary_insert','dispatch']
ranges=[(0x6a31c,0x6a40d),(0x69a24,0x69abf),(0x496ac,0x4977b),(0x49088,0x491fe),(0x5488c,0x54a25),(0x743d8,0x744ca),(0x48184,0x48296),(0x375a4,0x377d5),(0x6b210,0x72bdb),(0x46f4c,0x471ca),(0x40f4,0x41fe),(0x73e84,0x73eb8)]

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
    for name,value in [('verification-classification-tables.json',result),('runs.json',rows),('failures.json',failures),('schema.json',fields)]:
        (a.output/name).write_text(json.dumps(value,indent=2)+'\n',encoding='utf-8')
    print(json.dumps(result),flush=True)
def test(op,packet,label):
    global calls,heap,request_count,allocator_count
    state.clear();state.update(done=False);calls=0;heap=P+0x80000;events.clear()
    for address,size,off in fields:u.mem_write(address,bytes(packet[off:off+size]))
    for n in ['rax','rbx','rcx','rdx','rdi','rsi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:setreg(n,0)
    setreg('rsp',S+0x80008);setreg('eflags',0x202);put(reg('rsp'),'<Q',T);setreg('rcx',get(P+0x1f0018,'<Q'));setreg('rdx',get(P+0x1f0014,'<I'));setreg('r8',get(P+0x1f0000,'<I'))
    if op==6:setreg('rdx',get(P+0x1f0000,'<I')|(get(P+0x1f0014,'<I')<<32))
    error=None
    try:u.emu_start(B+rvas[op],0,count=100000)
    except U.UcError as e:error=str(e)
    expected=bytearray(packet)
    for address,size,off in fields:expected[off:off+size]=u.mem_read(address,size)
    data=C.create_string_buffer(bytes(packet));ev=(C.c_uint64*4096)();n=lib.classification_tables_probe(op,data,ev);actual=data.raw[:packet_size];actual_events=list(ev[:n])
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
for op in range(7):
    for n in range(256):test(op,new(n),f'{names[op]}-{n}')
finish()
