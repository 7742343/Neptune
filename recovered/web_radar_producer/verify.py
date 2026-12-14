"""EB2 only: full original JSON producer/actor/helpers versus recovered source.

Only realloc, memcpy and memset are modeled external boundaries. Original
formatter, numeric helpers, identity lookup, table traversal and trig execute.
"""
from pathlib import Path
import argparse,ctypes as C,datetime,hashlib,json,random,socket,struct,sys,time
assert socket.gethostname().upper()=='PC-20260922EB2','Identity verified EB2 only'
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for name in ('image','probe','output'):p.add_argument('--'+name,type=Path,required=True)
p.add_argument('--limit',type=int,default=0)
a=p.parse_args();a.output.mkdir();raw=a.image.read_bytes()
digest=hashlib.sha256(raw).hexdigest();assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
B,A,S,T=0x140000000,0x7e000000000,0x7f000000000,0x7d000000000
ARENA=0x100000;IP=A+ARENA
lib=C.CDLL(str(a.probe));lib.radar_producer_schema.argtypes=[C.c_void_p];lib.radar_producer_schema.restype=C.c_uint32
lib.radar_producer_probe.argtypes=[C.c_uint32,C.c_void_p,C.c_void_p];lib.radar_producer_probe.restype=C.c_uint32
triples=(C.c_uint64*256)();count=lib.radar_producer_schema(triples)
fields=[tuple(triples[i*3:i*3+3]) for i in range(count)];packet_size=max(n+off for _,n,off in fields)
def offset(address):
    for start,size,off in fields:
        if start<=address<start+size:return off+address-start
    raise KeyError(hex(address))
def put(packet,address,fmt,*v):struct.pack_into(fmt,packet,offset(address),*v)
def blob(packet,address,data):o=offset(address);packet[o:o+len(data)]=data
def get(packet,address,fmt):return struct.unpack_from(fmt,packet,offset(address))
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
for address,size in [(B,(len(raw)+4095)&~4095),(A,ARENA+0x1000),(S,0x100000),(T,0x1000)]:u.mem_map(address,size)
u.mem_write(B,raw);u.mem_write(T,b'\xc3')
def reg(name):return u.reg_read(getattr(X,'UC_X86_REG_'+name.upper()))
def setreg(name,v):u.reg_write(getattr(X,'UC_X86_REG_'+name.upper()),v&0xffffffffffffffff)
def ret(v):
    sp=reg('rsp');setreg('rax',v);setreg('rip',struct.unpack('<Q',u.mem_read(sp,8))[0]);setreg('rsp',sp+8)
def boundary(emu,pc,size,unused):
    global cursor
    rva=pc-B
    if rva==0xb4e5c:
        old,length=reg('rcx'),reg('rdx');new=A+cursor;cursor=(cursor+length+15)&~15
        assert cursor<=ARENA and old in allocations,(hex(old),length)
        u.mem_write(new,bytes(u.mem_read(old,min(allocations[old],length))));allocations[new]=length;events.extend([old,length,new]);ret(new)
    elif rva==0x108f80:
        to,source,n=reg('rcx'),reg('rdx'),reg('r8');u.mem_write(to,bytes(u.mem_read(source,n)));ret(to)
    elif rva==0x109620:
        to,value,n=reg('rcx'),reg('rdx')&255,reg('r8');u.mem_write(to,bytes([value])*n);ret(to)
    else:raise AssertionError(hex(pc))
for address in [0xb4e5c,0x108f80,0x109620]:u.hook_add(U.UC_HOOK_CODE,boundary,begin=B+address,end=B+address)
blocks=set();bad_pc=None
def block(emu,pc,size,unused):
    global bad_pc
    blocks.add(pc-B)
    if not (B+0x1000<=pc<B+0x110000 or pc==T):bad_pc=pc;emu.emu_stop()
u.hook_add(U.UC_HOOK_BLOCK,block)
def original(mode,packet):
    global cursor,allocations,events,bad_pc
    cursor=0x80000;allocations={};events=[];bad_pc=None
    for address,n,off in fields:u.mem_write(address,bytes(packet[off:off+n]))
    for i in range(3):
        data,capacity=get(packet,B+0x2a7360+i*40+16,'<QQ');allocations[data]=capacity
    for name in ['rax','rbx','rcx','rdx','r8','r9','r10','r11','r12','r13','r14','r15']:setreg(name,0)
    u.reg_write(X.UC_X86_REG_MXCSR,0x1f80);u.reg_write(X.UC_X86_REG_EFLAGS,2)
    for i in range(16):u.reg_write(getattr(X,'UC_X86_REG_XMM'+str(i)),0)
    argument,number,_,result=get(packet,IP,'<QIIQ')
    entries=[0x68bc2,0x3ccbc,0x48834,0xb1a60,0x47aec,0x72f74]
    sp=S+0x80000-(8 if mode else 0);setreg('rsp',sp);u.mem_write(sp,struct.pack('<Q',T));setreg('rbp',sp+0x130)
    end=B+0x694cf if not mode else T
    if not mode:
        setreg('r12',1);setreg('r14',0xffffffffffffffff);u.reg_write(X.UC_X86_REG_XMM13,0x3f800000)
        for disp,value in [(0x1bc,0x3bb400b4),(-0x48,0x3c8efa35),(0xf0,0x3fc90fdb)]:u.mem_write(sp+0x130+disp,struct.pack('<I',value))
    elif mode==1:setreg('rdx',argument)
    elif mode==4:setreg('rcx',argument)
    else:setreg('rcx',number)
    try:u.emu_start(B+entries[mode],end,count=8000000)
    except Exception as ex:raise AssertionError(('oracle exception',mode,hex(reg('rip')),str(ex))) from ex
    assert not bad_pc and reg('rip')==end,('oracle stopped',mode,hex(reg('rip')),bad_pc)
    if mode>=2:u.mem_write(IP+16,struct.pack('<Q',reg('rax')&((1<<32)-1 if mode in (2,3) else (1<<64)-1)))
    output=bytearray(packet_size)
    for address,n,off in fields:output[off:off+n]=u.mem_read(address,n)
    return bytes(output),events.copy()
def fbits(value):return struct.unpack('<I',struct.pack('<f',value))[0]
edge=[0,0x80000000,1,0x80000001,0x7f800000,0xff800000,0x7fc00000,0xffc12345,0x3f9e0610,0x42c80000]
def make(mode,n):
    rng=random.Random(0x68bc2+mode*100000+n);data=bytearray(packet_size)
    def w(r,fmt,*v):put(data,B+r,fmt,*v)
    def at(address,fmt,*v):put(data,address,fmt,*v)
    def content(address,value):blob(data,address,value)
    # Arena storage is deterministic and zeroed in data objects, nonzero in
    # allocated buffers, so every untouched byte/reallocation tail is checked.
    content(A+0x50000,bytes([0xa5])*(ARENA-0x50000))
    w(0x2d2388,'<q',1000);w(0x2d2390,'<Q',B+0x2a7360);w(0x2d2398,'<f',rng.choice([1,.5,1.5,-1]))
    w(0x2876b0,'<q',rng.choice([1000,1015,1016,1030,1100,999]) if mode==0 and n<24 else 1100)
    if mode==0 and n in [24,25]:w(0x2876b0,'<Q',0x8000000000000000);w(0x2d2388,'<Q',[0,0x7fffffffffffffff][n-24])
    w(0x2a5d0f,'<B',0 if mode==0 and n<4 else 1)
    w(0x2a6fd8,'<Q',A);w(0x2a5d80,'<Q',A+0x23000);w(0x2a5d78,'<Q',A+0x30000);w(0x2a5d70,'<Q',A+0x31000);w(0x2a70f8,'<Q',A+0x33000)
    w(0x2a5d08,'<I',3);w(0x20ad40,'<B',mode==0 and n%17==0)
    w(0x2a53b7,'<B',n%5!=0);w(0x2a5ca4,'<I',rng.choice([0,1,10,100,200,256]));w(0x2a54a0,'<256I',*[rng.choice([0,1,17,99,100,199,200,0xffffffff]) for _ in range(256)])
    w(0x2a7570,'<Q',B+0x2a7540 if mode==0 and n%19==0 else A+0x48000)
    at(A+0x48008,'<I',0xc7381 if n%2 else 816000);at(A+0x48020,'<Q',A+0x48080);content(A+0x48080,b'Map_Test\0')
    w(0x2a5468,'<3f',*[rng.uniform(-100,100000) for _ in range(3)]);w(0x2a5478,'<3f',*[rng.uniform(-100,100000) for _ in range(3)])
    w(0x2a64b0,'<II',rng.getrandbits(32),rng.getrandbits(32));w(0x2a6214,'<hh',rng.choice([-32768,-1,0,1,3,32767]),rng.choice([-32768,-1,0,1,600,32767]));w(0x2a7980,'<I',rng.choice([0,1,17,99,199]))
    for i in range(3):
        generation=[5,2,8][i]
        if n%7==0:generation=3
        if n%11==0:generation=0xffffffffffffffff
        gate=([1,0,1][i] if n%13==0 else [0,0,0][i])
        if n%23==0:gate=1
        if n%29==0:gate=2
        size=(0 if mode==0 else 7)+i*4;capacity=0x1000 if n%3 else 0x2000
        w(0x2a7360+i*40,'<QQQQQ',gate,generation,A+0x50000+i*0x10000,capacity,size)
        content(A+0x50000+i*0x10000,b'{"_":[[')
    def identity(address,j):
        at(address+0xc,'<B',1);at(address+0x28,'<B',rng.choice([0,1,15,255]));at(address+0x29,'<i',rng.choice([-5,0,1,3,5,20,32770]));at(address+0x40,'<f',rng.choice([-1,0,0.5,200,1000,40000]))
        for off,text in [(0x4c,'[Clan]'),(0xb8,'Player'+str(j))]:
            if n%9==0:text='A\u4e2d\x1f~"\\'+str(j)
            content(address+off,text.encode('utf-16-le')+b'\0\0')
        at(address+0x124,'<I',5+j)
    identity(B+0x2a5f30,0);identity(A+0x49000,1)
    # Cover address lookup, identifier lookup, stale records and fallback.
    remote_key=0x123456788;bucket=((((remote_key>>3)*0x397f4a7c15)&0xffffffffffffffff)>>32)&127
    ident=A+0x23000+bucket*0x1a0;identity(ident,2);at(ident,'<QI',remote_key,2 if n%7 else 0)
    at(A+0x30000+(37&127)*24,'<IIQQ',37,0,A+0x49000,0)
    actor_count=([0,1,2,8,16,32,64][n%7] if mode==0 else 1)
    for j in range(actor_count):
        address=A+j*0x8a8;at(address,'<B',1);at(address+0x89,'<B',n%7!=0 or j%2==0);at(address+0x1b,'<B',(n+j)%5==0)
        at(address+0x28,'<I',37 if (n+j)%3==1 else 0);at(address+0x40,'<Q',remote_key if (n+j)%3==2 else 0)
        at(address+0x58,'<i',rng.choice([-1,0,1,17,99,100,199,200,257,2147483647]));at(address+0x60,'<i',rng.choice([-2147483648,-17,-4,-3,-1,0,1,3,4,7,2147483647]));at(address+0x64,'<I',rng.getrandbits(32))
        at(address+0x9c,'<B',(n+j)%9==0);at(address+0x8d,'<B',(n+j)%3==0)
        for off in [0xc0,0xd0,0x248,0x24c,0x368,0x36c]:at(address+off,'<f',rng.uniform(-10000,10000))
        if n%4==0:at(address+[0xc0,0xd0,0x248,0x24c,0x368,0x36c][n//4%6],'<I',edge[n//24%len(edge)])
    if mode in (1,4) and not actor_count:at(A+0x89,'<B',1)
    if mode==1 and n%17==0:at(A+0x89,'<B',0)
    for j in [5,6,7]:
        address=A+0x33000+j*0xb0;at(address,'<I',j);at(address+0x20,'<BB',n%11!=0,n%7!=0);at(address+0x9c,'<ff',rng.uniform(-100,100),rng.uniform(-100,40000))
        if n%10==0:at(address+0x9c+(n//10%2)*4,'<I',edge[n//20%len(edge)])
    primary_count=n%17;secondary_count=n%11
    if mode==0 and n%31==0:primary_count=secondary_count=-1
    w(0x2a6e68,'<i',primary_count);w(0x2a6f3c,'<i',secondary_count);w(0x2a6e98,'<Q',A+0x40000);w(0x2a6f70,'<Q',A+0x44000)
    for j in range(max(primary_count,0)):
        address=A+0x41000+j*0x160;at(A+0x40000+j*8,'<Q',address);at(address+0x10,'<i',rng.choice([-1,0,1,4,50]));at(address+0x14,'<B',[0,29,30,31,32,35,36,255][(n+j)%8]);at(address+0x28,'<ff',rng.uniform(-10000,100000),rng.uniform(-10000,100000))
    for j in range(max(secondary_count,0)):
        address=A+0x45000+j*0x90;at(A+0x44000+j*8,'<Q',address);at(address+0xc,'<B',[24,25,26,27,28,29,30,255][(n+j)%8]);at(address+0x50,'<ff',rng.uniform(-10000,100000),rng.uniform(-10000,100000))
    w(0x2a67a0,'<12f',*[rng.uniform(-100,10000) for _ in range(12)])
    page=n%2;w(0x296944,'<II',page,0x77777777);peer_count=n%5;w(0x2c1df0,'<i',peer_count)
    for j in range(peer_count):
        index=(n+j)%110;w(0x2c1710+j*16,'<BBBBfff',index,0,0,0,rng.uniform(-10000,10000),rng.uniform(-10000,10000),123)
        record=B+0x299910+(page*110+index)*44;at(record+4,'<B',rng.choice([0,1,100,200]));content(record+6,b'PeerName_01234567890123456789abcd\0')
        at(record+0x26,'<B',rng.choice([0,1,3,8,31,32]));at(record+0x27,'<B',n%5==0);w(0x29bee8+index*16,'<H',[0,1,32767,32768,65534,65535][(n+j)%6])
    values=[0,1,5,6,7,17,100,199,200,255,256,257,0xffffffff,0x80000000,0x7fffffff]
    number=values[n%len(values)]
    if mode==3:number=[0,1,99,100,101,199,200,2147483647,0x80000000,0xffffffff][n%10] if n<32 else n-32
    at(IP,'<QIIQ',A,number,0,0x1122334455667788)
    return data
rows=[];failures=[];total_events=0;start=time.monotonic();counts={}
planned=[112,224,192,256,192,192]
with (a.output/'cases.jsonl').open('w') as log:
    for mode,total in enumerate(planned):
        for index in range(min(total,a.limit) if a.limit else total):
            packet=make(mode,index)
            try:
                expected,wanted_events=original(mode,packet)
                actual=C.create_string_buffer(bytes(packet));out_events=(C.c_uint64*4096)()
                words=lib.radar_producer_probe(mode,actual,out_events);observed=actual.raw[:packet_size];got_events=list(out_events)[:words]
                same=expected==observed and wanted_events==got_events;total_events+=len(wanted_events)//3
                row={'mode':mode,'case':index,'match':same,'original_sha256':hashlib.sha256(expected).hexdigest(),'recovered_sha256':hashlib.sha256(observed).hexdigest(),'reallocations':len(wanted_events)//3}
                if not same:
                    diffs=[]
                    for address,n,off in fields:
                        if expected[off:off+n]!=observed[off:off+n]:
                            bad=[i for i in range(n) if expected[off+i]!=observed[off+i]]
                            diffs.append({'field':hex(address),'different_bytes':len(bad),'first':[{'at':hex(address+i),'expected':expected[off+i:off+i+24].hex(),'observed':observed[off+i:off+i+24].hex()} for i in bad[:6]]})
                    failures.append({'mode':mode,'case':index,'differences':diffs,'expected_events':wanted_events,'observed_events':got_events})
                    for name,blobdata in [('input',packet),('original',expected),('recovered',observed)]:(a.output/(name+'.bin')).write_bytes(blobdata)
            except Exception as ex:
                failures.append({'mode':mode,'case':index,'exception':repr(ex)});row={'mode':mode,'case':index,'match':False,'exception':repr(ex)};(a.output/'input.bin').write_bytes(packet)
            rows.append(row);log.write(json.dumps(row)+'\n');log.flush();counts[str(mode)]=counts.get(str(mode),0)+1
            if failures:break
        print(json.dumps({'mode':mode,'cases':len(rows),'mismatches':len(failures),'seconds':time.monotonic()-start}),flush=True)
        if failures:break
source=Path(__file__).parent
result={'status':'PASS' if not failures else 'FAIL','cases':len(rows),'mismatches':len(failures),'counts':counts,'allocation_events':total_events,'source_identity':{name:hashlib.sha256((source/name).read_bytes()).hexdigest() for name in ['web_radar_producer.hpp','web_radar_producer.cpp','probe.cpp','verify.py']},'execution_vm':socket.gethostname(),'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'original_blocks':len(blocks),'boundaries':['realloc with full copy and events','CRT memcpy','CRT memset'],'original_formatter_identity_and_trig_executed':True,'network_contacted':False,'game_or_dma':False,'whole_application':False,'seconds':time.monotonic()-start,'utc':datetime.datetime.now(datetime.timezone.utc).isoformat()}
for name,value in [('verification.json',result),('failures.json',failures),('schema.json',fields),('original-blocks.json',[hex(x) for x in sorted(blocks)])]:(a.output/name).write_text(json.dumps(value,indent=2)+'\n')
print(json.dumps(result));raise SystemExit(bool(failures))
