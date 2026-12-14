"""EB2-only composed oracle: original 56570 region/table, original 33C58 on CPU."""
from pathlib import Path
import argparse,ctypes as C,datetime,hashlib,json,math,random,socket,struct,sys,time
if socket.gethostname().upper()!='PC-20260922EB2':raise SystemExit('Verified EB2 only')
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for name in ['image','probe','reference','output']:p.add_argument('--'+name,type=Path,required=True)
p.add_argument('--count',type=int,default=2048)
a=p.parse_args();a.output.mkdir(exist_ok=False);raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
B,P,S,T=0x140000000,0x7e000000000,0x7f000000000,0x7d000000000
lib=C.CDLL(str(a.probe));schema=lib.selected_projection_schema;probe=lib.selected_projection_probe
schema.argtypes=[C.c_void_p];schema.restype=C.c_uint32;probe.argtypes=[C.c_void_p];probe.restype=None
triples=(C.c_uint64*256)();number=schema(triples);fields=[tuple(triples[i*3:i*3+3]) for i in range(number)];packet_size=max(n+off for _,n,off in fields)
globals_=[f for f in fields if B<=f[0]<B+len(raw)]
def offset(address):
    for start,size,off in fields:
        if start<=address<start+size:return off+address-start
    raise KeyError(hex(address))
def write(packet,address,fmt,*values):struct.pack_into(fmt,packet,offset(address),*values)
def fill(packet,address,blob):off=offset(address);packet[off:off+len(blob)]=blob
k=C.WinDLL('kernel32',use_last_error=True)
k.VirtualAlloc.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32,C.c_uint32];k.VirtualAlloc.restype=C.c_void_p
k.VirtualProtect.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32,C.POINTER(C.c_uint32)];k.VirtualProtect.restype=C.c_int
k.VirtualFree.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32];k.VirtualFree.restype=C.c_int
image=k.VirtualAlloc(None,len(raw),0x3000,4)
if not image:raise C.WinError(C.get_last_error())
C.memmove(image,raw,len(raw));old=C.c_uint32()
if not k.VirtualProtect(image,len(raw),2,C.byref(old)):raise C.WinError(C.get_last_error())
for begin,length,permission in [(0x2000,0x3000,0x20),(0x7000,0x2000,0x20),(0x33000,0x2000,0x20),(0xf4000,0x6000,0x20),(0x287000,0x1000,4),(0x2a6000,0x2000,4),(0x2e8000,0x1000,4)]:
    if not k.VirtualProtect(image+begin,length,permission,C.byref(old)):raise C.WinError(C.get_last_error())
native=C.CDLL(str(a.reference)).native_actor_projection_reference
native.argtypes=[C.c_void_p,C.c_uint32,C.c_void_p,C.c_void_p,C.c_uint32];native.restype=None
actor_buffer=C.create_string_buffer(0x8a8);extra=C.create_string_buffer(32)
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
for address,size in [(B,(len(raw)+4095)&~4095),(P,0x30000),(S,0x100000),(T,4096)]:u.mem_map(address,size)
u.mem_write(B,raw)
def reg(name,value=None):
    rid=getattr(X,'UC_X86_REG_'+name.upper())
    if value is None:return u.reg_read(rid)
    u.reg_write(rid,value&((1<<128)-1))
def get(address,fmt):return struct.unpack(fmt,u.mem_read(address,struct.calcsize(fmt)))[0]
def put(address,fmt,*values):u.mem_write(address,struct.pack(fmt,*values))
def ret():sp=reg('rsp');reg('rip',get(sp,'<Q'));reg('rsp',sp+8)
state={};visited=set()
def hook(emu,pc,size,user):
    if pc==B+0x5660f:state['returned']=True;emu.emu_stop();return
    if pc==B+0x33c58:
        address=reg('rdx');state['visits'].append((address-P)//0x8a8)
        for start,length,_ in globals_:C.memmove(image+start-B,bytes(u.mem_read(start,length)),length)
        C.memmove(actor_buffer,bytes(u.mem_read(address,0x8a8)),0x8a8)
        native(image,0,actor_buffer,extra,0x1f80)
        u.mem_write(address,actor_buffer.raw)
        for start,length,_ in globals_:u.mem_write(start,C.string_at(image+start-B,length))
        ret();return
    if any(B+lo<=pc<B+hi for lo,hi in [(0x56570,0x5660f),(0x72c84,0x72cea),(0x32dd0,0x32de0)]):visited.add(pc-B);return
    state['unknown']=hex(pc);emu.emu_stop()
def fault(emu,access,address,size,value,user):state['fault']={'pc':hex(reg('rip')),'address':hex(address),'access':access,'size':size};return False
u.hook_add(U.UC_HOOK_BLOCK,hook);u.hook_add(U.UC_HOOK_MEM_INVALID,fault)
def fb(value):return struct.unpack('<I',struct.pack('<f',value))[0]
edges=[0,0x80000000,1,0x80000001,0x007fffff,0x807fffff,0x00800000,0x80800000,0x7f7fffff,0xff7fffff,0x7f800000,0xff800000,0x7fc00000,0xffc00000,0x7f812345,0xff812345,0x7fc12345,0xffc54321]
def make(n):
    rng=random.Random(0x56570+n);packet=bytearray(rng.randbytes(packet_size))
    def w(r,fmt,*v):write(packet,B+r,fmt,*v)
    def v(address,fmt,*values):write(packet,address,fmt,*values)
    w(0x2a6fd8,'<Q',P);w(0x2a6fe0,'<Q',P+(n%80)*0x8a8);w(0x28774c,'<I',edges[n%len(edges)] if n%2 else 0x80000000 if n%4 else 0)
    w(0x2a64b0,'<II',rng.choice([0,1,0x7fffffff,0x80000000,0xffffffff,rng.getrandbits(32)]),rng.getrandbits(32))
    w(0x28769c,'<B',n%3==0);w(0x2876e0,'<3f',0,0,0);w(0x2876f0,'<3f',*[rng.uniform(-10000,10000) for _ in range(3)])
    w(0x2876ec,'<f',960);w(0x2876fc,'<f',540);w(0x2e8e70,'<f',960);w(0x2e8e74,'<f',540)
    w(0x287700,'<16f',1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1)
    for axis in range(3):w(0x287740+axis*16,'<3f',*[float(axis==i) for i in range(3)])
    chain=list(range(64,80));rng.shuffle(chain)
    for i in range(80):
        actor=P+i*0x8a8;active=(n+i)%5!=0
        if n%29==0:active=False
        v(actor,'<B',active);v(actor+0x8a0,'<Q',P+chain[i]*0x8a8 if i<16 else 0)
        q=[rng.uniform(-1,1) for _ in range(4)];length=math.sqrt(sum(x*x for x in q));q=[x/length for x in q]
        v(actor+0x1bc,'<12f',*q,*[rng.uniform(-100,100) for _ in range(3)],0,*[rng.uniform(-2,2) for _ in range(3)],0)
        v(actor+0x89,'<B',(n+i)%17!=0);v(actor+0x8e,'<B',(n+i)%11==0);v(actor+0x8d,'<B',(n+i)%7==0);v(actor+0x1e,'<B',(n+i)%5==0)
        v(actor+0x18,'<B',[1,10,11,12,13,14,21,255][(n+i)%8]);v(actor+0x20,'<B',(n+i)//8%5)
        for at in [0x278,0x284,0x290,0x368]:v(actor+at,'<3f',*[rng.uniform(-20,20) for _ in range(3)])
        v(actor+0x1a8,'<I',edges[(n+i)%len(edges)] if n%5 else rng.getrandbits(32))
    if n%4==0:
        for r in [0x2876e0,0x287740,0x287750,0x287760]:w(r,'<3f',*[rng.uniform(-10,10) for _ in range(3)])
        w(0x287700,'<16f',*[rng.uniform(-2,2) for _ in range(16)])
    if n%5==0:v(P+(n%80)*0x8a8+0x368,'<I',edges[n//5%len(edges)])
    return packet
start=time.monotonic();rows=[];failures=[];total_visits=0
for index in range(a.count):
    packet=make(index);state.clear();state.update(returned=False,visits=[])
    for address,size,off in fields:u.mem_write(address,bytes(packet[off:off+size]))
    for name in ['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:reg(name,0)
    for i in range(16):reg('xmm'+str(i),0)
    reg('rsp',S+0x80008);reg('rbp',S+0x70000);reg('r12',1);reg('eflags',0x202);reg('mxcsr',0x1f80);put(reg('rsp'),'<Q',T)
    error=None
    try:u.emu_start(B+0x56570,B+0x5660f,count=100000)
    except U.UcError as exc:error=str(exc)
    state['returned']=reg('rip')==B+0x5660f
    expected=bytearray(packet)
    for address,size,off in fields:expected[off:off+size]=u.mem_read(address,size)
    actual=C.create_string_buffer(bytes(packet));probe(actual);observed=actual.raw[:packet_size]
    match=state['returned'] and not error and expected==observed;rows.append({'id':index,'visits':state['visits'],'match':bool(match)});total_visits+=len(state['visits'])
    if not match:
        differences=[]
        for address,size,off in fields:
            left,right=expected[off:off+size],observed[off:off+size]
            if left!=right:
                at=[i for i,(x,y) in enumerate(zip(left,right)) if x!=y]
                differences.append({'address':hex(address),'bytes':len(at),'first':[{'offset':hex(i),'original':left[i:i+16].hex(),'recovered':right[i:i+16].hex()} for i in at[:10]]})
        failures.append({'id':index,'state':dict(state),'error':error,'fields':differences});(a.output/'failed-input.bin').write_bytes(packet);break
    if len(rows)%256==0:print(json.dumps({'completed':len(rows),'mismatches':len(failures),'actor_visits':total_visits}),flush=True)
k.VirtualFree(image,0,0x8000)
result={'status':'PASS' if not failures and len(rows)==a.count else 'FAIL','cases':len(rows),'planned':a.count,'mismatches':len(failures),'native_actor_calls':total_visits,
        'oracle':'Unicorn original region/traversal composed with actual EB2 CPU original 33C58/all math callees','vm':socket.gethostname(),'seconds':time.monotonic()-start,'image_sha256':digest,
        'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'reference_sha256':hashlib.sha256(a.reference.read_bytes()).hexdigest(),
        'source_identity':{name:hashlib.sha256((Path(__file__).parent/name).read_bytes()).hexdigest() for name in ['selected_projection.hpp','selected_projection.cpp','selected_projection_probe.cpp','verify_selected_projection.py']},
        'whole_54a28':False,'real_game_or_dma':False,'mxcsr_flags_compared':False,'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'visited_blocks':sorted(map(hex,visited))}
for name,value in [('verification-selected-projection.json',result),('runs.json',rows),('failures.json',failures),('schema.json',fields)]:
    (a.output/name).write_text(json.dumps(value,indent=2)+'\n',encoding='utf-8')
print(json.dumps(result),flush=True);raise SystemExit(0 if result['status']=='PASS' else 1)
