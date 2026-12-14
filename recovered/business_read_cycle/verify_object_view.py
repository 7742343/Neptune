"""EB2-only original [55F56,5622C) differential, including CPU math callees."""
from pathlib import Path
import argparse,ctypes as C,hashlib,json,math,random,socket,struct,sys,time
if socket.gethostname().upper()!='PC-20260922EB2':raise SystemExit('Verified EB2 only')
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for name in ['image','probe','reference','output']:p.add_argument('--'+name,type=Path,required=True)
a=p.parse_args();a.output.mkdir(exist_ok=False)
raw=a.image.read_bytes();assert hashlib.sha256(raw).hexdigest()=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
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
lib=C.CDLL(str(a.probe));schema=lib.object_view_schema;schema.argtypes=[C.POINTER(C.c_uint64)];schema.restype=C.c_uint32
probe=lib.object_view_probe;probe.argtypes=[C.c_void_p];probe.restype=None
table=(C.c_uint64*256)();n=schema(table);fields=[tuple(table[i*3:i*3+3]) for i in range(n)];packet_size=sum(x[1] for x in fields)
B,S=0x140000000,0x7f000000000
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64);u.mem_map(B,(len(raw)+4095)&~4095);u.mem_map(S,0x100000);u.mem_write(B,raw)
def reg(name,value=None):
    rid=getattr(X,'UC_X86_REG_'+name.upper())
    if value is None:return u.reg_read(rid)
    u.reg_write(rid,value&((1<<128)-1))
def ret(value):sp=reg('rsp');reg('rip',struct.unpack('<Q',u.mem_read(sp,8))[0]);reg('rsp',sp+8);reg('rax',value)
state={};math_calls=0;visited=set();rows=[];bad=[];start=time.monotonic()
def hook(emu,pc,size,user):
    global math_calls
    if pc==B+0x5622c:state['returned']=True;emu.emu_stop();return
    if pc in [B+0x298c,B+0x2a48]:
        mode=9 if pc==B+0x298c else 5;words=[0]*48
        width=48 if mode==9 else 16;words[:width//4]=struct.unpack('<'+'I'*(width//4),u.mem_read(reg('rdx'),width))
        width2=48 if mode==9 else 12;words[16:16+width2//4]=struct.unpack('<'+'I'*(width2//4),u.mem_read(reg('r8'),width2))
        output=reg('rcx');inp=(C.c_uint32*48)(*words);out=(C.c_uint32*16)(*struct.unpack('<16I',u.mem_read(output,64)))
        native(image,mode,inp,out,0x1f80);u.mem_write(output,bytes(out)[:48 if mode==9 else 12]);math_calls+=1;ret(output);return
    if B+0x55f56<=pc<B+0x5622c:visited.add(pc-B);return
    state['unknown']=hex(pc);emu.emu_stop()
u.hook_add(U.UC_HOOK_CODE,hook)
def fill(packet,address,blob):
    for base,size,offset in fields:
        if base<=address and address+len(blob)<=base+size:packet[offset+address-base:offset+address-base+len(blob)]=blob;return
    raise ValueError(hex(address))
def make(n):
    rng=random.Random(0x55f56+n);packet=bytearray(rng.randbytes(packet_size))
    def w(r,fmt,*values):fill(packet,B+r,struct.pack(fmt,*values))
    w(0x2a66c0,'<B',n%11!=0);w(0x2a6559,'<B',n%7!=0);w(0x2a655a,'<B',n%3==0)
    w(0x2a655c,'<B',[0,1,5,6,10,12,13,14,255][n%9]);w(0x2a6760,'<B',n%6);w(0x2a6134,'<B',n%2)
    edge=[0.0,-0.0,0.1,-0.1,1.0,float('nan'),float('inf'),float('-inf')]
    primary=edge[n//6%8];secondary=edge[n//48%8]
    w(0x2a66dc,'<f',primary);w(0x2a66e4,'<f',secondary);w(0x2a66e0,'<f',primary if n%2 else 0.0);w(0x2a66e8,'<f',secondary if n%3 else 0.0)
    w(0x2a6764,'<f',edge[n//384%8] if n%13==0 else rng.uniform(-10,20))
    w(0x2876e0,'<3f',*[rng.uniform(-100,100) for _ in range(3)])
    for address in [0x2a6570,0x2a66fc]:
        q=[rng.uniform(-1,1) for _ in range(4)];length=math.sqrt(sum(x*x for x in q));q=[x/length for x in q]
        w(address,'<4f',*q);w(address+16,'<3f',*[rng.uniform(-100,100) for _ in range(3)])
        w(address+32,'<3f',*[rng.uniform(-2,2) if n%2 else rng.uniform(0,2) for _ in range(3)])
    return packet
for index in range(2048):
    packet=make(index);state.clear();state['returned']=False
    u.mem_write(S+0x60000,b'\xCC'*0x30000)
    for address,size,offset in fields:u.mem_write(address,bytes(packet[offset:offset+size]))
    for name in ['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:reg(name,0)
    for i in range(16):reg('xmm'+str(i),0)
    reg('rsp',S+0x80008);reg('rbp',S+0x70000);reg('r12',1);reg('rdi',2);reg('rsi',100);reg('xmm11',0x3dcccccd);reg('eflags',0x202);reg('mxcsr',0x1f80)
    error=None
    try:u.emu_start(B+0x55f56,0,count=20000)
    except U.UcError as exc:error=str(exc)
    expected=bytearray(packet)
    for address,size,offset in fields:expected[offset:offset+size]=u.mem_read(address,size)
    actual=C.create_string_buffer(bytes(packet));probe(actual);observed=actual.raw[:packet_size]
    match=state['returned'] and not error and expected==observed;rows.append({'id':index,'match':bool(match)})
    if not match:
        diffs=[]
        for address,size,offset in fields:
            left,right=expected[offset:offset+size],observed[offset:offset+size]
            if left!=right:
                positions=[i for i,(x,y) in enumerate(zip(left,right)) if x!=y]
                diffs.append({'address':hex(address),'bytes':len(positions),'first':[{'offset':hex(i),'expected':left[i:i+16].hex(),'actual':right[i:i+16].hex()} for i in positions[:10]]})
        bad.append({'id':index,'state':dict(state),'error':error,'fields':diffs});(a.output/'failed-input.bin').write_bytes(packet);break
    if len(rows)%256==0:print(json.dumps({'completed':len(rows),'mismatches':len(bad)}),flush=True)
k.VirtualFree(image,0,0x8000)
result={'status':'PASS' if len(rows)==2048 and not bad else 'FAIL','cases':len(rows),'planned':2048,'mismatches':len(bad),'original_cpu_math_calls':math_calls,
        'vm':socket.gethostname(),'range':'55F56..5622C','visited_instructions':list(map(hex,sorted(visited))),'seconds':time.monotonic()-start,
        'source_identity':{name:hashlib.sha256((Path(__file__).parent/name).read_bytes()).hexdigest() for name in ['object_view.cpp','object_view.hpp','object_view_probe.cpp','verify_object_view.py','transform_math.cpp']},
        'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'whole_54a28':False,'real_game_or_dma':False,
        'boundary':'original CPU math callees, full represented global state and composition scratch comparison'}
for name,value in [('verification-object-view.json',result),('runs.json',rows),('failures.json',bad),('schema.json',fields)]:
    (a.output/name).write_text(json.dumps(value,indent=2)+'\n',encoding='utf-8')
print(json.dumps({k:v for k,v in result.items() if k!='visited_instructions'}),flush=True);raise SystemExit(0 if result['status']=='PASS' else 1)
