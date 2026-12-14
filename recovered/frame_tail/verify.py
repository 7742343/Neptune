"""EB2-only original CPU vs rebuilt source, [6715C,68BC2) and its helpers.

The original formatter, draw writers, rank helpers, identity and catalog lookups,
and input functions execute. Only OS calls, allocation, CRT copies and font
measurement cross explicit test boundaries. Server action 1C5C0 is the sole
deliberate localization omission, logged separately from local side effects.
"""
from pathlib import Path
import argparse,ctypes as C,datetime,hashlib,json,random,socket,struct,sys,time
assert socket.gethostname().upper()=='PC-20260922EB2','Verified EB2 only'
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for name in ('image','probe','output'):p.add_argument('--'+name,type=Path,required=True)
p.add_argument('--limit',type=int,default=0)
p.add_argument('--mode',type=int,default=-1)
p.add_argument('--start',type=int,default=0)
a=p.parse_args();a.output.mkdir();raw=a.image.read_bytes()
digest=hashlib.sha256(raw).hexdigest();assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
B,A,S,T=0x140000000,0x7e000000000,0x7f000000000,0x7d000000000
H=A+0x200000;IP=A+0x400000
lib=C.CDLL(str(a.probe));lib.tail_schema.argtypes=[C.c_void_p];lib.tail_schema.restype=C.c_uint32
lib.tail_probe.argtypes=[C.c_uint32,C.c_void_p,C.c_void_p];lib.tail_probe.restype=C.c_uint32
triples=(C.c_uint64*512)();count=lib.tail_schema(triples)
fields=[tuple(triples[i*3:i*3+3]) for i in range(count)];packet_size=max(n+off for _,n,off in fields)
def offset(address):
    for start,size,off in fields:
        if start<=address<start+size:return off+address-start
    raise KeyError(hex(address))
def put(packet,address,fmt,*v):struct.pack_into(fmt,packet,offset(address),*v)
def blob(packet,address,data):o=offset(address);packet[o:o+len(data)]=data
def get(packet,address,fmt):return struct.unpack_from(fmt,packet,offset(address))
def fbits(value):return struct.unpack('<I',struct.pack('<f',value))[0]
def fvalue(bits):return struct.unpack('<f',struct.pack('<I',bits))[0]
def f32(value):return fvalue(fbits(value))
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
for address,size in [(B,(len(raw)+4095)&~4095),(A,0x402000),(S,0x100000),(T,0x1000)]:u.mem_map(address,size)
u.mem_write(B,raw);u.mem_write(T,b'\xc3'*0x1000)
def reg(name):return u.reg_read(getattr(X,'UC_X86_REG_'+name.upper()))
def setreg(name,v):u.reg_write(getattr(X,'UC_X86_REG_'+name.upper()),v&0xffffffffffffffff)
def read(address,fmt):return struct.unpack(fmt,u.mem_read(address,struct.calcsize(fmt)))
def ret(v=0):
    sp=reg('rsp');setreg('rax',v);setreg('rip',read(sp,'<Q')[0]);setreg('rsp',sp+8)
def utf16(address):
    result=bytearray()
    for i in range(2048):
        c=bytes(u.mem_read(address+i*2,2));result.extend(c)
        if c==b'\0\0':return bytes(result)
    raise AssertionError(('unterminated text',hex(address)))
def boundary(emu,pc,size,unused):
    global cursor
    rva=pc-B
    if rva==0xb46f0:
        n=reg('rcx');out=H+cursor;cursor=(cursor+n+15)&~15
        assert cursor<0x200000,(n,cursor)
        events.extend([1,n,out]);ret(out)
    elif rva==0x108f80:
        to,source,n=reg('rcx'),reg('rdx'),reg('r8');u.mem_write(to,bytes(u.mem_read(source,n)));ret(to)
    elif rva==0x109620:
        to,value,n=reg('rcx'),reg('rdx')&255,reg('r8');u.mem_write(to,bytes([value])*n);ret(to)
    elif rva==0xa2d1c:
        bits=reg('xmm0')&0xffffffff;length=reg('r8');only=read(reg('rsp')+0x28,'<B')[0]
        units=len(utf16(reg('rdx')))//2-1;events.extend([3,bits,length,only,units])
        ret();u.reg_write(X.UC_X86_REG_XMM0,fbits(f32(fvalue(bits)*units)))
    elif rva==0x1c5c0:
        omitted.append([reg('rcx')&0xffffffff,reg('rdx')&255]);ret()
    elif pc==T+0x10:
        events.append(2);u.mem_write(reg('rcx'),bytes(u.mem_read(IP+0x40,8)));ret(1)
    elif pc==T+0x20:events.append(4);ret()
    elif pc==T+0x30:events.append(5);ret()
    elif pc==T+0x40:events.extend([6,reg('rcx')&0xffffffff]);ret(read(IP+0x48,'<H')[0])
    else:raise AssertionError(hex(pc))
for address in [B+x for x in [0xb46f0,0x108f80,0x109620,0xa2d1c,0x1c5c0]]+[T+x for x in [0x10,0x20,0x30,0x40]]:
    u.hook_add(U.UC_HOOK_CODE,boundary,begin=address,end=address)
for rva,where in [(0x10b690,T+0x10),(0x10b198,T+0x20),(0x10b1a0,T+0x30),(0x10b620,T+0x40)]:u.mem_write(B+rva,struct.pack('<Q',where))
blocks=set();bad_pc=None
def block(emu,pc,size,unused):
    global bad_pc
    if B<=pc<B+len(raw):blocks.add(pc-B)
    if not (B+0x1000<=pc<B+0x110000 or T<=pc<T+0x1000):bad_pc=pc;emu.emu_stop()
u.hook_add(U.UC_HOOK_BLOCK,block)
def original(mode,packet):
    global cursor,events,omitted,bad_pc
    cursor=0x1c0000;events=[];omitted=[];bad_pc=None
    for address,n,off in fields:u.mem_write(address,bytes(packet[off:off+n]))
    for name in ['rax','rbx','rcx','rdx','rsi','rdi','r8','r9','r10','r11','r12','r13','r14','r15']:setreg(name,0)
    u.reg_write(X.UC_X86_REG_MXCSR,0x1f80);u.reg_write(X.UC_X86_REG_EFLAGS,2)
    for i in range(16):u.reg_write(getattr(X,'UC_X86_REG_XMM'+str(i)),0)
    argument,number,operation=get(packet,IP,'<QII');point=get(packet,IP+0x10,'<Q')[0]
    entries=[0x6715c,0x3bec8,0x3368c,0x33790,0x3ca74,0x3cbec,0x3cc38,0x1a440,0x6821c]
    sp=S+0x80000-(0 if mode in (0,8) else 8);setreg('rsp',sp);u.mem_write(sp,struct.pack('<Q',T));setreg('rbp',sp+0x130)
    end=B+(0x68bc2 if mode==0 else 0x68bbd) if mode in (0,8) else T
    if mode in (0,8):
        setreg('r12',1);u.reg_write(X.UC_X86_REG_XMM12,fbits(2.4));u.reg_write(X.UC_X86_REG_XMM13,get(packet,IP+0x34,'<I')[0] if mode==0 else fbits(1))
        for disp,value in [(-0x54,.2),(-0x60,1.2),(-0x58,.5),(-0x74,2),(-0x7c,1),(0xb4,.05),(0xb8,10),(0xa4,2.2),(0x268,4.2),(0x1b8,1.8),(0x64,.3)]:u.mem_write(sp+0x130+disp,struct.pack('<f',value))
        u.mem_write(sp+0x130-0x30,bytes([get(packet,IP+0x4c,'<B')[0]]))
    elif mode==1:setreg('rdx',point);setreg('r8',argument)
    elif mode in (2,3):setreg('rcx',argument)
    elif mode==4:setreg('rdx',point)
    elif mode in (5,6):
        header=S+0x3000;u.mem_write(header,struct.pack('<4Q',IP+0x18,IP+0x20,IP+0x30,IP+0x28));setreg('rcx',header);setreg('rdx',point)
    elif mode==7:setreg('rcx',number);setreg('rdx',operation);setreg('r8',get(packet,IP+0x4a,'<H')[0])
    try:u.emu_start(B+entries[mode],end,count=12000000)
    except Exception as ex:raise AssertionError(('oracle exception',mode,hex(reg('rip')),str(ex))) from ex
    assert not bad_pc and reg('rip')==end,('oracle stopped',mode,hex(reg('rip')),bad_pc)
    if mode==5:u.mem_write(IP+0x38,struct.pack('<Q',reg('rax')&255))
    message=read(B+0x2a75c0,'<Q')[0]
    if message:u.mem_write(H+0x1b2000,utf16(message));u.mem_write(B+0x2a75c0,struct.pack('<Q',H+0x1b2000))
    output=bytearray(packet_size)
    for address,n,off in fields:output[off:off+n]=u.mem_read(address,n)
    return bytes(output),events.copy(),omitted.copy()
edge=[0,0x80000000,1,0x80000001,0x7f800000,0xff800000,0x7fc00000,0xffc12345,0x3f9e0610,0x42c80000]
def make(mode,n):
    rng=random.Random(0x6715c+mode*100000+n);data=bytearray(packet_size)
    def w(r,fmt,*v):put(data,B+r,fmt,*v)
    def at(address,fmt,*v):put(data,address,fmt,*v)
    def content(address,value):blob(data,address,value)
    def text(address,value):content(address,value.encode('utf-16-le')+b'\0\0')
    content(A,b'\xa5'*0x100010);at(A,'<QQ',1,18);content(H+0x1c0000,b'\xcd'*0x40000)
    w(0x2e7f78,'<QQQQQ',A,A+0x10,A+0x100010,B+0x2e7f80,19);w(0x20ae48,'<B',n%5!=0)
    if n%17==16:w(0x2e7f88,'<Q',A+0x10+[0,20,64,287,288,400,1200][n//17%7])
    width,height=([1920,1080] if n%4 else [800,600]);line=rng.choice([12.,16.,20.,24.])
    w(0x2e8e68,'<14f',width,height,width*.5,height*.5,1,1,line*.5,line*.75,line,line*1.2,line*.65,line*.85,line,line*1.3)
    w(0x2e82b8,'<Q',IP+0xf0);at(IP+0x100,'<6I',0xff203040,0xffaabbcc,0xff102030,0xff445566,0x77112233,0xff889900)
    w(0x2c3e60,'<f',17.25);w(0x2c3e74,'<4I',0xff112233,0xff223344,0xff334455,0xff445566)
    w(0x28f0d8,'<Q',H);w(0x28f108,'<I',7);w(0x2a70f8,'<Q',H+0x180000);w(0x2a5d80,'<Q',H+0x18c000);w(0x2a5d08,'<I',3)
    w(0x2a7538,'<Q',H+0x19a000);w(0x2876b0,'<q',100000);w(0x2ce420,'<i',[0,1,7,-1][n%4]);w(0x2ce428,'<i',[0,29,30,40,41][n%5])
    w(0x2a53b7,'<B',n%3!=0);w(0x2a5ca4,'<I',200);w(0x2a54a0,'<256I',*[((i+1)*3)%200+1 if n%3==1 else 0 for i in range(256)])
    w(0x2a6214,'<hh',rng.choice([0,3,5,10]),rng.choice([0,100,400,1000]));w(0x2a6220,'<h',n%50);w(0x2a621c,'<B',n%2)
    w(0x28eff4,'<i',n%13);w(0x28eff1,'<B',n%3==1);w(0x291b94,'<B',n%3!=0);w(0x20ad44,'<H',n%101);w(0x296942,'<B',n%5)
    w(0x2e8204,'<B',n%2);w(0x28769d,'<B',n%3==0);w(0x2e8205,'<B',2);w(0x2a75d0,'<B',n%13!=0);w(0x287681,'<B',n%23==0);w(0x291b97,'<B',n%29==0)
    w(0x2ce430,'<ff',[-1000,0,1000,20][n%4],[-500,0,500,20][n//4%4])
    w(0x2e8794,'<4i',50,60,1970,1140);w(0x2e87c0,'<4i',60,80,1980,1160);w(0x2e87b8,'<ff',1,1)
    cursor_points=[(0,0),(100,110),(500,220),(1000,500)]
    cx,cy=cursor_points[n%4];w(0x2e8e58,'<ii',cx,cy)
    for i in range(3):w(0x5eafd0+i*64,'<B',4 if (n+i)%5 else 0)
    w(0x5eb0d0,'<B',4 if n%2 else 0)
    for r in (0x2d2360,0x2d2370):w(r,'<BBB',n%2,(n//2)%2,(n//4)%2);w(r+8,'<ff',cx-30,cy-10)
    w(0x2d2380,'<BB',n%2,n%3==0)
    key=0x51234
    def flags(k,j):
        target=H+(k&65535)*24
        if j%4:at(target,'<BBHIIIQ',1,[0,1,2,4,7,8,16,31][j%8],j%90,k,7 if j%5 else 6,0,0)
        return target
    def node(address,j):
        identifier=key+j;team=([1,1,7,20,200,0][j%6]);remote=0x123456780+j*0x8000
        bucket=((((remote>>3)*0x397f4a7c15)&0xffffffffffffffff)>>32)&127;ident=H+0x18c000+bucket*0x1a0
        at(ident,'<QI',remote,2 if (n+j)%11 else 0);at(ident+0xc,'<B',(n+j)%19!=0);at(ident+0x124,'<I',0x12345678+j)
        at(ident+0x28,'<B',[0,0,1,2,15][(n+j)%5]);at(ident+0x29,'<4i',(n+j)%13,1+(n%5),n%500,n%10);at(ident+0x39,'<B',n%40)
        at(ident+0x3c,'<ff',[0,3.5,2.5,100.3][(n+j)%4],float((n*11+j*300)%3000));text(ident+0x128,'Player_'+str(j)+('LongName0123456789012345' if n%7==0 else ''))
        at(address,'<iii',identifier,team,(n+j)%30);at(address+0x10,'<qQ',100000-[0,59999,60000,60001,-100][(n+j)%5],remote)
        at(address+0x20,'<9B',1,(n+j)%3!=0,(n+j)%2,1,1,0,(n+j)%4==0,1,(n+j)%5==0)
        at(address+0x30,'<Q',ident);text(address+0x52,'RankZH');text(address+0x72,'RankEN');at(address+0x98,'<Iff',(n+j)%100,float((n+j)%15),float((n*70+j)%2000))
        flags(identifier,n+j);return ident
    ident=node(H+0x180000,0);at(IP,'<QII',H+0x180000,key,n%6)
    at(IP+0x10,'<8f',10.5,20.25,10,20,800,200,650,20);at(IP+0x30,'<ff',line,.5)
    at(IP+0x38,'<Q',0x1122334455667788);at(IP+0x40,'<iihHB',cx,cy,-32768 if n%2 else 0,n%30000,n%2)
    w(0x2a7570,'<Q',H+0x1b0800);at(H+0x1b0800+0x18,'<Q',H+0x1b1000);text(H+0x1b1000,'Map_Test')
    if n%3:w(0x2a6fe0,'<Q',H+0x1b0000)
    at(H+0x1b0000+0x1b,'<B',n%7==0);at(H+0x1b0000+0x58,'<i',[1,7,20][n%3]);at(H+0x1b0000+0x1a8,'<f',17.5)
    w(0x2a70e8,'<Q',ident if n%2 else 0);w(0x28774c,'<f',35.75);w(0x2a64b0,'<ii',1234,-567);w(0x2a7aa8,'<3f',1.5,2.25,-3.125)
    for r in [0x2a4a60,0x2a71e4,0x2a6d90,0x2a676c,0x2a6770,0x2a6774,0x2a6f3c,0x2a6f40,0x2a6f80,0x2a6ff8,0x2a6ffc,0x2a6eb4,0x2a6e68]:w(r,'<I',rng.randrange(100))
    for r in [0x2a52ed,0x2a52ef,0x2a5485]:w(r,'<B',rng.randrange(6))
    w(0x29f860,'<7B',0,1,0,1,0,1,n%2)
    for r in [0x28dc92,0x2a5d0f,0x2a75a4,0x20ad58,0x2a627c,0x2a6287,0x2a628a,0x2a75ce,0x20ad59]:w(r,'<B',rng.randrange(2))
    feature_bits=n if mode==8 else rng.getrandbits(12)
    for i in range(12):w(0x2a62ac+i,'<B',(feature_bits>>i)&1)
    if mode==8:
        # Independent options, all feature predicates true; every 10-bit subset.
        for r,v in [(0x28dc92,0),(0x2a5d0f,1),(0x2a75a4,1),(0x20ad58,0),(0x2a627c,0),(0x2a6287,0),(0x2a628a,0),(0x2a75ce,1),(0x20ad59,0)]:w(r,'<B',v)
        at(IP+0x4c,'<B',1);w(0x2a62b6,'<BB',(n//7)%2,(n//11)%2)
    for i in range(3):w(0x2a6390+i*8,'<Q',H+0x1b1100+i*32);text(H+0x1b1100+i*32,'AR_'+str(i))
    for i in range(4):w(0x2a63f8+i*8,'<Q',H+0x1b1300+i*32);text(H+0x1b1300+i*32,'Item_'+str(i))
    w(0x2a63da,'<h',n%3);w(0x2a645a,'<h',(n//3)%4)
    for j in range(3):
        encoded=0x123456+j*0x8000;v=encoded^0xf6a4e94c;k=(((v>>15)|(v<<17))^((v&0xffff8000)*2)^0xa7c3c78b)&0xffffffff
        w(0x2a6d60+j*4,'<I',encoded);w(0x2a6b78+j*8,'<Q',(n+j)%2)
        w(0x2a6d48+j*8,'<Q',rng.getrandbits(42));w(0x2a6d70+j*8,'<Q',rng.getrandbits(42))
        entry=H+0x19a000+(k&1023)*0x30;at(entry,'<IBB',k,1,38 if n%5 else 1);at(entry+0x18,'<Q',H+0x1b1500+j*64 if n%7 else 0);text(H+0x1b1500+j*64,'Weapon_'+str(j))
    if mode in (2,3):
        w(0x2ce424,'<I',rng.randrange(20));w(0x2ce420,'<i',[1,7,-1][n%3])
        if mode==2:
            if n%7==0:at(H+0x180018,'<Q',0)
            if n%13==0:w(0x2876b0,'<Q',0x8000000000000000)
        else:
            at(H+0x180027,'<B',n%7!=0);team=1;mapped=get(data,B+0x2a54a0,'<I')[0] if n%3==1 else 1
            base=0 if n%3==0 else (mapped+1)*10
            for j in range(n%11):w(0x2ca500+(base+j)*8,'<Q',H+0x1a6000)
            if n%4==0:w(0x2ca500+(base+n%10)*8,'<Q',H+0x180000)
    elif mode==1:
        if n%17==0:at(H+0x180030,'<Q',0)
        if n%31==0:at(ident+0xc,'<B',0)
        if n%4==0:at(H+0x18009c+(n//4%2)*4,'<I',edge[n//8%len(edge)])
    elif mode==4:
        if n%3==0:at(IP+0x10+(n//3%2)*4,'<I',edge[n//6%len(edge)])
    elif mode==5:
        cases=[(10,20),(800,20),(9.99,20),(800.01,20),(10,19.9),(10,21+line),(10,21.01+line),(500,25)]
        at(IP+0x10,'<ff',*cases[n%8])
        if n>=64:at(IP+[0x10,0x14,0x18,0x1c,0x20,0x24][n%6],'<I',edge[n//6%len(edge)])
    elif mode==6:
        for j in range(10):w(0x2ce440+j*8,'<Q',H+0x180000)
        at(IP+0x10,'<ff',650+line*1.2*([-.1,0,.5,1,1.9,2,2.9,3][n%8]),20+line*1.2+[-1,0,1,3*line,9*line][n//8%5])
        at(IP+0x20,'<ff',800,20+line*1.2+10*line)
    elif mode==7:
        target=flags(key,n)
        if n%4==0:at(target,'<BBHIIIQ',0,0x55,123,0,0x11223344,0xdeadbeef,0)
        if n%4==2:at(target,'<BBHIIIQ',1,7,123,key+65536,6,0xdeadbeef,0)
    elif mode==0:
        for j in range(1,[1,2,8,32,80,180][n%6]):node(H+0x180000+j*0xb0,j)
        # Chain, not just inline buckets; 73058 must follow +A8.
        if n%4==1:
            node(H+0x1a6000,250);at(H+0x180000+0xa8,'<Q',H+0x1a6000)
    return data
rows=[];failures=[];start=time.monotonic();counts={};policy=[];event_words=0
planned={1:240,2:144,3:144,4:96,5:160,6:160,7:240,8:1024,0:260}
with (a.output/'cases.jsonl').open('w') as log:
    for mode,total in planned.items():
        if a.mode>=0 and a.mode!=mode:continue
        for index in range(a.start,min(total,a.start+a.limit) if a.limit else total):
            packet=make(mode,index)
            try:
                expected,wanted_events,excluded=original(mode,packet)
                actual=C.create_string_buffer(bytes(packet));out_events=(C.c_uint64*32768)()
                words=lib.tail_probe(mode,actual,out_events);observed=actual.raw[:packet_size];got_events=list(out_events)[:words]
                same=expected==observed and wanted_events==got_events;event_words+=len(wanted_events)
                policy.extend({'mode':mode,'case':index,'server_action':v} for v in excluded)
                row={'mode':mode,'case':index,'match':same,'original_sha256':hashlib.sha256(expected).hexdigest(),'recovered_sha256':hashlib.sha256(observed).hexdigest(),'boundary_words':len(wanted_events),'omitted_server_actions':len(excluded)}
                if not same:
                    diffs=[]
                    for address,n,off in fields:
                        if expected[off:off+n]!=observed[off:off+n]:
                            bad=[i for i in range(n) if expected[off+i]!=observed[off+i]]
                            diffs.append({'field':hex(address),'different_bytes':len(bad),'first':[{'at':hex(address+i),'expected':expected[off+i:off+i+24].hex(),'observed':observed[off+i:off+i+24].hex()} for i in bad[:6]]})
                    failures.append({'mode':mode,'case':index,'differences':diffs,'expected_events':wanted_events,'observed_events':got_events})
                    for name,value in [('input',packet),('original',expected),('recovered',observed)]:(a.output/(name+'.bin')).write_bytes(value)
            except Exception as ex:
                failures.append({'mode':mode,'case':index,'exception':repr(ex)});row={'mode':mode,'case':index,'match':False,'exception':repr(ex)};(a.output/'input.bin').write_bytes(packet)
            rows.append(row);log.write(json.dumps(row)+'\n');log.flush();counts[str(mode)]=counts.get(str(mode),0)+1
            if failures:break
        print(json.dumps({'mode':mode,'cases':len(rows),'mismatches':len(failures),'seconds':time.monotonic()-start}),flush=True)
        if failures:break
source=Path(__file__).parent
result={'status':'PASS' if not failures else 'FAIL','cases':len(rows),'mismatches':len(failures),'counts':counts,'boundary_words':event_words,'omitted_server_actions':len(policy),'source_identity':{name:hashlib.sha256((source/name).read_bytes()).hexdigest() for name in ['frame_tail.hpp','detail.hpp','frame_tail.cpp','rank_helpers.cpp','resources.cpp','probe.cpp','verify.py']},'execution_vm':socket.gethostname(),'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'original_blocks':len(blocks),'boundaries':['allocation with events','CRT memcpy','CRT memset','GetCursorPos','GetAsyncKeyState','critical section enter/leave with events','font measurement with identical explicit test metric'],'policy_omission':'1C5C0 remote action queue only; local flags fully compared','network_contacted':False,'game_or_dma':False,'whole_application':False,'seconds':time.monotonic()-start,'utc':datetime.datetime.now(datetime.timezone.utc).isoformat()}
for name,value in [('verification.json',result),('failures.json',failures),('schema.json',fields),('original-blocks.json',[hex(x) for x in sorted(blocks)]),('omitted-server-actions.json',policy)]:(a.output/name).write_text(json.dumps(value,indent=2)+'\n')
print(json.dumps(result));raise SystemExit(bool(failures))
