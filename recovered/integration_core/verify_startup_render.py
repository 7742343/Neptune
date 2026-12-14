"""Bounded EB2 comparison: original pre-device display selection/window math."""
import argparse, ctypes as C, datetime, hashlib, json, pathlib, random, socket, struct, sys
assert socket.gethostname().upper() == 'PC-20260922EB2', 'EB2 only'
sys.path.insert(0, r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p = argparse.ArgumentParser()
for key in ('image', 'probe', 'output'): p.add_argument('--'+key, type=pathlib.Path, required=True)
a = p.parse_args()
raw = a.image.read_bytes()
assert hashlib.sha256(raw).hexdigest() == '0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
class Rect(C.Structure): _fields_ = [(n, C.c_int32) for n in ('left','top','right','bottom')]
class Monitor(C.Structure): _fields_ = [('name',C.c_uint64),('rect',Rect),('frequency',C.c_uint32),('reserved',C.c_uint32)]
class Displays(C.Structure): _fields_ = [('monitors',Monitor*4),('count',C.c_int16),('reserved',C.c_uint16),('maximum',C.c_uint32)]
class Scale(C.Structure): _fields_ = [('display',Rect),('target',Rect),('x',C.c_float),('y',C.c_float)]
class Reset(C.Structure): _fields_ = [('value',C.c_uint16),('reserved',C.c_uint8*6),('q1',C.c_uint64),('q2',C.c_uint64)]
class State(C.Structure): _fields_ = [('reset',Reset),('revision',C.c_uint32),('active',C.c_uint64),('names',C.c_uint64*20),('monitors',C.c_uint64*4),('interval',C.c_float)]
lib = C.CDLL(str(a.probe))
select = lib.startup_selection_probe
select.argtypes = [C.c_void_p]*3+[C.c_int32]*4+[C.c_void_p]
rectangle = lib.startup_rectangle_probe
rectangle.argtypes = [C.c_void_p,C.c_float,C.c_void_p]
base,stack,trap = 0x140000000,0x7f000000000,0x7d000000000
u = U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
for address,size in ((base,(len(raw)+4095)&~4095),(stack,0x100000),(trap,4096)): u.mem_map(address,size)
u.mem_write(base,raw)
u.mem_write(base+0x10b690,struct.pack('<Q',trap))
rng = random.Random(57)
def reg(n): return u.reg_read(getattr(X,'UC_X86_REG_'+n.upper()))
def setreg(n,v): u.reg_write(getattr(X,'UC_X86_REG_'+n.upper()),v)
def put(rva,fmt,*values): u.mem_write(base+rva,struct.pack('<'+fmt,*values))
def reset():
    for n in ('rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15'): setreg(n,0)
    for i in range(16): setreg('xmm'+str(i),0)
    setreg('r12',1);setreg('r14',8);setreg('rdi',base)
    setreg('rsp',stack+0x80000);setreg('rbp',stack+0x90000)
    setreg('mxcsr',0x1f80);setreg('eflags',0x202)
def ret(value):
    setreg('rax',value);sp=reg('rsp');setreg('rip',struct.unpack('<Q',u.mem_read(sp,8))[0]);setreg('rsp',sp+8)
def hook(uc,pc,size,_):
    if pc==base+stop: uc.emu_stop();return
    if pc==base+0xb2580:
        assert u.mem_read(reg('rcx'),14)==b'login_monitor\x00'
        assert reg('r8')==4 and reg('r9')&255==1
        events.append('registry')
        if exists: u.mem_write(reg('rdx'),struct.pack('<i',index))
        ret(int(exists));return
    if pc==trap:
        events.append('cursor');u.mem_write(reg('rcx'),struct.pack('<ii',x,y));ret(1);return
    if not any(base+lo<=pc<base+hi for lo,hi in ((0xa49ad,0xa4ada),(0x778b0,0x778bf),(0xa4d04,0xa4dc7),(0xa809c,0xa80aa),(0xa66f4,0xa6702))):
        raise AssertionError(f'unexpected original code {pc-base:x}')
u.hook_add(U.UC_HOOK_CODE,hook)
def run(start,end):
    global stop
    stop=end;u.emu_start(base+start,0,count=10000)
    assert reg('rip')==base+end, hex(reg('rip'))
rows=[]
for i in range(64):
    state=State.from_buffer_copy(rng.randbytes(C.sizeof(State)))
    displays=Displays.from_buffer_copy(rng.randbytes(C.sizeof(Displays)))
    scale=Scale.from_buffer_copy(rng.randbytes(C.sizeof(Scale)))
    displays.count=1+i%4
    for j in range(4): displays.monitors[j].rect=Rect(-1920+j*1920,-200, j*1920,880)
    exists=(i%2==0);index=(-2147483648,-1,0,1,2,3,4,2147483647)[i%8]
    x,y=((-1920,-200),(0,0),(1919,879),(1920,880),(9000,0),(-1921,0),(3839,500),(3840,0))[i%8]
    original_state=State.from_buffer_copy(state);original_scale=Scale.from_buffer_copy(scale)
    reset();events=[]
    u.mem_write(base+0x2e86e8,bytes(displays.monitors));put(0x2e8788,'h',displays.count)
    u.mem_write(base+0x2e8768,bytes(state.monitors));put(0x2e81f0,'B',1)
    put(0x2e8e58,'Q',0x1122334455667788)
    run(0xa49ad,0xa4b64)
    original_state.monitors[:]=struct.unpack('<4Q',u.mem_read(base+0x2e8768,32))
    C.memmove(C.addressof(original_state)+State.interval.offset,bytes(u.mem_read(base+0x2e878c,4)),4)
    original_scale.display=Rect.from_buffer_copy(u.mem_read(base+0x2e8794,16));original_scale.x=1;original_scale.y=1
    expected=struct.unpack('<i',u.mem_read(stack+0x80064,4))[0]
    calls=(C.c_uint32*2)()
    actual=select(C.byref(state),C.byref(displays),C.byref(scale),exists,index,x,y,calls)
    assert expected==actual and bytes(state)==bytes(original_state) and bytes(scale)==bytes(original_scale), ('selection',i)
    assert events==['registry']+([] if exists else ['cursor']) and list(calls)==[1,int(not exists)]
    assert u.mem_read(base+0x2e8e58,8)==b'\0'*8
    rows.append({'kind':'monitor','id':i,'selected':actual,'events':events})
for i in range(64):
    r=Rect(*((0,0,1920,1080),(-1920,-1080,0,0),(2147483000,2147483000,2147483647,2147483647),(-2147483648,-2147483648,2147483647,2147483647))[i%4])
    h=(0.0,0.5,1.0,15.0,15.5,20.0,31.0,200.0)[(i//4)%8]
    reset();events=[];u.mem_write(base+0x2e8794,bytes(r));put(0x2e8e98,'f',h)
    run(0xa4d04,0xa4dd6)
    expected=bytes(u.mem_read(base+0x2e87c0,16));actual=Rect()
    rectangle(C.byref(r),h,C.byref(actual))
    assert bytes(actual)==expected, ('rectangle',i,bytes(actual).hex(),expected.hex())
    rows.append({'kind':'rectangle','id':i,'row':h,'result':list(struct.unpack('<4i',bytes(actual)))})
result={'status':'PASS','cases':len(rows),'monitor_cases':64,'rectangle_cases':64,'mismatches':0,
        'original_regions':['A49AD..A4B64 startup','A4D04..A4DD6'],
        'execution_vm':socket.gethostname(),'whole_application':False,
        'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'rows':rows}
a.output.write_text(json.dumps(result,indent=2)+'\n',encoding='utf-8')
print(json.dumps({k:v for k,v in result.items() if k!='rows'}))
