"""EB2-only differential: selection region, six visitors and local profile."""
from pathlib import Path
import argparse,ctypes as C,datetime,hashlib,json,random,socket,struct,sys,time
if socket.gethostname().upper()!='PC-20260922EB2':raise SystemExit('Verified EB2 only')
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for name in ['image','probe','output']:p.add_argument('--'+name,type=Path,required=True)
p.add_argument('--count',type=int,default=512)
a=p.parse_args();a.output.mkdir(exist_ok=False);raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
B,P,S,T=0x140000000,0x7e000000000,0x7f000000000,0x7d000000000;M=(1<<64)-1
lib=C.CDLL(str(a.probe));schema=lib.actor_selection_schema;probe=lib.actor_selection_probe
schema.argtypes=[C.c_void_p];schema.restype=C.c_uint32;probe.argtypes=[C.c_void_p];probe.restype=None
triples=(C.c_uint64*256)();number=schema(triples);fields=[tuple(triples[i*3:i*3+3]) for i in range(number)];packet_size=max(n+off for _,n,off in fields)
def offset(address):
    for start,size,off in fields:
        if start<=address<start+size:return off+address-start
    raise KeyError(hex(address))
def write(packet,address,fmt,*values):struct.pack_into(fmt,packet,offset(address),*values)
def fill(packet,address,blob):off=offset(address);packet[off:off+len(blob)]=blob
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
for address,size in [(B,(len(raw)+4095)&~4095),(P,0x70000),(S,0x100000),(T,4096)]:u.mem_map(address,size)
u.mem_write(B,raw)
def reg(name,value=None):
    rid=getattr(X,'UC_X86_REG_'+name.upper())
    if value is None:return u.reg_read(rid)
    u.reg_write(rid,value&((1<<128)-1))
def get(address,fmt):return struct.unpack(fmt,u.mem_read(address,struct.calcsize(fmt)))[0]
def put(address,fmt,*values):u.mem_write(address,struct.pack(fmt,*values))
def ret(value=0):sp=reg('rsp');reg('rip',get(sp,'<Q'));reg('rsp',sp+8);reg('rax',value)
starts=[0x56396,0x338cc,0x338fc,0x33928,0x33978,0x339b4,0x32d58,0x1a368,0x1a3c4]
names=['selection','count','address','identity','camera','fallback_camera','nearest','profile_active','profile_update']
ranges=[(0x56396,0x56570),(0x338cc,0x339ed),(0x32d58,0x32dcd),(0x72c84,0x72d54),(0x53f54,0x53f90),(0x6a540,0x6a580),(0x6a6a8,0x6a6f6),(0x1a368,0x1a484)]
state={};rows=[];failures=[];visited=set();counts={n:0 for n in names};start=time.monotonic()
def hook(emu,pc,size,user):
    if pc in [T,B+0x56570,B+0x56386]:
        state['returned']=True
        if state['mode']==0:put(P+0x60008,'<Q',pc==B+0x56570)
        elif state['mode'] in [2,3,4,5]:put(P+0x60008,'<Q',reg('rax')&255)
        emu.emu_stop();return
    if pc==B+0x1ddc4:
        assert reg('rcx')==0 and reg('rdx')==0 and reg('r8')==0 and reg('r9')==0 and get(reg('rsp')+40,'<Q')==0 and get(reg('rsp')+48,'<B')==0
        put(P+0x60010,'<Q',get(P+0x60010,'<Q')+1);ret();return
    if any(B+lo<=pc<B+hi for lo,hi in ranges):visited.add(pc-B);return
    state['unknown']=hex(pc);emu.emu_stop()
def fault(emu,access,address,size,value,user):state['fault']={'pc':hex(reg('rip')),'address':hex(address),'access':access,'size':size};return False
u.hook_add(U.UC_HOOK_BLOCK,hook);u.hook_add(U.UC_HOOK_MEM_INVALID,fault)
def bucket(key):return (((((key>>3)*0x397f4a7c15)&M)>>32)&127)
keys=[]
for i in range(144):
    key=0x10000+(0x100000 if i>=128 else 0)
    while bucket(key)!=i%128:key+=8
    keys.append(key)
def fb(value):return struct.unpack('<I',struct.pack('<f',value))[0]
def make(mode,n):
    packet=bytearray(packet_size);rng=random.Random(0x56396+mode*10000+n)
    def w(r,fmt,*v):write(packet,B+r,fmt,*v)
    def v(address,fmt,*values):write(packet,address,fmt,*values)
    generation=[0,1,2,10,0xffffffff][n//3%5]
    w(0x2a5d80,'<Q',P);w(0x2a5d78,'<Q',P+0x10000);w(0x2a5d08,'<I',generation)
    text='Name\u4f60\u597d\n "A"\x1f\x7f\u00ffZ\0'.encode('utf-16-le')
    for i in range(144):
        node=P+i*0x1a0;v(node,'<QI',keys[i],(generation-[0,1,2][(n+i)%3])&0xffffffff);v(node+12,'<B',(n+i)%4!=0);v(node+0x124,'<I',0x1000+i);fill(packet,node+0xd0,text)
        v(node+0x198,'<Q',P+(128+i)*0x1a0 if i<16 else 0)
        small=P+0x10000+i*24;v(small,'<IIQQ',i if i else 128,0x55555555,P+(i%144)*0x1a0 if (n+i)%5 else 0,P+0x10000+(128+i)*24 if i<16 else 0)
    w(0x2a5f30+0x124,'<I',0x12345678);fill(packet,B+0x2a5f30+0xd0,text);fill(packet,P+0x20000,text)
    actors=P+0x30000;w(0x2a6fd8,'<Q',actors)
    for i in range(80):
        actor=actors+i*0x8a8
        v(actor,'<B',int((n+i)%5!=0));v(actor+8,'<Q',0x4000000+i*0x1000);v(actor+0x28,'<I',i+1);v(actor+0x40,'<Q',keys[i] if i%3 else 0)
        v(actor+0x89,'<BBB',int((n+i)%4!=0),int((n+i)%3!=0),int((n+i)%2!=0));v(actor+0x160,'<QI',0x4000000+(i+1)*0x1000,int((n+i)%3==0))
        v(actor+0x368,'<3f',*[rng.uniform(-100,100) for _ in range(3)]);v(actor+0x8a0,'<Q',actors+(64+i)*0x8a8 if i<16 else 0)
    w(0x2a6fe0,'<Q',actors+(n%80)*0x8a8 if n%11==0 else 0);w(0x287687,'<B',n%2);w(0x28769c,'<B',n%3);w(0x2a5485,'<B',0x88)
    w(0x2a6d98,'<Q',0x4000000+(n%80)*0x1000 if n%5 in [0,1] else 0)
    w(0x2a5cc4,'<I',0 if n%4==0 else 0x12345678 if n%7==0 else 0x1000+n%80)
    clock=0x4000000+(n%80)*0x1000 if n%6 else 0
    w(0x2876d8,'<Q',clock);w(0x2a64c0,'<Q',clock if n%6==1 else 0x9000000 if n%9==0 else 0);w(0x2a7a98,'<Q',0 if n%3 else 0x1234)
    w(0x2876e0,'<3f',*[rng.uniform(-100,100) for _ in range(3)]);w(0x2a7aa0,'<I',[fb(0),fb(50),fb(10000),0x7f7fffff,0x7f800000,0xff800000,0x7fc12345][n%7])
    w(0x2a676c,'<3I',*[rng.choice([0,1,0x7fffffff,0xffffffff]) for _ in range(3)]);w(0x2a70e8,'<Q',B+0x2a5f30)
    now=[0,1,4999,5000,5001,6000,10000,0x7fffffffffffffff,0x8000000000000000,0xffffffffffffffff][n%10]
    w(0x2876b0,'<Q',now);w(0x2a4908,'<Q',rng.choice([0,1,5000,0xffffffffffffffff]));w(0x2a4910,'<I',rng.choice([0,0x12345678,0x1000+n%80]));w(0x28f10c,'<I',0x1000+n%80 if n%3 else 0)
    fill(packet,B+0x28f110,rng.randbytes(64));w(0x28f150,'<BB',n%3,n%255)
    if n%16==7:
        for i in range(80):v(actors+i*0x8a8+0x89,'<B',0)
        w(0x2a6fe0,'<Q',0)
    if n%16==8:
        w(0x2a6fe0,'<Q',0);w(0x2a6d98,'<Q',0);w(0x2a5cc4,'<I',0);w(0x2876d8,'<Q',0);w(0x2a64c0,'<Q',0)
    if n%17==0:v(actors+(n%80)*0x8a8+0x368,'<I',0x7fc12345)
    index=n%80 if mode<7 else n%3
    if mode==8:
        index=0;w(0x2a5cc4,'<I',n%4);w(0x2a4910,'<I',n%4 if n%3 else 5);w(0x28f10c,'<I',n%4 if n%5 else 8)
    v(P+0x60000,'<IIQQ',mode,index,0x55,0)
    return packet
for mode in range(9):
    for index in range(a.count):
        packet=make(mode,index);state.clear();state.update(returned=False,mode=mode)
        for address,size,off in fields:u.mem_write(address,bytes(packet[off:off+size]))
        for name in ['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:reg(name,0)
        for i in range(16):reg('xmm'+str(i),0)
        reg('rsp',S+0x80008);reg('rbp',S+0x70000);reg('r12',1);reg('eflags',0x202);reg('mxcsr',0x1f80);put(reg('rsp'),'<Q',T)
        actor_index=get(P+0x60004,'<I')
        if mode in range(1,7):reg('rcx',P+0x30000+actor_index*0x8a8)
        elif mode==7:reg('rcx',actor_index)
        elif mode==8:reg('rcx',get(B+0x2a5cc4,'<I'));reg('rdx',P+0x20000);reg('r8',get(B+0x2876b0,'<Q'))
        error=None
        try:u.emu_start(B+starts[mode],0,count=100000)
        except (U.UcError,AssertionError) as exc:error=str(exc)
        expected=bytearray(packet)
        for address,size,off in fields:expected[off:off+size]=u.mem_read(address,size)
        actual=C.create_string_buffer(bytes(packet));probe(actual);observed=actual.raw[:packet_size]
        match=state['returned'] and not error and expected==observed;rows.append({'mode':names[mode],'id':index,'match':bool(match)});counts[names[mode]]+=1
        if not match:
            differences=[]
            for address,size,off in fields:
                left,right=expected[off:off+size],observed[off:off+size]
                if left!=right:
                    at=[i for i,(x,y) in enumerate(zip(left,right)) if x!=y]
                    differences.append({'address':hex(address),'bytes':len(at),'first':[{'offset':hex(i),'original':left[i:i+16].hex(),'recovered':right[i:i+16].hex()} for i in at[:10]]})
            failures.append({'mode':names[mode],'id':index,'state':dict(state),'error':error,'fields':differences});(a.output/'failed-input.bin').write_bytes(packet);break
        if len(rows)%256==0:print(json.dumps({'completed':len(rows),'mismatches':len(failures),'mode':names[mode]}),flush=True)
    if failures:break
result={'status':'PASS' if not failures and len(rows)==a.count*9 else 'FAIL','cases':len(rows),'planned':a.count*9,'mismatches':len(failures),'counts':counts,
        'original_identity_and_visitors_executed':True,'sharing_reset_boundary_only':True,'vm':socket.gethostname(),'seconds':time.monotonic()-start,'image_sha256':digest,
        'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'source_identity':{name:hashlib.sha256((Path(__file__).parent/name).read_bytes()).hexdigest() for name in ['actor_selection.hpp','actor_selection.cpp','actor_selection_probe.cpp','verify_actor_selection.py']},
        'whole_54a28':False,'real_game_or_dma':False,'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'visited_blocks':sorted(map(hex,visited))}
for name,value in [('verification-actor-selection.json',result),('runs.json',rows),('failures.json',failures),('schema.json',fields)]:
    (a.output/name).write_text(json.dumps(value,indent=2)+'\n',encoding='utf-8')
print(json.dumps({k:v for k,v in result.items() if k!='visited_blocks'}),flush=True);raise SystemExit(0 if result['status']=='PASS' else 1)
