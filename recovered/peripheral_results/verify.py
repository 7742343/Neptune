"""EB2 full E9840 / original 10334(query_status) versus independently compiled C++."""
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
lib=C.CDLL(str(a.probe));lib.peripheral_results_probe.argtypes=[C.c_void_p,C.c_void_p];lib.peripheral_results_probe.restype=C.c_uint32
lib.peripheral_results_schema.argtypes=[C.c_void_p];lib.peripheral_results_schema.restype=C.c_uint32
triples=(C.c_uint64*1024)();num=lib.peripheral_results_schema(triples)
fields=[tuple(triples[i*3:i*3+3]) for i in range(num)];packet_size=max(off+size for address,size,off in fields)
def offset(address):
    for begin,size,off in fields:
        if begin<=address<begin+size:return off+address-begin
    raise KeyError(hex(address))
def write(packet,address,fmt,*values):struct.pack_into(fmt,packet,offset(address),*values)
def fingerprint(data):
    h=14695981039346656037
    for b in data:h=((h^b)*1099511628211)&M
    return h
texts={}
for kind,table in enumerate([0x1f7890,0x1f7d20,0x1f80d0]):
    for address in struct.unpack_from('<13Q',raw,table):
        r=address-B;e=r
        while raw[e:e+2]!=b'\0\0':e+=2
        texts[address]=(kind,fingerprint(raw[r:e]))
rows=[];failures=[];read_set=set();start=time.monotonic();event_count=0
def finish():
    result={'status':'FAIL' if failures else 'PASS','cases':len(rows),'mismatches':len(failures),'events':event_count,
        'execution_vm':socket.gethostname(),'historical_capture_vm':'EB3','utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),
        'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),
        'source_identity':{p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in pathlib.Path(__file__).parent.iterdir() if p.is_file()},
        'full_original_function':'E9840','original_callee':'10334(query_status)','read_set':sorted(read_set),'seconds':time.monotonic()-start,
        'boundaries':['A77A0 notification text/used arguments and explicit callback mutations','E7FCC option event; recovered memory::refresh executes in probe with success API input','CAA4 nonreturning boundary, not yet complete shutdown','standard memcpy/memset','hash-verified historical thread/module pages'],
        'real_vmm_io':False,'physical_dma':False,'whole_application':False}
    for name,value in [('verification-peripheral-results.json',result),('runs.json',rows),('failures.json',failures),('schema.json',fields)]:
        (a.output/name).write_text(json.dumps(value,indent=2)+'\n',encoding='utf-8')
    print(json.dumps(result),flush=True)
def test(packet,label):
    global event_count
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
    setreg('rcx',get(P,'<Q'));setreg('rsp',S+0x80008);setreg('gs_base',0x3ec000);setreg('eflags',0x202);setreg('mxcsr',0x1f80)
    put(reg('rsp'),'<Q',T)
    events=[];state={'done':False,'fault':None,'unknown':None,'terminated':False};calls=0
    def ret(v=0):
        sp=reg('rsp');pc=get(sp,'<Q');setreg('rax',v);setreg('rsp',sp+8);setreg('rip',pc)
    def event(id,x,y):
        nonlocal calls
        events.extend([id,x,y]);calls+=1
        mut,value,at,sz=struct.unpack('<QQII',u.mem_read(P+8,24))
        if at==calls and sz:u.mem_write(mut,struct.pack('<Q',value)[:sz])
    def boundary(emu,pc,size,user):
        if pc==T:state['done']=True;emu.emu_stop();return
        if pc==B+0xa77a0:
            kind,text=texts[reg('rcx')];event(10+kind,text,reg('edx') if kind==2 else 0);ret();return
        if pc==B+0xe7fcc:event(2,reg('rcx'),0);ret();return
        if pc==B+0xcaa4:
            event(3,0,0);put(P+32,'<I',1);state['done']=True;state['terminated']=True;emu.emu_stop();return
        if pc==B+0x108f80:u.mem_write(reg('rcx'),bytes(u.mem_read(reg('rdx'),reg('r8'))));ret(reg('rcx'));return
        if pc==B+0x109620:u.mem_write(reg('rcx'),bytes([reg('rdx')&255])*reg('r8'));ret(reg('rcx'));return
        if any(B+lo<=pc<B+hi for lo,hi in [(0xe9840,0xe9a9f),(0x10334,0x103b8)]):return
        state['unknown']=hex(pc);emu.emu_stop()
    def read(emu,access,addr,size,value,user):read_set.add(f'{addr-B:x}:{size}')
    def fault(emu,access,addr,size,value,user):state['fault']={'pc':hex(reg('rip')),'address':hex(addr),'access':access,'size':size};return False
    u.hook_add(U.UC_HOOK_BLOCK,boundary,begin=B+0x1000,end=B+0x10afff)
    u.hook_add(U.UC_HOOK_BLOCK,boundary,begin=1,end=B-1)
    u.hook_add(U.UC_HOOK_BLOCK,boundary,begin=B+len(raw),end=M)
    u.hook_add(U.UC_HOOK_MEM_READ,read,begin=B+0x10b000,end=B+0x614fff)
    u.hook_add(U.UC_HOOK_MEM_INVALID,fault)
    error=None
    try:u.emu_start(B+0xe9840,0,timeout=5000000,count=50000000)
    except U.UcError as e:error=str(e)
    expected=bytearray(packet)
    for addr,size,off in fields:expected[off:off+size]=u.mem_read(addr,size)
    actual=C.create_string_buffer(bytes(packet));ev=(C.c_uint64*128)();n=lib.peripheral_results_probe(actual,ev)
    actual=actual.raw[:packet_size];ev=list(ev[:n]);ok=state['done'] and not error and expected==actual and events==ev
    rows.append({'id':label,'match':ok,'events':calls,'state':state});event_count+=calls
    if not ok:
        diffs=[{'address':hex(addr),'original':expected[off:off+size].hex(),'recovered':actual[off:off+size].hex()}
            for addr,size,off in fields if expected[off:off+size]!=actual[off:off+size]]
        failures.append({'id':label,'input':packet.hex(),'state':state,'error':error,'fields':diffs,'original_events':events,'recovered_events':ev})
        finish();raise SystemExit(1)
    if len(rows)%64==0:print(json.dumps({'completed':len(rows),'mismatches':len(failures),'seconds':time.monotonic()-start}),flush=True)
    del u
rng=random.Random(0xe9840)
def new(n):
    data=bytearray(rng.randbytes(packet_size))
    def w(r,fmt,*v):write(data,B+r,fmt,*v)
    for i,r in enumerate([0x5eafb4,0x5eafb5,0x5eafb6,0x5eafb7,0x5eb11c,0x2e81f0,0x2a491c]):w(r,'<B',[0,0,1,2,255][(n//(1+i%3)+i)%5])
    for i,r in enumerate([0x5eb110,0x5eb114,0x5eb118]):w(r,'<I',[[0,63,64,65,M&0xffffffff],[0,7,8,9,M&0xffffffff],[0,3,4,5,M&0xffffffff]][i][n//(1+i)%5])
    w(0x5eafc8,'<Q',[0,1,2,3,4,(1<<63)-1,1<<63,M][n%8])
    w(0x5eb808,'<B',[0,1,9,10,11,255][n//2%6]);w(0x28eff4,'<i',n%13)
    w(0x2859c0,'<I',[0,1,0x04040001,0x04040003,0xffffffff][n//3%5])
    w(0x2859c4,'<I',[0,0x04040001,0xffffffff][n//4%3]);w(0x5eb120,'<I',[0,1,2,3,0xffffffff][n//5%5])
    w(0x2a4914,'<I',[0,1198,1199,1200,0xffffffff][n//6%5]);w(0x28f078,'<I',[0,1,0xffffffff][n%3]);w(0x2a4918,'<I',[0,1,0xffffffff][n//3%3])
    now=[0,1,10000000,10000001,(1<<63)-1,1<<63,M][n%7]
    w(0x5eb810,'<Q',0 if n%11==0 else (now-[0,9999999,10000000,10000001,(1<<63)-1,1<<63,M][n//7%7])&M)
    write(data,P,'<QQQIII',now,0,0,0,0,0)
    return data
for n in range(320):test(new(n),f'state-{n}')
for mask in range(8):
    for lengths in range(8):
        for valid in [0,1]:
            d=new(7);write(d,B+0x5eafb4,'<B',1);write(d,B+0x2859c0,'<I',0xffffffff if valid else 0)
            write(d,B+0x5eb810,'<Q',1);write(d,P,'<Q',20000000)
            for i,r in enumerate([0x5eafb5,0x5eafb6,0x5eafb7]):write(d,B+r,'<B',(mask>>i)&1)
            for i,r in enumerate([0x5eb110,0x5eb114,0x5eb118]):write(d,B+r,'<I',[64,8,4][i] if lengths&(1<<i) else 0)
            test(d,f'mixed-{mask}-{lengths}-{valid}')
for pending in [0,1,255]:
    for count in [0,1198,1199,1200,0xffffffff]:
        for ref,snapshot in [(0,0),(1,0),(0,1),(0xffffffff,1),(0xffffffff,0xffffffff)]:
            d=new(7)
            for r,v in [(0x5eafb4,1),(0x5eafb5,0),(0x5eafb6,0),(0x5eafb7,1),(0x2e81f0,0),(0x2a491c,pending)]:write(d,B+r,'<B',v)
            for r,v in [(0x5eb118,4),(0x2859c0,0xffffffff),(0x2a4914,count),(0x28f078,ref),(0x2a4918,snapshot)]:write(d,B+r,'<I',v)
            test(d,f'progress-{pending}-{count}-{ref}-{snapshot}')
for call in [1,2,3]:
    for r,size,values in [(0x5eb808,1,[0,9,10,255]),(0x28eff4,4,[0,1,12]),(0x5eb810,8,[0,M])]:
        for v in values:
            d=new(7)
            for q,value in [(0x5eafb4,1),(0x5eafb5,1),(0x5eafb6,0),(0x5eafb7,0),(0x5eb808,1)]:write(d,B+q,'<B',value)
            write(d,B+0x5eb110,'<I',0);write(d,B+0x5eb810,'<Q',1);write(d,P,'<QQQII',20000000,B+r,v,call,size)
            test(d,f'callback-{call}-{r:x}-{v}')
# The real caller supplies query_status; unsigned values >=3 increment by 4.
for status in [0,2,3,4,0x80000000,0xffffffff]:
    for count in [0,1195,1196,1197,1198,1199,1200,0xfffffffc,0xffffffff]:
        for pending in [0,1]:
            d=new(7)
            for r,v in [(0x5eafb4,1),(0x5eafb5,0),(0x5eafb6,0),(0x5eafb7,1),(0x2e81f0,0),(0x2a491c,pending)]:write(d,B+r,'<B',v)
            for r,v in [(0x5eb118,4),(0x2859c0,0x04040001),(0x2859c4,0x04040001),(0x5eb120,status),(0x2a4914,count),(0x28f078,5),(0x2a4918,5)]:write(d,B+r,'<I',v)
            test(d,f'query-argument-{status}-{count}-{pending}')
finish()
