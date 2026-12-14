"""EB2 only. Original scatter dispatch/wrappers versus recovered native source.

The API callbacks are explicit test inputs, not VMM/DMA acceptance. All original
instructions between entry and API boundaries execute in Unicorn in EB2.
"""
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
for address,size in [(B,(len(raw)+4095)&~4095),(P,0x10000),(S,0x100000),(T,0x10000)]:u.mem_map(address,size)
u.mem_write(B,raw);u.mem_write(T,b'\xcc'*0x10000)
lib=C.CDLL(str(a.probe));lib.memory_probe.argtypes=[C.c_uint32,C.c_void_p,C.c_void_p];lib.memory_probe.restype=C.c_uint32
def reg(name):return u.reg_read(getattr(X,'UC_X86_REG_'+name.upper()))
def setreg(name,value):u.reg_write(getattr(X,'UC_X86_REG_'+name.upper()),value&M)
def put(addr,fmt,*values):u.mem_write(addr,struct.pack(fmt,*values))
def get(addr,fmt):return struct.unpack(fmt,u.mem_read(addr,struct.calcsize(fmt)))[0]
def at(offset,fmt='<Q'):return struct.unpack_from(fmt,packet,offset)[0]
def ret(value=0):
    sp=reg('rsp');pc=get(sp,'<Q');setreg('rax',value);setreg('rsp',sp+8);setreg('rip',pc)

slots=[0x5eacb8,0x5eacf8,0x5ead00,0x5eace0,0x5eace8,0x5eacc8,0x5eacd8,
       0x5eb1e0,0x5eb220,0x5eb228,0x5eb208,0x5eb210,0x5eb1f0,0x5eb200,0x5eb230,0x5eb298]
rvas=[0xe76e4,0xe771c,0xe7764,0xe77fc,0xe784c,0xe78a8,0xe7968,0xe79a8,0xe7fcc,
      0x339f0,0x33a24,0x33a54,0x33a84,0x33ab4,0x33ae4,0x33b14,0x33b44,0x33b78,0x33bb0]
names=['clear','close','update_mode','execute','execute_read','initialize','prepare_read','prepare_write','refresh',
       'read_u8','read_u32','read_48','read_106','read_12','read_56','read_u64','read_u64_array','read_element48','read_byte_at']
events=[];done=False;packet=None;owner=B+0x287688;op=0
def event(id,args):
    events.extend([id,*args,*([0]*(5-len(args))),get(owner,'<Q'),get(owner+8,'<I'),get(owner+12,'<I'),
                   get(owner+16,'<I'),get(B+0x5e8ee0,'<I'),get(P+0x2000,'<I')])
    if at(108,'<I')!=id:return
    f=at(112,'<I')
    for bit,off,addr,fmt in [(1,116,B+0x5e8ee0,'<I'),(2,120,owner,'<Q'),(4,128,owner+8,'<I'),
                              (8,132,owner+12,'<I'),(16,136,owner+16,'<I')]:
        if f&bit:put(addr,fmt,at(off,fmt))
def hook(emu,pc,size,user):
    global done
    if pc==T:done=True;emu.emu_stop();return
    if pc==B+0xa77a0:
        assert reg('rcx')==T+0x5000
        event(17,[reg('rdx')]);ret();return
    if T+0x100<=pc<T+0x200 and (pc-T-0x100)%16==0:
        id=(pc-T-0x100)//16+1;k=(id-1)%7
        rcx,rdx,r8,r9=map(reg,['rcx','rdx','r8','r9'])
        if id==15:
            event(id,[rcx,get(rdx,'<Q'),r8&0xffffffff]);put(rdx,'<Q',at(88));ret(at(100,'<I'));return
        if id==16:event(id,[rcx,rdx,r8]);ret(at(104,'<I'));return
        if k==0:event(id,[rcx,rdx&0xffffffff,r8&0xffffffff]);ret(at(72 if id==8 else 80));return
        if k==1:event(id,[rcx,rdx&0xffffffff,r8&0xffffffff]);ret(at(96,'<I'));return
        if k in [2,3]:event(id,[rcx]);ret(0 if k==2 else at(96,'<I'));return
        if k==4:event(id,[rcx,rdx&0xffffffff]);ret(at(96,'<I'));return
        if k==5:
            read=get(reg('rsp')+40,'<Q');assert read in [0,P+0x2000]
            event(id,[rcx,rdx,r8&0xffffffff,r9,at(64) if read else 0])
            if read:put(read,'<I',(r8&0xffffffff)^0x31415926)
            ret(at(96,'<I'));return
        if k==6:event(id,[rcx,rdx,r8,r9&0xffffffff]);ret(at(96,'<I'));return
    if not any(B+lo<=pc<B+hi for lo,hi in [(0xe76e4,0xe79de),(0xe7fcc,0xe800f),(0x339f0,0x33be0)]):
        raise RuntimeError(f'Unexpected instruction {pc:x}')
u.hook_add(U.UC_HOOK_CODE,hook)

rows=[];failures=[];counts={};total_events=0
def finish():
    result={'status':'FAIL' if failures else 'PASS','cases':len(rows),'mismatches':len(failures),'counts':counts,
        'api_events':total_events,'execution_vm':socket.gethostname(),'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),
        'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),
        'source_identity':{p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in Path(__file__).parent.iterdir() if p.is_file()},
        'original_algorithms':[f'{x:X}' for x in rvas],
        'boundaries':['real API dispatch slots supplied with explicit test callbacks','notice emission'],
        'physical_dma':False,'real_vmm_io':False,'whole_application':False}
    for name,value in [('verification-memory-batch.json',result),('runs.json',rows),('failures.json',failures)]:
        (a.output/name).write_text(json.dumps(value,indent=2)+'\n',encoding='utf-8')
    print(json.dumps(result),flush=True)

def test(operation,data,label):
    global op,packet,done,total_events
    op=operation;packet=data;events.clear();done=False
    u.mem_write(owner,bytes(packet[:20]));put(B+0x5e8ee0,'<I',at(20,'<I'));put(P+0x2000,'<I',at(140,'<I'))
    for i,slot in enumerate(slots):put(B+slot,'<Q',T+0x100+16*i if i==15 or at(24,'<I')&(1<<i) else 0)
    put(B+0x28f038,'<Q',at(152));put(B+0x28eff4,'<I',0);put(B+0x1f7470,'<Q',T+0x5000)
    for name in ['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:setreg(name,0)
    setreg('eflags',2);setreg('mxcsr',0x1f80);setreg('rsp',S+0x80008);put(reg('rsp'),'<Q',T)
    sc=0 if at(28,'<I') else owner;a1=at(32);a2=at(40);a3=at(48);out=at(56)
    args={0:[sc,a2&0xffffffff,a3&0xffffffff],1:[sc],2:[sc],3:[sc],4:[sc,a3&0xffffffff],
          5:[sc,a1,a2&0xffffffff,a3&0xffffffff],6:[sc,a1,a3&0xffffffff,out,P+0x2000 if at(64) else 0],
          7:[sc,a1,out,a3&0xffffffff],8:[a1]}
    values=args.get(op,[a1,out] if op<16 else [a1,a2,out])
    for i,v in enumerate(values):
        if i<4:setreg(['rcx','rdx','r8','r9'][i],v)
        else:put(reg('rsp')+40+8*(i-4),'<Q',v)
    u.emu_start(B+rvas[op],0,count=4000);assert done,'Instruction budget exhausted'
    expected=bytearray(packet);expected[:20]=u.mem_read(owner,20);expected[20:24]=u.mem_read(B+0x5e8ee0,4)
    expected[140:144]=u.mem_read(P+0x2000,4);struct.pack_into('<I',expected,144,0 if op in [1,2,8] else reg('eax'))
    actual=C.create_string_buffer(bytes(packet));ev=(C.c_uint64*256)();n=lib.memory_probe(op,actual,ev)
    orig=(bytes(expected),list(events));recovered=(actual.raw[:len(packet)],list(ev[:n]));ok=orig==recovered
    rows.append({'id':label,'kind':names[op],'match':ok});counts[names[op]]=counts.get(names[op],0)+1;total_events+=len(events)//12
    if not ok:
        failures.append({'id':label,'packet':packet.hex(),'original':[orig[0].hex(),orig[1]],'recovered':[recovered[0].hex(),recovered[1]]})
        finish();raise SystemExit(1)

rng=random.Random(0xe7764339f0)
def new(n):
    p=bytearray(160)
    struct.pack_into('<QIIIII',p,0,[0,0x12345678,0x87654321][n%3],[0,1,2][n//3%3],
        [0,1,2][n//9%3],[0,1,0xfffffffe,0xffffffff][n//27%4],[0,1,2,0xffffffff][n//108%4],0x7fff)
    struct.pack_into('<I',p,28,int(n%29==0))
    for off in [32,40,48]:struct.pack_into('<Q',p,off,[0,1,0xffffffff,0x20000000,M,rng.getrandbits(64)][(n+off)%6])
    struct.pack_into('<QQ',p,56,0 if n%3==0 else 0x12340000,0 if n%4==0 else 0x3333)
    struct.pack_into('<QQQ',p,72,0 if n%4==0 else 0x5555,0 if n%5==0 else 0x6666,0 if n%6==0 else 0x7777)
    struct.pack_into('<III',p,96,[0,1,0x80,0x80000000,0xffffffff][n%5],int(n%3!=0),int(n%2==0))
    struct.pack_into('<I',p,140,0x12345678);struct.pack_into('<Q',p,152,0x1234567890)
    return p

for op0 in range(len(rvas)):
    # State, optional dispatch pointers, null input and return-bit coverage.
    for n in range(432):
        data=new(n)
        if n%4==1:struct.pack_into('<I',data,24,0)
        elif n%4==2:struct.pack_into('<I',data,24,rng.getrandbits(15))
        test(op0,data,f'{names[op0]}-state-{n}')
    # Explicit callback side effects verify the original reload order.
    for id in range(1,18):
        for f in [1,2,4,8,16,31]:
            data=new(id*6+f);struct.pack_into('<QII',data,0,0x12345678,0 if id<=7 else 1,2)
            struct.pack_into('<II',data,20,1 if id<=7 else 0,0x7fff);struct.pack_into('<I',data,28,0)
            struct.pack_into('<I',data,100,1);struct.pack_into('<Q',data,88,0x7777)
            struct.pack_into('<III',data,108,id,f,0xffffffff);struct.pack_into('<Q',data,120,0x8888)
            struct.pack_into('<III',data,128,0 if id>7 else 1,9,0xaabbccdd)
            test(op0,data,f'{names[op0]}-callback-{id}-{f}')
finish()
