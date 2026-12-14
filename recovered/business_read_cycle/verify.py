"""EB2-only original actor visitor versus recovered C++ differential.

Scatter calls record the exact deferred requests; they do not emulate a game,
hardware or successful data transfer. Original identity lookups execute intact.
"""
from pathlib import Path
import argparse,ctypes as C,datetime,hashlib,json,random,socket,struct,sys,time
if socket.gethostname().upper()!='PC-20260922EB2':raise SystemExit('Verified EB2 only')
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for n in ['image','probe','output']:p.add_argument('--'+n,type=Path,required=True)
p.add_argument('--count',type=int,default=512);p.add_argument('--op',type=int,choices=range(7))
a=p.parse_args();a.output.mkdir(exist_ok=False);raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
B,P,S,T=0x140000000,0x7e000000000,0x7f000000000,0x7d000000000;M=(1<<64)-1
lib=C.CDLL(str(a.probe));schema=lib.business_read_cycle_schema;probe=lib.business_read_cycle_probe
schema.argtypes=[C.c_void_p];schema.restype=C.c_uint32;probe.argtypes=[C.c_uint32,C.c_void_p,C.c_void_p];probe.restype=C.c_uint32
triples=(C.c_uint64*512)();number=schema(triples);fields=[tuple(triples[3*i:3*i+3]) for i in range(number)];packet_size=max(size+off for address,size,off in fields)
def offset(address):
    for start,size,off in fields:
        if start<=address<start+size:return off+address-start
    raise KeyError(hex(address))
def write(packet,address,fmt,*values):struct.pack_into(fmt,packet,offset(address),*values)
def fill(packet,address,data):off=offset(address);packet[off:off+len(data)]=data
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
for address,size in [(B,(len(raw)+4095)&~4095),(P,0x70000),(S,0x100000),(T,4096)]:u.mem_map(address,size)
u.mem_write(B,raw)
def reg(name):return u.reg_read(getattr(X,'UC_X86_REG_'+name.upper()))
def setreg(name,value):u.reg_write(getattr(X,'UC_X86_REG_'+name.upper()),value&M)
def put(address,fmt,*values):u.mem_write(address,struct.pack(fmt,*values))
def get(address,fmt):return struct.unpack(fmt,u.mem_read(address,struct.calcsize(fmt)))[0]
def ret(value=0):sp=reg('rsp');setreg('rip',get(sp,'<Q'));setreg('rsp',sp+8);setreg('rax',value)
rvas=[0x36ab0,0x3d070,0x53f54,0x54ce1,0x55130,0x554b9,0x55695];names=['actor-prepare-first','actor-consume-second','resolve-identity','object-prepare-first','object-consume-first','object-prepare-second','object-consume-second']
ranges=[(0x36ab0,0x375a4),(0x3d070,0x3de4f),(0x53f54,0x53f90),(0x6a540,0x6a580),(0x6a6a8,0x6a6f6)]
ranges.extend([(0x54ce1,0x54ff0),(0x55130,0x55496),(0x554b9,0x5564d),(0x55695,0x55929),(0x339f0,0x33be4)])
state={};events=[];rows=[];failures=[];visited=set();event_count=0;start=time.monotonic()
def hook(emu,pc,size,user):
    if pc==T or pc==state.get('end'):state['returned']=True;emu.emu_stop();return
    if pc==B+0x5f2000:setreg('rdx',reg('rcx'));setreg('rip',P+0x20000);return
    if P+0x20000<=pc<P+0x20080:return
    if pc==B+0xe7968:
        assert reg('rcx')==B+0x287688;handle=get(reg('rcx'),'<Q')
        if handle:events.extend([0,handle,reg('rdx'),reg('r8d'),reg('r9'),get(reg('rsp')+40,'<Q'),get(B+0x287698,'<I'),0])
        ret(get(P+0x60010,'<i') if handle else 0);return
    if pc==B+0xe79a8:
        assert reg('rcx')==B+0x287688;handle=get(reg('rcx'),'<Q')
        if handle:events.extend([1,handle,reg('rdx'),reg('r9d'),reg('r8'),0,get(B+0x287698,'<I'),0])
        ret(get(P+0x60010,'<i') if handle else 0);return
    if any(B+lo<=pc<B+hi for lo,hi in ranges):visited.add(pc-B);return
    state['unknown']=hex(pc);emu.emu_stop()
def fault(emu,access,address,size,value,user):state['fault']={'pc':hex(reg('rip')),'address':hex(address),'access':access,'size':size};return False
u.hook_add(U.UC_HOOK_BLOCK,hook);u.hook_add(U.UC_HOOK_MEM_INVALID,fault)
def finish():
    result={'status':'FAIL' if failures else 'PASS','cases':len(rows),'mismatches':len(failures),'events':event_count,'execution_vm':socket.gethostname(),'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'seconds':time.monotonic()-start,'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'source_identity':{p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in Path(__file__).parent.iterdir() if p.is_file()},'functions':dict(zip(names,map(hex,rvas))),'visited_blocks':sorted(map(hex,visited)),'boundaries':['deferred scatter request callback, exact address/length/destination/order','supplied scatter error status and zero handle'],'actual_identity_helpers':True,'whole_54a28':False,'real_game_or_dma':False}
    for name,data in [('verification-business-read-cycle.json',result),('runs.json',rows),('failures.json',failures),('schema.json',fields)]:
        (a.output/name).write_text(json.dumps(data,indent=2)+'\n',encoding='utf-8')
    print(json.dumps(result),flush=True)
def test(op,packet,label):
    global event_count
    state.clear();state['returned']=False;events.clear()
    for address,size,off in fields:u.mem_write(address,bytes(packet[off:off+size]))
    for name in ['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:setreg(name,0)
    for i in range(16):u.reg_write(getattr(X,'UC_X86_REG_XMM'+str(i)),0)
    setreg('rsp',S+0x80008);setreg('eflags',0x202);setreg('mxcsr',0x1f80);put(reg('rsp'),'<Q',T)
    if op==2:setreg('rcx',get(P+0x60000,'<Q'));setreg('rdx',get(P+0x60008,'<I'))
    elif op<3:setreg('rdx',P+0x30000+get(P+0x6000c,'<I')*0x8a8)
    else:
        state['end']=B+[0x54ff0,0x55496,0x5564d,0x55929][op-3]
        for name,value in [('rbx',B+0x2a4d20),('rbp',S+0x70000),('r12',1),('r13',0xffff800000000007),('r14',0x7fffffff0000),('rsi',999),('rdi',B+0x2a4f70 if op==6 else 100)]:setreg(name,value)
        for index,bits in [(6,0x4e6e6b28),(7,fb(-0.1)),(8,fb(1)),(9,fb(0.7)),(11,fb(0.1)),(12,0x7fffffff),(13,fb(20)),(14,fb(2))]:u.reg_write(getattr(X,'UC_X86_REG_XMM'+str(index)),sum(bits<<(32*i) for i in range(4)))
    error=None
    try:
        u.emu_start(B+rvas[op],state.get('end',0),count=100000)
        if state.get('end')==reg('rip'):state['returned']=True
    except (U.UcError,ValueError,AssertionError) as exc:error=str(exc)
    if op==2:put(P+0x60040,'<Q',reg('rax'))
    expected=bytearray(packet)
    for address,size,off in fields:expected[off:off+size]=u.mem_read(address,size)
    actual=C.create_string_buffer(bytes(packet));ev=(C.c_uint64*32768)();n=probe(op,actual,ev);actual=actual.raw[:packet_size];actual_events=list(ev[:n]);event_count+=len(events)//8
    match=state['returned'] and not error and expected==actual and events==actual_events;rows.append({'id':label,'match':bool(match),'events':len(events)//8})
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
    data=bytearray(packet_size);rng=random.Random(0x54a28+n+op*100000)
    def w(r,fmt,*v):write(data,B+r,fmt,*v)
    def v(address,fmt,*values):write(data,address,fmt,*values)
    generation=[0,1,2,10,0xffffffff][n//3%5];actor=P+0x30000
    w(0x2a5d80,'<Q',P);w(0x2a5d78,'<Q',P+0x10000);w(0x2a5d08,'<I',generation)
    for i in range(144):
        node=P+i*0x1a0;v(node,'<QI',keys[i],(generation-[0,1,2][(n+i)%3])&0xffffffff);v(node+12,'<B',(n+i)%4!=0);v(node+0x124,'<I',0x1000+i)
        v(node+0x198,'<Q',P+(128+i)*0x1a0 if i<16 else 0)
        small=P+0x10000+i*24;v(small,'<IIQQ',i if i else 128,0x55555555,P+(i%144)*0x1a0 if (n+i)%5 else 0,P+0x10000+(128+i)*24 if i<16 else 0)
    w(0x2a5f30+0x124,'<I',0x12345678)
    w(0x2876b0,'<q',10000);w(0x2a64b0,'<I',[0,1,0xffffffff,10000][n%4]);w(0x2a64b4,'<I',[0,30000,0x80000000,5][n%4]);w(0x287687,'<B',n%2)
    w(0x2a6fe0,'<Q',actor if n%7==0 else 0);w(0x2a5d0f,'<B',n%3==0);w(0x2a6d98,'<Q',0x4000000 if n%11==0 else 0);w(0x2a6ff0,'<Q',actor if n%5==0 else 0)
    w(0x2a5cc4,'<I',0x1000+n%144 if n%3 else 0x12345678);w(0x2a7980,'<I',0x1234);w(0x28769c,'<B',n%17==0);w(0x296909,'<B',n%2);w(0x29f85c,'<i',[-1,0,1,15,25,30,50,1000][n//2%8])
    w(0x2a52f0,'<Q',0x6000000);w(0x2a52f8,'<i',[0,1,16,64][n%4]);w(0x287685,'<B',n%3==0);w(0x287686,'<B',n%3==1);w(0x28f040,'<I',0x68312e30 if n%5==0 else 1)
    fill(data,B+0x20ad60,bytes(range(12)));fill(data,B+0x20ad70,bytes(range(12,24)));w(0x287688,'<QII',0 if n%13==0 else 0x1234,n%2,0);w(0x287698,'<I',n%3)
    fill(data,actor,b'\xa5'*0x8a8);v(actor,'<B',1);v(actor+8,'<Q',0x4000000);v(actor+0x28,'<I',n%129);v(actor+0x40,'<Q',keys[n%144] if n%3 else 0)
    for off in [0x50,0x68,0x70,0x178,0x180,0x270]:v(actor+off,'<Q',0 if n%4==0 else 0x5000000+off*0x100)
    for off in [0x1b,0x1d,0x1e,0x1f,0x21,0x3c,0x89,0x8b,0x8c,0x8d,0x8e,0x98,0x99,0x9b,0xa8,0xaa,0xab,0x148,0x19d,0x19e,0x19f,0x1ac,0x1b8,0x254,0x255]:v(actor+off,'<B',rng.randrange(2))
    v(actor+0x98,'<B',n%13==0);v(actor+0x9b,'<B',n%7==0);v(actor+0x18,'<B',10 if n%4==0 else 1);v(actor+0x19c,'<B',10 if n%5==0 else 2);v(actor+0x58,'<I',0x1234 if n%3 else 0x1235)
    edges=[-1,0,1,14,15,24,25,29,30,49,50,199,200,201,249,250,999,1000,1001,1499,1500,1501,1999,2000,2001,2999,3000,3001,3999,4000,4001,5999,6000,6001]
    for off in [0x90,0xa0,0x150,0x158,0x170,0x1a0]:v(actor+off,'<q',10000-rng.choice(edges))
    v(actor+0xac,'<i',[0,1,15,16,64,-1][n%6]);v(actor+0x1b0,'<II',n%3,5);v(actor+0x1cc,'<fff',125.5,-50.0,3.0);v(actor+0x8a0,'<Q',0)
    vectors=[0.0,0.5,1.0,100.0,949.9,950.0,950.1,9500.0,9500.1,-1000.0]
    for off in range(0x278,0x368,12):v(actor+off,'<fff',rng.choice(vectors),rng.choice(vectors[:4]),rng.choice(vectors[:4]))
    if n%11==1:v(actor+0x278,'<I',0x7fc12345)
    if n%11==2:v(actor+0x278,'<I',0x7f800000)
    v(P+0x60000,'<QIIiI',keys[n%144] if n%5 else 0,n%129,0,[0,1,-1][n%3],0);v(P+0x60040,'<Q',0x1234)
    if op>=3:
        w(0x2a6fe0,'<Q',actor);w(0x2a4d20,'<Q',0x4500000);w(0x2a4d29,'<B',n%9!=0);w(0x2a4e90,'<B',n%7!=0);w(0x2a4e91,'<B',n%6);w(0x2a6544,'<B',n%11!=0);w(0x2a6550,'<Q',0x4600000);w(0x2a66c0,'<B',n%5!=0)
        w(0x2a6559,'<B',n%4!=0);w(0x2a655c,'<B',10 if n%3==0 else 1);w(0x2a6134,'<B',n%2);w(0x2876f0,'<fff',1,2,3)
        for rva in [0x2a4d30,0x2a4d38,0x2a4d70,0x2a4da4,0x2a4e98,0x2a4ea0,0x2a4ea8,0x2a4eb0,0x2a4eb8,0x2a4ec0,0x2a4ec8,0x2a4f34,0x2a4f40,0x2a4f48,0x2a4f58,0x2a4f60,0x2a52d4,0x2a6560,0x2a6568,0x2a65a0]:w(rva,'<Q',rng.choice([0,1,0x6000000+(rva&0xff)*8,0xffff800000000000,0x10000]))
        w(0x2a4d78,'<I',[0,1,4,5,0xffffffff][n%5]);w(0x2a4dc8,'<B',n%2);w(0x2a4de6,'<B',n%3!=0)
        w(0x2a4f3c,'<i',[0,1,100,1000,1001,-1][n%6]);w(0x2a4f50,'<i',n%30);w(0x2a4f68,'<i',n%20);w(0x2a5294,'<I',n%100);w(0x2a52d0,'<i',[-1,0,1,10][n%4]);w(0x2a52dc,'<i',n%21)
        for i in range(100):w(0x2a4f70+i*8,'<Q',rng.choice([0,1,0x10000+8*i,0xffff800000000000]))
        for i in range(20):w(0x2a4dec+i*8,'<ff',float(i),float(25-i))
        w(0x2a66d0,'<B',n%7);w(0x2a66ec,'<I',[0,1000,1001,0xffffffff][n%4]);w(0x2a65a8,'<i',10);w(0x2a675c,'<i',[-1,0,9,10][n%4])
        for rva in [0x2a66dc,0x2a66e4]:w(rva,'<I',rng.choice([fb(-0.11),fb(-0.1),fb(0.7),fb(1.1),fb(1.11),0x7fc12345]))
        w(0x2a66f0,'<fff',rng.choice([0.0,19.99,20.0]),1,2);w(0x2a670c,'<fff',10,20,30);w(0x2a671c,'<fff',1,1,rng.choice([1,1.099,1.101]));w(0x2a66c8,'<f',rng.choice([2,22,22.01]));w(0x2a6760,'<B',n%5)
        code=b'\x48\x8d\x05'+b'\0'*4+b'\x48\x8b\xca\x48\xb8'+struct.pack('<Q',0x12345678)+b'\x48\x31\xc1\x48\x8b\xc1\xc3';fill(data,P+0x20000,code);v(P+0x60014,'<I',len(code));w(0x2a6940,'<Q',n%2);w(0x2a4d38,'<Q',0x4500000^0x12345678)
    return data
for op in ([a.op] if a.op is not None else range(7)):
    for n in range(a.count):test(op,new(op,n),f'{names[op]}-{n}')
finish()
