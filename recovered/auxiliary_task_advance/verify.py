"""EB2-only original4E438 + real table/compact helpers versus source.

Registry persistence compares the real original B2654 wrapper down to the
RegSetKeyValueA ABI; the OS call is modeled and no host/guest setting is changed.
"""
from pathlib import Path
import argparse,ctypes as C,datetime,hashlib,json,random,socket,struct,sys,time
if socket.gethostname().upper()!='PC-20260922EB2':raise SystemExit('Verified EB2 only')
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for n in ['image','probe','output']:p.add_argument('--'+n,type=Path,required=True)
p.add_argument('--count',type=int,default=512);p.add_argument('--op',type=int,choices=range(6))
a=p.parse_args();a.output.mkdir(exist_ok=False);raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
B,P,S,T=0x140000000,0x7e000000000,0x7f000000000,0x7d000000000;M=(1<<64)-1
lib=C.CDLL(str(a.probe));schema=lib.auxiliary_advance_schema;probe=lib.auxiliary_advance_probe
schema.argtypes=[C.c_void_p];schema.restype=C.c_uint32;probe.argtypes=[C.c_uint32,C.c_void_p,C.c_void_p];probe.restype=C.c_uint32
triples=(C.c_uint64*256)();number=schema(triples);fields=[tuple(triples[3*i:3*i+3]) for i in range(number)];packet_size=max(size+off for address,size,off in fields)
def offset(address):
    for start,size,off in fields:
        if start<=address<start+size:return off+address-start
    raise KeyError(hex(address))
def write(packet,address,fmt,*values):struct.pack_into(fmt,packet,offset(address),*values)
def fill(packet,address,data):off=offset(address);packet[off:off+len(data)]=data
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
for address,size in [(B,(len(raw)+4095)&~4095),(P,0x120000),(S,0x100000),(T,4096)]:u.mem_map(address,size)
u.mem_write(B,raw)
def reg(name):return u.reg_read(getattr(X,'UC_X86_REG_'+name.upper()))
def setreg(name,value):u.reg_write(getattr(X,'UC_X86_REG_'+name.upper()),value&M)
def put(address,fmt,*values):u.mem_write(address,struct.pack(fmt,*values))
def get(address,fmt):return struct.unpack(fmt,u.mem_read(address,struct.calcsize(fmt)))[0]
def ret(value=0):sp=reg('rsp');setreg('rip',get(sp,'<Q'));setreg('rsp',sp+8);setreg('rax',value)
def narrow(address):
    out=bytearray()
    for i in range(128):
        b=bytes(u.mem_read(address+i,1))
        if b==b'\0':return out.decode('ascii')
        out.extend(b)
    raise ValueError('unterminated narrow boundary string')
rvas=[0x4e438,0x6a540,0x72bdc,0x72d3c,0x6a6a8,0x6a018]
names=['advance-task7','lookup-identity-id','lookup-actor','insert-actor','lookup-identity-address','compact-actors']
ranges=[(0x4e438,0x4e641),(0x6a540,0x6a580),(0x72bdc,0x72c1e),(0x72d3c,0x72eec),(0x6a6a8,0x6a6f6),(0x6a018,0x6a12a),(0x72c84,0x72ce2),(0x32fc8,0x32fd0),(0x3333c,0x33349),(0xb2654,0xb2689)]
state={};events=[];rows=[];failures=[];visited=set();heap=P+0x60000;event_count=0;start=time.monotonic()
def hook(emu,pc,size,user):
    global heap
    if pc==T:state['returned']=True;emu.emu_stop();return
    if pc in [B+0xb46f0,B+0xb4e5c]:
        realloc=pc==B+0xb4e5c;old=reg('rcx') if realloc else 0;size=reg('rdx') if realloc else reg('rcx')
        assert heap+size<=P+0x100000;out=heap;heap+=(size+15)&~15;u.mem_write(out,b'\xcd'*size)
        if realloc:
            previous=get(P+0xef000,'<Q')
            if old:u.mem_write(out,bytes(u.mem_read(old,min(previous,size))))
            events.extend([1,old,size,out,previous,0,0,0])
        else:events.extend([0,size,out,0,0,0,0,0])
        ret(out);return
    if pc==B+0xa77a0:
        assert reg('rcx')==B+0x173fc0
        events.extend([3,reg('rdx'),reg('r8d'),0,0,0,0,0]);ret();return
    if pc==T+0x100:
        assert reg('rcx')==0xffffffff80000002 and narrow(reg('rdx'))=='SOFTWARE\\Neptune'
        assert narrow(reg('r8'))=='me_hash' and reg('r9d')==3
        data=get(reg('rsp')+40,'<Q');size=get(reg('rsp')+48,'<I');assert size==4
        events.extend([2,0,data,size,get(data,'<I'),0,0,0]);ret(get(P+0x110010,'<i'));return
    if any(B+lo<=pc<B+hi for lo,hi in ranges):visited.add(pc-B);return
    state['unknown']=hex(pc);emu.emu_stop()
def fault(emu,access,address,size,value,user):state['fault']={'pc':hex(reg('rip')),'address':hex(address),'access':access,'size':size};return False
u.hook_add(U.UC_HOOK_BLOCK,hook);u.hook_add(U.UC_HOOK_MEM_INVALID,fault);put(B+0x10b010,'<Q',T+0x100)
def finish():
    result={'status':'FAIL' if failures else 'PASS','cases':len(rows),'mismatches':len(failures),'events':event_count,'execution_vm':socket.gethostname(),'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'seconds':time.monotonic()-start,'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'source_identity':{p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in Path(__file__).parent.iterdir() if p.is_file()},'functions':dict(zip(names,map(hex,rvas))),'visited_blocks':sorted(map(hex,visited)),'boundaries':['allocator/reallocator deterministic fresh/preserved bytes','formatted-notice exact text and arguments','RegSetKeyValueA exact root/subkey/name/type/data/size and error result'],'actual_identity_helpers':True,'actual_actor_helpers':True,'actual_compact_prune':True,'original_registry_wrapper_executed':True,'real_registry_write':False,'whole_application':False}
    for name,data in [('verification-auxiliary-task-advance.json',result),('runs.json',rows),('failures.json',failures),('schema.json',fields)]:
        (a.output/name).write_text(json.dumps(data,indent=2)+'\n',encoding='utf-8')
    print(json.dumps(result),flush=True)
def test(op,packet,label):
    global heap,event_count
    state.clear();state['returned']=False;events.clear();heap=P+0x60000
    for address,size,off in fields:u.mem_write(address,bytes(packet[off:off+size]))
    for name in ['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:setreg(name,0)
    for i in range(16):u.reg_write(getattr(X,'UC_X86_REG_XMM'+str(i)),0)
    setreg('rsp',S+0x80008);setreg('eflags',0x202);setreg('mxcsr',0x1f80);put(reg('rsp'),'<Q',T)
    setreg('rcx',P+0x110040 if op==0 else get(P+0x110008,'<I') if op==1 else P+get(P+0x11000c,'<I')*0x80 if op==3 else get(P+0x110000,'<Q'))
    error=None
    try:u.emu_start(B+rvas[op],0,count=200000)
    except (U.UcError,ValueError,AssertionError) as exc:error=str(exc)
    if op in [0,1,2,4]:put(P+0x110048,'<Q',reg('rax')&255 if op==0 else reg('rax'))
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
    return bytearray(actual)
def identity_bucket(value):return (((((value>>3)*0x397f4a7c15)&M)>>32)&127)
def actor_bucket(value):return (((((value>>3)*0xfffffff97f4a7c15)&M)>>32)&63)
keys=[]
for i in range(144):
    value=0x10000+(0x100000 if i>=128 else 0)
    while identity_bucket(value)!=i%128:value+=8
    keys.append(value)
def fb(value):return struct.unpack('<I',struct.pack('<f',value))[0]
def new(op,n):
    data=bytearray(packet_size)
    def w(r,fmt,*values):write(data,B+r,fmt,*values)
    def v(address,fmt,*values):write(data,address,fmt,*values)
    index=n%16;chosen=n%80;address=0x1000000+chosen*8;generation=[0,1,2,10,0xffffffff][n//3%5]
    w(0x2a6db0,'<Q',P);w(0x2a6e40,'<Q',P+0x3000);w(0x2a6e48,'<i',index+1 if n%2 else 16);w(0x2a6e4c,'<I',index);w(0x2a6e64,'<I',n%3)
    w(0x2a6d90,'<i',17);w(0x2a6d98,'<Q',0x12345);w(0x2a6e58,'<Q',P+0x4000 if n%3 else 0);w(0x2a6e60,'<i',[0,16,80][n%3]);v(P+0xef000,'<Q',80*8)
    w(0x2a5d80,'<Q',P+0x10000);w(0x2a5d78,'<Q',P+0x20000);w(0x2a5d08,'<I',generation);w(0x2a6fd8,'<Q',P+0x30000)
    w(0x2876b0,'<q',12345678+n);w(0x2a5cc4,'<I',0x11223344);w(0x2e8e74,'<I',[fb(1080),0,0x80000000,fb(-100),0x7fc12345,0x7f800000][n//7%6]);w(0x28eff1,'<B',n%2)
    for i in range(80):
        node=P+i*0x80;fill(data,node,b'\x5a'*0x80);v(node,'<Q',0 if (n+i)%5==0 else 0x1000000+i*8)
        for off,value in [(0x11,n%4!=0),(0x1b,n//4%2),(0x19,n//8%2),(0x13,n//16%2),(0x40,n//32%3)]:v(node+off,'<B',value)
        v(node+0x20,'<I',((n+i)%127)+1 if n%7 else 0);v(node+0x38,'<Q',keys[(n+i)%144] if n%3 else 0)
        v(node+0x48,'<Q',0x88880000+i*8);v(node+0x78,'<Q',P+(64+i)*0x80 if i<16 else 0)
        actor=P+0x30000+i*0x8a8;fill(data,actor,b'\xcd'*0x8a8);v(actor,'<B',n//2%2);v(actor+8,'<Q',0x1000000+i*8);v(actor+0x8a0,'<Q',P+0x30000+(64+i)*0x8a8 if i<16 else 0)
    # due[index] points to chosen: advancing and standalone insertion use the
    # same deterministic node without equating all table identities.
    for i in range(16):v(P+0x3000+i*8,'<Q',P+((chosen+i-index)%80)*0x80)
    for i in range(144):
        node=P+0x10000+i*0x1a0;fill(data,node,b'\x5a'*0x1a0);v(node,'<QI',keys[i],(generation-[0,1,2][(n+i)%3])&0xffffffff);v(node+12,'<B',(n+i)%4!=0)
        v(node+0x48,'<I',[0,1,200,201,0xffffffff][(n+i)%5]);v(node+0x10,'<I',0x12340000+i);v(node+0x124,'<I',[0,0x11223344,0xabcdef01][(n+i//2)%3]);v(node+0x198,'<Q',P+0x10000+(128+i)*0x1a0 if i<16 else 0)
        small=P+0x20000+i*24;v(small,'<IIQQ',i if i else 128,0x55555555,P+0x10000+(i%144)*0x1a0 if (n+i)%5 else 0,P+0x20000+(128+i)*24 if i<16 else 0)
    if n%4==1:
        actor=P+0x30000+actor_bucket(address)*0x8a8;v(actor,'<B',1);fill(data,actor+8,bytes(data[offset(P+chosen*0x80):offset(P+chosen*0x80)+0x80]))
        if n%8==1:v(actor+0x28,'<I',0x7777)
    query=keys[n%144] if op==4 else address if n%4 else 0
    v(P+0x110000,'<QIIiI',query,n%129,chosen,[0,5,87][n//3%3],0);v(P+0x110040,'<B',0x55);v(P+0x110048,'<Q',0x1234)
    return data
for op in ([a.op] if a.op is not None else range(6)):
    for n in range(a.count):test(op,new(op,n),f'{names[op]}-{n}')
if a.op in [None,0]:
    for label,status,hashed,role,special in [('persist-success',0,0xabcdef01,2,0),('persist-failure',5,0xabcdef01,2,0),('persist-unchanged',0,0x11223344,2,0),('persist-zero',0,0,2,0),('not-self',0,0xabcdef01,1,0),('special-identity',0,0xabcdef01,2,1)]:
        packet=new(0,67);node=P+67*0x80;identity=P+0x10000+134*0x1a0
        for address,fmt,value in [(B+0x2a6e64,'<I',1),(B+0x2a6e48,'<i',5),(B+0x2a5d08,'<I',10),(node+0x11,'<B',1),(node+0x1b,'<B',0),(node+0x19,'<B',0),(node+0x13,'<B',special),(node+0x40,'<B',role),(node+0x38,'<Q',keys[134]),(identity+8,'<I',10),(identity+12,'<B',1),(identity+0x124,'<I',hashed),(P+0x110010,'<i',status)]:write(packet,address,fmt,value)
        result=test(0,packet,label)
        if label=='persist-success':
            write(result,B+0x2a6e64,'<I',1);write(result,B+0x2a6e4c,'<I',3);test(0,result,'persist-success-repeat-suppressed')
finish()
