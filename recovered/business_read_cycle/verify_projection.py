"""EB2 CPU oracle for tangent, Euler matrix, projection owner and movement."""
from pathlib import Path
import argparse,ctypes as C,datetime,hashlib,json,random,socket,struct,time
if socket.gethostname().upper()!='PC-20260922EB2':raise SystemExit('Verified EB2 only')
p=argparse.ArgumentParser()
for name in ['image','probe','reference','output']:p.add_argument('--'+name,type=Path,required=True)
p.add_argument('--max-failures',type=int,default=10)
a=p.parse_args();a.output.mkdir(exist_ok=False)
raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
k=C.WinDLL('kernel32',use_last_error=True)
k.VirtualAlloc.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32,C.c_uint32];k.VirtualAlloc.restype=C.c_void_p
k.VirtualProtect.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32,C.POINTER(C.c_uint32)];k.VirtualProtect.restype=C.c_int
k.VirtualFree.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32];k.VirtualFree.restype=C.c_int
image=k.VirtualAlloc(None,len(raw),0x3000,0x04)
if not image:raise C.WinError(C.get_last_error())
C.memmove(image,raw,len(raw));old=C.c_uint32()
if not k.VirtualProtect(image,len(raw),0x02,C.byref(old)):raise C.WinError(C.get_last_error())
for offset,length,permission in [(0x3000,0x1000,0x20),(0x7000,0x1000,0x20),(0xf4000,0x6000,0x20),(0x209000,0x1000,4),(0x287000,0x1000,4),(0x2e8000,0x1000,4)]:
    if not k.VirtualProtect(image+offset,length,permission,C.byref(old)):raise C.WinError(C.get_last_error())
native=C.CDLL(str(a.reference)).native_projection_reference
native.argtypes=[C.c_void_p,C.c_uint32,C.POINTER(C.c_uint32),C.POINTER(C.c_uint32),C.c_uint32];native.restype=None
probe=C.CDLL(str(a.probe)).projection_probe
probe.argtypes=[C.c_uint32,C.POINTER(C.c_uint32),C.POINTER(C.c_uint32),C.c_uint32];probe.restype=None
names=['tangent','euler_matrix','update_projection','update_movement'];rvas=[0xf5050,0x7b20,0x319c,0x3e78]
def fb(v):return struct.unpack('<I',struct.pack('<f',v))[0]
rng=random.Random(0xf5050319c);cases=[]
def case(mode,inputs,label,mxcsr=0x1f80):cases.append((mode,inputs+[0]*(16-len(inputs)),label,mxcsr))
edges=[0,0x80000000,1,0x80000001,0x007fffff,0x807fffff,0x00800000,0x80800000,0x7f7fffff,0xff7fffff,0x7f800000,0xff800000,0x7fc00000,0xffc00000,0x7f812345,0xff812345,0x7fc12345,0xffc54321]
for value in [0.5,1,1.5707963267948966,3.141592653589793,90,180,360,8192,8256,10000,1e8]:
    for delta in range(-4,5):edges.extend([(fb(value)+delta)&0xffffffff,((fb(value)+delta)^0x80000000)&0xffffffff])
for mxcsr in [0x1f80,0x3f80,0x5f80,0x7f80,0x9fc0]:
    for i,value in enumerate(edges):case(0,[value],f'edge-{i}',mxcsr)
    for exponent in range(256):
        for sign in [0,0x80000000]:
            for mantissa in [0,1,0x3fffff,0x7fffff,rng.getrandbits(23)]:
                case(0,[sign|(exponent<<23)|mantissa],f'exponent-{exponent}-{sign:x}-{mantissa:x}',mxcsr)
for i in range(4096):case(0,[rng.getrandbits(32)],f'random-bits-{i}')
for mode in [1,2,3]:
    for mxcsr in [0x1f80,0x3f80,0x5f80,0x7f80,0x9fc0]:
        for i in range(256):
            if mode==1:inputs=[fb(rng.uniform(-36000,36000)) for _ in range(3)]
            elif mode==2:
                inputs=[fb(rng.uniform(-3600,3600)) for _ in range(3)]+[fb(rng.uniform(0,360)),fb(rng.uniform(100,4000)),fb(rng.uniform(0.1,4)),0,127,rng.getrandbits(32)]
                inputs[6]=inputs[3] if i%2 else fb(rng.uniform(1,200))
            else:inputs=[fb(rng.uniform(-100,100)) for _ in range(5)]
            case(mode,inputs,f'finite-{i}',mxcsr)
        for i in range(128):case(mode,[rng.getrandbits(32) for _ in range(9)],f'random-bits-{i}',mxcsr)
        for index,value in enumerate(edges):
            inputs=[fb(10),fb(20),fb(30),fb(90),fb(1920),fb(1),fb(90),0,0x12345678] if mode==2 else [fb(1)]*9
            count=3 if mode==1 else 7 if mode==2 else 5;inputs[index%count]=value
            case(mode,inputs,f'edge-{index}',mxcsr)
start=time.monotonic();failures=[];completed=0;counts={name:0 for name in names}
with (a.output/'cases.jsonl').open('w',encoding='utf-8') as log:
    for mode,inputs,label,mxcsr in cases:
        inp=(C.c_uint32*16)(*inputs);original=(C.c_uint32*32)(*([0xcccccccc]*32));actual=(C.c_uint32*32)(*([0xcccccccc]*32))
        native(image,mode,inp,original,mxcsr);probe(mode,inp,actual,mxcsr)
        expected=list(original);observed=list(actual);match=expected==observed
        row={'mode':names[mode],'rva':hex(rvas[mode]),'case':label,'mxcsr':hex(mxcsr),'input':[hex(v) for v in inputs],
             'expected':[hex(v) for v in expected],'actual':[hex(v) for v in observed],'match':match}
        log.write(json.dumps(row)+'\n');completed+=1;counts[names[mode]]+=1
        if not match:
            failures.append(row)
            if len(failures)>=a.max_failures:break
        if completed%4096==0:log.flush();print(json.dumps({'completed':completed,'planned':len(cases),'mismatches':len(failures)}),flush=True)
if not k.VirtualFree(image,0,0x8000):raise C.WinError(C.get_last_error())
result={'status':'PASS' if completed==len(cases) and not failures else 'FAIL','cases':completed,'planned':len(cases),'mismatches':len(failures),
        'counts':counts,'oracle':'EB2 CPU audited original routines including original tangent and trig','original_helpers_replaced':False,'whole_application':False,
        'mxcsr_flags_compared':False,'all_output_words_and_retained_words_compared':True,'vm':socket.gethostname(),'seconds':time.monotonic()-start,
        'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'reference_sha256':hashlib.sha256(a.reference.read_bytes()).hexdigest(),
        'source_identity':{name:hashlib.sha256((Path(__file__).parent/name).read_bytes()).hexdigest() for name in ['projection_update.cpp','projection_update.hpp','projection_probe.cpp','verify_projection.py','../graphics_math/tangent.cpp','../graphics_math/tangent_tables.hpp']},
        'utc':datetime.datetime.now(datetime.timezone.utc).isoformat()}
for name,data in [('verification-projection.json',result),('mismatches.json',failures)]:
    (a.output/name).write_text(json.dumps(data,indent=2)+'\n',encoding='utf-8')
print(json.dumps(result),flush=True);raise SystemExit(0 if result['status']=='PASS' else 1)
