"""EB2 original 47B24 and [55953,55AC5), real reconstructed key/notification consumers."""
from pathlib import Path
import argparse,ctypes as C,datetime,hashlib,json,random,socket,struct,sys,time
if socket.gethostname().upper()!='PC-20260922EB2':raise SystemExit('Verified EB2 only')
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for name in ['image','probe','output']:p.add_argument('--'+name,type=Path,required=True)
p.add_argument('--count',type=int,default=256)
a=p.parse_args();a.output.mkdir(exist_ok=False);raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
B,P,S,T=0x140000000,0x7e000000000,0x7f000000000,0x7d000000000;M=(1<<64)-1
lib=C.CDLL(str(a.probe));schema=lib.business_hotkeys_schema;probe=lib.business_hotkeys_probe
schema.argtypes=[C.c_void_p];schema.restype=C.c_uint32;probe.argtypes=[C.c_void_p,C.c_void_p,C.c_void_p];probe.restype=C.c_uint32
triples=(C.c_uint64*256)();number=schema(triples);fields=[tuple(triples[i*3:i*3+3]) for i in range(number)];packet_size=max(n+off for _,n,off in fields)
def offset(address):
    for start,size,off in fields:
        if start<=address<start+size:return off+address-start
    raise KeyError(hex(address))
def write(packet,address,fmt,*values):struct.pack_into(fmt,packet,offset(address),*values)
def read(packet,address,fmt):return struct.unpack_from(fmt,packet,offset(address))[0]
def fill(packet,address,blob):off=offset(address);packet[off:off+len(blob)]=blob
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
for address,size in [(B,(len(raw)+4095)&~4095),(P,0x10000),(S,0x100000),(T,4096)]:u.mem_map(address,size)
u.mem_write(B,raw);u.mem_write(T,b'\xc3'*4096)
def reg(name,value=None):
    rid=getattr(X,'UC_X86_REG_'+name.upper())
    if value is None:return u.reg_read(rid)
    u.reg_write(rid,value&((1<<128)-1))
def get(address,fmt):return struct.unpack(fmt,u.mem_read(address,struct.calcsize(fmt)))[0]
def put(address,fmt,*values):u.mem_write(address,struct.pack(fmt,*values))
def ret(value=0):sp=reg('rsp');reg('rip',get(sp,'<Q'));reg('rsp',sp+8);reg('rax',value&M)
def text_at(address):
    if not address:return []
    assert B<=address<B+len(raw)
    result=[]
    for i in range(128):
        value=get(address+i*2,'<H')
        if not value:return result
        result.append(value)
    raise AssertionError('unterminated message')
state={};visited=set()
def hook(emu,pc,size,user):
    if pc==T or pc in [B+0x55ac5,B+0x67124,B+0x69458]:
        state['returned']=True
        if state['mode']:put(P+4,'<I',pc-B)
        emu.emu_stop();return
    if pc==T+16:
        key=C.c_int32(reg('rcx')).value;state['events'] += [0,key];ret(get(P+0x100+key*2,'<H'));return
    if pc==B+0xa77a0:
        text=text_at(reg('rcx'));state['events'] += [1,state['notices'],len(text),*text];state['notices']+=1;ret();return
    if any(B+lo<=pc<B+hi for lo,hi in [(0x47b24,0x48181),(0x55953,0x55ac5),(0xeafec,0xeb098)]):visited.add(pc-B);return
    state['unknown']=hex(pc);emu.emu_stop()
def fault(emu,access,address,size,value,user):state['fault']={'pc':hex(reg('rip')),'address':hex(address),'access':access,'size':size};return False
u.hook_add(U.UC_HOOK_BLOCK,hook);u.hook_add(U.UC_HOOK_MEM_INVALID,fault)
key_rvas=[0x2a61b6,0x2a61b2,0x2a61b4,0x2a60e0,0x2a61a2,0x2a627e,0x2a6288,0x2a628c,0x2a60e2,0x2a621a,0x2a614e,0x2a615c]
key_choices=[0,1,4,0x10,0x23,0x61,0xa3,0xa5,254,255,256,0x7fff,0x8000,0xffff]
def make(mode,n):
    rng=random.Random(0x47b24+mode*10000+n);packet=bytearray(rng.randbytes(packet_size))
    def w(r,fmt,*v):write(packet,B+r,fmt,*v)
    for r in [0x2a75a4,0x2a75a6,0x20ad58,0x20ad59,0x2a75ce,0x2a75d0,0x2a49c3,0x2a49c4,0x2a75d4,0x2a75d5,0x2a75a5,0x2a75a7,0x2a75cd,0x2a75c8,0x2a75c9,0x2a75ca,0x2a75cb,0x2a75cc,0x2a75cf,0x2a75d1,0x2a75d2,0x2a75d3]:w(r,'<B',rng.choice([0,0,0,1,2,255]))
    for r in key_rvas:w(r,'<H',rng.choice(key_choices) if n%3 else 0xa5 if n%2 else 0x61)
    w(0x2e8204,'<B',n%5==0);w(0x28eff1,'<B',n%4!=0);w(0x287681,'<B',n%3==0);w(0x28eff4,'<i',[0,1,-1,12][n%4]);w(0x2a75c0,'<Q',0)
    w(0x2a7910,'<Q',rng.choice([0,1,999,1000,1001,M,1<<63]));w(0x2a7570,'<Q',B+0x2a7540);w(0x2a754c,'<I',[0,20,255][n%3])
    w(0x28f070,'<I',[0,1,2,4,8,0x20,0x2000000,0x4000000][n%8]);w(0x2a6498,'<Q',0 if n%7==0 else 0x4000000);w(0x2a64b8,'<Q',0 if n%11==0 else 0x5000000)
    for r in [0x2a61a0,0x2a61a4,0x2a61a5,0x2a66c0,0x2a655a,0x2a6761]:w(r,'<B',rng.randrange(3))
    write(packet,P,'<II',mode,0x12345678)
    return packet,rng
start=time.monotonic();rows=[];failures=[];notice_count=0;key_count=0
for mode in range(2):
    for index in range(a.count):
        packet,rng=make(mode,index);initial=rng.choice([0,1,M-2000,(1<<63)-1000]);saved=bytes(packet)
        for step,delta in enumerate([0,1,999,1000,1001,2000,2001,6000000]):
            write(packet,B+0x2876b0,'<Q',(initial+delta)&M);samples=[bytearray(64) for _ in range(3)];async_values=[0]*256
            keys={read(packet,B+r,'<H') for r in key_rvas}|{0xa3,0xa5}
            for key in keys:
                if not 1<=key<255:continue
                down=step in [1,2,3,4,6,7]
                if index%3!=0:async_values[key]=0x8000 if down else 0
                if index%3!=1:
                    for sample in samples:
                        if down:sample[key>>2]|=1<<((key&3)*2)
            if index%7==0:samples[1][rng.randrange(64)]^=0x55
            fill(packet,B+0x5eafd0,b''.join(samples));write(packet,P+0x100,'<256H',*async_values)
            state.clear();state.update(returned=False,mode=mode,events=[],notices=0)
            for address,size,off in fields:u.mem_write(address,bytes(packet[off:off+size]))
            put(B+0x10b620,'<Q',T+16)
            for name in ['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:reg(name,0)
            for i in range(16):reg('xmm'+str(i),0)
            reg('rsp',S+0x80008);reg('rbp',S+0x70000);reg('r12',1);reg('eflags',0x202);reg('mxcsr',0x1f80);put(reg('rsp'),'<Q',T)
            error=None
            try:u.emu_start(B+[0x47b24,0x55953][mode],0,count=100000)
            except (U.UcError,AssertionError) as exc:error=str(exc)
            expected=bytearray(packet)
            for address,size,off in fields:expected[off:off+size]=u.mem_read(address,size)
            actual=C.create_string_buffer(bytes(packet));events=(C.c_uint32*2048)();last=(C.c_uint16*128)();words=probe(actual,events,last);observed=bytearray(actual.raw[:packet_size])
            original_pointer=read(expected,B+0x2a75c0,'<Q');expected_text=text_at(original_pointer)
            actual_text=[]
            for value in last:
                if not value:break
                actual_text.append(value)
            if actual_text:write(observed,B+0x2a75c0,'<Q',original_pointer)
            else:actual_text=text_at(read(observed,B+0x2a75c0,'<Q'))
            event_list=list(events[:words]);match=state['returned'] and not error and expected==observed and expected_text==actual_text and state['events']==event_list
            rows.append({'mode':mode,'id':index,'step':step,'match':bool(match),'notices':state['notices']});notice_count+=state['notices'];key_count+=sum(1 for j in state['events'] if j==0)
            if not match:
                differences=[]
                for address,size,off in fields:
                    left,right=expected[off:off+size],observed[off:off+size]
                    if left!=right:
                        at=[i for i,(x,y) in enumerate(zip(left,right)) if x!=y]
                        differences.append({'address':hex(address),'bytes':len(at),'first':[{'offset':hex(i),'original':left[i:i+16].hex(),'recovered':right[i:i+16].hex()} for i in at[:10]]})
                failures.append({'mode':mode,'id':index,'step':step,'state':dict(state),'error':error,'fields':differences,'original_text':expected_text,'recovered_text':actual_text,'recovered_events':event_list});(a.output/'failed-input.bin').write_bytes(packet);(a.output/'sequence-initial.bin').write_bytes(saved);break
            packet=observed
        if failures:break
        if len(rows)%512==0:print(json.dumps({'completed':len(rows),'mismatches':len(failures),'notices':notice_count}),flush=True)
    if failures:break
result={'status':'PASS' if not failures and len(rows)==a.count*16 else 'FAIL','cases':len(rows),'planned':a.count*16,'mismatches':len(failures),'notifications':notice_count,
        'original_combined_key_executed':True,'recovered_actual_notification_queue':True,'boundaries':['GetAsyncKeyState','original A77A0 notification contents/order'],'literal_pointer_normalization':'compare original UTF16 text, not image address',
        'vm':socket.gethostname(),'seconds':time.monotonic()-start,'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),
        'source_identity':{name:hashlib.sha256((Path(__file__).parent/name).read_bytes()).hexdigest() for name in ['business_hotkeys.hpp','business_hotkeys.cpp','post_read_preamble.hpp','post_read_preamble.cpp','business_hotkeys_probe.cpp','verify_business_hotkeys.py','../object_task_stages/object_task_stages.hpp']},
        'whole_54a28':False,'real_game_or_dma':False,'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'visited_blocks':sorted(map(hex,visited))}
for name,value in [('verification-business-hotkeys.json',result),('runs.json',rows),('failures.json',failures),('schema.json',fields)]:
    (a.output/name).write_text(json.dumps(value,indent=2)+'\n',encoding='utf-8')
print(json.dumps({k:v for k,v in result.items() if k!='visited_blocks'}),flush=True);raise SystemExit(0 if result['status']=='PASS' else 1)
