"""EB2 original instruction/state/read differential for 46DE4 and 55AC5..55F56.

Only VMM read is a test boundary. Math callees use audited original CPU bodies,
not a surrogate formula, because RSQRTSS approximations differ in emulators.
"""
from pathlib import Path
import argparse,ctypes as C,datetime,hashlib,json,random,socket,struct,sys,time
if socket.gethostname().upper()!='PC-20260922EB2':raise SystemExit('Verified EB2 only')
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for name in ['image','probe','reference','output']:p.add_argument('--'+name,type=Path,required=True)
a=p.parse_args();a.output.mkdir(exist_ok=False)
raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
k=C.WinDLL('kernel32',use_last_error=True)
k.VirtualAlloc.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32,C.c_uint32];k.VirtualAlloc.restype=C.c_void_p
k.VirtualProtect.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32,C.POINTER(C.c_uint32)];k.VirtualProtect.restype=C.c_int
k.VirtualFree.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32];k.VirtualFree.restype=C.c_int
image=k.VirtualAlloc(None,len(raw),0x3000,0x04)
if not image:raise C.WinError(C.get_last_error())
C.memmove(image,raw,len(raw));old=C.c_uint32()
if not k.VirtualProtect(image,len(raw),0x02,C.byref(old)):raise C.WinError(C.get_last_error())
for offset,length in [(0x2000,0x3000),(0xf4000,0x6000)]:
    if not k.VirtualProtect(image+offset,length,0x20,C.byref(old)):raise C.WinError(C.get_last_error())
native=C.CDLL(str(a.reference)).native_transform_reference
native.argtypes=[C.c_void_p,C.c_uint32,C.POINTER(C.c_uint32),C.POINTER(C.c_uint32),C.c_uint32];native.restype=None
lib=C.CDLL(str(a.probe));schema=lib.object_commit_schema;schema.argtypes=[C.POINTER(C.c_uint64)];schema.restype=C.c_uint32
probe=lib.object_commit_probe;probe.argtypes=[C.c_uint32,C.c_void_p,C.POINTER(C.c_uint64)];probe.restype=C.c_uint32
table=(C.c_uint64*256)();n=schema(table);fields=[tuple(table[i*3:i*3+3]) for i in range(n)];packet_size=sum(v[1] for v in fields)
B,P,R,S,T=0x140000000,0x7e000000000,0x7c000000000,0x7f000000000,0x7d000000000
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
for address,size in [(B,(len(raw)+4095)&~4095),(P,4096),(R,0x4000),(S,0x100000),(T,4096)]:u.mem_map(address,size)
u.mem_write(B,raw);u.mem_write(B+0x5eac98,struct.pack('<Q',T+0x100))
def reg(name,value=None):
    rid=getattr(X,'UC_X86_REG_'+name.upper())
    if value is None:return u.reg_read(rid)
    u.reg_write(rid,value&((1<<128)-1))
def get(address,fmt):return struct.unpack(fmt,u.mem_read(address,struct.calcsize(fmt)))[0]
def put(address,fmt,*values):u.mem_write(address,struct.pack(fmt,*values))
def ret(value=0):sp=reg('rsp');reg('rip',get(sp,'<Q'));reg('rsp',sp+8);reg('rax',value&0xffffffffffffffff)
state={};events=[];rows=[];bad=[];visited=set();math_calls=0;read_events=0;start=time.monotonic()
def hook(emu,pc,size,user):
    global math_calls
    if pc in [T,B+0x55f56]:state['returned']=True;emu.emu_stop();return
    if pc==T+0x100:
        count=state.get('reads',0)+1;state['reads']=count;sp=reg('rsp');source=reg('r8');length=get(sp+40,'<I');done=get(sp+48,'<Q');flags=get(sp+56,'<Q')
        result=int(get(P+16,'<I')!=count);events.extend([reg('rcx'),reg('edx'),source,length,int(done!=0),flags,result,count])
        pending=get(P+20,'<I');number=get(P+24,'<I')
        if pending!=0xffffffff:put(B+0x2a6544,'<B',pending&255)
        if number!=0xffffffff:put(B+0x2a4f3c,'<I',number)
        if result:
            assert R<=source and source-R+length<=0x4000
            u.mem_write(reg('r9'),bytes(u.mem_read(source,length)))
        ret(result);return
    if pc in [B+0x3b58,B+0x298c]:
        words=[0]*48
        if pc==B+0x3b58:
            words[:3]=struct.unpack('<3I',u.mem_read(reg('rcx'),12));output=reg('rdx');mode=6;length=16
        else:
            words[:12]=struct.unpack('<12I',u.mem_read(reg('rdx'),48));words[16:28]=struct.unpack('<12I',u.mem_read(reg('r8'),48));output=reg('rcx');mode=9;length=48
        inp=(C.c_uint32*48)(*words);out=(C.c_uint32*16)(*struct.unpack('<16I',u.mem_read(output,64)))
        native(image,mode,inp,out,0x1f80);u.mem_write(output,bytes(out)[:length]);math_calls+=1;ret(output if mode==9 else 0);return
    if B+0x55ac5<=pc<B+0x55f56 or B+0x46de4<=pc<B+0x46f4b:visited.add(pc-B);return
    state['unknown']=hex(pc);emu.emu_stop()
u.hook_add(U.UC_HOOK_CODE,hook)
def fill(packet,address,blob):
    consumed=0
    while consumed<len(blob):
        here=address+consumed
        for base,size,offset in fields:
            if base<=here<base+size:
                take=min(base+size-here,len(blob)-consumed);packet[offset+here-base:offset+here-base+take]=blob[consumed:consumed+take];consumed+=take;break
        else:raise ValueError(hex(here))
def write(packet,address,fmt,*values):fill(packet,address,struct.pack(fmt,*values))
def test(op,packet,label):
    global read_events
    state.clear();state['returned']=False;events.clear()
    u.mem_write(S+0x60000,b'\xCC'*0x30000)
    for address,size,offset in fields:u.mem_write(address,bytes(packet[offset:offset+size]))
    for name in ['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:reg(name,0)
    for i in range(16):reg('xmm'+str(i),0)
    reg('rsp',S+0x80008);reg('eflags',0x202);reg('mxcsr',0x1f80);put(reg('rsp'),'<Q',T)
    if op==0:reg('rcx',get(P,'<Q'));reg('rdx',get(P+8,'<Q'))
    else:
        reg('rbp',S+0x70000);reg('rbx',B+0x2a4d20);reg('r12',1);reg('xmm8',0x3f800000);reg('xmm11',0x3dcccccd)
    error=None
    try:u.emu_start(B+(0x46de4 if op==0 else 0x55ac5),0,count=50000)
    except (U.UcError,ValueError,AssertionError) as exc:error=str(exc)
    if op==0:put(P+0x40,'<I',reg('eax'))
    expected=bytearray(packet)
    for address,size,offset in fields:expected[offset:offset+size]=u.mem_read(address,size)
    actual=C.create_string_buffer(bytes(packet));ev=(C.c_uint64*4096)();used=probe(op,actual,ev);observed=actual.raw[:packet_size];trace=list(ev[:used]);read_events+=len(events)//8
    match=state['returned'] and not error and expected==observed and events==trace
    rows.append({'id':label,'operation':op,'match':bool(match),'reads':len(events)//8})
    if not match:
        diffs=[]
        for address,size,offset in fields:
            x,y=expected[offset:offset+size],observed[offset:offset+size]
            if x!=y:
                positions=[i for i,(left,right) in enumerate(zip(x,y)) if left!=right]
                diffs.append({'address':hex(address),'bytes':len(positions),'first':[{'offset':hex(i),'expected':x[i:i+16].hex(),'actual':y[i:i+16].hex()} for i in positions[:8]]})
        bad.append({'id':label,'state':dict(state),'error':error,'fields':diffs,'original_events':list(events),'actual_events':trace})
        (a.output/'failed-input.bin').write_bytes(packet);return False
    if len(rows)%128==0:print(json.dumps({'completed':len(rows),'mismatches':len(bad),'reads':read_events}),flush=True)
    return True
def make(n):
    rng=random.Random(0x55ac5+n);data=bytearray(rng.randbytes(packet_size))
    def w(r,fmt,*values):write(data,B+r,fmt,*values)
    name=0x1234567823456788;nodes=R+0x2000;bucket=(name+(name>>32))&7
    write(data,P,'<QQIIII',R-0x1b8,name,0,0xffffffff,0xffffffff,0)
    w(0x28f038,'<Q',0x1234);w(0x28f054,'<I',4567)
    write(data,R,'<Q',nodes);write(data,R+8,'<I',5);write(data,R+0x34,'<I',3)
    write(data,R+0x38,'<QQI',R+0x1000,R+0x1000,8);write(data,R+0x1000+bucket*4,'<i',0)
    write(data,nodes,'<QiIiI',name-1,81,0,1,0);write(data,nodes+24,'<QiIiI',name,n%7-2,0,-1,0)
    w(0x2a4d20,'<Q',0x4567890);w(0x2a6550,'<Q',0x4567890 if n%3 else 0x1122330)
    w(0x2a6544,'<B',1 if n%19 else 0);w(0x2a4e90,'<B',1 if n%7 else 0);w(0x2a4d29,'<B',1 if n%11 else 0)
    w(0x2a4e91,'<B',n%8);w(0x2a7a94,'<B',[0,1,4,5,6,255][n%6]);w(0x2a6558,'<B',n%2);w(0x2a66c0,'<B',n%2)
    w(0x2a4f40,'<Q',R-0x1b8);w(0x2a52a0,'<Q',name);w(0x2a4f3c,'<i',[1,2,10,0,-1,-2147483648][n%6])
    counts=[-1,0,1,2,100,2147483647,-2147483648];w(0x2a4f50,'<i',counts[n//3%7]);w(0x2a4f68,'<i',counts[n//7%7])
    w(0x2a4ec8,'<Q',name);w(0x2a5298,'<Q',name if n%3 else name+1)
    w(0x2a5290,'<I',n%6);w(0x2a5294,'<I',n%5 if n%17 else 0xffffffff)
    for transform in [0x2a4ed4,0x2a4f04]:
        q=[rng.uniform(-0.5,0.5) for _ in range(3)]+[rng.uniform(0.5,1)]
        w(transform,'<4f',*q);w(transform+16,'<3f',0,0,0);w(transform+32,'<3f',1,1,1)
    w(0x2a52b4,'<3f',rng.uniform(-360,360),rng.uniform(-360,360),rng.uniform(-360,360))
    for position,scale in [(0x2a4ee4,0x2a4ef4),(0x2a52a8,0x2a52c0)]:
        w(position,'<3f',[0,1,299.99997,300,300.00003,float('nan'),float('inf')][n//8%7],0,0)
        w(scale,'<3f',[1,0.9000001,0.9,1.0999999,1.1,float('nan')][n//56%6],1,1)
    if n%13==0:write(data,P+16,'<I',n%5+1)
    if n%23==0:write(data,P+20,'<I',0)
    if n%31==0:write(data,P+24,'<I',1)
    return data
complete=True
for n in range(192):
    data=make(n)
    write(data,P+16,'<I',n%6)
    mode=n//6%8;name=0x1234567823456788;bucket=(name+(name>>32))&7
    if mode==0:write(data,R+8,'<I',3)
    elif mode==1:write(data,R+0x38,'<QQ',0,0)
    elif mode==2:write(data,R+0x40,'<Q',0)
    elif mode==3:write(data,R+0x1000+bucket*4,'<i',-1)
    elif mode==4:write(data,R+0x2010,'<i',0)
    elif mode==5:write(data,R+0x2000,'<Q',name)
    elif mode==6:
        write(data,R+0x1000+bucket*4,'<i',-2);write(data,R+0x2000-48,'<QiIiI',name,17,0,-1,0)
    if not test(0,data,f'lookup-{n}'):complete=False;break
if complete:
    for n in range(2048):
        if not test(1,make(n),f'commit-{n}'):complete=False;break
if not k.VirtualFree(image,0,0x8000):raise C.WinError(C.get_last_error())
result={'status':'PASS' if complete and not bad else 'FAIL','cases':len(rows),'planned':2240,'mismatches':len(bad),'read_events':read_events,'original_cpu_math_calls':math_calls,
        'visited_blocks':list(map(hex,sorted(visited))),'vm':socket.gethostname(),'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),
        'source_identity':{name:hashlib.sha256((Path(__file__).parent/name).read_bytes()).hexdigest() for name in ['object_commit.cpp','object_commit.hpp','object_reads.hpp','object_commit_probe.cpp','verify_object_commit.py','transform_math.cpp']},
        'seconds':time.monotonic()-start,'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'whole_54a28':False,'real_game_or_dma':False,
        'math_oracle':'audited original CPU functions at call boundaries','memory_boundary':'explicit bytes and failure/owner mutation at VMM read API',
        'compared':'all represented global bytes, 48-byte composition scratch including retained padding, VMM read order/arguments/result'}
for name,value in [('verification-object-commit.json',result),('runs.json',rows),('failures.json',bad),('schema.json',fields)]:
    (a.output/name).write_text(json.dumps(value,indent=2)+'\n',encoding='utf-8')
print(json.dumps(result),flush=True);raise SystemExit(0 if result['status']=='PASS' else 1)
