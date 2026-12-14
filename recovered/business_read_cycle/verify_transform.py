"""Bounded EB2-only exact comparison against audited original CPU math bodies."""
from pathlib import Path
import argparse,ctypes as C,datetime,hashlib,json,math,random,socket,struct,time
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
for offset,length in [(0x2000,0x3000),(0xf4000,0x6000)]:
    if not k.VirtualProtect(image+offset,length,0x20,C.byref(old)):raise C.WinError(C.get_last_error())
native=C.CDLL(str(a.reference)).native_transform_reference
native.argtypes=[C.c_void_p,C.c_uint32,C.POINTER(C.c_uint32),C.POINTER(C.c_uint32),C.c_uint32];native.restype=None
probe=C.CDLL(str(a.probe)).transform_math_probe
probe.argtypes=[C.c_uint32,C.POINTER(C.c_uint32),C.POINTER(C.c_uint32),C.c_uint32];probe.restype=None
names=['matrix_multiply','quaternion_multiply','matrix_to_quaternion','normalize_axes','normalize_quaternion','rotate_vector','euler_quaternion','matrix_compose','compose_negative','compose']
rvas=[0x25ec,0x2a60,0x32bc,0x384c,0x40a4,0x3a6c,0x3b58,0x3004,0x3600,0x34d8]
def fb(v):return struct.unpack('<I',struct.pack('<f',v))[0]
identity=[fb(v) for v in [0,0,0,1,0,0,0,0,1,1,1,0,0,0,0,0]]
matrix=[fb(v) for v in [1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1]]
rng=random.Random(0x34d855ac5);cases=[]
def case(mode,first,second=None,third=None,label='',mxcsr=0x1f80):
    cases.append((mode,first+(second or [0]*16)+(third or [0x322bcc77]+[0]*15),label,mxcsr))
def transform():
    q=[rng.uniform(-1,1) for _ in range(4)];length=math.sqrt(sum(v*v for v in q));q=[v/length for v in q]
    return [fb(v) for v in q+[rng.uniform(-100,100) for _ in range(3)]+[0]+[rng.uniform(-3,3) for _ in range(3)]+[0]*5]
for mode in range(10):
    for i in range(512):
        first=transform() if mode in [8,9] else [fb(rng.uniform(-100,100)) for _ in range(16)]
        second=transform() if mode in [8,9] else [fb(rng.uniform(-100,100)) for _ in range(16)]
        third=[fb(rng.choice([-1,0,1])*rng.uniform(0,3)) for _ in range(16)] if mode==7 else None
        case(mode,first,second,third,f'finite-{i}')
    for i in range(128):case(mode,[rng.getrandbits(32) for _ in range(16)],[rng.getrandbits(32) for _ in range(16)],label=f'raw-{i}')
edge=[0,0x80000000,1,0x80000001,0x007fffff,0x807fffff,0x00800000,0x80800000,0x7f7fffff,0xff7fffff,0x7f800000,0xff800000,0x7fc00000,0xffc00000,0x7f812345,0xff812345,0x7fc12345,0xffc54321]
for value in [1e-8,1e-4,0.5,1.0,10000.0,10001.0,180,360]:
    for delta in [-1,0,1]:edge.extend([(fb(value)+delta)&0xffffffff,((fb(value)+delta)^0x80000000)&0xffffffff])
for mode in range(10):
    count=3 if mode==6 else 4 if mode in [1,4,5] else 12 if mode in [8,9] else 16
    for j,value in enumerate(edge):
        first=list(identity if mode in [8,9] else matrix if mode in [0,2,3,7] else identity)
        first[j%count]=value
        case(mode,first,identity if mode in [8,9] else matrix,label=f'edge-{j}')
    for mxcsr in [0x3f80,0x5f80,0x7f80,0x9fc0]:
        for i in range(16):
            first=transform() if mode in [8,9] else [fb(rng.uniform(-10,10)) for _ in range(16)]
            second=transform() if mode in [8,9] else matrix
            case(mode,first,second,label=f'rounding-{mxcsr:x}-{i}',mxcsr=mxcsr)
start=time.monotonic();failures=[];completed=0;counts={name:0 for name in names}
with (a.output/'cases.jsonl').open('w',encoding='utf-8') as log:
    for mode,inputs,label,mxcsr in cases:
        inp=(C.c_uint32*48)(*inputs);original=(C.c_uint32*16)(*([0xcccccccc]*16));actual=(C.c_uint32*16)(*([0xcccccccc]*16))
        native(image,mode,inp,original,mxcsr);probe(mode,inp,actual,mxcsr)
        expected=list(original);observed=list(actual);match=expected==observed
        row={'mode':names[mode],'rva':hex(rvas[mode]),'case':label,'mxcsr':hex(mxcsr),'input':[hex(v) for v in inputs],
             'expected':[hex(v) for v in expected],'actual':[hex(v) for v in observed],'match':match}
        log.write(json.dumps(row)+'\n');completed+=1;counts[names[mode]]+=1
        if not match:
            failures.append(row)
            if len(failures)>=a.max_failures:break
        if completed%512==0:log.flush();print(json.dumps({'completed':completed,'planned':len(cases),'mismatches':len(failures)}),flush=True)
if not k.VirtualFree(image,0,0x8000):raise C.WinError(C.get_last_error())
result={'status':'PASS' if completed==len(cases) and not failures else 'FAIL','cases':completed,'planned':len(cases),'mismatches':len(failures),
        'counts':counts,'oracle':'EB2 CPU audited original math routines','original_helpers_replaced':False,'whole_application':False,
        'mxcsr_flags_compared':False,'all_output_words_and_padding_compared':True,'vm':socket.gethostname(),'seconds':time.monotonic()-start,
        'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'reference_sha256':hashlib.sha256(a.reference.read_bytes()).hexdigest(),
        'source_identity':{name:hashlib.sha256((Path(__file__).parent/name).read_bytes()).hexdigest() for name in ['transform_math.cpp','transform_math.hpp','transform_probe.cpp','verify_transform.py']},
        'utc':datetime.datetime.now(datetime.timezone.utc).isoformat()}
for name,data in [('verification-transform.json',result),('mismatches.json',failures)]:
    (a.output/name).write_text(json.dumps(data,indent=2)+'\n',encoding='utf-8')
print(json.dumps(result),flush=True);raise SystemExit(0 if result['status']=='PASS' else 1)
