"""EB2 composed original item-draw oracle; no target execution on host."""
from pathlib import Path
import argparse,ctypes as C,datetime,hashlib,json,random,socket,struct,sys,time
if socket.gethostname().upper()!='PC-20260922EB2':raise SystemExit('Verified EB2 only')
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for name in ['image','probe','reference','output']:p.add_argument('--'+name,type=Path,required=True)
p.add_argument('--count',type=int,default=2048)
a=p.parse_args();a.output.mkdir(exist_ok=False);raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
B,P,S,T,D=0x140000000,0x7e000000000,0x7f000000000,0x7d000000000,0x7c000000000
lib=C.CDLL(str(a.probe));schema=lib.item_draw_schema;probe=lib.item_draw_probe
schema.argtypes=[C.c_void_p];schema.restype=C.c_uint32;probe.argtypes=[C.c_void_p,C.c_void_p,C.c_uint32];probe.restype=C.c_uint32
native=C.CDLL(str(a.reference)).native_item_projection;native.argtypes=[C.c_void_p,C.c_void_p,C.c_void_p];native.restype=C.c_uint32
triples=(C.c_uint64*512)();number=schema(triples);fields=[tuple(triples[i*4:i*4+4]) for i in range(number)];packet_size=max(n+off for _,n,off,_ in fields)
def offset(address):
    for start,size,off,_ in fields:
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
for begin,length,permission in [(0x2000,0x2000,0x20),(0x7000,0x2000,0x20),(0x287000,0x1000,4),(0x2e8000,0x1000,4)]:
    if not k.VirtualProtect(image+begin,length,permission,C.byref(old)):raise C.WinError(C.get_last_error())
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
for address,size in [(B,(len(raw)+4095)&~4095),(P,0x40000),(S,0x100000),(T,4096),(D,0x20000)]:u.mem_map(address,size)
u.mem_write(B,raw)
def reg(name,value=None):
    rid=getattr(X,'UC_X86_REG_'+name.upper())
    if value is None:return u.reg_read(rid)
    u.reg_write(rid,value&((1<<128)-1))
def get(address,fmt):return struct.unpack(fmt,u.mem_read(address,struct.calcsize(fmt)))[0]
def put(address,fmt,*values):u.mem_write(address,struct.pack(fmt,*values))
def ret(value=0):sp=reg('rsp');reg('rip',get(sp,'<Q'));reg('rsp',sp+8);reg('rax',value)
state={};visited=set();point=C.create_string_buffer(12);screen=C.create_string_buffer(8)
nt=struct.unpack_from('<I',raw,0x3c)[0];pd,sz=struct.unpack_from('<II',raw,nt+24+112+24);ends={b:e for b,e,_ in struct.iter_unpack('<III',raw[pd:pd+sz])}
allowed=[(0x570ef,0x578f8),(0x745d0,0x74610),(0x42150,0x42241),(0x54464,0x54496),(0x346b8,0x34c01),(0x72a78,ends[0x72a78]),(0x7a478,0x7a508),(0x7a800,0x7a9a8),(0xab798,0xb1510),(0xa918c,0xa9254),(0xaa32c,0xaa416)]
def hook(emu,pc,size,user):
    r=pc-B
    if r in [0x578f8,0x59258]:state['route']=r;emu.emu_stop();return
    if r==0x7e84:
        for address,length in [(0x2876e0,0x90),(0x2e8e68,56)]:C.memmove(image+address,bytes(u.mem_read(B+address,length)),length)
        C.memmove(point,bytes(u.mem_read(reg('rcx'),12)),12);C.memmove(screen,bytes(u.mem_read(reg('rdx'),8)),8);result=native(image,point,screen)
        u.mem_write(reg('rdx'),screen.raw[:8]);state['project']+=1;ret(result);return
    if r in [0x745d0,0x72a78,0x42150,0x34a70,0x346b8,0x7a478,0x7a800,0x7a8b8]:state['calls'][hex(r)]=state['calls'].get(hex(r),0)+1
    if r==0xfee90:
        address=reg('rcx');count=0
        while get(address+count*2,'<H'):count+=1
        ret(count);return
    if r==0xf4f40:ret(reg('rax'));return
    if r==0x109620:u.mem_write(reg('rcx'),bytes([reg('rdx')&255])*reg('r8'));ret(reg('rcx'));return
    if r in [0x108f80,0x109d30,0x109df0]:u.mem_write(reg('rcx'),bytes(u.mem_read(reg('rdx'),reg('r8'))));ret(reg('rcx'));return
    if any(lo<=r<hi for lo,hi in allowed):visited.add(r);return
    state['unknown']=hex(pc);emu.emu_stop()
def fault(emu,access,address,size,value,user):state['fault']={'pc':hex(reg('rip')),'address':hex(address),'access':access,'size':size};return False
u.hook_add(U.UC_HOOK_BLOCK,hook);u.hook_add(U.UC_HOOK_MEM_INVALID,fault)
def fb(value):return struct.unpack('<I',struct.pack('<f',value))[0]
tags=[0,1,2,3,4,5,6,7,8,9,10,11,12]+list(range(0x80,0xaa))+[0x1100,0x1200,0x1300,0x2100,0x2200,0x2300,0x3100,0x3200,0x3300,0x4100,0x5100,0x5300]
colors=[0xff1a86e0,0xffa6a3a1,0xffc1b750,0xffdca333,0xff123456,0xffffffff,0,0x80808080]
def make(n,mode):
    rng=random.Random(0x570ef000+n);packet=bytearray(rng.randbytes(packet_size))
    def w(r,fmt,*v):write(packet,B+r,fmt,*v)
    for address,size,_,_ in fields:
        if address>=P:fill(packet,address,bytes(size))
    fill(packet,B+0x2a60e0,b'\1'*0x2a1)
    for flag in [0x2a545f,0x2a6286,0x2a6287,0x2a628a,0x2a628e,0x2a627c,0x2a6278,0x2a624c,0x2a623a,0x2a6252,0x2a6242]:w(flag,'<B',rng.choice([0,0,1,2,255]))
    w(0x2a6276,'<H',n%5);w(0x2a6250,'<H',(n//5)%3);w(0x2a6240,'<H',(n//7)%3)
    for r in [0x2a626a,0x2a61ca,0x2a61c8,0x2a61c6]:w(r,'<h',rng.choice([-1,0,5,20,100,1000,32767]))
    for r in [0x2a6274,0x2a623e,0x2a624e]:w(r,'<h',rng.choice([9,12,16,19,25,0,-1]))
    for r in [0x2a627a,0x2a6244,0x2a6254]:w(r,'<h',rng.choice([100,125,33,0,-1]))
    w(0x2a6b00,'<18B',*[rng.choice([0,1,127,255]) for _ in range(18)]);w(0x2a6b60,'<11B',*[rng.choice([0,1,127,255]) for _ in range(11)]);w(0x2a6b70,'<Q',rng.getrandbits(64))
    w(0x2a6f10,'<Q',P);w(0x2a7538,'<Q',P+0x20000);w(0x2a6fb0,'<Q',P+0x33000);w(0x2a7128,'<Q',P+0x33100);w(0x2a6f70,'<Q',P+0x33200)
    w(0x2a6f80,'<i',[-1,0,4,16][n%4]);w(0x2a6ff8,'<i',[-1,0,1,4][(n//4)%4]);w(0x2a6f3c,'<i',[-1,0,1,8][(n//16)%4])
    w(0x2a64b0,'<II',1000,2000);w(0x2876e0,'<3f',0,0,0);w(0x2876ec,'<f',800);w(0x2876fc,'<f',600);w(0x287700,'<16f',1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1)
    w(0x2e8e68,'<14f',1600,1200,800,600,rng.choice([0.5,0.75,1,1.5,2]),1,12,16,24,32,13,18,26,36)
    w(0x2a7aa8,'<3f',rng.uniform(-50,50),rng.uniform(-50,50),rng.uniform(-50,50));w(0x2a7b58,'<9I',*[rng.getrandbits(32) for _ in range(9)])
    w(0x2a75a4,'<B',n%31==0);w(0x2a64f8,'<B',n%37==0);w(0x28eff4,'<i',n%3);w(0x2a75c0,'<Q',P+0x36000);fill(packet,P+0x36000,'unchanged\0'.encode('utf-16le'))
    references=[];occupied=set();overflow=2048
    for i in range(32):
        address=0x100000+i*16;references.append(address);idx=(((address>>3)*0x1b97f4a7c15)&((1<<64)-1))>>32&2047
        if idx in occupied:
            tail=idx
            while struct.unpack_from('<Q',packet,offset(P+tail*48+40))[0]:tail=(struct.unpack_from('<Q',packet,offset(P+tail*48+40))[0]-P)//48
            write(packet,P+tail*48+40,'<Q',P+overflow*48);idx=overflow;overflow+=1
        occupied.add(idx);assert overflow<=2056
        key=(i%16)+1+(i//16)*1024;write(packet,P+idx*48,'<QQIIQ',address,0,key,0,0)
        catidx=(key&1023) if i<16 else 1024+i-16;cat=P+0x20000+catidx*48
        if i>=16:write(packet,P+0x20000+(key&1023)*48+40,'<Q',cat)
        write(packet,cat,'<IBBHIII',key,1,22 if (n+i)%13 else 1,tags[(n+i)%len(tags)],colors[(n+i)%len(colors)],0 if (n+i)%3==0 else 100+i,0 if (n+i)%4==0 else 200+i)
        name=P+0x36000+(i+1)*48;fill(packet,name,('Item'+str(i)+'\0').encode('utf-16le'));write(packet,cat+24,'<QQQ',name,B+0x2a62b0+(i%16),0)
        # Reestablish collision next after initializing the node itself.
        if i>=16:write(packet,P+0x20000+(key&1023)*48+40,'<Q',cat)
    for i in range(64):write(packet,P+0x34000+i*8,'<Q',references[i%32] if (n+i)%19 else 0x55550000+i*8)
    last=(1000.,2000.,1000.)
    for i in range(32):
        if i%4==0:last=(1000+rng.uniform(-500,500),2000+rng.uniform(-500,500),rng.choice([100.,500.,1000.,-100.]))
        pos=(last[0]+rng.choice([0.,10.,299.,300.,301.]),last[1],last[2]+rng.choice([0.,1.,30.,31.]))
        write(packet,P+0x35000+i*12,'<3f',*pos)
        if i<16:
            node=P+0x30000+i*0x48;write(packet,P+0x33000+i*8,'<Q',node);write(packet,node+0x20,'<3f',*pos);write(packet,node+0x30,'<Q',references[i%32])
    for i in range(4):
        node=P+0x31000+i*0xc8;write(packet,P+0x33100+i*8,'<Q',node);write(packet,node+0x70,'<QQ',P+0x34000+i*8*8,P+0x35000+i*8*12);write(packet,node+0xb8,'<i',[-1,0,1,8][(n+i)%4])
    container_position=(1050.,2050.,500.)
    for i in range(8):
        node=P+0x32000+i*0x90;write(packet,P+0x33200+i*8,'<Q',node);write(packet,node+12,'<B',[25,26,27,28,29,29,29,24][(n+i)%8])
        if (n+i)%3:container_position=(1000+rng.uniform(-300,300),2000+rng.uniform(-300,300),rng.choice([10,100,1000,-1]))
        write(packet,node+0x50,'<3f',*container_position);write(packet,node+0x78,'<Qi',P+0x34000+i*8*8,[-1,0,1,8][(n+i)%4])
    return packet
start=time.monotonic();rows=[];failures=[];totals={};draw_bytes=0;project_calls=0
for index in range(a.count):
    mode=index&1;packet=make(index,mode);state.clear();state.update(calls={},project=0)
    for address,size,off,_ in fields:u.mem_write(address,bytes(packet[off:off+size]))
    u.mem_write(D,b'\xa5'*0x20000)
    for r,v in [(0x2e7f80,D),(0x2e7f88,D+0x20000),(0x2e7f90,B+0x2e7f80)]:put(B+r,'<Q',v)
    put(B+0x2e8200,'<B',0)
    for name in ['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:reg(name,0)
    for i in range(16):reg('xmm'+str(i),0)
    reg('rsp',S+0x80008);reg('rbp',S+0x60000);reg('r12',1);reg('eflags',0x202);reg('mxcsr',0x1f80);put(reg('rsp'),'<Q',T)
    reg('xmm6',fb(.9));reg('xmm7',fb(1.5));reg('xmm9',fb(100));reg('xmm10',0)
    put(reg('rbp')+0xe8,'<f',.1);put(reg('rbp')-0x80,'<f',100);put(reg('rbp')+0xb0,'<f',.9)
    if mode:reg('xmm4',fb(18));reg('xmm5',fb(16))
    error=None
    try:u.emu_start(B+(0x57337 if mode else 0x570ef),T,count=5000000)
    except U.UcError as exc:error=str(exc)
    expected=bytearray(packet)
    for address,size,off,out in fields:
        if out:expected[off:off+size]=u.mem_read(address,size)
    used=get(B+0x2e7f80,'<Q')-D;expected_draw=bytes(u.mem_read(D,used))
    actual=C.create_string_buffer(bytes(packet));output=C.create_string_buffer(0x20004);route=probe(actual,output,mode);observed=actual.raw[:packet_size];length=struct.unpack_from('<I',output.raw)[0];actual_draw=output.raw[4:4+length]
    match=state.get('route')==route and not error and expected==observed and expected_draw==actual_draw
    rows.append({'id':index,'mode':mode,'route':route,'draw_bytes':length,'project_calls':state['project'],'calls':dict(state['calls']),'match':bool(match)})
    for name,count in state['calls'].items():totals[name]=totals.get(name,0)+count
    project_calls+=state['project'];draw_bytes+=length
    if not match:
        differences=[]
        for address,size,off,out in fields:
            left,right=expected[off:off+size],observed[off:off+size]
            if left!=right:differences.append({'address':hex(address),'original':left[:32].hex(),'recovered':right[:32].hex()})
        first=[i for i,(x,y) in enumerate(zip(expected_draw,actual_draw)) if x!=y]
        failures.append({'id':index,'state':dict(state),'route':route,'error':error,'fields':differences,'original_draw_length':len(expected_draw),'recovered_draw_length':length,'first_draw_differences':[{'offset':i,'original':expected_draw[max(0,i-8):i+24].hex(),'recovered':actual_draw[max(0,i-8):i+24].hex()} for i in first[:12]]})
        for name,data in [('failed-input.bin',packet),('failed-draw-original.bin',expected_draw),('failed-draw-recovered.bin',actual_draw)]: (a.output/name).write_bytes(data)
        break
    if len(rows)%256==0:print(json.dumps({'cases':len(rows),'mismatches':len(failures),'draw_bytes':draw_bytes,'project_calls':project_calls}),flush=True)
k.VirtualFree(image,0,0x8000)
result={'status':'PASS' if not failures and len(rows)==a.count else 'FAIL','cases':len(rows),'planned':a.count,'mismatches':len(failures),'calls':totals,'draw_bytes':draw_bytes,'native_projection_calls':project_calls,
        'oracle':'original 570EF..578F8 including actual reference/catalog lookup,42150 filter,346B8/34A70 grouping,formatter/draw under Unicorn; actual EB2 CPU original 7E84 projection','vm':socket.gethostname(),'seconds':time.monotonic()-start,'image_sha256':digest,
        'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'reference_sha256':hashlib.sha256(a.reference.read_bytes()).hexdigest(),
        'source_identity':{name:hashlib.sha256((Path(__file__).parent/name).read_bytes()).hexdigest() for name in ['item_draw.hpp','item_draw.cpp','item_draw_probe.cpp','native_item_reference.cpp','verify_item_draw.py']},
        'boundaries':['allocator/memory/string-length/stack-probe primitives','prepopulated genuine cached metadata (remote name reads already separately verified)'],'whole_application':False,'real_game_or_dma':False,'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'visited_blocks':sorted(map(hex,visited))}
for name,value in [('verification-item-draw.json',result),('runs.json',rows),('failures.json',failures),('schema.json',fields)]:
    (a.output/name).write_text(json.dumps(value,indent=2)+'\n',encoding='utf-8')
print(json.dumps({k:v for k,v in result.items() if k!='visited_blocks'}),flush=True);raise SystemExit(0 if result['status']=='PASS' else 1)
