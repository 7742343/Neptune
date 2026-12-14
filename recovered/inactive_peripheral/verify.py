"""EB2-only full E95E0 plus real nested instructions versus compiled sources.

Explicit external API inputs below are private differential-test boundaries,
not a production backend or hardware acceptance. No E963C/E9840 shortcuts.
"""
import argparse,ctypes as C,datetime,hashlib,json,pathlib,random,socket,struct,sys,time
assert socket.gethostname().upper()=='PC-20260922EB2'
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for n in ['case','probe','output']:p.add_argument('--'+n,type=pathlib.Path,required=True)
p.add_argument('--count',type=int,default=320);p.add_argument('--replay',type=pathlib.Path)
a=p.parse_args();assert 1<=a.count<=2048;a.output.mkdir(exist_ok=False);root=a.case
raw=(root/'capture-01/mapped_image.bin').read_bytes();digest=hashlib.sha256(raw).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
manifest=json.loads((root/'migration-manifest.json').read_text())
pages={int(p.stem,16):p.read_bytes() for p in (root/'external-module-pages').glob('*.bin')}
for addr,b in pages.items():assert hashlib.sha256(b).hexdigest()==manifest['page_origins'][hex(addr)]['sha256']
B,S,P,T=0x140000000,0x7f000000000,0x7e000000000,0x7d000000000;M=(1<<64)-1
lib=C.CDLL(str(a.probe));lib.inactive_peripheral_probe.argtypes=[C.c_void_p,C.c_void_p];lib.inactive_peripheral_probe.restype=C.c_uint32
lib.inactive_peripheral_schema.argtypes=[C.c_void_p];lib.inactive_peripheral_schema.restype=C.c_uint32
triples=(C.c_uint64*1024)();num=lib.inactive_peripheral_schema(triples)
fields=[tuple(triples[i*3:i*3+3]) for i in range(num)];packet_size=max(off+size for address,size,off in fields)
for i,(begin,size,_) in enumerate(fields):assert not any(max(begin,b)<min(begin+size,b+n) for b,n,_ in fields[i+1:])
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
slots=[0x5eacb8,0x5eacf8,0x5ead00,0x5eace0,0x5eace8,0x5eacc8,0x5eacd8,
       0x5eb1e0,0x5eb220,0x5eb228,0x5eb208,0x5eb210,0x5eb1f0,0x5eb200,0x5eb230,0x5eb298]
rows=[];failures=[];read_set=set();write_set=set();event_count=0;counts={};start=time.monotonic()
u=None
def new_vm():
    global u
    u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
    for addr,size in [(B,(len(raw)+4095)&~4095),(S,0x100000),(P,0x10000),(T,4096)]:u.mem_map(addr,size)
    for addr,b in pages.items():u.mem_map(addr,4096,U.UC_PROT_READ|U.UC_PROT_EXEC);u.mem_write(addr,b)
    attach_hooks()
def reg(r):return u.reg_read(getattr(X,'UC_X86_REG_'+r.upper()))
def setreg(r,v):u.reg_write(getattr(X,'UC_X86_REG_'+r.upper()),v&M)
def get(addr,fmt):return struct.unpack(fmt,u.mem_read(addr,struct.calcsize(fmt)))[0]
def put(addr,fmt,*v):u.mem_write(addr,struct.pack(fmt,*v))
def ret(v=0):
    sp=reg('rsp');pc=get(sp,'<Q');setreg('rax',v);setreg('rsp',sp+8);setreg('rip',pc)
events=[];requests=[];state={};calls=0
def event(id,*args):
    global calls
    events.extend([id,*args,*([0]*(5-len(args)))]);calls+=1
    mut,value,at,sz=struct.unpack('<QQII',u.mem_read(P+8,24))
    if at==calls and sz:u.mem_write(mut,struct.pack('<Q',value)[:sz])
def boundary(emu,pc,size,user):
    if pc==T:state['done']=True;emu.emu_stop();return
    if pc==B+0xa77a0:
        kind,text=texts[reg('rcx')];event(100+kind,text,reg('edx') if kind==2 else 0);ret();return
    if pc==B+0xcaa4:
        event(103);put(P+52,'<I',1);state['done']=True;state['terminated']=True;emu.emu_stop();return
    if pc==B+0x108f80:u.mem_write(reg('rcx'),bytes(u.mem_read(reg('rdx'),reg('r8'))));ret(reg('rcx'));return
    if pc==B+0x109620:u.mem_write(reg('rcx'),bytes([reg('rdx')&255])*reg('r8'));ret(reg('rcx'));return
    if T+0x100<=pc<=T+0x1f0 and (pc-T-0x100)%16==0:
        id=(pc-T-0x100)//16+1;k=(id-1)%7
        h,rdx,r8,r9=map(reg,['rcx','rdx','r8','r9'])
        if id==15:event(id,h,get(rdx,'<Q'),r8&0xffffffff);put(rdx,'<Q',get(P+56,'<Q'));ret(get(P+40,'<I'));return
        if id==16:event(id,h,rdx,r8);ret(1);return
        if k==1:event(id,h,rdx&0xffffffff,r8&0xffffffff);requests.clear();ret(get(P+36,'<I'));return
        if k==2:event(id,h);ret();return
        if k==4:
            event(id,h,rdx&0xffffffff)
            mode=get(P+32,'<I')
            if mode:
                for address,sz,out,done in requests:
                    u.mem_write(out,bytes((address+i*37)&255 for i in range(sz)))
                    if sz==4:put(out,'<I',0x04040001)
                    if done:put(done,'<I',sz-(1 if mode==2 else 0))
            ret(get(P+36,'<I'));return
        if k==5:
            done=get(reg('rsp')+40,'<Q');event(id,h,rdx,r8&0xffffffff,r9,done)
            requests.append((rdx,r8&0xffffffff,r9,done));ret(get(P+36,'<I'));return
        state['unknown_api']=id;emu.emu_stop();return
    if any(B+lo<=pc<B+hi for lo,hi in [(0xe95e0,0xe95ef),(0xe963c,0xe965b),(0xe9820,0xe983d),
                (0xe9840,0xe9a9f),(0x10334,0x103b8),(0xe76e4,0xe79de),(0xe7fcc,0xe800f)]):return
    state['unknown']=hex(pc);emu.emu_stop()
def read(emu,access,addr,size,value,user):read_set.add(f'{addr-B:x}:{size}')
def changed(emu,access,addr,size,value,user):write_set.add(f'{addr-B:x}:{size}')
def fault(emu,access,addr,size,value,user):state['fault']={'pc':hex(reg('rip')),'address':hex(addr),'access':access,'size':size};return False
def attach_hooks():
    u.hook_add(U.UC_HOOK_BLOCK,boundary,begin=B+0x1000,end=B+0x10afff)
    u.hook_add(U.UC_HOOK_BLOCK,boundary,begin=1,end=B-1)
    u.hook_add(U.UC_HOOK_BLOCK,boundary,begin=B+len(raw),end=M)
    u.hook_add(U.UC_HOOK_MEM_READ,read,begin=B+0x10b000,end=B+0x614fff)
    u.hook_add(U.UC_HOOK_MEM_WRITE,changed,begin=B+0x10b000,end=B+0x614fff)
    u.hook_add(U.UC_HOOK_MEM_INVALID,fault)
def finish():
    here=pathlib.Path(__file__).parent
    dependencies=[p for folder in ['peripheral_reads','peripheral_results','memory_batch'] for p in (here.parent/folder).iterdir() if p.suffix in ['.cpp','.hpp','.inc'] and p.name!='probe.cpp']
    result={'status':'FAIL' if failures else 'PASS','cases':len(rows),'mismatches':len(failures),'events':event_count,'event_counts':counts,
        'execution_vm':socket.gethostname(),'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'image_sha256':digest,
        'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),
        'source_identity':{p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in here.iterdir() if p.is_file()},
        'dependency_identity':{p.relative_to(here.parent).as_posix():hashlib.sha256(p.read_bytes()).hexdigest() for p in dependencies},
        'full_original_function':'E95E0','original_callees':['E963C','E9840','10334(query_status)','E7968','E784C','E7764','E76E4','E7FCC'],
        'read_set':sorted(read_set),'write_set':sorted(write_set),'seconds':time.monotonic()-start,
        'boundaries':['explicit external scatter API results and completion writes','notification text and callback mutations','CAA4 nonreturning shutdown boundary','memcpy/memset'],
        'real_vmm_io':False,'physical_dma':False,'whole_application':False}
    for name,value in [('verification-inactive-peripheral.json',result),('runs.json',rows),('failures.json',failures),('schema.json',fields)]:
        (a.output/name).write_text(json.dumps(value,indent=2)+'\n',encoding='utf-8')
    print(json.dumps(result),flush=True)
def test(packet,label):
    global calls,event_count
    new_vm()
    calls=0;events.clear();requests.clear();state.clear();state.update(done=False,fault=None,unknown=None,terminated=False)
    u.mem_write(B,raw)
    for addr,size,off in fields:u.mem_write(addr,bytes(packet[off:off+size]))
    for i,slot in enumerate(slots):put(B+slot,'<Q',T+0x100+16*i if i==15 or get(P+48,'<I')&(1<<i) else 0)
    put(B+0x28f038,'<Q',0x12345)
    for r in ['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:setreg(r,0)
    setreg('rcx',get(P,'<Q'));setreg('rsp',S+0x80008);setreg('gs_base',0x3ec000);setreg('eflags',0x202);setreg('mxcsr',get(P+44,'<I'));put(reg('rsp'),'<Q',T)
    error=None
    try:u.emu_start(B+0xe95e0,0,timeout=5000000,count=25000000)
    except U.UcError as e:error=str(e)
    expected=bytearray(packet)
    for addr,size,off in fields:expected[off:off+size]=u.mem_read(addr,size)
    actual=C.create_string_buffer(bytes(packet));ev=(C.c_uint64*512)();n=lib.inactive_peripheral_probe(actual,ev)
    actual=actual.raw[:packet_size];ev=list(ev[:n]);ok=state['done'] and not error and expected==actual and events==ev
    rows.append({'id':label,'match':ok,'events':calls,'state':dict(state)});event_count+=calls
    for id in events[::6]:counts[str(id)]=counts.get(str(id),0)+1
    if not ok:
        diffs=[{'address':hex(addr),'original':expected[off:off+size].hex(),'recovered':actual[off:off+size].hex()}
            for addr,size,off in fields if expected[off:off+size]!=actual[off:off+size]]
        failures.append({'id':label,'input':packet.hex(),'state':dict(state),'error':error,'fields':diffs,'original_events':events[:],'recovered_events':ev})
        finish();raise SystemExit(1)
    if len(rows)%64==0:print(json.dumps({'completed':len(rows),'mismatches':len(failures)}),flush=True)
    return bytearray(actual)
if a.replay:
    failure=json.loads(a.replay.read_text())[0];test(bytearray.fromhex(failure['input']),'replay-'+failure['id']);finish();raise SystemExit(0)
rng=random.Random(0xe95e0)
def new(n):
    data=bytearray(rng.randbytes(packet_size))
    def w(r,fmt,*v):write(data,B+r,fmt,*v)
    w(0x5eafb8,'<QII',0 if n%17==0 else 0x12345,n%2,n//2%3);w(0x5eb124,'<I',[0,1,0x80000000,0xffffffff][n%4]);w(0x5e8ee0,'<I',n//2%2)
    for i,r in enumerate([0x28dc93,0x2e8203,0x2e86c8,0x2e8204,0x2e81f0,0x2e8200,0x2e8205,0x2a491c]):w(r,'<B',[0,0,1,2,255][(n//(1+i%3)+i)%5])
    now=[0,1,1666,1667,5000000,5000001,20000000,(1<<63)-1,1<<63,M][n%10]
    w(0x2e878c,'<I',[0,0x461c4000,0x40c00000,0xbf800000,0x7f800000,0x7fc00000,0x80000000,1,0x7f7fffff][n//10%9])
    w(0x5eb7f8,'<Q',[0,1,M,(now-1667)&M,(now-1)&M][n//3%5]);w(0x5eb800,'<Q',(now-[0,4999999,5000000,5000001,M][n//2%5])&M)
    for i,r in enumerate([0x5eaf90,0x5eaf98,0x5eafc8,0x28f058]):w(r,'<Q',[0,0x100000+i*0x1000,M,rng.getrandbits(64)][(n+i)%4])
    w(0x5eb120,'<I',[0,1,2,3,0x7fffffff,0xffffffff][n//5%6]);w(0x5eb364,'<I',[0,1,0x7fffffff,0x80000000,0xffffffff][n//4%5])
    for i,r in enumerate([0x5eb110,0x5eb114,0x5eb118]):w(r,'<I',[[0,64,0xffffffff],[0,8,0xffffffff],[0,4,0xffffffff]][i][n//(i+1)%3])
    w(0x5eb808,'<B',[0,1,9,10,11,255][n//2%6]);w(0x28eff4,'<i',n%13)
    w(0x2a4914,'<I',[0,1198,1199,1200,0xffffffff][n//6%5]);w(0x28f078,'<I',[0,1,0xffffffff][n%3]);w(0x2a4918,'<I',[0,1,0xffffffff][n//3%3])
    w(0x5eb810,'<Q',0 if n%11==0 else (now-[0,9999999,10000000,10000001,(1<<63)-1,1<<63,M][n//7%7])&M)
    write(data,P,'<QQQIIIIIIIIQ',now,0,0,0,0,n%3,[0,1,0xffffffff][n%3],n%2,0x1f80 if n%2 else 0x9fc0,0x7fff,0,0 if n%5==0 else 0x67890)
    return data
for n in range(a.count):
    data=new(n)
    if n%7==1:write(data,P+48,'<I',0)
    elif n%7==2:write(data,P+48,'<I',rng.getrandbits(15))
    test(data,f'state-{n}')
for output in [0,1,2]:
    for result in [0,1,0x80000000,0xffffffff]:
        for phase in [0,2]:
            data=new(6);write(data,B+0x28dc93,'<B',1);write(data,B+0x2e8203,'<B',1);write(data,B+0x2e86c8,'<B',phase)
            write(data,P+32,'<II',output,result);write(data,B+0x5eb800,'<Q',0);write(data,B+0x5eb120,'<I',0)
            test(data,f'output-{output}-{result}-{phase}')
for call in [1,2,3,4,5,6]:
    for rva,size,values in [(0x5eb124,4,[0,0xaabbccdd]),(0x5eafb8,8,[0,0xabcde]),(0x5e8ee0,4,[0,1]),(0x5eafc0,4,[0,1]),
            (0x5eafc4,4,[0,2]),(0x5eafb4,1,[0,1]),(0x5eb808,1,[0,10]),(0x5eb11c,1,[0,1]),(0x2e8203,1,[0,1]),(0x5eb810,8,[0,M])]:
        for value in values:
            data=new(6);write(data,B+0x28dc93,'<B',1);write(data,B+0x2e8203,'<B',1);write(data,B+0x2e86c8,'<B',2)
            write(data,B+0x5eb800,'<Q',0);write(data,B+0x5eb120,'<I',0);write(data,P+8,'<QQII',B+rva,value,call,size)
            test(data,f'callback-{call}-{rva:x}-{value}')
for n in [6,7,13]:
    data=new(n);write(data,B+0x28dc93,'<B',1)
    for step in range(16):
        write(data,P,'<Q',20000000+step*10000001);write(data,P+32,'<I',2 if step<12 else 1)
        data=test(data,f'repeat-{n}-{step}')
        if struct.unpack_from('<I',data,offset(P+52))[0]:break
# Full-composition verification of the two exact cadence thresholds.
for status in [0,2,3,4,0xffffffff]:
    for delta in [0,1,4999999,5000000,5000001,10000000,10000001,19999999,20000000,20000001,30000000,0x7fffffffffffffff,0x8000000000000000,0xffffffffffffffff]:
        data=new(13);write(data,B+0x28dc93,'<B',1);write(data,B+0x2e8203,'<B',1);write(data,B+0x5eb120,'<I',status)
        write(data,P,'<Q',60000000);write(data,B+0x5eb800,'<Q',(60000000-delta)&M);test(data,f'cadence-{status}-{delta}')
finish()
