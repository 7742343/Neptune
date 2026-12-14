"""EB2 only: real catalog tree, cache, name-pool and ASCII reader versus C++."""
from pathlib import Path
import argparse,ctypes as C,datetime,hashlib,json,random,socket,struct,sys,time
assert socket.gethostname().upper()=='PC-20260922EB2'
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for n in ['image','probe','catalog','output']:p.add_argument('--'+n,type=Path,required=True)
p.add_argument('--ops',type=int,nargs='+',choices=range(6),default=list(range(6)))
p.add_argument('--count',type=int,default=96)
p.add_argument('--skip-descriptors',action='store_true')
a=p.parse_args();a.output.mkdir(exist_ok=False);raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
catalog=json.loads(a.catalog.read_text());by_hash={r['hash']:r['args'][1:] for r in catalog['records']}
lib=C.CDLL(str(a.probe));lib.catalog_descriptor.argtypes=[C.c_uint32,C.c_void_p];lib.catalog_descriptor.restype=None
lib.object_catalog_schema.argtypes=[C.c_void_p];lib.object_catalog_schema.restype=C.c_uint32
lib.object_catalog_probe.argtypes=[C.c_uint32,C.c_void_p,C.c_void_p];lib.object_catalog_probe.restype=C.c_uint32
triples=(C.c_uint64*512)();num=lib.object_catalog_schema(triples);fields=[tuple(triples[i*3:i*3+3]) for i in range(num)];packet_size=max(off+size for address,size,off in fields)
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
rvas=[0x72ae8,0x46f4c,0x40f4,0x73e84,0x6b210,0x72a78]
names=['insert','resolve','read_ascii','read_name','classify','lookup']
ranges=[(0x6b210,0x72bdb),(0x46f4c,0x471ca),(0x40f4,0x41fe),(0x73e84,0x73eb8)]
def hook(emu,pc,size,user):
    global calls,heap
    if pc==T:state['done']=True;emu.emu_stop();return
    if pc==B+0xb46f0:
        size=reg('rcx');assert heap+size<=P+0x100000
        out=heap;heap+=(size+15)&~15;u.mem_write(out,b'\xcd'*size);events.extend([2,size,out,0,0,0,0,0]);ret(out);return
    if pc==B+0x109620:u.mem_write(reg('rcx'),bytes([reg('rdx')&255])*reg('r8'));ret(reg('rcx'));return
    if pc==T+0x100:
        calls+=1;sp=reg('rsp');vmm,pid,addr,out=reg('rcx'),reg('edx'),reg('r8'),reg('r9');size=get(sp+0x28,'<I');flags=get(sp+0x38,'<Q');assert get(sp+0x30,'<Q')==0
        destination=out if P<=out<P+0x200000 or B<=out<B+0x2700000 else 0
        events.extend([1,vmm,pid,addr,destination,size,flags,calls]);fail=get(P+0x1f0020,'<I');api=get(P+0x1f0024,'<I')
        if calls==fail or not api or addr<R or addr-R+size>0x40000:ret(0);return
        if size:u.mem_write(out,bytes(u.mem_read(P+0x110000+addr-R,size)))
        ret(api);return
    if not any(B+lo<=pc<B+hi for lo,hi in ranges):state['unknown']=hex(pc);emu.emu_stop()
u.hook_add(U.UC_HOOK_BLOCK,hook);put(B+0x5eac98,'<Q',T+0x100)
def finish():
    result={'status':'FAIL' if failures else 'PASS','cases':len(rows),'mismatches':len(failures),'requests':request_count,'allocator_events':allocator_count,
        'execution_vm':socket.gethostname(),'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'seconds':time.monotonic()-start,
        'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'source_identity':{p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in Path(__file__).parent.iterdir() if p.is_file()},
        'original_functions':['6B210','72A78','72AE8','46F4C','40F4','73E84'],
        'selected_operations':a.ops,'cases_per_operation':a.count,
        'classification_branches':0 if a.skip_descriptors else 761,
        'boundaries':['real VMM read ABI modeled with explicit target bytes and failures','allocator with deterministic fresh storage','memset'],'whole_application':False,'real_vmm_io':False,'full_table_fail_fast_tested':False}
    for name,value in [('verification-object-catalog.json',result),('runs.json',rows),('failures.json',failures),('schema.json',fields)]:
        (a.output/name).write_text(json.dumps(value,indent=2)+'\n',encoding='utf-8')
    print(json.dumps(result),flush=True)
for r in ([] if a.skip_descriptors else catalog['records']):
    out=(C.c_uint64*8)();lib.catalog_descriptor(r['hash'],out);expected=r['args'][1:];actual=list(out);match=expected==actual
    rows.append({'id':f'descriptor-{r["hash"]:08x}','match':match})
    if not match:failures.append({'expected':expected,'actual':actual});finish();raise SystemExit(1)
def test(op,packet,label):
    global calls,heap,request_count,allocator_count
    state.clear();state.update(done=False);calls=0;heap=P+0x80000;events.clear()
    for address,size,off in fields:u.mem_write(address,bytes(packet[off:off+size]))
    for n in ['rax','rbx','rcx','rdx','rdi','rsi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:setreg(n,0)
    setreg('rsp',S+0x80008);setreg('eflags',0x202);put(reg('rsp'),'<Q',T);setreg('rcx',get(P+0x1f0000,'<I'))
    if op==0:
        kind,primary,secondary,color,payload,va,vb,tag=by_hash.get(get(P+0x1f0004,'<I'),[1,0,0,0,0,0,0,0]);setreg('rdx',kind);setreg('r8',primary);setreg('r9',secondary)
        for off,fmt,val in [(0x28,'<I',color),(0x30,'<Q',payload),(0x38,'<I',va),(0x40,'<I',vb),(0x48,'<H',tag)]:put(reg('rsp')+off,fmt,val)
    if op==1:setreg('rdx',P+0x1f0008)
    if op in [2,3]:setreg('rdx',P+0x50000)
    if op==2:setreg('rcx',get(P+0x1f0018,'<Q'));setreg('r8',get(P+0x1f0014,'<I'))
    error=None
    try:u.emu_start(B+rvas[op],0,count=100000)
    except U.UcError as e:error=str(e)
    if op in [1,2,3]:put(P+0x1f0010,'<I',reg('eax'))
    if op==5:put(P+0x1f0008,'<Q',reg('rax'))
    expected=bytearray(packet)
    for address,size,off in fields:expected[off:off+size]=u.mem_read(address,size)
    data=C.create_string_buffer(bytes(packet));ev=(C.c_uint64*4096)();n=lib.object_catalog_probe(op,data,ev);actual=data.raw[:packet_size];actual_events=list(ev[:n])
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
rng=random.Random(0x72a78);hashes=[r['hash'] for r in catalog['records'] if r['is_candidate']]
def new(n):
    data=bytearray(rng.randbytes(packet_size))
    def w(r,fmt,*v):write(data,B+r,fmt,*v)
    root=R+[0,0xff8,0x1000][n%3];base=R+[0x2000,0x2ff8,0x3000][n//3%3]
    key=[0,1,16771,16772,16773,2000000,2000001,0xffffffff][n%8];group=key//16772 if key<=2000000 else 0;index=key%16772
    w(0x2a6480,'<Q',root);w(0x2a6f00,'<Q',P+0x10000);w(0x2a6f08,'<Q',P+0x11000);w(0x2a7538,'<Q',P)
    w(0x28eff4,'<i',[0,1,12,-1][n%4]);w(0x28f038,'<Q',0x12345);w(0x28f054,'<I',789)
    for i in range(1040):write(data,P+i*0x30,'<IBB',0xaaaa,0,0x55);write(data,P+i*0x30+0x28,'<Q',0)
    bucket=P+(key&1023)*0x30
    if n%4 in [1,2,3]:write(data,bucket,'<IBB',key if n%4==1 else key^0x400,1,0x33)
    if n%4==3:write(data,bucket+0x28,'<Q',P+1024*0x30)
    for i in range(120):write(data,P+0x10000+i*8,'<Q',0)
    for i in range(1024):write(data,P+0x11000+i*16,'<QQ',0,0)
    # Fill remote directory and a name page; local cache may be absent/hit.
    for i in range(120):write(data,P+0x110000+root-R+i*8,'<Q',base)
    for i in range(16772):write(data,P+0x110000+base-R+i*8,'<Q',R+0x30000)
    source=[b'MouseX\0',b'MouseY\0',b'PlayerMale_A\0',b'\0',b'Invalid\x80Name\0',b'x'*90][n//4%6]
    write(data,P+0x110000+0x30010,'<'+str(len(source))+'s',source)
    if n%5 in [1,2,3,4]:write(data,P+0x10000+group*8,'<Q',base)
    if n%5 in [2,3,4]:
        h=((base>>12)^(base>>21))&1023;write(data,P+0x11000+h*16,'<QQ',base,P+0x20000)
        write(data,P+0x20000,'<'+str(0x20c20)+'s',b'\0'*0x20c20)
        if n%5==3:write(data,P+0x20000+index*8,'<Q',R+0x30000)
        if n%5==4:write(data,P+0x20000+index*8,'<Q',1) # Cached nonzero skips revalidation.
    write(data,P+0x1f0000,'<IIQiIQII',key,hashes[n%len(hashes)],0xabcdef,0x12345,[1,2,7,8,9,64][n%6],R+0x30010+[0,8][n%2],[0,1,2,3,4][n//7%5],[0,1,0xffffffff][n//9%3])
    return data
for op in a.ops:
    for n in range(a.count):test(op,new(n),f'{names[op]}-{n}')
finish()
