"""EB2 original-instruction differential for ten real post-read consumers."""
import argparse,ctypes as C,datetime,hashlib,json,random,socket,struct,sys,time
from pathlib import Path
assert socket.gethostname().upper()=='PC-20260922EB2'
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for n in ['image','probe','output']:p.add_argument('--'+n,type=Path,required=True)
a=p.parse_args();a.output.mkdir(exist_ok=False)
raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
B,P,S,T=0x140000000,0x7e000000000,0x7f000000000,0x7d000000000;M=(1<<64)-1
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
for address,size in [(B,(len(raw)+4095)&~4095),(P,0x20000),(S,0x100000),(T,4096)]:u.mem_map(address,size)
u.mem_write(B,raw)
lib=C.CDLL(str(a.probe));lib.results_schema.argtypes=[C.c_void_p];lib.results_schema.restype=C.c_uint32
lib.results_probe.argtypes=[C.c_uint32,C.c_void_p,C.c_uint32];lib.results_probe.restype=None
triples=(C.c_uint64*2048)();num=lib.results_schema(triples)
fields=[tuple(triples[i*3:i*3+3]) for i in range(num)];packet_size=max(off+size for address,size,off in fields)
def offset(address):
    for b,size,off in fields:
        if b<=address<b+size:return off+address-b
    raise KeyError(hex(address))
def write(data,address,fmt,*v):struct.pack_into(fmt,data,offset(address),*v)
def read(data,address,fmt):return struct.unpack_from(fmt,data,offset(address))[0]
def reg(name):return u.reg_read(getattr(X,'UC_X86_REG_'+name.upper()))
def setreg(name,v):u.reg_write(getattr(X,'UC_X86_REG_'+name.upper()),v&M)
def put(address,fmt,*v):u.mem_write(address,struct.pack(fmt,*v))
names=['world','camera','status','entity','detail','controls','primary','secondary','selection','chains']
starts=[0x7497c,0x48548,0x69864,0x6963c,0x6a4d0,0x74568,0x49e94,0x499c4,0x49be0,0x4a468]
ends=[0x74a17,0x48689,0x6988f,0x6967c,0x6a53e,0x745cd,0x4a0d6,0x49b2b,0x49c3e,0x4a74c]
done=False;op=0
def hook(emu,pc,size,user):
    global done
    if pc==T:done=True;emu.emu_stop();return
    if not B+starts[op]<=pc<B+ends[op]:raise RuntimeError(f'Unexpected instruction {pc:x}')
u.hook_add(U.UC_HOOK_CODE,hook)
rows=[];failures=[];counts={};began=time.monotonic()
def finish():
    folders=[Path(__file__).parent,Path(__file__).parent.parent/'frame_reads']
    result={'status':'FAIL' if failures else 'PASS','cases':len(rows),'mismatches':len(failures),'counts':counts,
        'execution_vm':socket.gethostname(),'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),
        'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),
        'source_identity':{str(p.relative_to(Path(__file__).parent.parent)):hashlib.sha256(p.read_bytes()).hexdigest() for d in folders for p in d.iterdir() if p.is_file()},
        'original_functions':[f'{x:X}' for x in starts],'boundaries':[],'seconds':time.monotonic()-began,
        'input_domain':['primary subobject array count <= 4 from its previous validated stage','chain identity selector -1 or 0..3',
                        'qNaN/sNaN/subnormal/infinity/signed-zero and five MXCSR configurations'],
        'physical_dma':False,'real_vmm_io':False,'full_54A28':False,'whole_application':False}
    for name,value in [('verification-frame-results.json',result),('runs.json',rows),('failures.json',failures),('schema.json',fields)]:
        (a.output/name).write_text(json.dumps(value,indent=2)+'\n',encoding='utf-8')
    print(json.dumps(result),flush=True)
def test(operation,packet,label,csr=0x1f80):
    global op,done
    op=operation;done=False
    for address,size,off in fields:u.mem_write(address,bytes(packet[off:off+size]))
    for name in ['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:setreg(name,0)
    setreg('eflags',0x202);setreg('mxcsr',csr);setreg('rsp',S+0x80008);put(reg('rsp'),'<Q',T)
    u.emu_start(B+starts[op],0,count=20000);assert done,'Original instruction budget exhausted'
    expected=bytearray(packet_size)
    for address,size,off in fields:expected[off:off+size]=u.mem_read(address,size)
    actual=C.create_string_buffer(bytes(packet));lib.results_probe(op,actual,csr);actual=actual.raw[:packet_size]
    ok=expected==actual;rows.append({'id':label,'kind':names[op],'match':ok,'mxcsr':csr});counts[names[op]]=counts.get(names[op],0)+1
    if not ok:
        diffs=[{'address':hex(address),'original':expected[off:off+size].hex(),'recovered':actual[off:off+size].hex()}
               for address,size,off in fields if expected[off:off+size]!=actual[off:off+size]]
        failures.append({'id':label,'input':packet.hex(),'mxcsr':csr,'fields':diffs});finish();raise SystemExit(1)
    return bytearray(actual)
rng=random.Random(0x7497c49e94)
floats=[0,0x80000000,1,0x80000001,0x3f800000,0xbf800000,0x3ca3d70a,0x3b03126f,0x3e4ccccd,
        0x4e6e6b28,0xce6e6b28,0x4e6e6b27,0x7f800000,0xff800000,0x7fc01234,0xffc05678,0x7f801234,
        0xbf000000,0x42220000,0xc3348000,0x43348000,0x41f00000,0x42a00000]
ptrs=[0,8,0xfff8,0x10000,0x10008,0x10001,0x7ffffffffff8,0x800000000000,M,0x800008]
def new(n):
    d=bytearray(rng.randbytes(packet_size))
    def w(r,fmt,*v):write(d,B+r,fmt,*v)
    now=[0,1,1000,3000,12345,-1,(1<<63)-1,-(1<<63)][n%8]
    w(0x2876b0,'<q',now)
    for i,r in enumerate([0x2a5cf7,0x2a5d0c,0x2a549a,0x2a549b,0x2a549d,0x2a549e,0x2a5cf4,0x2a5cf6,0x2a542d,0x2a544c,0x2a544e]):w(r,'<B',[0,1,2,255][(n//3+i)%4])
    for i,r in enumerate([0x2a72e8,0x2a72f0,0x2a7318,0x2a731c,0x2a7320,0x2a7324,0x2a72d0,0x2a72d4]):w(r,'<I',[0,1,4,8,12,0xffffffff][(n//2+i)%6])
    for i,r in enumerate([0x2876d8,0x2a6500,0x2a72d8,0x2a64a8,0x2a5368,0x2a5370]):w(r,'<Q',ptrs[(n+i)%len(ptrs)])
    w(0x2a64b0,'<I',[0,1,0xffffffff,1000000,0x7fffffff,0x80000000][n%6]);w(0x2a64b4,'<I',0 if n%3 else 1000000)
    w(0x2a72e0,'<II',[0,1000000,1000001,(-1000000)&0xffffffff,(-1000001)&0xffffffff][n%5],n%2)
    for i,r in enumerate([0x2a72ec,0x2a7314,0x209008,0x20900c,0x2a6798,0x2a679c]):w(r,'<I',floats[(n+i*3)%len(floats)])
    for r in [0x2a72f8,0x2a7308]:w(r,'<3I',*[floats[(n+i)%len(floats)] for i in range(3)])
    w(0x2a6531,'<B',[0,4,5,255][n%4]);w(0x2a6534,'<I',[0,1,2,0xffffffff][n//4%4])
    w(0x2a6e68,'<i',[-1,0,1,4,8][n%5]);w(0x2a6f3c,'<i',[-1,0,1,4,8][n//5%5])
    w(0x2a6e98,'<Q',P+0x100);w(0x2a6f70,'<Q',P+0x200)
    w(0x2a6ea8,'<Q',0 if n%3==0 else P+0x1000+(n%8)*0x160)
    w(0x2a6fe0,'<Q',P+0x6000);w(0x2a6788,'<Q',P+0x7000)
    for i in range(32):write(d,P+0x7010+i*24,'<Q',0)
    for i in range(8):
        aa=P+0x1000+i*0x160;bb=P+0x4000+i*0x90
        write(d,P+0x100+8*i,'<Q',aa);write(d,P+0x200+8*i,'<Q',bb)
        for r in [0x19,0x1a]:write(d,aa+r,'<B',[0,1,255][(n+i+r)%3])
        write(d,aa+0x14,'<B',0x25 if (n+i)%2 else 1)
        write(d,aa+0x99,'<B',(n+i)%4);write(d,aa+0x9a,'<B',(n+i)%5)
        write(d,aa+0xc0,'<i',[-1,0,1,4][(n+i)%4])
        for r in [0x78,0x80,0xb0]:write(d,aa+r,'<Q',(now-[0,100,101,999,1000,1001,3000,3001][(n+i)%8])&M)
        for j,r in enumerate([0xa0,0xa8,0xb8,0xc8,0xd0,0xd8,0xe0]):write(d,aa+r,'<Q',ptrs[(n+i+j)%len(ptrs)])
        for j,r in enumerate([0x20,0x24,0x28,0x2c,0x30,0x34,0x38,0x3c]):write(d,aa+r,'<I',floats[(n+i+j)%len(floats)])
        for r in [0xd,0x10]:write(d,bb+r,'<B',[0,1,255][(n+i+r)%3])
        for r in [0x20,0x28]:write(d,bb+r,'<Q',(now-[0,499,500,501,1000,1001,-1][(n+i)%7])&M)
        for j,r in enumerate([0x50,0x54,0x58,0x5c,0x60,0x64]):write(d,bb+r,'<I',floats[(n+i+j)%len(floats)])
    w(0x2a544d,'<B',[0,1,2,4,8,16,31,255][n%8]);w(0x20ad4c,'<i',[-1,0,1,2,3][n%5])
    for i in range(5):
        r=0x2a67d0+i*0x48
        for j,off in enumerate([0,8,16,24,36]):w(r+off,'<Q',ptrs[(n+i+j)%len(ptrs)])
        w(r+32,'<I',[0,1,16,17,0xffffffff][(n+i)%5]);w(r+44,'<I',[0,1,99,100,0xffffffff][(n+i)%5])
        w(r+0x44,'<B',[0,1,2,3,4,5,255][(n+i)%7]);w(r+56,'<3I',*[floats[(n+i+j)%len(floats)] for j in range(3)])
    return d
for operation in range(10):
    for n in range(400):test(operation,new(n),f'{names[operation]}-{n}',[0x1f80,0x9fc0,0x3f80,0x5f80,0x7f80][n%5])
    print(json.dumps({'function':names[operation],'completed':len(rows),'mismatches':0}),flush=True)
# World offset inclusive bounds, including 32-bit wraparound.
for x in [-1000001,-1000000,-999999,0,999999,1000000,1000001,-(1<<31),(1<<31)-1]:
    for y in [-1000001,-1000000,0,1000000,1000001]:
        d=new(1);write(d,B+0x2a5cf7,'<B',1);write(d,B+0x2a72e8,'<I',8);write(d,B+0x2a72e0,'<ii',x,y)
        test(0,d,f'world-pair-{x}-{y}')
# Explicit numeric thresholds, short reads, and NaN handling.
for operation,rvas,bounds in [(0,[0x2a72ec],[-10000.,1e7]),(1,[0x2a7314],[1.,170.]),
                            (5,[0x209008,0x20900c],[0.002,0.2]),(8,[0x2a6798],[-0.5,40.5]),(8,[0x2a679c],[-180.5,180.5])]:
    values=list(floats)
    for v in bounds:
        bits=struct.unpack('<I',struct.pack('<f',v))[0];values += [bits-1,bits,bits+1]
    for rva in rvas:
        for v in values:
            d=new(1)
            for r in [0x2a5cf7,0x2a5d0c,0x2a5cf6,0x2a542d]:write(d,B+r,'<B',1)
            for r in [0x2a72f0,0x2a7320]:write(d,B+r,'<I',4)
            write(d,B+0x2a5368,'<Q',0x10000);write(d,B+0x2a5370,'<Q',0x20000)
            write(d,B+0x2a6798,'<2f',1.,1.);write(d,B+rva,'<I',v)
            test(operation,d,f'float-{operation}-{rva:x}-{v:x}')
# Primary stationary timeouts and equality (including signed zeros and NaNs).
for delta in [100,101,1000,1001,3000,3001]:
    for tag in [1,0x25]:
        for x in [0.,30.,30.00001,float('nan')]:
            d=new(4);aa=P+0x1000
            write(d,B+0x2a6e68,'<i',1);write(d,B+0x2a6ea8,'<Q',aa);write(d,B+0x2a64b0,'<II',0,0)
            write(d,aa+0x19,'<BB',1,1);write(d,aa+0x14,'<B',tag);write(d,aa+0x28,'<3f',x,0.,0.)
            write(d,aa+0x34,'<3f',0.,0.,0.);write(d,aa+0x78,'<QQ',(12345-delta)&M,(12345-delta)&M)
            write(d,aa+0x20,'<2f',x,x);test(6,d,f'primary-time-{delta}-{tag}-{x}')
# Secondary previous-value restoration, stationary timeout, and both flag bytes.
for delta in [499,500,501,1000,1001]:
    for v in [(0.,0.,0.),(-0.,0.,0.),(10.,20.,30.),(float('nan'),0.,1.),(1e9,0.,1.)]:
        d=new(4);bb=P+0x4000;write(d,B+0x2a6f3c,'<i',1);write(d,B+0x2a64b0,'<II',0,0)
        write(d,bb+0x10,'<H',0x7f01);write(d,bb+0xd,'<B',1);write(d,bb+0x50,'<3f',*v);write(d,bb+0x5c,'<3f',10.,20.,30.)
        write(d,bb+0x20,'<QQ',(12345-delta)&M,(12345-delta)&M);test(7,d,f'secondary-time-{delta}-{v}')
# Complete and incomplete pointer-chain stages, preserving real prior output.
for identity in [-1,0,1,2,3]:
    d=new(8);write(d,B+0x2a544c,'<B',2);write(d,B+0x20ad4c,'<i',identity)
    for step in range(6):
        write(d,B+0x2a544d,'<B',31);write(d,B+0x2a544e,'<B',1)
        for i in range(5):
            r=B+0x2a67d0+i*0x48
            for off in [0,8,16,24,36]:write(d,r+off,'<Q',0x10000+i*0x1000+off*8)
            write(d,r+32,'<I',16);write(d,r+44,'<i',99);write(d,r+0x44,'<B',min(step,4 if i==4 else 5))
            write(d,r+56,'<3f',float(i+1),float(i+2),float(i+3))
        d=test(9,d,f'chain-stages-{identity}-{step}')
finish()
