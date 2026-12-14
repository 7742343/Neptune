"""EB2-only sequencing oracle for [54C77,55953), not whole application.

Every called producer/consumer and the four inline object fragments are
explicit boundary models here. Their real code is linked separately into
neptune_business_cycle, and their existing differential evidence is retained.
This suite checks dispatch order, live current-task reload, count assignment
and reset, zero-pass skips, write/read selection, and unconditional finish.
"""
from pathlib import Path
import argparse,ctypes as C,hashlib,json,random,socket,struct,sys
if socket.gethostname().upper()!='PC-20260922EB2':raise SystemExit('Verified EB2 only')
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for n in ['image','probe','output']:p.add_argument('--'+n,type=Path,required=True)
p.add_argument('--count',type=int,default=4096)
a=p.parse_args();a.output.mkdir(exist_ok=False)
raw=a.image.read_bytes();assert hashlib.sha256(raw).hexdigest()=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
B,S,T=0x140000000,0x7f000000000,0x7d000000000
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
for addr,size in [(B,(len(raw)+4095)&~4095),(S,0x100000),(T,4096)]:u.mem_map(addr,size)
u.mem_write(B,raw)
lib=C.CDLL(str(a.probe));probe=lib.cycle_sequence;probe.argtypes=[C.c_void_p,C.c_void_p,C.c_void_p];probe.restype=C.c_uint32
def reg(name):return u.reg_read(getattr(X,'UC_X86_REG_'+name.upper()))
def sr(name,value):u.reg_write(getattr(X,'UC_X86_REG_'+name.upper()),value)
def get(r,fmt):return struct.unpack(fmt,u.mem_read(B+r,struct.calcsize(fmt)))[0]
def put(r,fmt,*v):u.mem_write(B+r,struct.pack(fmt,*v))
def ret(value=0):sp=reg('rsp');sr('rip',struct.unpack('<Q',u.mem_read(sp,8))[0]);sr('rsp',sp+8);sr('rax',value)
prepare=[struct.unpack_from('<Q',raw,0x16f3a0+i*8)[0]-B for i in range(14)]
consume=[struct.unpack_from('<Q',raw,0x16f410+i*8)[0]-B for i in range(14)]
inline={0x54ce1:0x54ff0,0x55130:0x55496,0x554b9:0x5564d,0x55695:0x55929}
normal={0x5164c,0xe963c,0x748d8,0x48458,0x696cc,0x69524,0x6a410,0x744cc,0x49c40,0x49948,0x49b2c,0x4a0d8,0xe784c,0xe77fc,0xe76e4,0xe9840,0x7497c,0x48548,0x69864,0x6963c,0x6a4d0,0x74568,0x49e94,0x499c4,0x49be0,0x4a468,0x697a4,0x695f4,0x69890,0x6967c,0x4c570}
events=[];state={};cfg=();runs=[];failures=[]
def event(rva,arg0=0,arg1=0):
    initial,peripheral,first,second,current,consume_current,mode_a,mode_b,mutate=cfg
    count=get(0x287698,'<I');events.extend([rva,count,get(0x2a5499,'<B'),get(0x287685,'<H'),arg0,arg1])
    if rva==0x5164c:put(0x287698,'<I',(count+42)&0xffffffff);put(0x2a5499,'<B',current)
    if rva==0x748d8:put(0x287698,'<I',(count+first)&0xffffffff)
    if rva==0x697a4:put(0x287698,'<I',(count+second)&0xffffffff)
    if rva==0x32fb8 and mutate&1:put(0x287685,'<BB',get(0x287685,'<B')^1,get(0x287686,'<B')^1)
    if 0x100000<=rva<0x10000e and mutate&2:put(0x2a5499,'<B',15)
    if rva in [0xe784c,0xe77fc]:
        if state['executions']==0 and consume_current!=255:put(0x2a5499,'<B',consume_current)
        state['executions']+=1
    if 0x110000<=rva<0x11000e and mutate&4:put(0x2a5499,'<B',15)
    if rva==0x4c570:put(0x2a5499,'<B',15)
def hook(emu,pc,size,user):
    rva=pc-B
    if rva in inline:event(rva);sr('rip',B+inline[rva]);return
    if rva==0x72c84:event(rva);event(reg('rcx')-B);ret();return
    if rva in prepare:event(0x100000+prepare.index(rva));ret();return
    if rva in consume:event(0x110000+consume.index(rva));ret();return
    if rva in normal:
        arg0=123 if rva==0x5164c else reg('rdx') if rva==0xe963c else reg('rcx') if rva==0xe9840 else reg('edx') if rva in [0xe784c,0xe76e4] else 0
        event(rva,arg0,reg('r8d') if rva==0xe76e4 else 0)
        ret(cfg[1] if rva==0xe963c else 0);return
    if 0x54c77<=rva<0x55953:return
    state['unknown']=hex(pc);emu.emu_stop()
u.hook_add(U.UC_HOOK_CODE,hook)
def finish():
    result={'status':'FAIL' if failures else 'PASS','cases':len(runs),'mismatches':len(failures),'scope':'54C77..55953 boundary-sequence differential only','execution_vm':socket.gethostname(),'source_identity':{n:hashlib.sha256((Path(__file__).parent/n).read_bytes()).hexdigest() for n in ['cycle.hpp','cycle.cpp','sequence_probe.cpp','verify_cycle.py']},'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'called_business_bodies_are_explicit_test_models':True,'whole_54a28':False,'complete_application':False}
    for n,v in [('verification-cycle.json',result),('runs.json',runs),('failures.json',failures)]: (a.output/n).write_text(json.dumps(v,indent=2)+'\n',encoding='utf-8')
    print(json.dumps(result),flush=True)
rng=random.Random(0x54c7755953)
for i in range(a.count):
    cfg=(rng.getrandbits(32),rng.choice([0,1,2,0xffffffff]),rng.choice([0,1,2,0xffffffff]),rng.choice([0,0,1,2,0xffffffff]),rng.choice(list(range(14))+[15]),rng.choice(list(range(14))+[15,255]),rng.randrange(2),rng.randrange(2),rng.randrange(8))
    packet=struct.pack('<IIIIBBBBI',*cfg);events.clear();state.clear();state['executions']=0
    put(0x287698,'<I',cfg[0]);put(0x2a5499,'<B',15);put(0x287685,'<BB',cfg[6],cfg[7]);put(0x2876b0,'<qq',123,456)
    for n in ['rax','rbx','rcx','rdx','rsi','rdi','r8','r9','r10','r11','r12','r13','r14','r15']:sr(n,0)
    sr('rsp',S+0x70008);sr('rbp',S+0x80000);sr('r12',1);sr('eflags',0x202);sr('mxcsr',0x1f80)
    error=None
    try:u.emu_start(B+0x54c77,B+0x55953,count=10000)
    except U.UcError as exc:error=str(exc)
    expected=[get(0x287698,'<I'),get(0x2a5499,'<B'),get(0x287685,'<B'),get(0x287686,'<B')]
    actual=(C.c_uint64*4)();out=(C.c_uint64*4096)();n=probe(C.create_string_buffer(packet),out,actual)
    match=reg('rip')==B+0x55953 and not error and expected==list(actual) and events==list(out[:n])
    runs.append({'id':i,'match':match,'configuration':cfg,'events':len(events)//6})
    if not match:
        failures.append({'id':i,'configuration':cfg,'state':dict(state),'pc':hex(reg('rip')),'error':error,'expected':expected,'actual':list(actual),'original_events':events[:],'recovered_events':list(out[:n])});finish();raise SystemExit(1)
finish()
