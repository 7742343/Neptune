"""EB2-only byte comparison: real CPU original 3ED4, original inline display code."""
from pathlib import Path
import argparse,ctypes as C,datetime,hashlib,json,random,socket,struct,sys,time
if socket.gethostname().upper()!='PC-20260922EB2':raise SystemExit('Verified EB2 only')
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for name in ['image','probe','reference','output']:p.add_argument('--'+name,type=Path,required=True)
p.add_argument('--count',type=int,default=4096)
a=p.parse_args();a.output.mkdir(exist_ok=False);raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
B,P,S,T=0x140000000,0x7e000000000,0x7f000000000,0x7d000000000
lib=C.CDLL(str(a.probe));schema=lib.motion_display_schema;probe=lib.motion_display_probe;motion=lib.motion_probe
schema.argtypes=[C.c_void_p];schema.restype=C.c_uint32;probe.argtypes=[C.c_void_p,C.c_uint32];probe.restype=C.c_uint32
motion.argtypes=[C.c_void_p,C.c_uint64,C.c_int64,C.c_void_p,C.c_uint32];motion.restype=C.c_uint32
native=C.CDLL(str(a.reference)).native_motion_reference
native.argtypes=[C.c_void_p,C.c_void_p,C.c_uint64,C.c_int64,C.c_void_p,C.c_uint32];native.restype=C.c_uint32
triples=(C.c_uint64*256)();number=schema(triples);fields=[tuple(triples[i*3:i*3+3]) for i in range(number)];packet_size=max(n+off for _,n,off in fields)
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
for begin,length,permission in [(0x3000,0x2000,0x20),(0x109000,0x2000,0x20)]:
    if not k.VirtualProtect(image+begin,length,permission,C.byref(old)):raise C.WinError(C.get_last_error())
def fb(value):return struct.unpack('<I',struct.pack('<f',value))[0]
def signed(value):return (value+(1<<63))%(1<<64)-(1<<63)
edges=[0,0x80000000,1,0x80000001,0x007fffff,0x807fffff,0x00800000,0x80800000,0x7f7fffff,0xff7fffff,0x7f800000,0xff800000,0x7fc00000,0xffc00000,0x7f812345,0xff812345,0x7fc12345,0xffc54321]
rounding=[0x1f80,0x3f80,0x5f80,0x7f80,0x9fc0,0xbfc0,0xdfc0,0xffc0]
start=time.monotonic();failures=[];rows=[];motion_count=0
for sequence in range(96):
    rng=random.Random(0x3ed4+sequence);initial=bytearray(rng.randbytes(0x3238));struct.pack_into('<Qqq',initial,0,0,0,0)
    original=C.create_string_buffer(bytes(initial));recovered=C.create_string_buffer(bytes(initial));identity=100+sequence;timestamp=(-10000 if sequence&1 else 10000)
    for step in range(256):
        timestamp+=rng.choice([0,1,19,20,21,63,143,144,145,173])
        if step%31==0:identity=0
        elif step%31==1:identity=sequence*256+step
        point=struct.pack('<3I',*[edges[(sequence+step+i)%len(edges)] if step%5==0 else fb(rng.uniform(-10000,10000)) for i in range(3)])
        xyz=C.create_string_buffer(point);mxcsr=rounding[sequence%len(rounding)]
        expected_flags=native(image,original,identity,timestamp,xyz,mxcsr);actual_flags=motion(recovered,identity,timestamp,xyz,mxcsr);motion_count+=1
        if original.raw!=recovered.raw or expected_flags!=actual_flags:
            differences=[i for i,(x,y) in enumerate(zip(original.raw,recovered.raw)) if x!=y]
            failures.append({'mode':'motion_sequence','sequence':sequence,'step':step,'identity':identity,'timestamp':timestamp,'mxcsr':hex(mxcsr),'expected_flags':hex(expected_flags),'actual_flags':hex(actual_flags),'different_bytes':len(differences),'first':[(hex(i),original.raw[i:i+16].hex(),recovered.raw[i:i+16].hex()) for i in differences[:12]]});break
    if failures:break
print(json.dumps({'motion_sequences':sequence+1,'motion_calls':motion_count,'mismatches':len(failures)}),flush=True)
# Signed wrap, sparse ring records, unchanged timestamps, missing history and
# out-of-order timestamps. Histories are byte-random except the required bounds.
for n in range(768 if not failures else 0):
    rng=random.Random(0x3ed40000+n);data=bytearray(rng.randbytes(0x3238));first=rng.choice([-(1<<63),-1000,0,1000,(1<<63)-4096]);elapsed=rng.choice([-20,0,1,19,20,144,145,146,511,512,1024,2048]);timestamp=signed(first+elapsed)
    identity=n+1;struct.pack_into('<Qqq',data,0,identity,first,timestamp if n%11==0 else signed(timestamp-1));data[0x34:0x234]=bytes(512)
    # The original DEC loop cannot terminate if it misses at INT64_MIN and
    # wraps to INT64_MAX. Give that input a real matching first sample.
    if first==-(1<<63) and elapsed>144:
        data[0x34+(first&511)]=1;struct.pack_into('<q3f',data,0x238+(first&511)*24,first,1.0,2.0,3.0)
    if n%3 and elapsed>144 and first<=timestamp-144:
        sample=timestamp-144-rng.randrange(min(elapsed-144,600)+1);idx=sample&511;data[0x34+idx]=[1,127,255][n%3]
        struct.pack_into('<q3I',data,0x238+idx*24,sample if n%5 else signed(sample+512),*[fb(rng.uniform(-1000,1000)) for _ in range(3)])
    xyz=C.create_string_buffer(struct.pack('<3I',*[edges[(n+i)%len(edges)] if n%4==0 else fb(rng.uniform(-1000,1000)) for i in range(3)]));original=C.create_string_buffer(bytes(data));recovered=C.create_string_buffer(bytes(data));mxcsr=rounding[n%len(rounding)]
    expected_flags=native(image,original,identity,timestamp,xyz,mxcsr);actual_flags=motion(recovered,identity,timestamp,xyz,mxcsr);motion_count+=1
    if original.raw!=recovered.raw or expected_flags!=actual_flags:
        differences=[i for i,(x,y) in enumerate(zip(original.raw,recovered.raw)) if x!=y]
        failures.append({'mode':'motion_edge','id':n,'first_timestamp':first,'timestamp':timestamp,'expected_flags':hex(expected_flags),'actual_flags':hex(actual_flags),'first':[(hex(i),original.raw[i:i+16].hex(),recovered.raw[i:i+16].hex()) for i in differences[:12]]});break
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
for address,size in [(B,(len(raw)+4095)&~4095),(P,0x3000),(S,0x100000),(T,4096)]:u.mem_map(address,size)
u.mem_write(B,raw)
def reg(name,value=None):
    rid=getattr(X,'UC_X86_REG_'+name.upper())
    if value is None:return u.reg_read(rid)
    u.reg_write(rid,value&((1<<128)-1))
def get(address,fmt):return struct.unpack(fmt,u.mem_read(address,struct.calcsize(fmt)))[0]
def put(address,fmt,*values):u.mem_write(address,struct.pack(fmt,*values))
def ret():sp=reg('rsp');reg('rip',get(sp,'<Q'));reg('rsp',sp+8)
state={};visited=set();motion_buffer=C.create_string_buffer(0x3238);position_buffer=C.create_string_buffer(12);routes={0x570ef,0x578ec,0x59258}
def hook(emu,pc,size,user):
    if pc-B in routes:state['route']=pc-B;emu.emu_stop();return
    if pc==B+0x3ed4:
        address=reg('rcx');C.memmove(motion_buffer,bytes(u.mem_read(address,0x3238)),0x3238);C.memmove(position_buffer,bytes(u.mem_read(reg('r9'),12)),12)
        flags=native(image,motion_buffer,reg('rdx'),signed(reg('r8')),position_buffer,reg('mxcsr'))
        u.mem_write(address,motion_buffer.raw[:0x3238]);reg('mxcsr',flags);ret();return
    if B+0x56ae4<=pc<B+0x570ef:visited.add(pc-B);return
    state['unknown']=hex(pc);emu.emu_stop()
def fault(emu,access,address,size,value,user):state['fault']={'pc':hex(reg('rip')),'address':hex(address),'access':access,'size':size};return False
u.hook_add(U.UC_HOOK_BLOCK,hook);u.hook_add(U.UC_HOOK_MEM_INVALID,fault)
def make(n):
    rng=random.Random(0x56ae400+n);packet=bytearray(rng.randbytes(packet_size))
    def w(r,fmt,*v):write(packet,B+r,fmt,*v)
    w(0x2a6fe0,'<Q',P);w(0x28a9c0,'<Q',n+100);write(packet,P+8,'<Q',n+101)
    w(0x28774c,'<I',edges[n%len(edges)] if n%3==0 else fb(rng.uniform(-1e8,1e8)))
    for flag,bit in [(0x2a6761,0),(0x2a655a,1),(0x2a655b,2),(0x2a75a4,3),(0x2a64f8,4)]:w(flag,'<B',0 if not(n&(1<<bit)) else rng.randrange(1,256))
    for r in [0x2a6124,0x2a6126,0x2a6128,0x2a612a,0x2a612c]:w(r,'<h',rng.choice([-32768,-100,-1,0,1,100,32767,rng.randint(-32768,32767)]))
    for i,r in enumerate([0x2a626c,0x2a626e,0x2a6270,0x2a6272,0x2a6228,0x2a622a,0x2a6232,0x2a6234,0x2a623c]):w(r,'<H',(n*9+i)&0xffff)
    for i,r in enumerate([0x2876ec,0x2e8e70,0x2e8e74]):w(r,'<I',edges[(n//3+i)%len(edges)] if n%4==0 else fb(rng.uniform(-2000,2000)))
    write(packet,P+0x368,'<3I',*[edges[(n+i)%len(edges)] if n%4==0 else fb(rng.uniform(-1000,1000)) for i in range(3)])
    return packet
for index in range(a.count if not failures else 0):
    packet=make(index);state.clear();mxcsr=0x1f80
    for address,size,off in fields:u.mem_write(address,bytes(packet[off:off+size]))
    for name in ['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:reg(name,0)
    for i in range(16):reg('xmm'+str(i),0)
    reg('rsp',S+0x80008);reg('rbp',S+0x60000);reg('eflags',0x202);reg('mxcsr',mxcsr);put(reg('rsp'),'<Q',T)
    reg('xmm1',struct.unpack_from('<I',packet,offset(B+0x28774c))[0]);reg('xmm6',fb(1000));reg('xmm9',fb(100))
    error=None
    try:u.emu_start(B+0x56ae4,T,count=100000)
    except U.UcError as exc:error=str(exc)
    expected=bytearray(packet)
    for address,size,off in fields:expected[off:off+size]=u.mem_read(address,size)
    actual=C.create_string_buffer(bytes(packet));route=probe(actual,mxcsr);observed=actual.raw[:packet_size]
    match=state.get('route')==route and not error and expected==observed;rows.append({'id':index,'route':route,'match':bool(match)})
    if not match:
        differences=[]
        for address,size,off in fields:
            left,right=expected[off:off+size],observed[off:off+size]
            if left!=right:
                at=[i for i,(x,y) in enumerate(zip(left,right)) if x!=y]
                differences.append({'address':hex(address),'bytes':len(at),'first':[{'offset':hex(i),'original':left[i:i+16].hex(),'recovered':right[i:i+16].hex()} for i in at[:10]]})
        failures.append({'mode':'inline_region','id':index,'state':dict(state),'route':route,'error':error,'fields':differences});(a.output/'failed-input.bin').write_bytes(packet);break
    if len(rows)%1024==0:print(json.dumps({'display_completed':len(rows),'mismatches':len(failures)}),flush=True)
k.VirtualFree(image,0,0x8000)
result={'status':'PASS' if not failures and len(rows)==a.count else 'FAIL','motion_calls':motion_count,'motion_sequences':96,'motion_edge_cases':768,'motion_mxcsr_compared':True,'display_cases':len(rows),'display_planned':a.count,'mismatches':len(failures),
        'oracle':'actual EB2 CPU original 3ED4 with original memset; original inline 56AE4..570EF under Unicorn composed with actual CPU 3ED4','vm':socket.gethostname(),'seconds':time.monotonic()-start,'image_sha256':digest,
        'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'reference_sha256':hashlib.sha256(a.reference.read_bytes()).hexdigest(),
        'source_identity':{name:hashlib.sha256((Path(__file__).parent/name).read_bytes()).hexdigest() for name in ['motion_history.hpp','motion_history.cpp','display_parameters.hpp','display_parameters.cpp','motion_display_probe.cpp','native_motion_reference.cpp','verify_motion_display.py']},
        'whole_54a28':False,'real_game_or_dma':False,'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'visited_blocks':sorted(map(hex,visited))}
for name,value in [('verification-motion-display.json',result),('runs.json',rows),('failures.json',failures),('schema.json',fields)]:
    (a.output/name).write_text(json.dumps(value,indent=2)+'\n',encoding='utf-8')
print(json.dumps(result),flush=True);raise SystemExit(0 if result['status']=='PASS' else 1)
