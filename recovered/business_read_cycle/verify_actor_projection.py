"""EB2 CPU oracle for complete 33C58, 7F7C and 42B8."""
from pathlib import Path
import argparse,ctypes as C,datetime,hashlib,json,math,random,socket,struct,time
if socket.gethostname().upper()!='PC-20260922EB2':raise SystemExit('Verified EB2 only')
p=argparse.ArgumentParser()
for name in ['image','probe','reference','output']:p.add_argument('--'+name,type=Path,required=True)
p.add_argument('--count',type=int,default=4096)
a=p.parse_args();a.output.mkdir(exist_ok=False);raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
B,P=0x140000000,0x7e000000000
lib=C.CDLL(str(a.probe));schema=lib.actor_projection_schema;probe=lib.actor_projection_probe
schema.argtypes=[C.c_void_p];schema.restype=C.c_uint32;probe.argtypes=[C.c_uint32,C.c_void_p,C.c_uint32];probe.restype=None
triples=(C.c_uint64*256)();number=schema(triples);fields=[tuple(triples[i*3:i*3+3]) for i in range(number)];packet_size=max(n+off for _,n,off in fields)
def offset(address):
    for start,size,off in fields:
        if start<=address<start+size:return off+address-start
    raise KeyError(hex(address))
def write(packet,address,fmt,*values):struct.pack_into(fmt,packet,offset(address),*values)
def fill(packet,address,blob):off=offset(address);packet[off:off+len(blob)]=blob
k=C.WinDLL('kernel32',use_last_error=True)
k.VirtualAlloc.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32,C.c_uint32];k.VirtualAlloc.restype=C.c_void_p
k.VirtualProtect.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32,C.POINTER(C.c_uint32)];k.VirtualProtect.restype=C.c_int
k.VirtualFree.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32];k.VirtualFree.restype=C.c_int
image=k.VirtualAlloc(None,len(raw),0x3000,4)
if not image:raise C.WinError(C.get_last_error())
C.memmove(image,raw,len(raw));old=C.c_uint32()
if not k.VirtualProtect(image,len(raw),2,C.byref(old)):raise C.WinError(C.get_last_error())
for begin,length,permission in [(0x2000,0x3000,0x20),(0x7000,0x2000,0x20),(0x33000,0x2000,0x20),(0xf4000,0x6000,0x20),(0x287000,0x1000,4),(0x2a6000,0x2000,4),(0x2e8000,0x1000,4)]:
    if not k.VirtualProtect(image+begin,length,permission,C.byref(old)):raise C.WinError(C.get_last_error())
native=C.CDLL(str(a.reference)).native_actor_projection_reference
native.argtypes=[C.c_void_p,C.c_uint32,C.c_void_p,C.c_void_p,C.c_uint32];native.restype=None
def fb(value):return struct.unpack('<I',struct.pack('<f',value))[0]
edges=[0,0x80000000,1,0x80000001,0x007fffff,0x807fffff,0x00800000,0x80800000,0x7f7fffff,0xff7fffff,0x7f800000,0xff800000,0x7fc00000,0xffc00000,0x7f812345,0xff812345,0x7fc12345,0xffc54321]
for value in [1e-7,1e-6,-1.25,1.25,0.4999995,-0.4999995,0.5,1,90,180,360,10000]:
    for delta in [-1,0,1]:edges.append((fb(value)+delta)&0xffffffff)
def make(mode,n):
    rng=random.Random(0x33c58+mode*10000+n);packet=bytearray(rng.randbytes(packet_size))
    def w(r,fmt,*v):write(packet,B+r,fmt,*v)
    def v(address,fmt,*values):write(packet,address,fmt,*values)
    w(0x28769c,'<B',n%3==0);w(0x2876e0,'<3f',0,0,0);w(0x2876f0,'<3f',*[rng.uniform(-10000,10000) for _ in range(3)])
    w(0x2876ec,'<f',960);w(0x2876fc,'<f',540);w(0x2e8e70,'<f',960);w(0x2e8e74,'<f',540)
    w(0x287700,'<16f',1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1)
    for axis in range(3):w(0x287740+axis*16,'<3f',*[float(axis==i) for i in range(3)])
    w(0x2a7628,'<2I',rng.getrandbits(32),rng.getrandbits(32));w(0x2a6778,'<QQ',rng.choice([0,1,0xffffffffffffffff]),rng.choice([0,1,0xffffffffffffffff]))
    q=[rng.uniform(-1,1) for _ in range(4)];length=math.sqrt(sum(x*x for x in q));q=[x/length for x in q]
    v(P+0x1bc,'<12f',*q,*[rng.uniform(-100,100) for _ in range(3)],0,*[rng.uniform(-2,2) for _ in range(3)],0)
    v(P+0x89,'<B',n%17!=0);v(P+0x8e,'<B',n%11==0);v(P+0x8d,'<B',n%7==0);v(P+0x1e,'<B',n%5==0)
    v(P+0x18,'<B',[1,10,11,12,13,14,21,255][n%8]);v(P+0x20,'<B',n//8%5)
    for at in [0x278,0x284,0x290,0x368]:v(P+at,'<3f',*[rng.uniform(-20,20) for _ in range(3)])
    v(P+0x10000,'<3f',rng.uniform(-100,100),rng.uniform(-100,100),rng.uniform(-50,150));v(P+0x10018,'<f',rng.uniform(-100,100))
    if n%4==0:
        for r in [0x2876e0,0x287740,0x287750,0x287760]:w(r,'<3f',*[rng.uniform(-10,10) for _ in range(3)])
        w(0x287700,'<16f',*[rng.uniform(-2,2) for _ in range(16)])
        for r in [0x2876ec,0x2876fc,0x2e8e70,0x2e8e74]:w(r,'<f',rng.uniform(-10,1000))
    if n%5==0:
        positions=[B+0x2876e0,B+0x2876f4,B+0x2876ec,B+0x2876fc,B+0x287700,B+0x287708,B+0x287728,B+0x2e8e70,B+0x2e8e74,P+0x1bc,P+0x1c0,P+0x1c4,P+0x1c8,P+0x1cc,P+0x1dc,P+0x278,P+0x368,P+0x10008,P+0x10018]
        v(positions[(n//5)%len(positions)],'<I',edges[(n//5)//len(positions)%len(edges)])
    if mode and n%2==0:v(P+0x10008,'<I',edges[n//2%len(edges)])
    if mode and n%13==0:
        for i in range(3):v(P+0x10000+i*4,'<I',rng.getrandbits(32))
    return packet
start=time.monotonic();rows=[];failures=[];counts=[0,0,0]
for mode in range(3):
    for index in range(a.count):
        mxcsr=[0x1f80,0x3f80,0x5f80,0x7f80,0x9fc0][index%5]
        packet=make(mode,index);original=C.create_string_buffer(bytes(packet))
        for address,size,off in fields:
            if B<=address<B+len(raw):C.memmove(image+address-B,C.addressof(original)+off,size)
        native(image,mode,C.addressof(original)+offset(P),C.addressof(original)+offset(P+0x10000),mxcsr)
        for address,size,off in fields:
            if B<=address<B+len(raw):C.memmove(C.addressof(original)+off,image+address-B,size)
        expected=original.raw[:packet_size];actual=C.create_string_buffer(bytes(packet));probe(mode,actual,mxcsr);observed=actual.raw[:packet_size]
        match=expected==observed;rows.append({'mode':mode,'id':index,'mxcsr':hex(mxcsr),'match':match});counts[mode]+=1
        if not match:
            differences=[]
            for address,size,off in fields:
                left,right=expected[off:off+size],observed[off:off+size]
                if left!=right:
                    at=[i for i,(x,y) in enumerate(zip(left,right)) if x!=y]
                    differences.append({'address':hex(address),'bytes':len(at),'first':[{'offset':hex(i),'original':left[i:i+16].hex(),'recovered':right[i:i+16].hex()} for i in at[:10]]})
            failures.append({'mode':mode,'id':index,'mxcsr':hex(mxcsr),'fields':differences});(a.output/'failed-input.bin').write_bytes(packet);break
        if len(rows)%1024==0:print(json.dumps({'completed':len(rows),'mismatches':len(failures),'mode':mode}),flush=True)
    if failures:break
k.VirtualFree(image,0,0x8000)
result={'status':'PASS' if not failures and len(rows)==a.count*3 else 'FAIL','cases':len(rows),'planned':a.count*3,'mismatches':len(failures),'counts':dict(zip(['actor_project','project_point_depth','point_screen_size'],counts)),
        'oracle':'actual EB2 CPU original routines with all original math callees','vm':socket.gethostname(),'seconds':time.monotonic()-start,'image_sha256':digest,
        'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'reference_sha256':hashlib.sha256(a.reference.read_bytes()).hexdigest(),
        'source_identity':{name:hashlib.sha256((Path(__file__).parent/name).read_bytes()).hexdigest() for name in ['actor_projection.hpp','actor_projection.cpp','actor_projection_probe.cpp','verify_actor_projection.py','../remaining_task_stages/rotation_math.cpp']},
        'whole_54a28':False,'real_game_or_dma':False,'mxcsr_flags_compared':False,'utc':datetime.datetime.now(datetime.timezone.utc).isoformat()}
for name,value in [('verification-actor-projection.json',result),('runs.json',rows),('failures.json',failures),('schema.json',fields)]:
    (a.output/name).write_text(json.dumps(value,indent=2)+'\n',encoding='utf-8')
print(json.dumps(result),flush=True);raise SystemExit(0 if result['status']=='PASS' else 1)
