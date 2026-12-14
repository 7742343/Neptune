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
rvas=[0x748d8,0x48458,0x696cc,0x69524,0x6a410,0x744cc,0x49c40,0x49948,0x49b2c,0x4a0d8,0x6992c]
ends=[0x74979,0x48546,0x697a2,0x695f3,0x6a4cd,0x74568,0x49e92,0x499c4,0x49bde,0x4a466,0x69978]
names=['world','camera','status','entity','detail','controls','primary','secondary','selection','chains','cache']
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
        'boundaries':['scatter prepare API with explicit returns and memory side effects','memset'],
        'physical_dma':False,'real_vmm_io':False,'full_54A28':False,'whole_application':False}
    for name,value in [('verification-frame-reads.json',result),('runs.json',rows),('failures.json',failures),('schema.json',fields)]:
        (a.output/name).write_text(json.dumps(value,indent=2)+'\n',encoding='utf-8')
    print(json.dumps(result),flush=True)
def test(op,packet,label):
    global done,calls,event_count
    for address,size,off in fields:u.mem_write(address,bytes(packet[off:off+size]))
    done=False;calls=0;events.clear()
    for name in ['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:setreg(name,0)
    setreg('eflags',2);setreg('mxcsr',0x1f80);setreg('rsp',S+0x80008);put(reg('rsp'),'<Q',T)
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

rng=random.Random(0x54a284a0d8)
def new(n):
    data=bytearray(rng.randbytes(packet_size))
    def w(r,fmt,*v):write(data,B+r,fmt,*v)
    now=[0,1,500,1000,2001,1000000,(1<<63)-1,-(1<<63),-50000][n%9]
    frame=[1,16666,66666,100000,-1,0,(1<<63)-1,1<<62][n//9%8]
    w(0x2876b0,'<q',now);w(0x2876b8,'<q',now);w(0x209010,'<q',frame)
    for r,mul,limit in [(0x2a7958,6,400000),(0x2a7968,6,400000),(0x2a7970,14,1000000)]:
        delta=threshold(frame,mul,limit)+[-1,0,1][n//3%3];w(r,'<Q',(now-delta)&M)
    w(0x2a6938,'<Q',(now-[0,499,500,501,-1][n%5])&M)
    w(0x287688,'<QII',0 if n%17==0 else 0x12345,n%2,n%2);w(0x287698,'<I',[0,1,0xfffffffe,0xffffffff][n%4])
    for i,r in enumerate([0x2a6488,0x2a64b8,0x2a64e8,0x2a64f0,0x2a64d8,0x2a64e0,0x2a64a8,0x2a5368,0x2a5370,0x2a5d60]):
        w(r,'<Q',0 if (n+i)%7==0 else [0x1000000,M,M-0x500,rng.getrandbits(64)][(n+i)%4])
    for i,r in enumerate([0x2a6530,0x2a64f8,0x28769e,0x2a66c0,0x2a66c2,0x287687,0x291b97,0x2a5d0f,0x2a542d,0x2a544e]):
        w(r,'<B',[0,0,1,255][(n+i)//3%4])
    w(0x2a5d68,'<I',int(n%5!=0));w(0x2a5d40,'<4Q',0,0x20000,0x30000,0x40000)
    w(0x2a6e68,'<i',[-1,0,1,4,8][n%5]);w(0x2a6f3c,'<i',[-1,0,1,4,8][n//5%5])
    w(0x2a6e98,'<Q',P+0x100);w(0x2a6f70,'<Q',P+0x200)
    w(0x2a6ea8,'<Q',0 if n%3==0 else P+0x1000+(n%8)*0x160)
    for i in range(8):
        write(data,P+0x100+8*i,'<Q',P+0x1000+i*0x160);write(data,P+0x200+8*i,'<Q',P+0x4000+i*0x90)
        a0=P+0x1000+i*0x160;b0=P+0x4000+i*0x90
        write(data,a0,'<Q',0 if (n+i)%9==0 else 0x100000+i*0x1000)
        for off in [0x19,0x1a]:write(data,a0+off,'<B',[0,1,255][(n+i+off)%3])
        write(data,a0+0x99,'<B',(n+i)%4);write(data,a0+0x9a,'<B',(n+i)%5)
        write(data,a0+0xb0,'<Q',(now-[999,1000,1001,-1][(n+i)%4])&M)
        for off in [0xd,0x10]:write(data,b0+off,'<B',[0,1,255][(n+i+off)%3])
    for i in range(5):
        w(0x2a67d0+i*0x48,'<Q',0 if (n+i)%5==0 else 0x100000+i*0x1000)
        w(0x2a67d0+i*0x48+0x44,'<B',[0,1,2,3,4,5,255][(n+i)%7])
        w(0x2a67d0+i*0x48+0x2c,'<I',[0,1,0x80000000,0xffffffff][(n+i)%4])
    w(0x2a6fe0,'<Q',0 if n%11==0 else P+0x6000);w(0x2a6788,'<Q',P+0x7000)
    generation=[0,1,2,0xffffffff][n%4];w(0x2876c8,'<I',generation)
    query=rng.getrandbits(64);write(data,P+0x6160,'<Q',query);write(data,P+0x6168,'<I',int(n%7==0))
    for i in range(32):
        write(data,P+0x7000+i*24,'<QIIQ',rng.getrandbits(64),rng.getrandbits(32),rng.getrandbits(32),P+0x7000+(i+16)*24 if i<16 else 0)
    chosen=bucket(query)+(16 if n%2 else 0)
    if n%5:write(data,P+0x7000+chosen*24,'<QI',query,(generation+[-2,-1,0,1][n//4%4])&0xffffffff)
    write(data,P+0xf000,'<QQQIIIII',0,0,query,0,0,n%2,[0,1,0xffffffff][n%3],0)
    return data

for operation in range(11):
    for n in range(576):test(operation,new(n),f'{names[operation]}-{n}')
    if operation==10:continue
    mutations=[(0x2a6488,8,0x900000),(0x2a64b8,8,0x900000),(0x2a64e8,8,0x900000),(0x2a64a8,8,0x900000),
               (0x2a5370,8,0x900000),(0x2a6e68,4,1),(0x2a6f3c,4,1),(0x2a544d,1,0x1f),
               (0x2876b0,8,123456),(0x2a544e,1,0)]
    for n in range(48):
        for target,size,value in mutations:
            data=new(n+100);write(data,P+0xf000,'<QQ',B+target,value);write(data,P+0xf018,'<II',1,size)
            test(operation,data,f'{names[operation]}-mutate-{n}-{target:x}')
# Sequential pointer-chain rounds with real prior output, including eventual reset.
for n in range(32):
    data=new(n+500);write(data,B+0x2a544e,'<B',0);write(data,B+0x2a64f8,'<B',1)
    write(data,B+0x291b97,'<B',0);write(data,B+0x2a5d60,'<Q',0x500000);write(data,B+0x2a5d68,'<I',1)
    write(data,B+0x2a6938,'<q',-1000000);write(data,B+0x2876b0,'<q',10000)
    for step in range(16):data=test(9,data,f'chain-sequence-{n}-{step}')
finish()
