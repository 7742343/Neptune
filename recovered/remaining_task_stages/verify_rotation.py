"""EB2-only original SSE low-lane and quaternion differential verification.

All original F5680/F5760 instructions are executed, including slow paths.
No math helper replacement, libm oracle or machine-code payload in the source.
"""
from pathlib import Path
import argparse,ctypes as C,datetime,hashlib,json,math,random,socket,struct,sys,time
if socket.gethostname().upper()!='PC-20260922EB2':raise SystemExit('Verified EB2 only')
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for name in ['image','probe','output']:p.add_argument('--'+name,type=Path,required=True)
p.add_argument('--mode',choices=['all','asin','atan2','quaternion'],default='all')
p.add_argument('--max-failures',type=int,default=1)
p.add_argument('--native-reference',type=Path,help='EB2-only bridge to the audited original math code on CPU')
a=p.parse_args();a.output.mkdir(exist_ok=False)
raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
B,S,P,T=0x140000000,0x7f000000000,0x7e000000000,0x7d000000000
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
for address,size in [(B,(len(raw)+4095)&~4095),(S,0x100000),(P,0x1000),(T,4096)]:u.mem_map(address,size)
u.mem_write(B,raw);u.mem_write(T,b'\xcc'*4096)
lib=C.CDLL(str(a.probe));probe=lib.rotation_math_probe
probe.argtypes=[C.c_uint32,C.POINTER(C.c_uint32),C.POINTER(C.c_uint32),C.c_uint32];probe.restype=None
rvas=[0xf5680,0xf5760,0x3694];names=['asin','atan2','quaternion']
allowed=[(B+0xf5680,B+0xf5752),(B+0xf5760,B+0xf5bf0),(B+0x3694,B+0x384b),(B+0xf4f90,B+0xf4fa5)]
state={};rows=[];failures=[];start=time.monotonic()
native_original=None;native_image=None
if a.native_reference:
    k=C.WinDLL('kernel32',use_last_error=True)
    k.VirtualAlloc.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32,C.c_uint32];k.VirtualAlloc.restype=C.c_void_p
    k.VirtualProtect.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32,C.POINTER(C.c_uint32)];k.VirtualProtect.restype=C.c_int
    k.VirtualFree.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32];k.VirtualFree.restype=C.c_int
    native_image=k.VirtualAlloc(None,len(raw),0x3000,0x04)
    if not native_image:raise C.WinError(C.get_last_error())
    C.memmove(native_image,raw,len(raw));old=C.c_uint32()
    if not k.VirtualProtect(native_image,len(raw),0x02,C.byref(old)):raise C.WinError(C.get_last_error())
    for offset,length in [(0x3000,0x1000),(0xf4000,0x2000)]:
        if not k.VirtualProtect(native_image+offset,length,0x20,C.byref(old)):raise C.WinError(C.get_last_error())
    native_library=C.CDLL(str(a.native_reference));native_original=native_library.native_rotation_reference
    native_original.argtypes=[C.c_void_p,C.c_uint32,C.POINTER(C.c_uint32),C.POINTER(C.c_uint32),C.c_uint32]
    native_original.restype=None
def reg(name,value=None):
    rid=getattr(X,'UC_X86_REG_'+name.upper())
    if value is None:return u.reg_read(rid)
    u.reg_write(rid,value&((1<<128)-1))
def hook(emu,pc,size,user):
    if pc==T:state['returned']=True;emu.emu_stop();return
    if not any(lo<=pc<hi for lo,hi in allowed):state['unknown']=hex(pc);emu.emu_stop()
u.hook_add(U.UC_HOOK_BLOCK,hook)
def fb(value):return struct.unpack('<I',struct.pack('<f',value))[0]
rng=random.Random(0x3694f5680)
edge=[0,0x80000000,1,0x80000001,0x007fffff,0x807fffff,0x00800000,0x80800000,0x00800001,0x80800001,
      0x7f7fffff,0xff7fffff,0x7f800000,0xff800000,0x7fc00000,0xffc00000,0x7f812345,0xff812345,0x7fc12345,0xffc54321]
for value in [0.5,1.0,2.0,0.4999994933605194,1e-30,1e-7,1e9]:
    for delta in [-2,-1,0,1,2]:
        for sign in [0,0x80000000]:edge.append((fb(value)+delta)^sign)
edge=list(dict.fromkeys(edge))
cases=[]
def case(mode,values,tag,mxcsr=0x1f80):
    if a.mode!='all' and a.mode!=names[mode]:return
    cases.append((mode,list(values)+[0]*(4-len(values)),mxcsr,tag))
for i,value in enumerate(edge):case(0,[value],f'asin-edge-{i}')
for i in range(1024):case(0,[fb(rng.uniform(-1,1))],f'asin-unit-{i}')
for i in range(2048):case(0,[rng.getrandbits(32)],f'asin-raw-{i}')
for i,y in enumerate(edge[:36]):
    for j,x in enumerate(edge[:36]):case(1,[y,x],f'atan2-edge-{i}-{j}')
for i in range(2048):case(1,[rng.getrandbits(32),rng.getrandbits(32)],f'atan2-raw-{i}')
for i in range(1024):case(1,[fb(rng.uniform(-100,100)),fb(rng.uniform(-100,100))],f'atan2-finite-{i}')
for i,value in enumerate(edge):
    for lane in range(4):
        q=[0,0,0,fb(1.0)];q[lane]=value;case(2,q,f'quaternion-lane-{lane}-edge-{i}')
for i in range(512):
    q=[rng.uniform(-1,1) for _ in range(4)];length=math.sqrt(sum(x*x for x in q));case(2,[fb(x/length) for x in q],f'quaternion-unit-{i}')
for i in range(512):case(2,[rng.getrandbits(32) for _ in range(4)],f'quaternion-raw-{i}')
# Branch points near both singular thresholds, including +/-0 and all
# rounding directions. MXCSR flags are not compared: the original SIMD body
# also computes unused lanes while the recovered ABI is intentionally scalar.
for mxcsr in [0x3f80,0x5f80,0x7f80,0x9fc0]:
    for i,value in enumerate(edge[:40]):
        case(0,[value],f'asin-mxcsr-{mxcsr:x}-{i}',mxcsr)
        case(1,[value,edge[(i*7)%len(edge)]],f'atan2-mxcsr-{mxcsr:x}-{i}',mxcsr)
        case(2,[value,fb(0.5),fb(-0.5),fb(0.5)],f'quaternion-mxcsr-{mxcsr:x}-{i}',mxcsr)
log=(a.output/'cases.jsonl').open('w',encoding='utf-8')
for index,(mode,inputs,mxcsr,label) in enumerate(cases):
    state.clear();state['returned']=False
    for name in ['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:reg(name,0)
    for i in range(16):reg('xmm'+str(i),0)
    sp=S+0x80008;u.mem_write(sp-0x100,b'\0'*0x300);u.mem_write(sp,struct.pack('<Q',T))
    reg('rsp',sp);reg('eflags',0x202);reg('mxcsr',mxcsr)
    u.mem_write(P,struct.pack('<4I',*inputs));u.mem_write(P+0x100,struct.pack('<4I',*([0xcccccccc]*4)))
    if mode==2:reg('rcx',P);reg('rdx',P+0x100)
    else:reg('xmm0',inputs[0]);reg('xmm1',inputs[1])
    error=None
    if native_original:
        original_input=(C.c_uint32*4)(*inputs);original_output=(C.c_uint32*4)(*([0xcccccccc]*4))
        native_original(native_image,mode,original_input,original_output,mxcsr)
        original=list(original_output);state['returned']=True
    else:
        try:u.emu_start(B+rvas[mode],0,count=10000)
        except U.UcError as exc:error=str(exc)
        original=list(struct.unpack('<4I',u.mem_read(P+0x100,16))) if mode==2 else [reg('xmm0')&0xffffffff,0xcccccccc,0xcccccccc,0xcccccccc]
    inp=(C.c_uint32*4)(*inputs);out=(C.c_uint32*4)(*([0xcccccccc]*4));probe(mode,inp,out,mxcsr);actual=list(out)
    match=state['returned'] and not state.get('unknown') and not error and original==actual
    row={'id':label,'mode':names[mode],'rva':hex(rvas[mode]),'mxcsr':hex(mxcsr),'inputs':[hex(v) for v in inputs],
         'original':[hex(v) for v in original],'recovered':[hex(v) for v in actual],'match':bool(match)}
    rows.append(row);log.write(json.dumps(row)+'\n')
    if not match:
        failures.append(dict(row,state=dict(state),error=error,pc='native-original-returned' if native_original else hex(reg('rip'))))
        if len(failures)>=a.max_failures:break
    if len(rows)%512==0:log.flush();print(json.dumps({'completed':len(rows),'planned':len(cases),'mismatches':len(failures)}),flush=True)
log.close();complete=len(rows)==len(cases)
result={'status':'PASS' if complete and not failures else 'FAIL','cases':len(rows),'planned_cases':len(cases),'mismatches':len(failures),
        'mode':a.mode,'case_set_completed':complete,'execution_vm':socket.gethostname(),'seconds':time.monotonic()-start,
        'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),
        'source_identity':{name:hashlib.sha256((Path(__file__).parent/name).read_bytes()).hexdigest() for name in ['rotation_math.cpp','rotation_math.hpp','rotation_probe.cpp','verify_rotation.py']},
        'original_helpers_replaced':False,'full_original_simd_executed':True,'compared_abi':'low lane for math; all 3 quaternion outputs and trailing canary',
        'mxcsr_status_flags_compared':False,'instruction_limit_per_call':None if native_original else 10000,'whole_application':False,
        'oracle':'EB2 CPU audited original math functions' if native_original else 'Unicorn original instructions',
        'native_reference_sha256':hashlib.sha256(a.native_reference.read_bytes()).hexdigest() if native_original else None}
if native_image:
    if not k.VirtualFree(native_image,0,0x8000):raise C.WinError(C.get_last_error())
for name,obj in [('verification-rotation-math.json',result),('failures.json',failures)]:
    (a.output/name).write_text(json.dumps(obj,indent=2)+'\n',encoding='utf-8')
print(json.dumps(result),flush=True);raise SystemExit(0 if result['status']=='PASS' else 1)
