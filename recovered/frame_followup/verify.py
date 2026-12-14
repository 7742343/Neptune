"""EB2 original instructions versus recovered per-frame request production."""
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

assert socket.gethostname().upper()=='PC-20260922EB2'
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for name in ['image','probe','output']:p.add_argument('--'+name,type=Path,required=True)
a=p.parse_args();a.output.mkdir(exist_ok=False)
raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
B,P,S,T=0x140000000,0x7e000000000,0x7f000000000,0x7d000000000
M=(1<<64)-1
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
for address,size in [(B,(len(raw)+4095)&~4095),(P,0x20000),(S,0x100000),(T,0x10000)]:u.mem_map(address,size)
u.mem_write(B,raw);u.mem_write(T,b'\xcc'*0x10000)
lib=C.CDLL(str(a.probe))
lib.frame_probe.argtypes=[C.c_uint32,C.c_void_p,C.c_void_p];lib.frame_probe.restype=C.c_uint32
lib.frame_schema.argtypes=[C.c_void_p];lib.frame_schema.restype=C.c_uint32
triples=(C.c_uint64*2048)();num=lib.frame_schema(triples)
fields=[tuple(triples[i*3:i*3+3]) for i in range(num)]
packet_size=max(off+size for address,size,off in fields)
def offset(address):
    for start,size,off in fields:
        if start<=address<start+size:return off+address-start
    raise KeyError(hex(address))
def reg(name):return u.reg_read(getattr(X,'UC_X86_REG_'+name.upper()))
def setreg(name,value):u.reg_write(getattr(X,'UC_X86_REG_'+name.upper()),value&M)
def put(addr,fmt,*values):u.mem_write(addr,struct.pack(fmt,*values))
def get(addr,fmt):return struct.unpack(fmt,u.mem_read(addr,struct.calcsize(fmt)))[0]
def write(data,address,fmt,*values):struct.pack_into(fmt,data,offset(address),*values)
def ret(value=0):
    sp=reg('rsp');pc=get(sp,'<Q');setreg('rax',value);setreg('rsp',sp+8);setreg('rip',pc)
def bit64(v):return (v+(1<<63))%(1<<64)-(1<<63)
def threshold(frame,mult,limit):return min(bit64(frame*mult),limit)
def bucket(address):return (((address>>3)*0xfffffff97f4a7c15&M)>>32)&15

events=[];done=False;calls=0
def hook(emu,pc,size,user):
    global done,calls
    if pc==T:done=True;emu.emu_stop();return
    if pc==T+0x100:
        h,address,size,out=reg('rcx'),reg('rdx'),reg('r8')&0xffffffff,reg('r9')
        read=get(reg('rsp')+40,'<Q');calls+=1
        events.extend([h,address,size,out,read,get(B+0x287698,'<I'),calls])
        mut,values,query,at,mutsize,output,result=struct.unpack('<QQQIIII',u.mem_read(P+0xf000,40))
        if at==calls and mutsize:u.mem_write(mut,struct.pack('<Q',values)[:mutsize])
        if output:
            u.mem_write(out,bytes(((address>>(i*8))^0xa5^i)&255 for i in range(min(size,4))))
            if read:put(read,'<I',size)
        ret(result);return
    if pc==B+0x109620:
        u.mem_write(reg('rcx'),bytes([reg('rdx')&255])*reg('r8'));ret(reg('rcx'));return
    if not any(B+lo<=pc<B+hi for lo,hi in ranges):raise RuntimeError(f'Unexpected instruction {pc:x}')
u.hook_add(U.UC_HOOK_CODE,hook)
rvas=[0x697a4,0x695f4,0x69890,0x6967c]
ends=[0x69861,0x69639,0x6992c,0x696c9]
names=['prepare_status','prepare_entity','consume_status','consume_entity']
ranges=list(zip(rvas,ends))+[(0xe7968,0xe79a8)]
for addr in [0x5eacc8,0x5eb1f0]:put(B+addr,'<Q',T+0x100)
rows=[];failures=[];counts={};event_count=0
def finish():
    result={'status':'FAIL' if failures else 'PASS','cases':len(rows),'mismatches':len(failures),'counts':counts,'requests':event_count,
        'execution_vm':socket.gethostname(),'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'image_sha256':digest,
        'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),
        'source_identity':{str(p.relative_to(Path(__file__).parent.parent)):hashlib.sha256(p.read_bytes()).hexdigest()
            for folder in [Path(__file__).parent,Path(__file__).parent.parent/'memory_batch'] for p in folder.iterdir() if p.is_file()},
        'original_algorithms':[f'{x:X}' for x in rvas]+['E7968'],
        'boundaries':['scatter prepare API with explicit returns and memory side effects'],
        'physical_dma':False,'real_vmm_io':False,'full_54A28':False,'whole_application':False}
    for name,value in [('verification-frame-followup.json',result),('runs.json',rows),('failures.json',failures),('schema.json',fields)]:
        (a.output/name).write_text(json.dumps(value,indent=2)+'\n',encoding='utf-8')
    print(json.dumps(result),flush=True)
def read_packet(data,addr,fmt):return struct.unpack_from(fmt,data,offset(addr))[0]

def test(op,packet,label):
    global done,calls,event_count
    for address,size,off in fields:u.mem_write(address,bytes(packet[off:off+size]))
    done=False;calls=0;events.clear()
    for name in ['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:setreg(name,0)
    setreg('eflags',2);setreg('mxcsr',read_packet(packet,P+0xf028,'<I'));setreg('rsp',S+0x80008);put(reg('rsp'),'<Q',T)
    if op==10:setreg('rcx',get(P+0xf010,'<Q'))
    u.emu_start(B+rvas[op],0,count=20000);assert done,'Instruction budget exhausted'
    if op==10:put(P+0xf028,'<I',reg('al'))
    expected=bytearray(packet_size)
    for address,size,off in fields:expected[off:off+size]=u.mem_read(address,size)
    data=C.create_string_buffer(bytes(packet));ev=(C.c_uint64*4096)();n=lib.frame_probe(op,data,ev)
    actual=data.raw[:packet_size];ev=list(ev[:n]);ok=expected==actual and events==ev
    rows.append({'id':label,'kind':names[op],'match':ok});counts[names[op]]=counts.get(names[op],0)+1;event_count+=calls
    if not ok:
        differences=[]
        for address,size,off in fields:
            if expected[off:off+size]!=actual[off:off+size]:differences.append({'address':hex(address),'original':expected[off:off+size].hex(),'recovered':actual[off:off+size].hex()})
        failures.append({'id':label,'input':packet.hex(),'fields':differences,'original_events':list(events),'recovered_events':ev})
        finish();raise SystemExit(1)
    return bytearray(actual)

rng=random.Random(0x697a469890)
floats=[0,0x80000000,1,0x80000001,0x3f800000,0xbf800000,0x42c7ffff,0x42c80000,0x42c80001,
        0x4983d5ff,0x4983d600,0x4983d601,0x4e6e6b28,0x4e6e6b27,0x7fc00123,0x7f800123,0x7f800000,0xff800000]
def new(n):
    d=bytearray(rng.randbytes(packet_size))
    def w(r,fmt,*v):write(d,B+r,fmt,*v)
    now=[0,1,1000,3000,12345,-1,(1<<63)-1,-(1<<63)][n%8]
    frame=[0,1,75000,75001,100000,-1,(1<<63)-1,1<<62][n//8%8]
    w(0x2876b8,'<q',now);w(0x209010,'<q',frame)
    w(0x2a7960,'<Q',(now-threshold(frame,2,150000)-[-1,0,1][n//2%3])&M)
    for i,r in enumerate([0x2a549b,0x2a549c,0x2a549f]):w(r,'<B',[0,1,2,255][(n//3+i)%4])
    for i,r in enumerate([0x2a64e0,0x2a64f0]):w(r,'<Q',[0,0x10000,M,rng.getrandbits(64)][(n+i)%4])
    w(0x287688,'<QII',0 if n%7==0 else 0x12345,n%2,n%2);w(0x287698,'<I',[0,1,0xfffffffe,0xffffffff][n%4])
    w(0x2a64b0,'<I',[0,1,0xffffffff,1000000,0x7fffffff,0x80000000][n%6]);w(0x2a64b4,'<I',n%3)
    for i,r in enumerate([0x2a6538,0x2a653c,0x2a6540,0x2a6510,0x2a6514]):w(r,'<I',floats[(n+i*3)%len(floats)])
    w(0x2a6e98,'<Q',P+0x100);w(0x2a6f70,'<Q',P+0x200);w(0x2a6ea8,'<Q',P+0x1000)
    w(0x2a6fe0,'<Q',P+0x6000);w(0x2a6788,'<Q',P+0x7000)
    for i in range(32):write(d,P+0x7010+i*24,'<Q',0)
    for i in range(8):write(d,P+0x100+8*i,'<Q',P+0x1000+i*0x160);write(d,P+0x200+8*i,'<Q',P+0x4000+i*0x90)
    write(d,P+0xf000,'<QQQIIIII',0,0,0,0,0,n%2,[0,1,0xffffffff][n%3],[0x1f80,0x9fc0,0x3f80,0x5f80,0x7f80][n%5])
    return d
for op in range(4):
    for n in range(480):test(op,new(n),f'{names[op]}-{n}')
    if op<2:
        for n in range(48):
            for r,size,v in [(0x2a64f0,8,M),(0x2a64e0,8,M),(0x2a549b,1,0),(0x2a549f,1,0),
                             (0x2a549c,1,255),(0x2a7960,8,0),(0x287698,4,0xffffffff),(0x287688,8,0)]:
                d=new(n);write(d,P+0xf000,'<QQ',B+r,v);write(d,P+0xf018,'<II',1,size)
                test(op,d,f'mutate-{op}-{n}-{r:x}')
for n in range(96):
    d=new(n);d=test(0,d,f'sequence-status-read-{n}');d=test(1,d,f'sequence-entity-read-{n}')
    d=test(2,d,f'sequence-status-consume-{n}');d=test(3,d,f'sequence-entity-consume-{n}')
finish()
