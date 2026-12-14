"""EB2-only five-stage differential check, with real catalog and decoder IR.

The reference executes the original stage/helper instructions. The two
synthetic decoder bodies are declared ISA inputs, not captured game material.
VMM, allocation and notification are explicit ABI boundaries, not real I/O.
"""
from pathlib import Path
import argparse,ctypes as C,datetime,hashlib,json,random,socket,struct,sys,time
if socket.gethostname().upper()!='PC-20260922EB2':raise SystemExit('Verified EB2 only')
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for name in ['image','probe','output']:p.add_argument('--'+name,type=Path,required=True)
p.add_argument('--count',type=int,default=256)
p.add_argument('--directed',action='store_true')
p.add_argument('--op',type=int,choices=range(13))
p.add_argument('--native-reference',type=Path,help='Audited original math CPU bridge, avoids Unicorn NaN payload divergence')
a=p.parse_args();a.output.mkdir(exist_ok=False)
raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
B,P,S,T,R=0x140000000,0x7e000000000,0x7f000000000,0x7d000000000,0x50000000
D=P+0x7d000;M=(1<<64)-1
rvas=[0x4cb68,0x4cddc,0x4c158,0x4c2b0,0x4e644,0x4e9dc,0x51b24,0x522a0,0x510f8,0x512d8,0x44b74,0x54128,0x54264]
ends=[0x4cddb,0x4d253,0x4c2af,0x4c4d7,0x4e9db,0x4f051,0x5229e,0x52cb6,0x512d8,0x515b2,0x44bb8,0x54189,0x5432e]
names=['task0-prepare','task0-consume','task10-prepare','task10-consume','task7-prepare','task7-consume','task5-prepare','task5-consume','task8-prepare','task8-consume','selected-slot','selected-cache-lookup','selected-cache-insert']
allowed=list(zip(rvas,ends))+[(0x6b210,0x72bdb),(0x46f4c,0x471ca),(0x40f4,0x41fe),(0x73e84,0x73eb8),(0xe7968,0xe79a8),(0x3694,0x384b),(0xf4f90,0xf4fa5),(0xf5680,0xf5752),(0xf5760,0xf5bf0)]
messages=['Role: %d not in range [%d, %d]!','EnAHealthValueSelector: %d not in range [%d, %d]!','EnAHealthIsEncrypted: %d not in range [%d, %d]!','EnAGroggyHealthValueSelector: %d not in range [%d, %d]!','EnAGroggyHealthIsEncrypted: %d not in range [%d, %d]!','HealthFlag: %d not in range [%d, %d]!','audience: %d not in range [%d, %d]!','ObjectType : %d CharacterId zero','characterstate: %d not in range [%d, %d]!','LastTeamNum: %d not in range [%d, %d]!','Slot%d AttachedItem.Count=%d exceeds WEAPON_ATTACH_MAX(%d)','槽%d AttachedItem.Count=%d 超 WEAPON_ATTACH_MAX(%d)']
lib=C.CDLL(str(a.probe));probe=lib.unified_stage_probe;schema=lib.unified_stage_schema
probe.argtypes=[C.c_uint32,C.c_void_p,C.c_void_p];probe.restype=C.c_uint32
schema.argtypes=[C.c_void_p];schema.restype=C.c_uint32
triples=(C.c_uint64*2048)();number=schema(triples)
fields=[tuple(triples[i*3:i*3+3]) for i in range(number)]
packet_size=max(off+size for address,size,off in fields)
def offset(address):
    for begin,size,off in fields:
        if begin<=address<begin+size:return off+address-begin
    raise KeyError(hex(address))
def write(packet,address,fmt,*values):struct.pack_into(fmt,packet,offset(address),*values)
def fill(packet,address,data):off=offset(address);packet[off:off+len(data)]=data
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
for address,size in [(B,(len(raw)+4095)&~4095),(P,0x200000),(S,0x100000),(T,4096)]:u.mem_map(address,size)
u.mem_write(B,raw)
native_original=None;native_image=None;native_math_calls=0
if a.native_reference:
    k=C.WinDLL('kernel32',use_last_error=True)
    k.VirtualAlloc.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32,C.c_uint32];k.VirtualAlloc.restype=C.c_void_p
    k.VirtualProtect.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32,C.POINTER(C.c_uint32)];k.VirtualProtect.restype=C.c_int
    k.VirtualFree.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32];k.VirtualFree.restype=C.c_int
    native_image=k.VirtualAlloc(None,len(raw),0x3000,0x04)
    if not native_image:raise C.WinError(C.get_last_error())
    C.memmove(native_image,raw,len(raw));old=C.c_uint32()
    if not k.VirtualProtect(native_image,len(raw),0x02,C.byref(old)):raise C.WinError(C.get_last_error())
    for off,length in [(0x3000,0x1000),(0xf4000,0x2000)]:
        if not k.VirtualProtect(native_image+off,length,0x20,C.byref(old)):raise C.WinError(C.get_last_error())
    native_library=C.CDLL(str(a.native_reference));native_original=native_library.native_rotation_reference
    native_original.argtypes=[C.c_void_p,C.c_uint32,C.POINTER(C.c_uint32),C.POINTER(C.c_uint32),C.c_uint32];native_original.restype=None
def reg(name):return u.reg_read(getattr(X,'UC_X86_REG_'+name.upper()))
def setreg(name,value):u.reg_write(getattr(X,'UC_X86_REG_'+name.upper()),value&M)
def put(address,fmt,*values):u.mem_write(address,struct.pack(fmt,*values))
def get(address,fmt):return struct.unpack(fmt,u.mem_read(address,struct.calcsize(fmt)))[0]
def ret(value=0):
    sp=reg('rsp');setreg('rip',get(sp,'<Q'));setreg('rsp',sp+8);setreg('rax',value)
state={};events=[];rows=[];failures=[];heap=P+0x80000;calls=0;event_total=0;start=time.monotonic();visited=set()
def hook(emu,pc,size,user):
    global calls,heap,native_math_calls
    if pc==state.get('decoder_return'):
        events.extend([6,state.pop('decoder_input'),reg('rax'),get(P+0x1f0004,'<I'),get(B+0x2a6940,'<Q'),0,0,0]);state.pop('decoder_return')
    if pc==T:state['returned']=True;emu.emu_stop();return
    if pc==B+0x3694 and native_original:
        inputs=(C.c_uint32*4).from_buffer_copy(bytes(u.mem_read(reg('rcx'),16)));outputs=(C.c_uint32*4)()
        native_original(native_image,2,inputs,outputs,reg('mxcsr'));u.mem_write(reg('rdx'),bytes(outputs)[:12]);native_math_calls+=1;ret();return
    if pc==B+0x5f2000:
        state['decoder_input']=reg('rcx');state['decoder_return']=get(reg('rsp'),'<Q')
        setreg('rdx',reg('rcx'));setreg('rip',D);return
    if D<=pc<D+get(P+0x1f0004,'<I'):return
    if pc in [B+0xb46f0,B+0xb4e5c]:
        realloc=pc==B+0xb4e5c;old=reg('rcx') if realloc else 0;size=reg('rdx') if realloc else reg('rcx')
        assert size<=0x40000 and heap+size<=P+0x100000
        out=heap;heap+=(size+15)&~15;u.mem_write(out,b'\xcd'*size)
        if realloc:
            previous=get(P+(0x7e000 if old==get(B+0x2a6b18,'<Q') else 0x7e008),'<Q')
            if old:u.mem_write(out,bytes(u.mem_read(old,min(previous,size))))
            events.extend([4,old,size,out,previous,0,0,0])
        else:events.extend([2,size,out,0,0,0,0,0])
        ret(out);return
    if pc==B+0x109620:u.mem_write(reg('rcx'),bytes([reg('rdx')&255])*reg('r8'));ret(reg('rcx'));return
    if pc==B+0xa77a0:
        address=reg('rcx');text=bytearray()
        for i in range(256):
            pair=bytes(u.mem_read(address+2*i,2))
            if pair==b'\0\0':break
            text.extend(pair)
        message=text.decode('utf-16-le');index=messages.index(message);argc=1 if index==7 else 3
        events.extend([5,index,argc,reg('edx'),reg('r8d') if argc==3 else 0,reg('r9d') if argc==3 else 0,0,0]);ret();return
    if pc==T+0x100:
        calls+=1;sp=reg('rsp');vmm,pid,address,out=reg('rcx'),reg('edx'),reg('r8'),reg('r9');size=get(sp+40,'<I');flags=get(sp+56,'<Q')
        destination=out if P<=out<P+0x200000 or B<=out<B+0x2700000 else 0
        events.extend([1,vmm,pid,address,destination,size,flags,calls]);api=get(P+0x1f0024,'<I')
        if calls==get(P+0x1f0020,'<I') or not api or address<R or address-R+size>0x40000:ret(0);return
        if size:u.mem_write(out,bytes(u.mem_read(P+0x110000+address-R,size)))
        done=get(sp+48,'<Q')
        if done:put(done,'<I',size)
        ret(api);return
    if pc==T+0x200:
        events.extend([3,reg('rcx'),reg('rdx'),reg('r8d'),reg('r9'),get(reg('rsp')+40,'<Q'),get(B+0x287698,'<I'),0]);ret(get(P+0x1f0024,'<I'));return
    if any(B+lo<=pc<B+hi for lo,hi in allowed):visited.add(pc-B);return
    state['unknown']=hex(pc);emu.emu_stop()
def fault(emu,access,address,size,value,user):state['fault']={'pc':hex(reg('rip')),'address':hex(address),'access':access,'size':size};return False
u.hook_add(U.UC_HOOK_BLOCK,hook);u.hook_add(U.UC_HOOK_MEM_INVALID,fault)
put(B+0x5eac98,'<Q',T+0x100)
for address in [0x5eacc8,0x5eb1f0]:put(B+address,'<Q',T+0x200)
def finish():
    result={'status':'FAIL' if failures else 'PASS','cases':len(rows),'mismatches':len(failures),'events':event_total,'execution_vm':socket.gethostname(),'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'seconds':time.monotonic()-start,'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'source_identity':{p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in Path(__file__).parent.iterdir() if p.is_file()},'functions':dict(zip(names,map(hex,rvas))),'basic_blocks_visited':sorted(map(hex,visited)),'boundaries':['deterministic allocator/reallocator','modeled VMM read and scatter ABI','diagnostic text and arguments','explicit synthetic decoder body adapted from stage RCX to decoder RDX'],'pointer_transform_implementation':'real parse_exact/Program/evaluate','real_catalog_helpers':True,'rotation_math_reference':'original code on CPU' if native_original else 'original code in Unicorn','native_math_calls':native_math_calls,'actual_game_decoder_captured':False,'real_vmm_io':False,'whole_application':False}
    for name,data in [('verification-remaining-task-stages.json',result),('runs.json',rows),('failures.json',failures),('schema.json',fields)]:
        (a.output/name).write_text(json.dumps(data,indent=2)+'\n',encoding='utf-8')
    print(json.dumps(result),flush=True)
def test(op,packet,label):
    global heap,calls,event_total
    state.clear();state['returned']=False;events.clear();heap=P+0x80000;calls=0
    for address,size,off in fields:u.mem_write(address,bytes(packet[off:off+size]))
    u.ctl_remove_cache(D,D+4096)
    for name in ['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:setreg(name,0)
    for i in range(16):u.reg_write(getattr(X,'UC_X86_REG_XMM'+str(i)),0)
    setreg('rsp',S+0x80008);setreg('eflags',0x202);setreg('mxcsr',0x1f80);put(reg('rsp'),'<Q',T)
    if op==10:setreg('rcx',get(P+0x1f0014,'<I'));setreg('rdx',get(P+0x1f0010,'<i'))
    if op in [11,12]:setreg('rcx',get(P+0x1f0018,'<Q'));setreg('rdx',get(P+0x1f0014,'<I'))
    error=None
    try:u.emu_start(B+rvas[op],0,count=200000)
    except (U.UcError,ValueError,AssertionError) as exc:error=str(exc)
    if op in [10,11]:put(P+0x1f0008,'<Q',reg('rax') if op==10 else reg('rax')&255)
    expected=bytearray(packet)
    for address,size,off in fields:expected[off:off+size]=u.mem_read(address,size)
    actual=C.create_string_buffer(bytes(packet));ev=(C.c_uint64*32768)();count=probe(op,actual,ev);actual_events=list(ev[:count]);actual=actual.raw[:packet_size]
    event_total+=len(events)//8;match=state['returned'] and not error and expected==actual and events==actual_events
    rows.append({'id':label,'match':bool(match),'events':len(events)//8})
    if not match:
        diffs=[]
        for address,size,off in fields:
            x,y=expected[off:off+size],actual[off:off+size]
            if x!=y:
                positions=[i for i,(a,b) in enumerate(zip(x,y)) if a!=b]
                diffs.append({'address':hex(address),'differing_bytes':len(positions),'first':[{'offset':hex(i),'original':x[i:i+16].hex(),'recovered':y[i:i+16].hex()} for i in positions[:20]]})
        failures.append({'id':label,'state':dict(state),'error':error,'fields':diffs,'original_events':events[:],'recovered_events':actual_events});(a.output/'failed-input.bin').write_bytes(packet);finish();raise SystemExit(1)
    if len(rows)%64==0:print(json.dumps({'completed':len(rows),'mismatches':len(failures),'last':label}),flush=True)
    return bytearray(actual)

def rol(x,n):return ((x<<n)|(x>>(64-n)))&M
def ror(x,n):return ((x>>n)|(x<<(64-n)))&M
def decoder(variant):
    prefix=bytes.fromhex('488d05')+struct.pack('<i',0)+bytes.fromhex('488bca')
    if variant==0:
        body=bytes.fromhex('48c1c1074831c148c1c90b4881c178563412')
        encode=lambda value:ror(rol((value-0x12345678)&M,11)^(D+7),7)
    else:
        body=bytes.fromhex('48b8efcdab89674523014831c1486bc90348c1c909')
        encode=lambda value:((rol(value,9)*pow(3,-1,1<<64))&M)^0x0123456789abcdef
    return prefix+body+bytes.fromhex('488bc1c3'),encode
def decode32(value):
    x=value^0xf6a4e94c;return (((x>>15)|(x<<17))^((x&0xffff8000)<<1)^0xa7c3c78b)&0xffffffff
def encode32(value):
    target=value^decode32(0);basis={}
    for i in range(32):
        v=decode32(1<<i)^decode32(0);bits=1<<i
        while v:
            pivot=v.bit_length()-1
            if pivot not in basis:basis[pivot]=(v,bits);break
            other,which=basis[pivot];v^=other;bits^=which
    result=0
    while target:
        other,which=basis[target.bit_length()-1];target^=other;result^=which
    assert decode32(result)==value;return result
ptrs=[0,1,0xfff8,0x10000,0x10008,R+0x8000,0x7ffffffffff8,0x800000000000,M]
keys=[]
for i in range(144):
    value=0x10000+(0x100000 if i>=128 else 0)
    while (((((value>>3)*0x397f4a7c15)&M)>>32)&127)!=i%128:value+=8
    keys.append(value)
def fb(value):return struct.unpack('<I',struct.pack('<f',value))[0]
float_bits=[0,0x80000000,fb(0.1),fb(10),fb(-10),fb(-0.1),fb(100),fb(100.1),0x7fc12345,0x7f800000,fb(1e9),fb(1),fb(-1)]
def new(op,n):
    data=bytearray(packet_size)
    def w(r,fmt,*values):write(data,B+r,fmt,*values)
    def v(address,fmt,*values):write(data,address,fmt,*values)
    choose=lambda values,step=1:values[(n//step)%len(values)]
    code,encode=decoder(n%2);fill(data,D,code)
    v(P+0x1f0000,'<IIQiIQII',0,len(code),0x123456,[0,1,-1,20,0x7fffffff,-0x80000000][n%6],[0,1,6,8,17,18,19,20,255][n%9],keys[n%144],n//5%5,[0,1,0xffffffff][n//7%3])
    w(0x2a6940,'<Q',0 if n%7==0 else 0x1234);w(0x287688,'<QII',0 if n%11==0 else 0x12345,n%2,n%2);w(0x287698,'<I',choose([0,1,0xfffffffe,0xffffffff]))
    w(0x2876b0,'<q',123456789+n);w(0x2a64b0,'<ii',choose([0,17,-100,0x7fffffff,-0x80000000],3),choose([0,100,-17],5))
    w(0x28eff1,'<B',n%2);w(0x28eff4,'<i',n//2%2);w(0x28f038,'<Q',0x12345);w(0x28f054,'<I',123)
    w(0x2a6480,'<Q',R);w(0x2a6f00,'<Q',P+0x10000);w(0x2a6f08,'<Q',P+0x11000);w(0x2a7538,'<Q',P)
    for i in range(1040):v(P+i*48,'<IBBH',i,1,[0,6,1,18][(i+n)%4],[0x1101,0x2202,0x3303,0x4304,0x5305,0x6306,0x0010][(i+n)%7])
    # Complete low-key remote name-page model for cache misses; normal cases
    # intentionally cover real cache hits without replacing lookup itself.
    for i in range(120):v(P+0x110000+i*8,'<Q',R+0x2000)
    for i in range(32):v(P+0x112000+i*8,'<Q',R+0x30000)
    fill(data,P+0x140010,b'PlayerMale_A\0')
    for base,due,stride,r in [(0x20000,0x56000,0x80,0x2a6db0),(0x26000,0x57000,0x48,0x2a6f88),(0x44000,0x58000,0x160,0x2a6e70)]:
        w(r,'<Q',P+base)
        for i in range(16):v(P+due+i*8,'<Q',P+base+i*stride)
    w(0x2a6e40,'<Q',P+0x56000);w(0x2a6e4c,'<I',n%16);w(0x2a6e64,'<I',n//32%2)
    for due_r,count_r,index_r,end_r,batch_r,phase_r,active_r,due in [(0x2a6f90,0x2a6f9c,0x2a6fa0,0x2a6fa4,0x2a6fa8,0x2a6fd0,0x2a5484,0x57000),(0x2a6e78,0x2a6e84,0x2a6e88,0x2a6e8c,0x2a6e90,0x2a6eb0,0x2a5475,0x58000)]:
        count=choose([0,1,2,4,16],3);w(due_r,'<Q',P+due);w(count_r,'<i',count);w(index_r,'<I',0 if n%3 else min(count,1));w(end_r,'<i',count);w(batch_r,'<I',choose([0,1,2,16,0xffffffff],4));w(phase_r,'<I',n%3);w(active_r,'<B',n%13!=0)
    for i in range(16):
        address=P+0x20000+i*0x80;v(address,'<Q',R+0x4000+i*8)
        for off,value in [(0x10,choose([0,14,18,19],3)),(0x11,n%2),(0x13,n//3%2),(0x15,n//5%2),(0x19,n//7%2),(0x24,2),(0x25,1),(0x2c,3),(0x2d,0),(0x34,1),(0x40,1),(0x41,2)]:v(address+off,'<B',value)
        for off,value in [(0x20,99),(0x50,42),(0x5c,2)]:v(address+off,'<I',value)
        for off in [0x38,0x48,0x60,0x68]:v(address+off,'<Q',R+0x8000+off)
        # A single invalid field per case reaches progressively later checks.
        bad=n//2%13
        for j,(off,fmt,value) in enumerate([(0x48,'<Q',1),(0x40,'<B',0),(0x24,'<B',5),(0x25,'<B',2),(0x2c,'<B',5),(0x2d,'<B',2),(0x34,'<B',2),(0x5c,'<I',201),(0x20,'<I',0),(0x41,'<B',8),(0x50,'<I',100201),(0x60,'<Q',1),(0x68,'<Q',1)]):
            if bad==j and n//26%2:v(address+off,fmt,value)
        address=P+0x26000+i*0x48;v(address,'<Q',R+0x4000+i*8);v(address+0xc,'<B',n%2);v(address+0x18,'<Q',choose(ptrs,3));v(address+0x20,'<III',float_bits[(n+i)%len(float_bits)],fb(i),fb(-i));v(address+0x30,'<Q',0 if n%9==0 else encode(ptrs[(n+i)%len(ptrs)]))
        address=P+0x44000+i*0x160;v(address,'<Q',R+0x4000+i*8)
        for off,value in [(0x14,choose([35,36,37],2)),(0x16,n//3%2),(0x18,n%3!=0),(0x19,n//5%2),(0x1a,n//7%2),(0x1c,n//11%2)]:v(address+off,'<B',value)
        v(address+0x20,'<II',float_bits[n%len(float_bits)],float_bits[(n+1)%len(float_bits)])
        v(address+0x28,'<III',float_bits[(n+i)%len(float_bits)],fb(i),fb(-i));v(address+0x34,'<fff',1,2,3)
        v(address+0x48,'<ffff',0.1*(i%3),-0.2,0.3,0.9)
        v(address+0x88,'<Q',0 if n%9==0 else encode(ptrs[(n+i)%len(ptrs)]));v(address+0x90,'<Q',R+0x8000)
    # Shadow bytes use the selected node's same verified field layout.
    fill(data,B+0x2a6dc0,bytes(data[offset(P+0x20000+(n%16)*0x80):offset(P+0x20000+(n%16)*0x80)+0x70]))
    w(0x2a6da0,'<Q',0 if n%4==0 else encode(ptrs[n%len(ptrs)]));w(0x2a6da8,'<Q',encode(R+0x10000))
    w(0x2a52ec,'<BB',n%5,0x55);w(0x28f060,'<Q',R)
    for j,r in enumerate([0x2a52e0,0x2a5308,0x2a5330,0x2a5340,0x2a5348,0x2a5350]):w(r,'<Q',0 if n%9==0 else encode(ptrs[(n+j)%len(ptrs)]))
    for j,r in enumerate([0x2a5300,0x2a5318,0x2a5320,0x2a5328]):w(r,'<Q',ptrs[(n+j)%len(ptrs)])
    for r in [0x2a52f0,0x2a6490,0x2a64a0,0x2a6488,0x2a64a8,0x2a64b8,0x2a6498,0x2a5338,0x2a64c8,0x2a64d0]:w(r,'<Q',0 if n%3 else R+0x10000)
    w(0x2a52e8,'<I',choose([0,1,0x400000,0x400001,0xffffffff],3));w(0x2a52f8,'<I',31)
    w(0x2a5310,'<II',float_bits[n%len(float_bits)],float_bits[(n+3)%len(float_bits)]);w(0x2876d0,'<ff',2.5,-2.5)
    w(0x2a5358,'<I',0 if n%3 else 6);w(0x2a535c,'<I',0 if n%4==0 else encode32(n%32));w(0x2a5360,'<Q',P+48*(n%32))
    phase=n%16;generation=choose([0,1,2,10,0xfffffffe,0xffffffff],5)
    w(0x2a6948,'<Q',R+0x4000);w(0x2a5d88,'<I',generation);w(0x2a6bc4,'<I',generation);w(0x2a6bc8,'<I',phase);w(0x2a5474,'<B',0);w(0x2a545f,'<B',0x55)
    w(0x2a6950,'<Q',0 if n%5==0 else encode(ptrs[n%len(ptrs)]));w(0x2a6958,'<Q',ptrs[n%len(ptrs)]);w(0x2a6960,'<Q',ptrs[(n+1)%len(ptrs)])
    w(0x2a6968,'<Qi',ptrs[(n+2)%len(ptrs)],choose([-1,0,1,3,16,100,101],3))
    count=choose([0,1,2,4,16],2);inventory_count=choose([-1,0,1,1000,1001],5) if phase==6 else count
    w(0x2a6978,'<Qi',ptrs[(n+3)%len(ptrs)],inventory_count);w(0x2a69b8,'<i',count);w(0x2a69bc,'<i',choose([0,2,16],3));w(0x2a6b28,'<i',choose([0,2,16],7))
    w(0x2a6b18,'<Q',P+0x60000);w(0x2a6b20,'<Q',P+0x64000);v(P+0x7e000,'<Q',16*8);v(P+0x7e008,'<Q',16*24)
    w(0x2a5d8c,'<i',0);w(0x2a699c,'<i',0);w(0x2a6974,'<i',count);w(0x2a69b4,'<i',count);w(0x2a6d88,'<Q',P+0x6c000)
    for i in range(20):w(0x2a6988+i,'<b',[-128,-1,0,1,2,3,127][(n+i)%7]);w(0x2a69a0+i,'<b',[-128,-1,0,1,2,3,127][(n+2*i)%7])
    for i in range(5):
        address=B+0x2a69c0+i*64;v(address,'<BBHI',n%7!=0,i,0x1100*(i+1),float_bits[(n+i)%len(float_bits)])
        v(address+8,'<QQQQII',R+0x8000,ptrs[(n+i)%len(ptrs)],ptrs[(n+i+1)%len(ptrs)],ptrs[(n+i+2)%len(ptrs)],(n+i)%32,(n+i+1)%32)
        v(address+0x30,'<BBBxII',n%2,n//2%2,n//3%2,generation,(generation-choose([0,4,5,6]))&0xffffffff)
    for i in range(16):v(P+0x60000+i*8,'<Q',keys[(n+i)%144] if i%2 else ptrs[(n+i)%len(ptrs)]);v(P+0x64000+i*24,'<QIBBHII',ptrs[(n+i)%len(ptrs)],(n+i)%32,(n+i)%16,n%2,0x5555,[0,1,99999,100000,0xffffffff][(n+i)%5],0xaaaaaaaa)
    for i in range(144):v(P+0x6c000+i*32,'<QBBHIIIQ',keys[i] if (n+i)%5 else 0,(n+i)%16,(n+i)%2,0x5555,(generation-[0,1,2][(n+i)%3])&0xffffffff,(generation-[0,4,5,6][(n+i)%4])&0xffffffff,0xaaaaaaaa,P+0x6c000+(128+i)*32 if i<16 else 0)
    w(0x2a6b90,'<Qi',R+0x8000,choose([-1,0,1,2,3,4],3))
    for i in range(3):
        w(0x2a6b78+i*8,'<Q',ptrs[(n+i)%len(ptrs)]);w(0x2a6ba0+i*12,'<Qi',ptrs[(n+i+1)%len(ptrs)],choose([-1,0,1,6,7,100,101],i+1));w(0x2a6d38+i*4,'<i',(n+i)%7)
    for i in range(18):w(0x2a6bd0+i*8,'<Q',ptrs[(n+i)%len(ptrs)]);w(0x2a6c60+i*8,'<Q',ptrs[(n+i+1)%len(ptrs)]);w(0x2a6cf0+i*4,'<I',(n+i)%32)
    return data
for op in ([a.op] if a.op is not None else range(13)):
    for n in range(a.count):test(op,new(op,n),f'{names[op]}-{n}')
if a.directed:
    # Break the general generator's n%3 / (n//2)%3 correlation, which never
    # reaches kind36 while phase1. Exercise the actual quaternion consumer.
    quaternions=[(0,0,0,0x3f800000),(fb(0.1),fb(-0.2),fb(0.3),fb(0.9)),
        (0,0x3f000000,0,0x3f800000),(0,0xbf000000,0,0x3f800000),
        (0x80000000,0,0,0x3f800000),(0,0,0,0),
        (fb(100),fb(-1),fb(2),fb(-100)),(1,0x80000001,0,0x3f800000),
        (0x7fc12345,0,0,0x3f800000),(0x7f800000,0,0,0x3f800000)]
    for qi,q in enumerate(quaternions):
        for moved in [0,1]:
            for cached in [0,1]:
                for kind in [35,36,37]:
                    packet=new(9,1)
                    for r,fmt,value in [(0x2a5475,'<B',1),(0x2a6eb0,'<I',1),(0x2a6e84,'<i',1),(0x2a6e88,'<I',0),(0x2a6e8c,'<i',1),(0x2a64b0,'<i',17),(0x2a64b4,'<i',-10)]:write(packet,B+r,fmt,value)
                    node=P+0x44000
                    for off,value in [(0x14,kind),(0x16,cached),(0x18,1),(0x19,moved)]:write(packet,node+off,'<B',value)
                    write(packet,node+0x28,'<fff',10,20,-0.0);write(packet,node+0x34,'<fff',1,2,3);write(packet,node+0x48,'<4I',*q)
                    test(9,packet,f'task8-rotation-{qi}-moved{moved}-cached{cached}-kind{kind}')
    assert native_math_calls>0 if native_original else True
finish()
if native_image:k.VirtualFree(native_image,0,0x8000)
