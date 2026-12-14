"""EB2 only: full 39234 visitor and 4211C/1000 health calculation.

The original lookup, native mix, name-pool and ASCII functions execute intact.
VMM reads, allocation and variadic diagnostic/notification sinks are explicit
recorded boundaries; this does not attest real DMA or a running game.
"""
from pathlib import Path
import argparse,ctypes as C,datetime,hashlib,json,random,socket,struct,sys,time
if socket.gethostname().upper()!='PC-20260922EB2':raise SystemExit('Verified EB2 only')
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for n in ['image','probe','output']:p.add_argument('--'+n,type=Path,required=True)
p.add_argument('--count',type=int,default=512);p.add_argument('--op',type=int,choices=range(2))
a=p.parse_args();a.output.mkdir(exist_ok=False);raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
B,P,S,T,R=0x140000000,0x7e000000000,0x7f000000000,0x7d000000000,0x50000000;M=(1<<64)-1
lib=C.CDLL(str(a.probe));schema=lib.actor_consume_schema;probe=lib.actor_consume_probe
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
def text_value(address,wide):
    out=[]
    for i in range(1024):
        ch=get(address+i*(2 if wide else 1),'<H' if wide else '<B')
        if not ch:return out
        out.append(ch)
    raise ValueError('unterminated diagnostic text')
formats={
 0x174080:[],0x1740c0:[3,3],0x1740e0:[3,3],0x1740f0:[0,1,2],0x174138:[0,1,2],
 0x174160:[0,1,0],0x1741b0:[0,1,0],0x1741e0:[0,0],0x174228:[0,0],
 0x174250:[2],0x174270:[2],0x174280:[0],0x1742a8:[0],0x1742c0:[],0x1742f0:[],
 0x174308:[0,0],0x174328:[0],0x174340:[1,1],0x174388:[1,1]}
rvas=[0x39234,0x4211c];names=['actor-consume-first','health-value']
ranges=[(0x39234,0x39c89),(0x4211c,0x4214d),(0x1000,0x10c3),(0x53f54,0x53f90),(0x6a540,0x6a580),(0x6a6a8,0x6a6f6),(0x46f4c,0x471ca),(0x40f4,0x41fe),(0x73e84,0x73eb8)]
state={};events=[];rows=[];failures=[];visited=set();counts={'read':0,'allocation':0,'log':0};totals=dict(counts);calls=0;heap=P+0x80000;start=time.monotonic()
def hook(emu,pc,size,user):
    global calls,heap
    if pc==T:state['returned']=True;emu.emu_stop();return
    if pc==B+0xb46f0:
        size=reg('rcx');assert heap+size<=P+0x100000
        out=heap;heap+=(size+15)&~15;u.mem_write(out,b'\xcd'*size);events.extend([2,size,out,0,0,0,0,0]);counts['allocation']+=1;ret(out);return
    if pc==B+0x109620:u.mem_write(reg('rcx'),bytes([reg('rdx')&255])*reg('r8'));ret(reg('rcx'));return
    if pc==T+0x100:
        calls+=1;counts['read']+=1;sp=reg('rsp');vmm,pid,addr,out=reg('rcx'),reg('edx'),reg('r8'),reg('r9');size=get(sp+0x28,'<I');flags=get(sp+0x38,'<Q');assert get(sp+0x30,'<Q')==0
        destination=out if P<=out<P+0x200000 or B<=out<B+0x2700000 else 0
        events.extend([1,vmm,pid,addr,destination,size,flags,calls]);fail=get(P+0x1f0018,'<I');api=get(P+0x1f0014,'<I')
        if calls==fail or not api or addr<R or addr-R+size>0x40000:ret(0);return
        if size:u.mem_write(out,bytes(u.mem_read(P+0x110000+addr-R,size)))
        ret(api);return
    if pc in [B+0xa77a0,B+0xb3f1c]:
        rva=reg('rcx')-B;kinds=formats[rva];values=[reg('rdx'),reg('r8'),reg('r9')];events.extend([3,rva,len(kinds)]);counts['log']+=1
        for kind,value in zip(kinds,values):
            events.append(kind)
            if kind in [2,3]:chars=text_value(value,kind==3);events.extend([len(chars)]+chars)
            else:events.append(value)
        ret();return
    if any(B+lo<=pc<B+hi for lo,hi in ranges):visited.add(pc-B);return
    state['unknown']=hex(pc);emu.emu_stop()
def fault(emu,access,address,size,value,user):state['fault']={'pc':hex(reg('rip')),'address':hex(address),'access':access,'size':size};return False
u.hook_add(U.UC_HOOK_BLOCK,hook);u.hook_add(U.UC_HOOK_MEM_INVALID,fault);put(B+0x5eac98,'<Q',T+0x100)
def finish():
    result={'status':'FAIL' if failures else 'PASS','cases':len(rows),'mismatches':len(failures),'events':totals,'execution_vm':socket.gethostname(),'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'seconds':time.monotonic()-start,'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'source_identity':{p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in Path(__file__).parent.iterdir() if p.is_file()},'functions':dict(zip(names,map(hex,rvas))),'visited_blocks':sorted(map(hex,visited)),'boundaries':['VMM reads with target bytes and explicit failure','deterministic allocator and memset','ordered diagnostic/notification calls with exact format RVA and argument/text content'],'actual_identity_helpers':True,'actual_health_mix':True,'actual_name_pool_reader':True,'whole_54a28':False,'real_game_or_dma':False}
    for name,data in [('verification-actor-consume.json',result),('runs.json',rows),('failures.json',failures),('schema.json',fields)]:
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
    if op==0:setreg('rdx',P+0x30000+get(P+0x1f0010,'<I')*0x8a8)
    else:setreg('rcx',get(P+0x1f0000,'<Q'));setreg('rdx',get(P+0x1f0008,'<Q'))
    error=None
    try:u.emu_start(B+rvas[op],0,count=300000)
    except (U.UcError,ValueError,AssertionError,KeyError) as exc:error=str(exc)
    if op==1:put(P+0x1f0040,'<I',u.reg_read(X.UC_X86_REG_XMM0)&0xffffffff)
    expected=bytearray(packet)
    for address,size,off in fields:expected[off:off+size]=u.mem_read(address,size)
    actual=C.create_string_buffer(bytes(packet));ev=(C.c_uint64*32768)();n=probe(op,actual,ev);actual=actual.raw[:packet_size];actual_events=list(ev[:n])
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
def bucket(value):return (((((value>>3)*0x397f4a7c15)&M)>>32)&127)
keys=[]
for i in range(144):
    value=0x10000+(0x100000 if i>=128 else 0)
    while bucket(value)!=i%128:value+=8
    keys.append(value)
def fb(value):return struct.unpack('<I',struct.pack('<f',value))[0]
def new(op,n):
    data=bytearray(packet_size);rng=random.Random(0x39234+n+op*100000)
    def w(r,fmt,*v):write(data,B+r,fmt,*v)
    def v(address,fmt,*values):write(data,address,fmt,*values)
    generation=10;actor=P+0x30000;directed=n%16==15
    w(0x2a5d80,'<Q',P);w(0x2a5d78,'<Q',P+0x10000);w(0x2a5d08,'<I',generation)
    for i in range(144):
        node=P+i*0x1a0;v(node,'<QI',keys[i],generation if directed else generation-(n+i)%3);v(node+12,'<B',1 if directed else (n+i)%4!=0);v(node+0x124,'<I',0x1000+i)
        v(node+0x18,'<Q',rng.getrandbits(64) if (n+i)%3 else 0);v(node+0x44,'<B',0);fill(data,node+0x4c,f'Player{i}'.encode('utf-16le')+b'\0\0');v(node+0xd0,'<H',1)
        v(node+0x198,'<Q',P+(128+i)*0x1a0 if i<16 else 0)
        small=P+0x10000+i*24;v(small,'<IIQQ',i if i else 128,0x55555555,P+(i%144)*0x1a0 if (n+i)%5 else 0,P+0x10000+(128+i)*24 if i<16 else 0)
    w(0x2a5f30+0xc,'<B',1);fill(data,B+0x2a5f30+0x4c,b'F\0a\0l\0l\0b\0a\0c\0k\0\0\0');w(0x2a5f30+0xd0,'<H',1)
    w(0x2876b0,'<q',10000);w(0x28eff1,'<B',1 if directed else n%2);fill(data,B+0x2a6ec0,rng.randbytes(64) if n%2 else b'\0'*64)
    w(0x2a62be,'<h',[-1,0,10,50,32767][n%5]);w(0x2a62c0,'<h',[-1,0,15,200,32767][n//5%5])
    fill(data,actor,b'\xa5'*0x8a8);v(actor+0x28,'<I',n%129);v(actor+0x40,'<Q',keys[n%144] if n%3 else 0)
    for off in [0x1b,0x1d,0x21,0x3c,0x2d,0x35,0x8c,0x8d,0x8e,0x98,0x99,0x9b,0xa8,0xa9,0xaa,0xab,0xc4,0xc5,0xc6,0x148,0x16c,0x19d,0x19e,0x19f]:v(actor+off,'<B',rng.randrange(2))
    if n%4!=0:
        for off in [0x1d,0x21,0x8d,0x8e,0x98,0xc4]:v(actor+off,'<B',0)
        v(actor+0x8c,'<B',1);v(actor+0x148,'<B',1)
    v(actor+0x9a,'<B',n%5);v(actor+0x30,'<I',rng.getrandbits(32));v(actor+0x38,'<I',rng.getrandbits(32))
    for off in [0xb8,0xc8]:v(actor+off,'<Q',rng.getrandbits(64))
    health=[fb(-1),fb(0),fb(0.001),fb(1.23456),fb(99),fb(100),fb(100.1),fb(1e9),fb(-1e9),0x7fc12345,0x7f800000,0xff800000]
    for off in [0xc0,0xd0,0xd4]:v(actor+off,'<I',rng.choice(health))
    v(actor+0x128,'<B',n%256);v(actor+0x134,'<B',n%256 if n%7==0 else (n+1)%256);v(actor+0x140,'<q',rng.choice([-1,0,1,9900,9999,10000,10001]))
    for off in [0x68,0x160,0x188,0x270]:v(actor+off,'<Q',rng.choice([0,1,0x10000,0x4000000,0xffff800000000000]))
    v(actor+0x190,'<I',rng.choice([0,1,99,100,101,0xffffffff]));v(actor+0x194,'<b',rng.choice([-1,0,1,99,100,127]));v(actor+0x198,'<I',rng.choice([0,1,0xf6a4e94c,rng.getrandbits(32)]));v(actor+0x19c,'<B',n%19)
    for off in [0x1bc,0x1cc,0x1dc,0x1ec]:v(actor+off,'<fff',1,2,3)
    v(actor+0x1c8,'<f',1);v(actor+0x1bc+4*(n%4),'<I',rng.choice([fb(1),fb(1e9),0x7fc12345]))
    v(actor+0x122,'<B',rng.randrange(256));v(actor+0xf4,'<i',rng.choice([-1,0,1,20]));v(actor+0xf8,'<I',rng.getrandbits(32));v(actor+0xb0,'<Q',keys[n%144]);v(actor+0xec,'<Q',rng.getrandbits(64));v(actor+0x120,'<BB',n%256,(n+17)%256)
    ids=[0,1,16772,2000001];v(actor+0x12c,'<I',ids[n//16%4]);v(actor+0x114,'<I',ids[n//64%4])
    if directed:
        for off in [0x1b,0x1d,0x21,0x8d,0x8e,0x98,0xa9,0xaa]:v(actor+off,'<B',0)
        for off in [0x8c,0x148,0xc4,0x9b,0xab]:v(actor+off,'<B',1)
        v(actor+0x9a,'<B',0);v(actor+0xb0,'<Q',keys[0]);v(actor+0x40,'<Q',keys[1]);v(actor+0xd4,'<f',42.25)
    root=R;base=R+0x2000;w(0x2a6480,'<Q',root);w(0x2a6f00,'<Q',P+0x40000);w(0x2a6f08,'<Q',P+0x41000);w(0x28f038,'<Q',0x12345);w(0x28f054,'<I',789)
    for i in range(120):v(P+0x110000+i*8,'<Q',base)
    for i in range(16772):v(P+0x110000+0x2000+i*8,'<Q',R+0x30000)
    text=[b'WeaponName\0',b'BoneName\0',b'\0',b'Invalid\x80Name\0',b'x'*90][n//16%5];fill(data,P+0x110000+0x30010,text)
    if n%3:
        for i in range(120):v(P+0x40000+i*8,'<Q',base)
    if n%5==0:
        h=((base>>12)^(base>>21))&1023;v(P+0x41000+h*16,'<QQ',base,P+0x50000)
        for i in [0,1]:v(P+0x50000+i*8,'<Q',R+0x30000)
    fail=0 if n%4==3 else n%5;api=1 if directed else [0,1,0xffffffff][n%3]
    v(P+0x1f0000,'<QQIIII',0 if n%8==0 else rng.getrandbits(64),rng.getrandbits(64),0,api,fail,0);v(P+0x1f0040,'<I',0x12345678)
    return data
for op in ([a.op] if a.op is not None else range(2)):
    for n in range(a.count):test(op,new(op,n),f'{names[op]}-{n}')
finish()
