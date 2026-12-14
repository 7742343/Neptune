"""EB2-only original widget instructions vs recovered C++ drawing contracts.

The complete panel/checkbox/toggle bodies and original B300C color interpolation
execute. Only drawing consumers and free are intercepted, not UI decisions.
The production Drawing adapter independently connects to recovered geometry.
"""
import argparse,ctypes as C,datetime,hashlib,json,pathlib,random,socket,struct,sys
if socket.gethostname().upper()!='PC-20260922EB2':raise SystemExit('Verified EB2 only')
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for n in ['image','probe','output']:p.add_argument('--'+n,type=pathlib.Path,required=True)
a=p.parse_args();a.output.mkdir(exist_ok=False);(a.output/'failures').mkdir()
raw=a.image.read_bytes();sha=hashlib.sha256(raw).hexdigest()
assert sha=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
base,stack,trap=0x140000000,0x7f000000000,0x7d000000000
capacity=0x30000;storage=C.create_string_buffer(capacity+4096);arena=(C.addressof(storage)+4095)&~4095
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
for address,size in [(base,(len(raw)+4095)&~4095),(stack,0x100000),(trap,4096),(arena,capacity)]:u.mem_map(address,size)
u.mem_write(base,raw);u.mem_write(trap,b'\xc3'*4096)
targets={0:0x7c6fc,1:0x7bc1c,2:0x7eadc,3:0x9cde8,4:0x7c8c4,5:0x7d000,6:0x7df4c,7:0x7e2bc,8:0x7b8a0,9:0x7c9f0,10:0x7cdfc,11:0x7bda4,12:0x7d674,13:0x7e694,14:0x7c1e8,15:0x7d170,16:0x81eec}
nt=struct.unpack_from('<I',raw,0x3c)[0];pd,sz=struct.unpack_from('<II',raw,nt+24+112+24)
ranges={s:e for s,e,_ in struct.iter_unpack('<III',raw[pd:pd+sz])}
allowed=[(base+s,base+ranges[s]) for s in list(targets.values())+[0x81da0,0x778e4,0xab010,0x77a18,0xf68e0,0xf79c0,0xf5f70,0xf7080,0xf9280,0xf92f0]]+[(base+0xb300c,base+0xb30e3),(base+0xeafc8,base+0xeb020),(base+0xf4fc0,base+0xf4fd2),(base+0xf4fe0,base+0xf4ff2)]

input_targets=[0xe9e80,0xeb098,0xeafec,0xeaf78,0xea8a4,0x81a84,0x81c28,0x81814,0x815d0,0x81a0c,0x81ca0,0x81e70,0x9d270,0x9e520,0x9d1b8,0x9df8c,0x9e040,0x9e1f4,0x9e420,0x9d694,0x9d558,0x9d344,0x9d990,0x9d728,0x9daf4,0x9ce18]
leaves={0xe9e80:0xe9f0c,0x81a0c:0x81a84,0x81ca0:0x81d21,0xb1a60:0xb1aad}
allowed += [(base+r,base+ranges.get(r,leaves.get(r,0))) for r in input_targets+[0xb1a60,0x77ce0,0x7845c,0x78ecc,0x792a4,0x9d054,0x797ac]]
assert all(lo<hi for lo,hi in allowed)
keys_addr=arena+0x11000;runtime_addr=arena+0x12000
runtime_map=[(0x2e87d0,0,1),(0x2e87d1,1,1),(0x2e8200,2,1),(0x2e87d8,8,8),(0x2e87e0,16,8),(0x2e81f0,24,1),(0x2e8204,25,1),(0x2e8206,26,1),(0x2e8df8,28,2),(0x2e8dfa,30,2),(0x2e87c0,32,16)]
key_map=[(0x5eafd0,0),(0x5eb010,64),(0x5eb050,128),(0x5eb0d0,192)]
async_values=[0]*256;async_toggle=False
def signed16(n):return C.c_int16(n).value
status_address=arena+0x10000
status_map=[(0x28f018,0,4),(0x2e89f0,4,4),(0x2e89e8,8,8),(0x2e8201,16,1),(0x2e8202,17,1),(0x2e8e00,24,4),(0x2e8df4,28,4),(0x2e87e8,32,512),(0x2e89f4,544,1024)]
rng=random.Random(0x4e455055);events=[];errors=[];original=False;returned=False;last_pc=0;unknown=[];rows=[]
def read(address,n):return bytes(u.mem_read(address,n)) if original else C.string_at(address,n)
def put(address,data):
 if original:u.mem_write(address,data)
 else:C.memmove(address,data,len(data))
def pack(address,fmt,*v):put(address,struct.pack(fmt,*v))
def fbits(value):return struct.unpack('<I',struct.pack('<f',value))[0]
def value(fmt,address):return struct.unpack(fmt,read(address,struct.calcsize(fmt)))[0]
def string(address,units=0):
 data=bytearray()
 for i in range(units or 512):
  c=read(address+i*2,2)
  if c==b'\0\0':return bytes(data)
  data+=c
 if units:return bytes(data)
 raise AssertionError('Unterminated label')
RECT=C.CFUNCTYPE(None,C.c_void_p,C.c_void_p,C.c_void_p,C.c_uint32,C.c_float,C.c_uint16)
OUTLINE=C.CFUNCTYPE(None,C.c_void_p,C.c_void_p,C.c_void_p,C.c_uint32,C.c_float,C.c_uint16,C.c_float)
CIRCLE=C.CFUNCTYPE(None,C.c_void_p,C.c_void_p,C.c_float,C.c_uint32,C.c_int32)
TEXT=C.CFUNCTYPE(None,C.c_void_p,C.c_void_p,C.c_uint32,C.c_float,C.c_void_p,C.c_uint16)
TEXT_N=C.CFUNCTYPE(None,C.c_void_p,C.c_void_p,C.c_uint32,C.c_float,C.c_void_p,C.c_int32,C.c_uint16)
MEASURE=C.CFUNCTYPE(C.c_float,C.c_void_p,C.c_float,C.c_void_p,C.c_uint64)
HEIGHT=C.CFUNCTYPE(C.c_float,C.c_void_p,C.c_float)
FAIL_FAST=C.CFUNCTYPE(None,C.c_void_p,C.c_uint32)
VALIDATE=C.CFUNCTYPE(C.c_uint8,C.c_void_p)
CIRCLE_OUTLINE=C.CFUNCTYPE(None,C.c_void_p,C.c_void_p,C.c_float,C.c_uint32,C.c_int32,C.c_float)
LINE=C.CFUNCTYPE(None,C.c_void_p,C.c_void_p,C.c_void_p,C.c_uint32,C.c_float)
POLY=C.CFUNCTYPE(None,C.c_void_p,C.c_void_p,C.c_uint32)
LOCK=C.CFUNCTYPE(None,C.c_void_p)
ALLOC=C.CFUNCTYPE(C.c_void_p,C.c_void_p,C.c_size_t)
FREE=C.CFUNCTYPE(None,C.c_void_p,C.c_void_p)
FAIL=C.CFUNCTYPE(None,C.c_void_p,C.c_char_p)
@RECT
def rectangle(_,lo,hi,color,radius,flags):events.append(['rectangle',read(lo,8).hex(),read(hi,8).hex(),color,fbits(radius),flags])
@OUTLINE
def outline(_,lo,hi,color,radius,flags,width):events.append(['outline',read(lo,8).hex(),read(hi,8).hex(),color,fbits(radius),flags,fbits(width)])
@CIRCLE
def circle(_,center,radius,color,segments):events.append(['circle',read(center,8).hex(),fbits(radius),color,segments])
@TEXT
def text(_,at,color,size,label,flags):events.append(['text',read(at,8).hex(),color,fbits(size),string(label).hex(),0,flags])
@TEXT_N
def text_n(_,at,color,size,label,bytes_,flags):events.append(['text',read(at,8).hex(),color,fbits(size),string(label,(bytes_//2-1) if bytes_ else 0).hex(),bytes_,flags])
@MEASURE
def measure(_,size,label,units):
 s=string(label,units);result=C.c_float((sum(s)+len(s)*23)*size*measure_scale).value
 events.append(['measure',fbits(size),s.hex(),units,fbits(result)]);return result
@HEIGHT
def height(_,size):
 result=C.c_float(size*.793+height_bias).value;events.append(['height',fbits(size),fbits(result)]);return result
@FAIL_FAST
def fastfail(_,code):errors.append(['unexpected test callback',code])
@VALIDATE
def validate(address):events.append(['validate',string(address).hex(),validator_result]);return validator_result
@CIRCLE_OUTLINE
def circle_outline(_,center,radius,color,segments,width):events.append(['circle_outline',read(center,8).hex(),fbits(radius),color,segments,fbits(width)])
@LINE
def line(_,lo,hi,color,width):events.append(['line',read(lo,8).hex(),read(hi,8).hex(),color,fbits(width)])
@POLY
def triangle(_,points,color):events.append(['triangle',read(points,24).hex(),color])
@POLY
def quad(_,points,color):events.append(['quad',read(points,32).hex(),color])
@LOCK
def enter(_):events.append(['enter'])
@LOCK
def leave(_):events.append(['leave'])
validator_pointer=C.cast(validate,C.c_void_p).value
u.mem_map(validator_pointer&~4095,4096);u.mem_write(validator_pointer,b'\xc3')
@ALLOC
def allocate(_,size):errors.append('Unexpected allocation');return 0
@FREE
def release(_,address):events.append(['release',(address or 0)-arena,read(address,0x38).hex() if address else None])
@FAIL
def fail(_,message):errors.append('Unexpected fail-fast')
class Theme(C.Structure):_fields_=[('colors',C.c_uint32*6),('line_height',C.c_float),('text_size',C.c_float),('now',C.c_int64),('clock_divisor',C.c_int64),('row_height',C.c_float),('preset_index',C.c_int32),('viewport',C.c_int32*4)]
class Drawing(C.Structure):_fields_=[('user',C.c_void_p),('rectangle',RECT),('outline',OUTLINE),('circle',CIRCLE),('text',TEXT),('text_n',TEXT_N),('measure',MEASURE),('font_height',HEIGHT),('fail_fast',FAIL_FAST),('circle_outline',CIRCLE_OUTLINE),('line',LINE),('triangle',POLY),('quad',POLY)]
class Memory(C.Structure):_fields_=[('user',C.c_void_p),('allocate',ALLOC),('release',FREE),('fail_fast',FAIL)]
class Sync(C.Structure):_fields_=[('user',C.c_void_p),('enter',LOCK),('leave',LOCK)]
sync=Sync(None,enter,leave)
theme=Theme();drawing=Drawing(None,rectangle,outline,circle,text,text_n,measure,height,fastfail,circle_outline,line,triangle,quad);memory=Memory(None,allocate,release,fail)
ASYNC=C.CFUNCTYPE(C.c_int16,C.c_void_p,C.c_int32)
BUTTON=C.CFUNCTYPE(None)
MINIMIZE=C.CFUNCTYPE(None,C.c_void_p)
MOVE=C.CFUNCTYPE(None,C.c_void_p,C.c_int32,C.c_int32)
PASTE=C.CFUNCTYPE(None,C.c_void_p,C.c_void_p,C.c_uint64)
@ASYNC
def async_state(_,key):
 result=async_values[key]
 if async_toggle and len(events)%3==1:result^=0x8000
 events.append(['key',key,result]);return signed16(result)
@BUTTON
def activate():
 events.append(['activate',value('<I',arena+0xe00)])
 pack(arena+0xe00,'<I',(value('<I',arena+0xe00)+1)&0xffffffff)
@MINIMIZE
def minimize(_):events.append(['minimize'])
@MOVE
def move(_,x,y):events.append(['move',x,y])
@PASTE
def paste(_,out,limit):
 events.append(['paste',out-arena,limit])
 if limit:
  text='Paste_42'[:limit-1].encode('utf-16-le')+b'\0\0';put(out,text)
button_ptr=C.cast(activate,C.c_void_p).value
if button_ptr>>12 != validator_pointer>>12:u.mem_map(button_ptr&~4095,4096)
u.mem_write(button_ptr,b'\xc3')
class Keys(C.Structure):_fields_=[('data',C.c_uint8*256),('user',C.c_void_p),('async_state',ASYNC)]
class Platform(C.Structure):_fields_=[('user',C.c_void_p),('minimize',MINIMIZE),('move',MOVE),('paste',PASTE)]
theme=Theme();keys=Keys.from_address(keys_addr);platform=Platform(None,minimize,move,paste)
LINE_METRICS=C.CFUNCTYPE(C.c_float,C.c_void_p,C.c_float,C.c_void_p,C.c_uint64,C.c_void_p)
@LINE_METRICS
def measure_line(_,size,label,units,out):
 result=measure(None,size,label,units);h=C.c_float(size*.793+height_bias).value
 if original:u.mem_write(out,struct.pack('<f',h))
 else:pack(out,'<f',h)
 events.append(['line_height',fbits(h)]);return result
class Metrics(C.Structure):_fields_=[('user',C.c_void_p),('line',LINE_METRICS)]
metrics=Metrics(None,measure_line)

ICONIC=C.CFUNCTYPE(C.c_bool,C.c_void_p)
SLEEP=C.CFUNCTYPE(None,C.c_void_p,C.c_uint32)
CURSOR=C.CFUNCTYPE(C.c_bool,C.c_void_p,C.c_void_p)
FOREGROUND=C.CFUNCTYPE(C.c_bool,C.c_void_p)
@ICONIC
def iconic(_):events.append(['iconic',is_iconic]);return is_iconic
@SLEEP
def sleep(_,ms):events.append(['sleep',ms])
@CURSOR
def cursor(_,out):events.append(['cursor',cursor_xy]);pack(out,'<ii',*cursor_xy);return True
@FOREGROUND
def foreground(_):events.append(['foreground',is_foreground]);return is_foreground
class System(C.Structure):_fields_=[('user',C.c_void_p),('iconic',ICONIC),('sleep',SLEEP),('cursor',CURSOR),('foreground',FOREGROUND)]
class Settings(C.Structure):_fields_=[('target_mouse',C.c_int32*2),('scale',C.c_float*2),('target_origin',C.c_int32*2),('local_mode_a',C.c_uint8),('local_mode_b',C.c_uint8),('animated_cursor',C.c_uint8),('reserved',C.c_uint8)]
system=System(None,iconic,sleep,cursor,foreground);settings=Settings()
lib=C.CDLL(str(a.probe));probe=lib.frame_probe;probe.restype=None
probe.argtypes=[C.c_void_p,C.POINTER(Settings),C.c_void_p,C.c_void_p,C.POINTER(Theme),C.POINTER(Drawing),C.c_void_p,C.POINTER(Sync),C.POINTER(Metrics),C.POINTER(Platform),C.POINTER(System)]

def reg(n):return u.reg_read(getattr(X,'UC_X86_REG_'+n.upper()))
def setreg(n,v):u.reg_write(getattr(X,'UC_X86_REG_'+n.upper()),v)
def ret():sp=reg('rsp');dest=value('<Q',sp);setreg('rsp',sp+8);setreg('rip',dest)
def floating(n):return struct.unpack('<f',struct.pack('<I',reg('xmm'+str(n))&0xffffffff))[0]
def code(emu,pc,size,_):
 global returned,last_pc,failed
 last_pc=pc
 if pc==trap:returned=True;emu.emu_stop();return
 if pc==base+0x81e38:failed=reg('rcx')&0xffffffff;returned=True;emu.emu_stop();return
 if pc==validator_pointer:setreg('rax',validate(reg('rcx')));ret();return
 if pc==base+0xfee90:setreg('rax',len(string(reg('rcx')))//2);ret();return
 if pc==base+0x108f80:u.mem_write(reg('rcx'),read(reg('rdx'),reg('r8')));setreg('rax',reg('rcx'));ret();return
 if pc==base+0xfaeec:
  text_data=string(reg('rcx'));target=struct.pack('<H',reg('rdx')&0xffff);offset=next((i for i in range(0,len(text_data),2) if text_data[i:i+2]==target),None);setreg('rax',0 if offset is None else reg('rcx')+offset);ret();return
 if pc in [trap+32,trap+48]:
  assert reg('rcx')==base+0x2e8e08
  (enter if pc==trap+32 else leave)(None);ret();return
 sp=reg('rsp')
 if pc==base+0xa1d20:rectangle(None,reg('rcx'),reg('rdx'),reg('r8')&0xffffffff,floating(3),value('<H',sp+0x28));ret();return
 if pc==base+0xa1cac:outline(None,reg('rcx'),reg('rdx'),reg('r8')&0xffffffff,floating(3),value('<H',sp+0x28),value('<f',sp+0x30));ret();return
 if pc==base+0xa08b0:circle(None,reg('rcx'),floating(1),reg('r8')&0xffffffff,C.c_int32(reg('r9')).value);ret();return
 if pc==base+0xa0804:circle_outline(None,reg('rcx'),floating(1),reg('r8')&0xffffffff,C.c_int32(reg('r9')).value,value('<f',sp+0x28));ret();return
 if pc==base+0xa0d88:line(None,reg('rcx'),reg('rdx'),reg('r8')&0xffffffff,floating(3));ret();return
 if pc==base+0xa2c40:events.append(['triangle',b''.join(read(reg(r),8) for r in ['rcx','rdx','r8']).hex(),reg('r9')&0xffffffff]);ret();return
 if pc==base+0xa1c5c:events.append(['quad',b''.join(read(reg(r),8) for r in ['rcx','rdx','r8','r9']).hex(),value('<I',sp+0x28)]);ret();return
 if pc==base+0xa2450:
  assert (reg('r8')&0xffffffff,reg('r9')&0xffffffff)==(0,0)
  text_n(None,reg('rcx'),reg('rdx')&0xffffffff,value('<f',sp+0x28),value('<Q',sp+0x30),value('<i',sp+0x38),value('<H',sp+0x40));ret();return
 if pc==base+0xa2d1c:
  assert value('<B',sp+0x28)==0
  result=measure_line(None,floating(0),reg('rdx'),reg('r8'),reg('r9')) if reg('r9') else measure(None,floating(0),reg('rdx'),reg('r8'))
  setreg('xmm0',fbits(result));ret();return
 if pc==base+0xa873c:
  assert reg('rdx')&255==0
  h=height(None,floating(0));u.mem_write(arena+0x1150,struct.pack('<f',h));setreg('rax',arena+0x1100);ret();return
 if pc==trap+16:
  assert reg('r8')&0xffffffff==10
  n=C.c_int32(reg('rcx')).value;data=str(n).encode('utf-16-le')+b'\0\0';u.mem_write(reg('rdx'),data);setreg('rax',reg('rdx'));ret();return
 if pc==base+0xb4dd4:release(None,reg('rcx'));ret();return
 if pc==trap+0x100:setreg('rax',async_state(None,C.c_int32(reg('rcx')).value)&0xffff);ret();return
 if pc==trap+0x110:
  assert [reg(r) for r in ['rcx','rdx','r8','r9']]==[0x55667788,0x112,0xf020,0]
  minimize(None);setreg('rax',0);ret();return
 if pc==trap+0x120:
  assert reg('rcx')==0x55667788 and reg('rdx')==0
  assert [value('<I',reg('rsp')+off) for off in [0x28,0x30,0x38]]==[0,0,5]
  move(None,C.c_int32(reg('r8')).value,C.c_int32(reg('r9')).value);setreg('rax',1);ret();return
 if pc==button_ptr:activate();ret();return

 if pc==base+0xb2e00:paste(None,reg('rcx'),reg('rdx'));ret();return
 if pc==trap+0x200:assert reg('rcx')==0x55667788;setreg('rax',int(iconic(None)));ret();return
 if pc==trap+0x210:sleep(None,reg('rcx')&0xffffffff);ret();return
 if pc==trap+0x220:setreg('rax',int(cursor(None,reg('rcx'))));ret();return
 if pc==trap+0x230:setreg('rax',0x55667788 if foreground(None) else 0x11223344);ret();return
 if not any(lo<=pc<hi for lo,hi in allowed):unknown.append(hex(pc));emu.emu_stop()
u.hook_add(U.UC_HOOK_CODE,code)
log=(a.output/'cases.jsonl').open('w',encoding='utf-8')

def check(node,metadata):
 global original,events,errors,returned,failed
 ident=f'frame{len(rows):05}';original=False;data=C.string_at(arena,capacity);events=[];errors=[]
 probe(node,C.byref(settings),keys_addr,runtime_addr,C.byref(theme),C.byref(drawing),status_address,C.byref(sync),C.byref(metrics),C.byref(platform),C.byref(system))
 native=C.string_at(arena,capacity);native_events=list(events);assert not errors,errors
 original=True;events=[];returned=False;failed=0;unknown.clear();u.mem_write(arena,data)
 u.mem_write(base+0x2e82b8,struct.pack('<Q',arena+0x1000));u.mem_write(arena+0x1010,bytes(theme.colors))
 for rva,v in [(0x2e8e94,struct.pack('<f',theme.line_height)),(0x2e8e84,struct.pack('<f',theme.text_size)),(0x2e7f60,struct.pack('<q',theme.now)),(0x28f020,struct.pack('<q',theme.clock_divisor)),(0x2e8e98,struct.pack('<f',theme.row_height)),(0x28eff4,struct.pack('<i',theme.preset_index)),(0x5eab40,struct.pack('<Q',trap+16)),(0x5e8ef8,struct.pack('<Q',node)),(0x2e7fa0,struct.pack('<Q',0x55667788))]:u.mem_write(base+rva,v)
 for rva,offset,size in status_map:u.mem_write(base+rva,data[0x10000+offset:0x10000+offset+size])
 for rva,offset,size in runtime_map:u.mem_write(base+rva,data[0x12000+offset:0x12000+offset+size])
 for rva,offset in key_map:u.mem_write(base+rva,data[0x11000+offset:0x11000+offset+64])
 for rva,b in [(0x2e8e58,bytes(settings.target_mouse)),(0x2e87b8,bytes(settings.scale)),(0x2e8794,bytes(settings.target_origin)),(0x2e86bc,bytes([settings.local_mode_a])),(0x2e86be,bytes([settings.local_mode_b])),(0x28dc93,bytes([settings.animated_cursor]))]:u.mem_write(base+rva,b)
 for rva,off in [(0x10b620,0x100),(0x10b688,0x110),(0x10b6e8,0x120),(0x10b6e0,0x200),(0x10b1b0,0x210),(0x10b690,0x220),(0x10b6a0,0x230)]:u.mem_write(base+rva,struct.pack('<Q',trap+off))
 u.mem_write(base+0x10b198,struct.pack('<QQ',trap+32,trap+48));u.mem_write(base+0x286228,struct.pack('<I',2))
 sp=stack+0x80008;u.mem_write(sp,struct.pack('<Q',trap)+rng.randbytes(256))
 for r in ['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:setreg(r,0)
 for n in range(16):setreg('xmm'+str(n),0)
 setreg('rsp',sp);setreg('mxcsr',0x1f80);setreg('eflags',2);error=None
 try:u.emu_start(base+0x797ac,0,count=1500000)
 except Exception as ex:error=repr(ex)
 for rva,offset,size in status_map:u.mem_write(status_address+offset,read(base+rva,size))
 for rva,offset,size in runtime_map:u.mem_write(runtime_addr+offset,read(base+rva,size))
 for rva,offset in key_map:u.mem_write(keys_addr+offset,read(base+rva,64))
 actual=bytes(u.mem_read(arena,capacity));actual=actual[:0x1000]+native[0x1000:0x1400]+actual[0x1400:]
 ok=returned and not unknown and not error and not failed and actual==native and events==native_events
 row=dict(id=ident,match=ok,events=len(events),metadata=metadata);rows.append(row);log.write(json.dumps(row)+'\n');log.flush()
 if not ok:
  bad=dict(row,error=error,unknown=list(unknown),last_pc=hex(last_pc),returned=returned,original_failed=failed,native_events=native_events,original_events=list(events),different_offsets=[i for i,(x,y) in enumerate(zip(actual,native)) if x!=y])
  (a.output/'failures'/(ident+'.json')).write_text(json.dumps(bad,indent=2),encoding='utf-8')
  for suffix,b in [('input',data),('native',native),('original',actual)]:(a.output/'failures'/(ident+'-'+suffix+'.bin')).write_bytes(b)
  raise AssertionError(dict(id=ident,error=error,unknown=list(unknown),last_pc=hex(last_pc),different_offsets=bad['different_offsets'][:20],events_native=len(native_events),events_original=len(events)))
 original=False
 if len(rows)%100==0:print(json.dumps(dict(done=len(rows),mismatches=0)),flush=True)

def label(at,text):put(at,text.encode('utf-16-le')+b'\0\0');return at
def setup(index):
 global original,measure_scale,height_bias,validator_result,is_iconic,is_foreground,cursor_xy,async_values,async_toggle
 original=False;C.memset(arena,0,capacity);keys.user=None;keys.async_state=async_state
 theme.colors[:]=[rng.getrandbits(32) for _ in range(6)];theme.line_height=18;theme.text_size=16;theme.row_height=25;theme.now=10000000+index*163211;theme.clock_divisor=10000;theme.preset_index=0
 viewport=[index%41-20,index%37-18,900,700];theme.viewport[:]=viewport;pack(runtime_addr+32,'<4i',*viewport)
 pack(runtime_addr+24,'<BBB',index//8%2,1,0)
 settings.target_origin[:]=[0,0];settings.scale[:]=[1,1];settings.local_mode_a=index%2;settings.local_mode_b=index//2%2;settings.animated_cursor=index//16%2
 is_iconic=index%23==0;is_foreground=index//4%2!=0;cursor_xy=[0,0]
 async_values=[0]*256;async_toggle=False;measure_scale=.002;height_bias=0;validator_result=index%2
 node=arena+0x100;pack(node,'<iB',0,1);pack(node+0x10,'<4f',8,8,704,504);pack(node+0x38,'<Q',label(arena+0x2000,'Original frame test'))
 pack(node+0x40,'<fff',688,20,9);pack(node+0x50,'<fff',662,20,9)
 pack(status_address,'<IIQBB',1,1,0,1,1)
 for off,text in [(32,'Primary status'),(544,'Secondary status')]:label(status_address+off,text);pack(status_address+(24 if off==32 else 28),'<I',len(text)*2+2)
 addresses=[arena+0x4000+i*0x200 for i in range(14)];kinds=[2,1,5,6,7,8,9,10,11,12,13,14,15,4]
 pack(node+0x20,'<Q',addresses[0])
 for i,(at,kind) in enumerate(zip(addresses,kinds)):
  pack(at,'<iB',kind,1);x=28 if i<8 else 360;y=[34,67,77,114,149,184,303,360,80,124,180,220,260,310][i];width=286 if i<8 else 300;h=[406,18,18,18,18,80,35,56,25,50,18,18,18,106][i]
  pack(at+0x10,'<4f',x,y,width,h);pack(at+0x28,'<Q',addresses[i+1] if i+1<len(addresses) else 0);pack(at+0x38,'<Q',label(arena+0x6000+i*0x100,'Control '+str(kind)))
  value_at=arena+0x9000+i*0x100;pack(at+0x40,'<Q',value_at);pack(value_at,'<h',1)
  if kind==2:pack(at+0x40,'<fff',16,13,140)
  elif kind==1:pack(at+0x40,'<Q',node)
  elif kind==5:pack(at+0x40,'<QQ',0,0);pack(at+0x54,'<ff',16,13)
  elif kind==7:pack(at+0x4c,'<B',1);pack(at+0x50,'<qff',theme.now-2000000,16,13)
  elif kind==8:
   pack(at+0x40,'<B',0)
   for j in range(3):pack(at+0x48+j*8,'<Q',label(arena+0x8000+j*0x80,['First','Second','Third'][j]))
   pack(at+0x64,'<3f',40,58,42);pack(at+0x70,'<Q',value_at);pack(at+0x7c,'<ff',16,13)
  elif kind==9:pack(value_at,'<h',72);pack(at+0x48,'<ffqhhhhQ',72,72,theme.now-2000000,0,100,1,0,label(arena+0xa000,'px'));pack(at+0x6c,'<ff',16,13)
  elif kind==10:pack(at+0x40,'<Q',button_ptr);pack(at+0x5c,'<fff',16,13,0)
  elif kind==11:pack(at+0x40,'<B',0);pack(at+0x44,'<fffQQ',190,16,13,label(value_at,'Local input'),64);pack(at+0x80,'<Q',validator_pointer)
  elif kind==12:
   pack(at+0x40,'<QQQ',arena+0xa100,value_at+16,value_at);pack(value_at+16,'<h',3);pack(at+0x68,'<Q',node);pack(at+0x74,'<6f',180,480,124,660,149,0);pack(at+0x8c,'<ff',16,13)
   for j in range(3):pack(arena+0xa100+j*8,'<Q',label(arena+0xa200+j*0x80,'Option '+str(j)))
  elif kind==13:pack(value_at,'<h',0x24);pack(at+0x50,'<ff',16,13)
  elif kind==14:pack(value_at,'<H',0x7e0);pack(at+0x58,'<Q',node);pack(at+0x60,'<ff',16,13)
  elif kind==15:pack(value_at,'<h',42);pack(at+0x48,'<hhh',0,99,3);pack(at+0x50,'<Q',arena+0xa000);pack(at+0x60,'<12f',16,13,150,178,184,212,282,-3,21,21,3,9)
  elif kind==4:
   pack(at+0x38,'<Q',node);pack(at+0x44,'<iiiif',-1,-1,2,0,30)
   for j in range(2):
    page=arena+0xb000+j*0x200;pack(page,'<iB',2,j==0);pack(page+0x10,'<4f',0,30,300,76);pack(page+0x38,'<Q',label(arena+0xb500+j*0x80,'Tab '+str(j)));pack(page+0x40,'<fff',16,13,40);pack(at+0x58+j*8,'<Q',page)
    pack(at+0xa8+j*8,'<ff',2+j*148,2);pack(at+0xf8+j*8,'<ff',75+j*149,6);pack(at+0x148+j*8,'<ff',150+j*148,30)
   pack(at+0x20,'<Q',arena+0xb000);pack(arena+0xb028,'<Q',arena+0xb200)
 if index%17==0:pack(addresses[0]+4,'<B',0)
 return node,addresses

points=[(100,120),(100,155),(30,210),(220,330),(100,380),(550,90),(550,135),(500,187),(600,188),(640,225),(280,250),(520,267),(555,267),(600,324),(100,10),(688,20),(662,20),(-20,-20)]
for n in range(360):
 root,children=setup(n);xy=points[n%len(points)]
 for step in range(5):
  theme.now+=170000;pressed=step in (1,2);remote=n//18%2==0
  for k in range(3):pack(keys_addr+k*64,'<B',4 if pressed and remote else 0)
  async_values[1]=0x8000 if pressed and not remote else 0
  if step==2:
   for key in [0x31,0x41]:
    for k in range(3):pack(keys_addr+k*64+(key>>2),'<B',1<<((key&3)*2))
  else:
   for key in [0x31,0x41]:
    for k in range(3):pack(keys_addr+k*64+(key>>2),'<B',0)
  v=list(struct.unpack('<4i',C.string_at(runtime_addr+32,16)));theme.viewport[:]=v
  x,y=xy;dx=10 if step>=2 and n%len(points)==14 else 0
  settings.target_mouse[:]=[x+8+v[0]+dx,y+8+v[1]];cursor_xy=[x+8+v[0]+dx,y+8+v[1]]
  if n%7==0:settings.scale[:]=[.5,1.25];settings.target_origin[:]=[7,-3]
  check(root,dict(sequence=n,step=step,remote=remote,point=xy,iconic=is_iconic,modes=[settings.local_mode_a,settings.local_mode_b,value('<B',runtime_addr+24),is_foreground]))
log.close();src=pathlib.Path(__file__).resolve().parent
identities={}
for module in ['ui_frame','ui_render','ui_interaction','ui_overlays']:
 for file in (src.parent/module).glob('*'):
  if file.is_file() and file.suffix in ['.cpp','.hpp','.py','.txt']:identities[module+'/'+file.name]=hashlib.sha256(file.read_bytes()).hexdigest()
report=dict(status='PASS',cases=len(rows),mismatches=0,api_and_drawing_events=sum(r['events'] for r in rows),compared_arena_bytes=len(rows)*capacity,execution_vm=socket.gethostname(),utc=datetime.datetime.now(datetime.timezone.utc).isoformat(),image_sha256=sha,probe_sha256=hashlib.sha256(a.probe.read_bytes()).hexdigest(),source_identity=identities,original_full_frame_executed=True,original_draw_input_and_overlays_executed=True,boundary_models=['drawing and measurement','Win32 window/input APIs','clipboard and button callback','CRT strings','critical section'],get_cursor_pos_failure_excluded=True,whole_application=False,original_menu_complete=False)
(a.output/'verification-frame.json').write_text(json.dumps(report,indent=2),encoding='utf-8');print(json.dumps(report),flush=True)
