"""EB2: compare the actual business entry, scheduler and actor traversals."""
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

p = argparse.ArgumentParser()
for name in ['image', 'probe', 'output']: p.add_argument('--'+name, type=Path, required=True)
a = p.parse_args(); a.output.mkdir(exist_ok=False)
raw = a.image.read_bytes(); digest = hashlib.sha256(raw).hexdigest()
assert digest == '0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
B,P,S,T = 0x140000000,0x7e000000000,0x7f000000000,0x7d000000000
M = (1<<64)-1
u = U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
for address,size in [(B,(len(raw)+4095)&~4095),(P,0x100000),(S,0x100000),(T,0x10000)]: u.mem_map(address,size)
u.mem_write(B,raw);u.mem_write(T,b'\xcc'*0x10000)
lib = C.CDLL(str(a.probe))
lib.schedule_probe.argtypes=[C.c_void_p,C.c_int64,C.c_void_p,C.c_uint32,C.c_void_p]
lib.actors_probe.argtypes=[C.c_uint32,C.c_void_p,C.c_uint32,C.c_uint32,C.c_uint32,C.c_void_p]
lib.entry_probe.argtypes=[C.c_void_p,C.c_void_p]
for f in [lib.schedule_probe,lib.actors_probe,lib.entry_probe]: f.restype=C.c_uint32

def reg(name):return u.reg_read(getattr(X,'UC_X86_REG_'+name.upper()))
def setreg(name,value):u.reg_write(getattr(X,'UC_X86_REG_'+name.upper()),value&M)
def put(addr,fmt,*values):u.mem_write(addr,struct.pack(fmt,*values))
def get(addr,fmt):return struct.unpack(fmt,u.mem_read(addr,struct.calcsize(fmt)))[0]
def ret(value=0):
    sp=reg('rsp');pc=get(sp,'<Q');setreg('rax',value);setreg('rsp',sp+8);setreg('rip',pc)

events=[];mode=None;done=False;values=None;mutate=0;stop=0;entry=None
def hook(emu,pc,size,user):
    global done
    if pc==T or (mode=='entry' and pc==B+0x54c77):done=True;emu.emu_stop();return
    if mode=='schedule' and T+0x100<=pc<T+0x1e0:
        i=(pc-T-0x100)//16
        events.extend([i,get(B+0x2a72c0,'<Q'),get(B+0x2a72c8,'<Q')])
        if mutate:
            put(B+0x2a7238+i,'<B',0x7f);put(B+0x2a7250+i*8,'<q',-777);put(B+0x2a5499,'<B',3)
        ret(values[i]);return
    if mode=='actors':
        if pc==T+0x300:
            actor=reg('rcx');i=get(actor+8,'<I');events.append(i)
            if mutate:
                put(actor,'<B',0);n=get(actor+0x8a0,'<Q')
                if n:put(actor+0x8a0,'<Q',get(n+0x8a0,'<Q'))
            ret(0x80 if i==stop else 0);return
        if pc==B+0xb46f0:
            assert reg('rcx')==0x22a00;events.append(reg('rcx'));ret(P+0x10000);return
        if pc==B+0x109620:
            assert reg('r8')==0x22a00
            emu.mem_write(reg('rcx'),bytes([reg('rdx')&255])*reg('r8'));ret(reg('rcx'));return
    if mode=='entry':
        flags=struct.unpack_from('<I',entry,72)[0];after=struct.unpack_from('<q',entry,80)[0]
        if pc==B+0xe7fcc:
            events.extend([1,reg('rcx')])
            if flags&4:put(B+0x2876b0,'<q',after)
            ret();return
        if pc==B+0x72a78:
            events.extend([2,reg('rcx')&0xffffffff])
            if flags&1:put(B+0x2a6fe0,'<Q',P+0x2000)
            if flags&2:put(B+0x2876b0,'<q',after)
            ret(0 if flags&8 else P+0x3000);return
    allowed = {'schedule':[(0x5164c,0x5173c)],
               'actors':[(0x72c20,0x72d39)],
               'entry':[(0x54a52,0x54c77),(0x7aa08,0x7aadf)]}[mode]
    if not any(B+lo<=pc<B+hi for lo,hi in allowed):raise RuntimeError(f'Unexpected {mode} instruction {pc-B:x}')
u.hook_add(U.UC_HOOK_CODE,hook)

def run(rva,args=None,body=False):
    global done
    done=False
    for name in ['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:setreg(name,0)
    setreg('eflags',2);setreg('mxcsr',0x1f80);setreg('rsp',S+0x80000+(0 if body else 8));put(reg('rsp'),'<Q',T)
    for name,value in (args or {}).items():setreg(name,value)
    u.emu_start(B+rva,0,count=100000)
    assert done,'Instruction budget exhausted'

rows=[];failures=[];counts={};rng=random.Random(0x54a285164c)
def check(kind,label,original,actual):
    ok=original==actual;rows.append({'id':label,'kind':kind,'match':ok})
    counts[kind]=counts.get(kind,0)+1
    if not ok:
        def printable(v):return [x.hex() if isinstance(x,bytes) else x for x in v]
        failures.append({'id':label,'original':printable(original),'actual':printable(actual)})
        finish();raise SystemExit(1)
def finish():
    result={'status':'FAIL' if failures else 'PASS','cases':len(rows),'mismatches':len(failures),'counts':counts,
        'execution_vm':socket.gethostname(),'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),
        'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),
        'source_identity':{p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in Path(__file__).parent.iterdir() if p.is_file()},
        'original_algorithms':['54A52..54C77','5164C','72C20','72C84','72CE4','7AA58','7AA08'],
        'boundaries':['E7FCC configuration calls','72A78 metadata producer','14 read task callbacks','heap allocation/memset','decoded actor inputs'],
        'full_54A28':False,'physical_dma':False,'whole_application':False}
    for name,value in [('verification-business-frame.json',result),('runs.json',rows),('failures.json',failures)]:
        (a.output/name).write_text(json.dumps(value,indent=2)+'\n',encoding='utf-8')
    print(json.dumps(result),flush=True)

for i in range(14):put(B+0x16f330+8*i,'<Q',T+0x100+16*i)
periods=struct.unpack_from('<14q',raw,0x16f2c0)
for n in range(1152):
    mode='schedule';events.clear();packet=bytearray(rng.randbytes(161));values=bytes(rng.choice([0,0,0,1,128,255]) for _ in range(14));mutate=n%2
    now=[0,1,500,501,2000,2001,5000,5001,(1<<63)-1,-(1<<63)][n%10]
    read=rng.getrandbits(64);queued=rng.sample(range(14),n%15)
    packet[16:30]=bytes(14)
    for j,k in enumerate(queued):packet[(read+j)&15]=k;packet[16+k]=1
    for j in range(14):
        delta=[-1,0,periods[j],periods[j]+1,100000,-100000][(n+j)%6]
        struct.pack_into('<Q',packet,32+j*8,(now-delta)&M)
    struct.pack_into('<QQ',packet,144,read,(read+len(queued))&M);packet[160]=[15,15,0,13][n%4]
    u.mem_write(B+0x2a7228,bytes(packet[:16]));u.mem_write(B+0x2a7238,bytes(packet[16:30]));u.mem_write(B+0x2a7250,bytes(packet[32:144]))
    put(B+0x2a72c0,'<QQ',read,(read+len(queued))&M);put(B+0x2a5499,'<B',packet[160]);put(B+0x2876b0,'<q',now)
    run(0x5164c)
    expected=bytearray(packet);expected[:16]=u.mem_read(B+0x2a7228,16);expected[16:30]=u.mem_read(B+0x2a7238,14)
    expected[32:144]=u.mem_read(B+0x2a7250,112);expected[144:160]=u.mem_read(B+0x2a72c0,16);expected[160]=get(B+0x2a5499,'<B')
    data=C.create_string_buffer(bytes(packet));ev=(C.c_uint64*128)();count=lib.schedule_probe(data,now,C.create_string_buffer(values),mutate,ev)
    check(mode,f'schedule-{n}',(bytes(expected),list(events)),(data.raw[:161],list(ev[:count])))

for n in range(168):
    mode='actors';events.clear();kind=n%4;mutate=(n//4)%2;stop=[0,7,32,63,72,0xffffffff][(n//8)%6]
    count=80;packet=bytearray(rng.randbytes(count*0x8a8))
    for i in range(count):
        packet[i*0x8a8]=rng.choice([0,1,128]);struct.pack_into('<I',packet,i*0x8a8+8,i)
        link=i+64 if i<16 else M
        struct.pack_into('<Q',packet,i*0x8a8+0x8a0,link)
    mapped=bytearray(packet)
    for i in range(count):
        link=struct.unpack_from('<Q',packet,i*0x8a8+0x8a0)[0]
        struct.pack_into('<Q',mapped,i*0x8a8+0x8a0,0 if link==M else P+0x10000+link*0x8a8)
    u.mem_write(P+0x10000,bytes(mapped));put(B+0x2a6fd8,'<Q',0 if kind==3 else P+0x10000)
    run([0x72c20,0x72c84,0x72ce4,0x72c20][kind],{'rcx':T+0x300})
    size=0x22a00 if kind==3 else len(packet);expected=bytearray(u.mem_read(P+0x10000,size))
    if kind!=3:
        for i in range(count):
            link=struct.unpack_from('<Q',expected,i*0x8a8+0x8a0)[0]
            struct.pack_into('<Q',expected,i*0x8a8+0x8a0,M if not link else (link-P-0x10000)//0x8a8)
    data=C.create_string_buffer(bytes(packet));ev=(C.c_uint64*256)();num=lib.actors_probe(kind,data,count,stop,mutate,ev)
    check(mode,f'actors-{n}',(bytes(expected),list(events)),(data.raw[:size],list(ev[:num])))

flags_rva=[0x2a75a6,0x20ad40,0x287687,0x2a6544,0x2a6558,0x2a4e91,0x2a4e90,
           0x2a75ce,0x28769c,0x2a66c0,0x2a4d2c,0x2a4d29,0x2a4d2a,0x2a4d2b]
fields=[(0,0x2876b0,8),(8,0x2a7978,8),(32,0x2a6548,8),(40,0x2a6550,8),
        (48,0x2a4d20,8),(56,0x2a7980,4)]
for n in range(1024):
    mode='entry';events.clear();entry=bytearray(rng.randbytes(1056))
    now=[10000,0,(1<<63)-1,-(1<<63),-10000][n%5];delta=[666,667,668,-1,1<<63][(n//5)%5]
    struct.pack_into('<qQ',entry,0,now,(now-delta)&M)
    for i in range(14):entry[16+i]=rng.choice([0,0,1,255])
    entry[17]=n%13==0;entry[18]=n%17==0;entry[19]=n%7==0
    selected=[0,1,1,1,2][n%5];struct.pack_into('<I',entry,60,selected)
    struct.pack_into('<II',entry,64,n%2,[0x5ac7dc38,rng.getrandbits(32)][n%2])
    lookup_flags=n%16
    struct.pack_into('<I',entry,72,lookup_flags);struct.pack_into('<q',entry,80,now+123 if now<(1<<63)-124 else 567)
    for i in range(2):
        start=88+i*0x1a0;entry[start+0x9c]=n%19==0;entry[start+0x19e]=n%11==0;entry[start+0x19f]=0 if n%23==0 else 1
        entry[start+0x19c]=[0,1,5,6,8,9,12,13,255][(n+i)%9]
        if lookup_flags&8 and entry[start+0x19c]==5:entry[start+0x19c]=6
        struct.pack_into('<I',entry,start+0x58,[0,rng.getrandbits(32)][n%2])
        u.mem_write(P+0x1000+i*0x1000,bytes(entry[start:start+0x1a0]))
    obj=struct.unpack_from('<Q',entry,88+0x178)[0]
    struct.pack_into('<Q',entry,40,obj if n%3==0 else obj^0x10)
    diff=[4999,5000,5001,-1,1<<63][(n//8)%5];struct.pack_into('<Q',entry,32,(now-diff)&M)
    for off,rva,size in fields:u.mem_write(B+rva,bytes(entry[off:off+size]))
    for i,rva in enumerate(flags_rva):put(B+rva,'<B',entry[16+i])
    put(B+0x2a6fe0,'<Q',P+selected*0x1000 if selected else 0)
    put(B+0x2a7578,'<Q',P+0x3000 if n%2 else 0);u.mem_write(P+0x3008,bytes(entry[68:72]))
    for i in range(3):
        lock=[0,1,2,3][(n+i)%4];seq=[1,2,3,M,7][(n//4+i)%5]
        struct.pack_into('<QQ',entry,920+16*i,lock,seq);put(B+0x2e8eb0+i*0x100010,'<QQ',lock,seq)
    run(0x54a52,body=True)
    expected=bytearray(entry)
    for off,rva,size in fields:expected[off:off+size]=u.mem_read(B+rva,size)
    for i,rva in enumerate(flags_rva):expected[16+i]=get(B+rva,'<B')
    node=get(B+0x2a6fe0,'<Q');struct.pack_into('<I',expected,60,(node-P)//0x1000 if node else 0)
    struct.pack_into('<I',expected,64,int(get(B+0x2a7578,'<Q')!=0))
    active,cursor,end,advance=struct.unpack('<4Q',u.mem_read(B+0x2e7f78,32))
    struct.pack_into('<IIQQQ',expected,976,(active-B-0x2e8eb0)//0x100010,get(B+0x20ae48,'<B'),cursor-active-16,end-active-16,int(advance==B+0x2e7f80))
    for i in range(3):expected[1008+i*16:1024+i*16]=u.mem_read(B+0x2e8eb0+i*0x100010,16)
    data=C.create_string_buffer(bytes(entry));ev=(C.c_uint64*128)();num=lib.entry_probe(data,ev)
    check(mode,f'entry-{n}',(bytes(expected),list(events)),(data.raw[:1056],list(ev[:num])))
finish()
