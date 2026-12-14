"""EB2-only full 39F10 bone requests/diagnostics and four native helpers.

Original 46B68/3D2C/29A4/7E84, catalog, strcmp, draw and formatter code run.
Only VMM/scatter, allocator/memset, stack probing and the notification sink
are explicit boundaries. No actual hardware/game or complete 54A28 claim.
"""
from pathlib import Path
import argparse,ctypes as C,datetime,hashlib,json,random,socket,struct,sys,time
if socket.gethostname().upper()!='PC-20260922EB2':raise SystemExit('Verified EB2 only')
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for n in ['image','probe','output']:p.add_argument('--'+n,type=Path,required=True)
p.add_argument('--count',type=int,default=256);p.add_argument('--op',type=int,choices=range(5));p.add_argument('--directed',action='store_true')
a=p.parse_args();a.output.mkdir(exist_ok=False);raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
B,P,S,T,R=0x140000000,0x7e000000000,0x7f000000000,0x7d000000000,0x50000000;M=(1<<64)-1
lib=C.CDLL(str(a.probe));schema=lib.bone_schema;probe=lib.bone_probe
schema.argtypes=[C.c_void_p];schema.restype=C.c_uint32;probe.argtypes=[C.c_uint32,C.c_void_p,C.c_void_p];probe.restype=C.c_uint32
triples=(C.c_uint64*512)();number=schema(triples);fields=[tuple(triples[3*i:3*i+3]) for i in range(number)];packet_size=max(size+off for address,size,off in fields)
def offset(address):
    for start,size,off in fields:
        if start<=address<start+size:return off+address-start
    raise KeyError(hex(address))
def write(packet,address,fmt,*values):struct.pack_into(fmt,packet,offset(address),*values)
def fill(packet,address,data):off=offset(address);packet[off:off+len(data)]=data
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
for address,size in [(B,(len(raw)+4095)&~4095),(P,0x200000),(S,0x100000),(T,4096)]:u.mem_map(address,size)
u.mem_write(B,raw)
def reg(name):return u.reg_read(getattr(X,'UC_X86_REG_'+name.upper()))
def setreg(name,value):u.reg_write(getattr(X,'UC_X86_REG_'+name.upper()),value&M)
def put(address,fmt,*values):u.mem_write(address,struct.pack(fmt,*values))
def get(address,fmt):return struct.unpack(fmt,u.mem_read(address,struct.calcsize(fmt)))[0]
def ret(value=0):sp=reg('rsp');setreg('rip',get(sp,'<Q'));setreg('rsp',sp+8);setreg('rax',value)
def text_value(address):
    out=[]
    for i in range(1024):
        ch=get(address+i,'<B')
        if not ch:return out
        out.append(ch)
    raise ValueError('unterminated diagnostic text')
rvas=[0x39f10,0x46b68,0x3d2c,0x29a4,0x7e84];names=['actor-prepare-second','bone-count','transform-matrix','matrix-point','project-point']
ranges=[(0x39f10,0x3bc37),(0x46b68,0x46de2),(0x3d2c,0x3e77),(0x29a4,0x2a45),(0x7e84,0x7f7c),(0x46f4c,0x471ca),(0x40f4,0x41fe),(0x73e84,0x73eb8),(0x109cb0,0x109d17),(0x7a420,0x7a478),(0x7a800,0x7a8b6),(0xaba88,0xabd6a),(0xabe94,0xabfd8),(0xac0b8,0xac1a8),(0xac290,0xac380),(0xac444,0xac524),(0xb0cd8,0xb1510)]
state={};events=[];rows=[];failures=[];visited=set();counts={'read':0,'plain_read':0,'scatter':0,'allocation':0,'log':0};totals=dict(counts);calls=0;heap=P+0x80000;start=time.monotonic()
def hook(emu,pc,size,user):
    global calls,heap
    if pc==T:state['returned']=True;emu.emu_stop();return
    if pc==B+0xf4f40:ret(reg('rax'));return
    if pc==B+0xb46f0:
        size=reg('rcx');assert heap+size<=P+0x100000
        out=heap;heap+=(size+15)&~15;u.mem_write(out,b'\xcd'*size);events.extend([2,size,out,0,0,0,0,0]);counts['allocation']+=1;ret(out);return
    if pc==B+0x109620:u.mem_write(reg('rcx'),bytes([reg('rdx')&255])*reg('r8'));ret(reg('rcx'));return
    if pc==B+0xe7968:
        assert reg('rcx')==B+0x287688;handle=get(reg('rcx'),'<Q')
        if handle:events.extend([0,handle,reg('rdx'),reg('r8d'),reg('r9'),get(reg('rsp')+40,'<Q'),get(B+0x287698,'<I'),0]);counts['scatter']+=1
        ret(get(P+0x1f000c,'<I') if handle else 0);return
    if pc in [T+0x100,T+0x200]:
        calls+=1;plain=pc==T+0x200;counts['plain_read' if plain else 'read']+=1;sp=reg('rsp');vmm,pid,addr,out=reg('rcx'),reg('edx'),reg('r8'),reg('r9');size=get(sp+0x28,'<I');flags=0 if plain else get(sp+0x38,'<Q')
        if not plain:assert get(sp+0x30,'<Q')==0
        destination=out if P<=out<P+0x200000 or B<=out<B+0x2700000 else 0
        events.extend([4 if plain else 1,vmm,pid,addr,destination,size,flags,calls]);fail=get(P+0x1f0010,'<I');api=get(P+0x1f000c,'<I')
        if calls==fail or not api or addr<R or addr-R+size>0x40000:ret(0);return
        if size:u.mem_write(out,bytes(u.mem_read(P+0x110000+addr-R,size)))
        ret(api);return
    if pc==B+0xa77a0:
        assert reg('rcx')==B+0x174560
        chars=text_value(reg('rdx'));events.extend([3,0x174560,2,2,len(chars)]+chars+[0,reg('r8d')]);counts['log']+=1;ret();return
    if any(B+lo<=pc<B+hi for lo,hi in ranges):visited.add(pc-B);return
    state['unknown']=hex(pc);emu.emu_stop()
def fault(emu,access,address,size,value,user):state['fault']={'pc':hex(reg('rip')),'address':hex(address),'access':access,'size':size};return False
u.hook_add(U.UC_HOOK_BLOCK,hook);u.hook_add(U.UC_HOOK_MEM_INVALID,fault);put(B+0x5eac98,'<Q',T+0x100);put(B+0x5eac90,'<Q',T+0x200)
def finish():
    result={'status':'FAIL' if failures else 'PASS','cases':len(rows),'mismatches':len(failures),'events':totals,'execution_vm':socket.gethostname(),'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'seconds':time.monotonic()-start,'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'source_identity':{p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in Path(__file__).parent.iterdir() if p.is_file()},'functions':dict(zip(names,map(hex,rvas))),'visited_blocks':sorted(map(hex,visited)),'boundaries':['VMM reads with target bytes and explicit failure','scatter read requests, not successful memory transfer','deterministic allocator and memset','stack probe with mapped stack','notification format RVA and argument/text content'],'actual_name_pool_reader':True,'actual_transform_and_projection':True,'actual_draw_commands_and_formatter':True,'whole_54a28':False,'real_game_or_dma':False}
    for name,data in [('verification-bones.json',result),('runs.json',rows),('failures.json',failures),('schema.json',fields)]:
        (a.output/name).write_text(json.dumps(data,indent=2)+'\n',encoding='utf-8')
    print(json.dumps(result),flush=True)
def test(op,packet,label):
    global calls,heap
    state.clear();state['returned']=False;events.clear();calls=0;heap=P+0x80000
    for name in counts:counts[name]=0
    for address,size,off in fields:u.mem_write(address,bytes(packet[off:off+size]))
    for name in ['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:setreg(name,0)
    for i in range(16):u.reg_write(getattr(X,'UC_X86_REG_XMM'+str(i)),0)
    setreg('rsp',S+0x80008);setreg('eflags',0x202);setreg('mxcsr',0x1f80);put(reg('rsp'),'<Q',T)
    if op==0:setreg('rdx',P+0x30000+get(P+0x1f0008,'<I')*0x8a8)
    elif op==1:setreg('rcx',get(P+0x1f0000,'<Q'))
    elif op==2:setreg('rcx',P+0x20000);setreg('rdx',P+0x20100)
    elif op==3:setreg('rcx',P+0x20300);setreg('rdx',P+0x20200);setreg('r8',P+0x20100)
    else:setreg('rcx',P+0x20200);setreg('rdx',B+0x2a7628)
    error=None
    try:u.emu_start(B+rvas[op],0,count=5000000)
    except (U.UcError,ValueError,AssertionError,KeyError) as exc:error=str(exc)
    if op==1:put(P+0x1f0040,'<I',reg('eax'))
    if op==4:put(P+0x1f0040,'<I',reg('al'))
    expected=bytearray(packet)
    for address,size,off in fields:expected[off:off+size]=u.mem_read(address,size)
    actual=C.create_string_buffer(bytes(packet));ev=(C.c_uint64*65536)();n=probe(op,actual,ev);actual=actual.raw[:packet_size];actual_events=list(ev[:n])
    for name in counts:totals[name]+=counts[name]
    match=state['returned'] and not error and expected==actual and events==actual_events;rows.append({'id':label,'match':bool(match),'events':dict(counts)})
    if not match:
        diffs=[]
        for address,size,off in fields:
            x,y=expected[off:off+size],actual[off:off+size]
            if x!=y:
                pos=[i for i,(a,b) in enumerate(zip(x,y)) if a!=b];diffs.append({'address':hex(address),'bytes':len(pos),'first':[{'offset':hex(i),'original':x[i:i+16].hex(),'recovered':y[i:i+16].hex()} for i in pos[:20]]})
        failures.append({'id':label,'state':dict(state),'error':error,'fields':diffs,'original_events':events[:],'recovered_events':actual_events});(a.output/'failed-input.bin').write_bytes(packet);finish();raise SystemExit(1)
    if len(rows)%64==0:print(json.dumps({'completed':len(rows),'mismatches':len(failures),'last':label}),flush=True)
def fb(value):return struct.unpack('<I',struct.pack('<f',value))[0]
def new(op,n):
    data=bytearray(packet_size);rng=random.Random(0x39f10+n+op*100000)
    def w(r,fmt,*v):write(data,B+r,fmt,*v)
    def v(address,fmt,*values):write(data,address,fmt,*values)
    def remote(address,fmt,*values):v(P+0x110000+address-R,fmt,*values)
    actor=P+0x30000;object=R+0x31000
    fill(data,actor,b'\xa5'*0x8a8)
    for off,val in [(0x8c,n%17!=0),(0x8e,n%19==0),(0x89,n%23!=0),(0x1e,n%29==0),(0x19e,n%2),(0x18,[10,11,12,13,14,21,1,0][n%8]),(0x20,n//8%4)]:v(actor+off,'<B',val)
    v(actor+0x24,'<I',[0,1,0xffffffff][n%3]);v(actor+0x14,'<I',10);v(actor+0x50,'<Q',object);v(actor+0x188,'<Q',0x4100000);v(actor+0x194,'<b',[-1,0,1,127][n%4]);v(actor+0x270,'<Q',R+0x38000)
    v(actor+0x1bc,'<12f',0,0,0,1,5,10,15,0,1,1,1,0);v(actor+0x278,'<fff',1,1,1)
    w(0x2a6fe0,'<Q',actor if n%2 else 0);w(0x2a655c,'<B',10 if n%3 else 1);w(0x28eff1,'<B',n//8%2)
    w(0x2a7a90,'<i',0 if n%5 else 1);w(0x2a7990,'<I',10 if n%5==0 else 11);w(0x2a7628,'<ff',-123,-456)
    w(0x287688,'<QII',0 if n%13==0 else 0x1234,n%2,0);w(0x287698,'<I',n%3)
    w(0x2876e0,'<fff',0,0,0);w(0x2876ec,'<f',640);w(0x2876fc,'<f',480)
    identity=[1 if i in [0,5,10,15] else 0 for i in range(16)];w(0x287700,'<16f',*identity)
    w(0x2e8e68,'<14f',1280,960,640,480,1,1,10,15,20,30,10,15,20,30)
    w(0x2e7f80,'<Q',P+0x60000);w(0x2e7f88,'<Q',P+0x60000+[0,23,24,287,288,65536][n%6]);w(0x2e7f90,'<Q',B+0x2e7f80 if n%2 else P+0x70000);v(P+0x70000,'<Q',P+0x60080);fill(data,P+0x60000,b'\xa5'*0x10000)
    root=R;base=R+0x2000;w(0x2a6480,'<Q',root);w(0x2a6f00,'<Q',P+0x40000);w(0x2a6f08,'<Q',P+0x41000);w(0x28f038,'<Q',0x12345);w(0x28f054,'<I',789)
    for i in range(120):remote(root+i*8,'<Q',base)
    for i in range(16772):remote(base+i*8,'<Q',R+0x24000+(i%16)*0x100)
    for i in range(16):fill(data,P+0x110000+0x24010+i*0x100,f'Bone{i}'.encode()+b'\0')
    title=[b'UnknownKind21\0',b'ZuluBPChar_Dog_C\0',b'Invalid\x80Name\0',b'\0'][n//16%4];fill(data,P+0x110000+0x24a10,title)
    if n%3:
        for i in range(120):v(P+0x40000+i*8,'<Q',base)
    if n%5==0:
        h=((base>>12)^(base>>21))&1023;v(P+0x41000+h*16,'<QQ',base,P+0x50000)
        for i in range(16):v(P+0x50000+i*8,'<Q',R+0x24000+i*0x100)
    remote(object+0xae8,'<Q',R+0x32000);header=R+0x321b8;remote(header,'<Q',R+0x33000);remote(header+8,'<I',3);remote(header+0x34,'<I',1);remote(header+0x38,'<Q',R+0x37000);remote(header+0x40,'<Q',0 if n%2 else R+0x37000);remote(header+0x48,'<I',3)
    for i,index in enumerate([0,2,-1]):remote(R+0x37000+i*4,'<i',index)
    for i,(order,next_) in enumerate([(3,1),(6,-1),(2,2)]):remote(R+0x33000+i*24,'<QiIiI',i+1,order,0,next_,0)
    for i in range(512):remote(R+0x38010+i*48,'<fff',float(i),float(i)*0.5,100.0)
    edges=[0.0,-0.0,1.0,-1.0,0.000001,100.0,-50.0,640.0,0.25]
    vals=[rng.choice(edges) if n%3==0 else rng.uniform(-3,3) for _ in range(12)];v(P+0x20000,'<12f',*vals)
    matrix=[rng.uniform(-2,2) for _ in range(16)] if n%2 else identity;v(P+0x20100,'<16f',*matrix)
    v(P+0x20200,'<fff',rng.uniform(-200,200),rng.uniform(-200,200),[0,0.0000005,0.000001,1,100,-1][n%6]);fill(data,P+0x20300,b'\xa5'*16)
    fail=[0,0,0,1,2,3,4,5,6,7,8,9][n%12];api=[1,1,0,0xffffffff][n%4]
    v(P+0x1f0000,'<QIIII',object,0,api,fail,0);v(P+0x1f0040,'<I',0x12345678)
    return data
for op in ([a.op] if a.op is not None else range(5)):
    for n in range(a.count):test(op,new(op,n),f'{names[op]}-{n}')
if a.directed and a.op in [None,0,1]:
    def directed_packet(n):
        d=new(0,n)
        for off,val in [(0x8c,1),(0x8e,0),(0x89,1),(0x1e,0),(0x19e,1),(0x18,13),(0x20,0)]:write(d,P+0x30000+off,'<B',val)
        write(d,B+0x28eff1,'<B',1);write(d,P+0x1f000c,'<II',1,0);write(d,B+0x287688,'<Q',0x1234);write(d,B+0x2e7f90,'<Q',B+0x2e7f80);write(d,B+0x2e7f88,'<Q',P+0x70000);write(d,B+0x2a7a90,'<i',0)
        return d
    for fail in range(25):
        d=directed_packet(1);write(d,P+0x1f0010,'<I',fail);test(0,d,f'diagnostic13-read-failure-{fail}')
    for variant in range(10):
        d=directed_packet(1);write(d,P+0x30018,'<B',21)
        if variant==1:write(d,B+0x2a7a90,'<i',1);write(d,B+0x2a7990,'<I',10)
        if variant==2:write(d,B+0x2a7a90,'<i',64)
        if variant==3:write(d,B+0x2a7a90,'<i',-1)
        if variant in [4,5,6,7]:fill(d,P+0x110000+0x24a10,[b'ZuluBPChar_Dog_C\0',b'\0',b'Invalid\x80Name\0',b'OtherUnknown\0'][variant-4])
        if variant==8:write(d,P+0x30014,'<I',2000001)
        if variant==9:write(d,P+0x1f0010,'<I',1)
        test(0,d,f'diagnostic21-variant-{variant}')
    for mode in ['equal','zero_root','zero_table','empty','cap512']:
        d=directed_packet(1);header=P+0x110000+0x321b8
        if mode=='equal':write(d,header+0x34,'<I',3)
        if mode=='zero_root':write(d,P+0x110000+0x31ae8,'<Q',0)
        if mode=='zero_table':write(d,header+0x38,'<QQ',0,0)
        if mode=='empty':write(d,header+0x48,'<I',0)
        if mode=='cap512':
            write(d,header+0x48,'<I',1)
            for i in range(513):write(d,P+0x110000+0x33000+i*24,'<QiIiI',2000001+i,i,0,i+1,0)
        test(1,d,'bone-count-'+mode)
finish()
