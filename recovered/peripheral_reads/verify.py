"""EB2 differential E963C devirtualization; full original entry through return."""
import argparse,ctypes as C,datetime,hashlib,json,pathlib,random,socket,struct,sys,time
assert socket.gethostname().upper()=='PC-20260922EB2'
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for n in ['case','probe','output']:p.add_argument('--'+n,type=pathlib.Path,required=True)
a=p.parse_args();a.output.mkdir(exist_ok=False);root=a.case
raw=(root/'capture-01/mapped_image.bin').read_bytes();digest=hashlib.sha256(raw).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
manifest=json.loads((root/'migration-manifest.json').read_text())
pages={int(p.stem,16):p.read_bytes() for p in (root/'external-module-pages').glob('*.bin')}
for addr,b in pages.items():assert hashlib.sha256(b).hexdigest()==manifest['page_origins'][hex(addr)]['sha256']
B,S,P,T=0x140000000,0x7f000000000,0x7e000000000,0x7d000000000;M=(1<<64)-1
lib=C.CDLL(str(a.probe));lib.peripheral_probe.argtypes=[C.c_void_p,C.c_void_p];lib.peripheral_probe.restype=C.c_uint32
lib.peripheral_schema.argtypes=[C.c_void_p];lib.peripheral_schema.restype=C.c_uint32
triples=(C.c_uint64*1024)();num=lib.peripheral_schema(triples)
fields=[tuple(triples[i*3:i*3+3]) for i in range(num)];packet_size=max(off+size for address,size,off in fields)
def offset(address):
    for begin,size,off in fields:
        if begin<=address<begin+size:return off+address-begin
    raise KeyError(hex(address))
def write(packet,address,fmt,*values):struct.pack_into(fmt,packet,offset(address),*values)
rows=[];failures=[];request_count=0;read_set=set();start=time.monotonic()
def finish():
    result={'status':'FAIL' if failures else 'PASS','cases':len(rows),'mismatches':len(failures),'requests':request_count,
        'execution_vm':socket.gethostname(),'historical_capture_vm':'EB3','utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),
        'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),
        'source_identity':{p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in pathlib.Path(__file__).parent.iterdir() if p.is_file()},
        'full_original_function':'E963C','original_native_callee':'E7968','read_set':sorted(read_set),'seconds':time.monotonic()-start,
        'boundaries':['scatter prepare API with explicit return and memory side effects','hash-verified historical thread/module pages'],
        'real_vmm_io':False,'physical_dma':False,'whole_application':False}
    for name,value in [('verification-peripheral-reads.json',result),('runs.json',rows),('failures.json',failures),('schema.json',fields)]:
        (a.output/name).write_text(json.dumps(value,indent=2)+'\n',encoding='utf-8')
    print(json.dumps(result),flush=True)

def test(packet,label):
    global request_count
    u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
    for addr,size in [(B,(len(raw)+4095)&~4095),(S,0x100000),(P,0x10000),(T,4096)]:u.mem_map(addr,size)
    u.mem_write(B,raw)
    for addr,b in pages.items():u.mem_map(addr,4096,U.UC_PROT_READ|U.UC_PROT_EXEC);u.mem_write(addr,b)
    for addr,size,off in fields:u.mem_write(addr,bytes(packet[off:off+size]))
    def reg(r):return u.reg_read(getattr(X,'UC_X86_REG_'+r.upper()))
    def setreg(r,v):u.reg_write(getattr(X,'UC_X86_REG_'+r.upper()),v&M)
    def get(addr,fmt):return struct.unpack(fmt,u.mem_read(addr,struct.calcsize(fmt)))[0]
    def put(addr,fmt,*v):u.mem_write(addr,struct.pack(fmt,*v))
    for i,r in enumerate(['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']):setreg(r,P+0x1000+0x100*i)
    setreg('rcx',B+0x287688);setreg('rdx',get(P,'<Q'));setreg('rsp',S+0x80008)
    setreg('gs_base',0x3ec000);setreg('eflags',0x202);setreg('mxcsr',get(P+44,'<I'))
    put(reg('rsp'),'<Q',T)
    put(B+0x5eacc8,'<Q',T+0x100);put(B+0x5eb1f0,'<Q',T+0x100)
    events=[];state={'done':False,'fault':None,'unknown':None};calls=0
    def ret(v):
        sp=reg('rsp');pc=get(sp,'<Q');setreg('rax',v);setreg('rsp',sp+8);setreg('rip',pc)
    def boundary(emu,pc,size,user):
        nonlocal calls
        if pc==T:state['done']=True;emu.emu_stop();return
        if pc==T+0x100:
            calls+=1;addr,size,out=reg('rdx'),reg('r8')&0xffffffff,reg('r9');done=get(reg('rsp')+40,'<Q')
            events.extend([reg('rcx'),addr,size,out,done])
            mut,value,at,sz,output,result=struct.unpack('<QQIIII',u.mem_read(P+8,32))
            if at==calls and sz:u.mem_write(mut,struct.pack('<Q',value)[:sz])
            if output:
                u.mem_write(out,bytes((addr+i*37)&255 for i in range(size)))
                if done:put(done,'<I',size)
            ret(result);return
        if any(B+lo<=pc<B+hi for lo,hi in [(0xe963c,0xe965b),(0xe9820,0xe983d),(0xe7968,0xe79a8)]):return
        state['unknown']=hex(pc);emu.emu_stop()
    def read(emu,access,addr,size,value,user):read_set.add(f'{addr-B:x}:{size}')
    def fault(emu,access,addr,size,value,user):state['fault']={'pc':hex(reg('rip')),'address':hex(addr),'access':access,'size':size};return False
    u.hook_add(U.UC_HOOK_BLOCK,boundary,begin=B+0x1000,end=B+0x10afff)
    u.hook_add(U.UC_HOOK_BLOCK,boundary,begin=1,end=B-1)
    u.hook_add(U.UC_HOOK_BLOCK,boundary,begin=B+len(raw),end=0xffffffffffffffff)
    u.hook_add(U.UC_HOOK_MEM_READ,read,begin=B+0x10b000,end=B+0x614fff)
    u.hook_add(U.UC_HOOK_MEM_INVALID,fault)
    error=None
    try:u.emu_start(B+0xe963c,0,timeout=5000000,count=50000000)
    except U.UcError as e:error=str(e)
    put(P+40,'<I',reg('eax'))
    expected=bytearray(packet)
    for addr,size,off in fields:expected[off:off+size]=u.mem_read(addr,size)
    actual=C.create_string_buffer(bytes(packet));ev=(C.c_uint64*128)();n=lib.peripheral_probe(actual,ev)
    actual=actual.raw[:packet_size];ev=list(ev[:n]);ok=state['done'] and not error and expected==actual and events==ev
    rows.append({'id':label,'match':ok,'requests':calls,'state':state});request_count+=calls
    if not ok:
        diffs=[{'address':hex(addr),'original':expected[off:off+size].hex(),'recovered':actual[off:off+size].hex()}
            for addr,size,off in fields if expected[off:off+size]!=actual[off:off+size]]
        failures.append({'id':label,'input':packet.hex(),'state':state,'error':error,'fields':diffs,'original_events':events,'recovered_events':ev})
        finish();raise SystemExit(1)
    if len(rows)%64==0:print(json.dumps({'completed':len(rows),'mismatches':len(failures),'seconds':time.monotonic()-start}),flush=True)
    del u

rng=random.Random(0xe963c)
def new(n):
    data=bytearray(rng.randbytes(packet_size))
    def w(r,fmt,*v):write(data,B+r,fmt,*v)
    w(0x287688,'<QII',0 if n%17==0 else 0x12345,n%2,n%2)
    for i,r in enumerate([0x28dc93,0x2e8203,0x2e86c8,0x2e8204,0x2e81f0,0x2e8200,0x2e8205]):w(r,'<B',[0,0,1,2,255][(n//(1+i%3)+i)%5])
    now=[0,1,1666,1667,5000000,5000001,6000000,(1<<63)-1,-(1<<63),-1][n%10]
    w(0x2e878c,'<I',[0,0x461c4000,0x40c00000,0xbf800000,0x7f800000,0x7fc00000,0x80000000,1,0x7f7fffff][n//10%9])
    w(0x5eb7f8,'<Q',[0,1,M,(now-1667)&M,(now-1)&M][n//3%5])
    w(0x5eb800,'<Q',(now-[0,4999999,5000000,5000001,M][n//2%5])&M)
    for i,r in enumerate([0x5eaf90,0x5eaf98,0x5eafc8,0x28f058]):w(r,'<Q',[0,0x100000+i*0x1000,M,rng.getrandbits(64)][(n+i)%4])
    w(0x5eb120,'<I',[0,1,2,3,0x7fffffff,0xffffffff][n//5%6])
    w(0x5eb364,'<I',[0,1,0x7fffffff,0x80000000,0xffffffff][n//4%5])
    write(data,P,'<qQQIIIIII',now,0,0,0,0,n%2,[0,1,0xffffffff][n%3],0,0x1f80 if n%2 else 0x9fc0)
    return data
for n in range(320):test(new(n),f'state-{n}')
# Specific cadence equality and float rounding, without a force override.
for period,delta in [(6.,0),(6.,1),(6.,2),(10000.,1666),(10000.,1667),(0.,0),(0.,1),(-1.,0),(float('inf'),M),(float('nan'),1)]:
    d=new(5);write(d,B+0x28dc93,'<B',0);write(d,B+0x2e878c,'<f',period);write(d,B+0x5eb7f8,'<Q',0);write(d,P,'<Q',delta)
    test(d,f'float-{period}-{delta}')
for call in [1,2]:
    for rva,size,values in [(0x28dc93,1,[0,1]),(0x2e8203,1,[0,1,2]),(0x2e86c8,1,[0,2]),(0x5eb11c,1,[0,1,2]),
            (0x2e8204,1,[0,1]),(0x2e81f0,1,[0,1]),(0x2e8200,1,[0,1]),(0x2e8205,1,[0,1]),
            (0x5eaf98,8,[0,M]),(0x5eb120,4,[0,3,M&0xffffffff]),(0x5eb800,8,[0,M]),
            (0x28f058,8,[0,M]),(0x5eb364,4,[0,0xffffffff]),(0x287688,8,[0,0x98765])]:
        for v in values:
            d=new(7);write(d,B+0x28dc93,'<B',1);write(d,B+0x2e8203,'<B',1);write(d,B+0x5eb120,'<I',0)
            write(d,B+0x5eb800,'<Q',0);write(d,P,'<qQQII',6000000,B+rva,v,call,size)
            test(d,f'mutate-{call}-{rva:x}-{v}')
for force in [0,1]:
    for mode in [0,1]:
        for layout in [0,2]:
            for flags in range(16):
                d=new(7);write(d,B+0x28dc93,'<B',force);write(d,B+0x2e8203,'<B',mode)
                write(d,B+0x2e86c8,'<B',layout);write(d,B+0x5eb7f8,'<Q',0)
                write(d,B+0x2e878c,'<f',10000.);write(d,P,'<q',6000000)
                for i,r in enumerate([0x2e8204,0x2e81f0,0x2e8200,0x2e8205]):write(d,B+r,'<B',(flags>>i)&1)
                test(d,f'flags-{force}-{mode}-{layout}-{flags}')
for ctr in [0,1,8,0xfff8,0x10000,0x10008,0x10001,0x7fffffff0000,0x800000000000,0x7ffffffffff8,0x2000000,0x2000001,M]:
    d=new(7);write(d,B+0x28dc93,'<B',1);write(d,B+0x2e86c8,'<B',0);write(d,B+0x5eafc8,'<Q',ctr)
    test(d,f'ring-{ctr:x}')
# Exact query cadence both before and after the stable-status transition.
for status in [0,2,3,4,0xffffffff]:
    for delta in [0,1,4999999,5000000,5000001,10000000,10000001,19999999,20000000,20000001,30000000,0x7fffffffffffffff,0x8000000000000000,0xffffffffffffffff]:
        d=new(7);write(d,B+0x28dc93,'<B',1);write(d,B+0x2e8203,'<B',1);write(d,B+0x5eb120,'<I',status)
        write(d,P,'<Q',60000000);write(d,B+0x5eb800,'<Q',(60000000-delta)&M);test(d,f'query-cadence-{status}-{delta}')
finish()
