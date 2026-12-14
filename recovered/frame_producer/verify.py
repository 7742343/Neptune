"""EB2 only: full 47E8 and 3CAC originals, with explicit clock/business/OS boundaries."""
import argparse
import ctypes as C
import datetime
import hashlib
import json
from pathlib import Path
import random
import socket
import struct
import sys

assert socket.gethostname().upper() == 'PC-20260922EB2'
sys.path.insert(0, r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X

p=argparse.ArgumentParser()
for name in ['image','probe','output']:p.add_argument('--'+name,type=Path,required=True)
a=p.parse_args();a.output.mkdir(exist_ok=False)
raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
B,A,S=0x140000000,0x7e000000000,0x7f000000000
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
for address,size in [(B,(len(raw)+4095)&~4095),(A,0x10000),(S,0x100000)]:u.mem_map(address,size)
u.mem_write(B,raw)
for slot,target in [(0x10b1a8,A+0x100),(0x10b200,A+0x200),(0x10b208,A+0x300)]:u.mem_write(B+slot,struct.pack('<Q',target))
mask=(1<<64)-1
def reg(name):return u.reg_read(getattr(X,'UC_X86_REG_'+name.upper()))
def setreg(name,value):u.reg_write(getattr(X,'UC_X86_REG_'+name.upper()),value&mask)
def put(rva,fmt,*values):u.mem_write(B+rva,struct.pack(fmt,*values))
def get(rva,fmt):return struct.unpack(fmt,u.mem_read(B+rva,struct.calcsize(fmt)))[0]
def ret(value=0):
    setreg('rax',value);sp=reg('rsp');pc=struct.unpack('<Q',u.mem_read(sp,8))[0];setreg('rsp',sp+8);setreg('rip',pc)

events=[];tick=0;step=0;kind=0;limit=0;signals=0;done=False
def hook(_,pc,size,unused):
    global tick,signals,done
    rva=pc-B
    if pc==A+0x800:done=True;u.emu_stop();return
    if rva==0xb270c:
        value=tick;tick=(tick+step)&mask;events.append((1,value,0));ret(value);return
    if rva==0x54a28:
        events.append((2,get(0x2876b8,'<Q'),get(0x2876c0,'<Q')));ret();return
    if pc==A+0x100:
        events.append((3,reg('rcx'),get(0x2876c0,'<Q')));signals+=1
        if kind and signals>=limit:put(0x2e86cc,'<I',0)
        ret(1);return
    if pc==A+0x200:events.append((4,0,0));ret(mask-1);return
    if pc==A+0x300:events.append((5,reg('rcx'),reg('rdx')));ret(1);return
    if not (0x47e8<=rva<0x48ff or 0x3cac<=rva<0x3d29):
        raise AssertionError(('unknown original flow',hex(pc),events[-4:]))
u.hook_add(U.UC_HOOK_CODE,hook)

def original(packet,state):
    global events,tick,step,kind,limit,signals,done
    kind,limit,enabled,csr,tick,step,event,mode,active,target,frame=struct.unpack('<4IqqQBBB5xq',packet)
    tick&=mask;events=[];signals=0;done=False
    for name in ['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:setreg(name,0)
    setreg('rsp',S+0x80000);setreg('mxcsr',csr);setreg('eflags',0x202);u.mem_write(S+0x80000,struct.pack('<Q',A+0x800))
    words=struct.unpack('<14Q',state)
    for rva,value in zip([0x2876b8,0x2876b0,0x209010,0x209018,0x28dbf8],words[:5]):put(rva,'<Q',value)
    u.mem_write(B+0x28dc00,state[40:104]);put(0x2876c0,'<Q',words[13]);put(0x2e86e0,'<Q',event)
    put(0x2e86cc,'<I',enabled);put(0x2e86c8,'<B',mode);put(0x2e8203,'<B',active);put(0x28eff3,'<B',target);put(0x2e7f60,'<q',frame)
    u.emu_start(B+(0x3cac if kind else 0x47e8),0,count=100000)
    assert done
    values=[get(rva,'<Q') for rva in [0x2876b8,0x2876b0,0x209010,0x209018,0x28dbf8]]
    result=struct.pack('<5Q',*values)+bytes(u.mem_read(B+0x28dc00,64))+struct.pack('<Q',get(0x2876c0,'<Q'))
    return result,list(events),reg('mxcsr'),get(0x2e86cc,'<I')

lib=C.CDLL(str(a.probe));probe=lib.producer_probe;probe.argtypes=[C.c_void_p,C.c_void_p,C.c_void_p];probe.restype=C.c_int
def native(packet,state):
    args=C.create_string_buffer(packet);data=C.create_string_buffer(state);out=C.create_string_buffer(6160)
    assert probe(args,data,out)==0
    count,csr,enabled,result=struct.unpack_from('<4I',out.raw);assert result==0
    log=[struct.unpack_from('<3Q',out.raw,16+24*i) for i in range(count)]
    return data.raw[:112],log,csr,enabled

rng=random.Random(0x47e83cac);rows=[];failures=[];event_count=0
def check(packet,state,label):
    global event_count
    expected=original(packet,state);actual=native(packet,state);ok=expected==actual
    rows.append({'id':label,'match':ok,'events':len(expected[1])});event_count+=len(expected[1])
    if not ok:
        failures.append({'id':label,'input':packet.hex(),'state':state.hex(),'expected':[expected[0].hex(),*expected[1:]],'actual':[actual[0].hex(),*actual[1:]]})
        finish();raise SystemExit(1)
def finish():
    report={'status':'FAIL' if failures else 'PASS','cases':len(rows),'mismatches':len(failures),'events':event_count,
        'original_functions':['47E8','3CAC'],'original_algorithms_replaced':False,'business_54A28_recovered':False,
        'boundaries':['B270C clock values','54A28 call observation only','SetEvent','GetCurrentThread','SetThreadPriority'],
        'real_concurrency':False,'whole_application':False,'execution_vm':socket.gethostname(),'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),
        'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),
        'source_identity':{p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in Path(__file__).parent.iterdir() if p.is_file()}}
    for name,value in [('verification-producer.json',report),('runs.json',rows),('failures.json',failures)]:
        (a.output/name).write_text(json.dumps(value,indent=2)+'\n',encoding='utf-8')
    print(json.dumps(report),flush=True)
def signed(value):return C.c_int64(value).value
for i in range(576):
    state=rng.randbytes(112)
    packet=struct.pack('<4IqqQBBB5xq',0,0,rng.getrandbits(32),0x1f80|(i%4)*0x2000,
        signed(rng.getrandbits(64)),1200,rng.getrandbits(64),[0,1,2,255][i%4],[0,1,128][(i//4)%3],[0,1,2,255][(i//12)%4],signed(rng.getrandbits(64)))
    check(packet,state,'step-'+str(i))
for i in range(96):
    enabled=[0,1,2,0xffffffff][i%4];count=1+i%5
    packet=struct.pack('<4IqqQBBB5xq',1,count,enabled,0x1f80|((i//4)%4)*0x2000,
        100000,1200,0x12340000+i,2,[0,1][(i//2)%2],[0,1,2][(i//3)%3],0)
    check(packet,rng.randbytes(112),'worker-'+str(i))
finish()
