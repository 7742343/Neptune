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
capacity=0x20000;storage=C.create_string_buffer(capacity+4096);arena=(C.addressof(storage)+4095)&~4095
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
for address,size in [(base,(len(raw)+4095)&~4095),(stack,0x100000),(trap,4096),(arena,capacity)]:u.mem_map(address,size)
u.mem_write(base,raw);u.mem_write(trap,b'\xc3'*4096)
targets={0:0x7f2b4,1:0x7f51c,2:0x7f644,3:0x7f888,4:0x7fbec,5:0x7fe0c,6:0x7fee4,7:0x800f4,8:0x80354,9:0x804f4,10:0x806d0,11:0x80b18,12:0x80e8c,13:0x812c0,14:0x812f0,15:0x813a0,16:0x7b70c,17:0x7f258,18:0x7f4b0,19:0x7f5e0,20:0x7f814,21:0x7fb4c,22:0x7fda8,23:0x7fe7c,24:0x802a8,25:0x80314,26:0x80490,27:0x80978,28:0x80dac,29:0x811e0,30:0x81564}
nt=struct.unpack_from('<I',raw,0x3c)[0];pd,sz=struct.unpack_from('<II',raw,nt+24+112+24)
ranges={s:e for s,e,_ in struct.iter_unpack('<III',raw[pd:pd+sz])}
leaves={0x7fe0c:0x7fee4,0x812c0:0x812ee,0x812f0:0x813a0}
allowed=[(base+r,base+ranges.get(r,leaves.get(r,0))) for r in list(targets.values())+[0x81da0]]
assert all(lo<hi for lo,hi in allowed)
status_address=arena+0x10000
status_map=[(0x28f018,0,4),(0x2e89f0,4,4),(0x2e89e8,8,8),(0x2e8201,16,1),(0x2e8202,17,1),(0x2e8e00,24,4),(0x2e8df4,28,4),(0x2e87e8,32,512),(0x2e89f4,544,1024)]
rng=random.Random(0x4e455055);events=[];errors=[];original=False;returned=False;last_pc=0;unknown=[];rows=[]
def read(address,n):return bytes(u.mem_read(address,n)) if original else C.string_at(address,n)
def put(address,data):C.memmove(address,data,len(data))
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

class Parameters(C.Structure):
 _fields_=[('position',C.c_float*2),('size',C.c_float*2),('width',C.c_float),('field_width',C.c_float),('next',C.c_void_p),('owner',C.c_void_p),('labels',C.c_void_p),('secondary',C.c_void_p),('tertiary',C.c_void_p),('options',C.c_void_p),('value',C.c_void_p),('count',C.c_void_p),('callback',C.c_void_p),('capacity',C.c_uint64),('flag',C.c_uint8),('flag2',C.c_uint8),('minimum',C.c_int16),('maximum',C.c_int16),('step',C.c_int16)]
assert C.sizeof(Parameters)==112
params=Parameters()
lib=C.CDLL(str(a.probe));probe=lib.construction_probe;probe.restype=C.c_float;probe.argtypes=[C.c_uint,C.c_void_p,C.POINTER(Parameters),C.POINTER(Theme),C.POINTER(Drawing)]

def reg(n):return u.reg_read(getattr(X,'UC_X86_REG_'+n.upper()))
def setreg(n,v):u.reg_write(getattr(X,'UC_X86_REG_'+n.upper()),v)
def ret():sp=reg('rsp');dest=value('<Q',sp);setreg('rsp',sp+8);setreg('rip',dest)
def floating(n):return struct.unpack('<f',struct.pack('<I',reg('xmm'+str(n))&0xffffffff))[0]
def code(emu,pc,size,_):
 global returned,last_pc,failed
 last_pc=pc
 if pc==trap:returned=True;emu.emu_stop();return
 if pc in [base+0x81e38,base+0x7ff2c,base+0x7b73b]:failed=reg('rcx')&0xffffffff;returned=True;emu.emu_stop();return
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
  assert reg('r9')==0 and value('<B',sp+0x28)==0
  setreg('xmm0',fbits(measure(None,floating(0),reg('rdx'),reg('r8'))));ret();return
 if pc==base+0xa873c:
  assert reg('rdx')&255==0
  h=height(None,floating(0));u.mem_write(arena+0x1150,struct.pack('<f',h));setreg('rax',arena+0x1100);ret();return
 if pc==trap+16:
  assert reg('r8')&0xffffffff==10
  n=C.c_int32(reg('rcx')).value;data=str(n).encode('utf-16-le')+b'\0\0';u.mem_write(reg('rdx'),data);setreg('rax',reg('rdx'));ret();return
 if pc==base+0xb4dd4:release(None,reg('rcx'));ret();return
 if not any(lo<=pc<hi for lo,hi in allowed):unknown.append(hex(pc));emu.emu_stop()
u.hook_add(U.UC_HOOK_CODE,code)
log=(a.output/'cases.jsonl').open('w',encoding='utf-8')

def check(mode,node,metadata):
 global original,events,errors,returned,failed
 ident=f'construction{len(rows):05}';original=False;data=C.string_at(arena,capacity);events=[];errors=[]
 result=probe(mode,node,C.byref(params),C.byref(theme),C.byref(drawing));native=C.string_at(arena,capacity);native_events=list(events);native_errors=list(errors)
 original=True;events=[];returned=False;failed=0;unknown.clear();u.mem_write(arena,data)
 for rva,v in [(0x2e8e94,struct.pack('<f',theme.line_height)),(0x2e8e84,struct.pack('<f',theme.text_size)),(0x2e7f60,struct.pack('<q',theme.now)),(0x28f020,struct.pack('<q',theme.clock_divisor)),(0x2e8e98,struct.pack('<f',theme.row_height)),(0x28eff4,struct.pack('<i',theme.preset_index)),(0x5eab40,struct.pack('<Q',trap+16))]:u.mem_write(base+rva,v)
 sp=stack+0x80008;u.mem_write(sp,struct.pack('<Q',trap)+rng.randbytes(256))
 for r in ['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:setreg(r,0)
 for n in range(16):setreg('xmm'+str(n),0)
 setreg('rsp',sp);setreg('rcx',node);setreg('rdx',struct.unpack('<Q',bytes(params.position))[0]);setreg('r9',params.next or 0);setreg('xmm2',fbits(params.width));setreg('mxcsr',0x1f80);setreg('eflags',2)
 def args(*items):
  for i,(fmt,v) in enumerate(items):u.mem_write(sp+0x28+8*i,struct.pack(fmt,v or 0))
 if mode==0:args(('<Q',params.labels),('<Q',params.callback))
 elif mode==1:setreg('r8',params.next or 0);setreg('r9',params.labels);args(('<Q',params.value))
 elif mode==2:args(('<Q',params.owner),('<Q',params.labels),('<Q',params.value))
 elif mode==3:args(('<Q',params.owner),('<Q',params.labels),('<Q',params.options),('<Q',params.count),('<Q',params.value),('<B',params.flag),('<B',params.flag2),('<f',params.field_width))
 elif mode==4:setreg('r8',struct.unpack('<Q',bytes(params.size))[0]);args(('<Q',params.labels))
 elif mode==5:setreg('r8',params.next or 0);setreg('r9',params.owner);args(('<Q',params.labels),('<B',params.flag))
 elif mode==6:setreg('xmm3',fbits(params.field_width));args(('<Q',params.next),('<Q',params.labels),('<Q',params.value),('<Q',params.capacity),('<Q',params.callback),('<B',params.flag))
 elif mode==7:args(('<Q',params.labels),('<Q',params.value))
 elif mode==8:setreg('r8',params.next or 0);setreg('r9',params.labels);args(('<Q',params.value))
 elif mode==9:setreg('r8',struct.unpack('<Q',bytes(params.size))[0]);setreg('r9',params.labels)
 elif mode==10:setreg('r8',params.next or 0);setreg('r9',params.flag);args(('<f',params.width),('<Q',params.labels),('<Q',params.secondary),('<Q',params.tertiary),('<Q',params.value),('<Q',params.options))
 elif mode in [11,12]:args(('<Q',params.labels),('<Q',params.secondary),('<Q',params.value),('<h',params.minimum),('<h',params.maximum),('<h',params.step))
 elif mode==13:setreg('rdx',params.next or 0);setreg('r8',params.labels)
 elif mode==14:setreg('r8',struct.unpack('<Q',bytes(params.size))[0])
 elif mode==15:args(('<Q',params.labels),('<Q',params.value))
 def pair(address):return [('<Q',value('<Q',address)),('<Q',value('<Q',address+8))]
 if mode==17:args(('<Q',params.secondary),('<Q',params.callback))
 elif mode==18:args(*pair(params.labels),('<Q',params.callback))
 elif mode==19:setreg('r8',params.next or 0);setreg('r9',value('<Q',params.labels));args(('<Q',value('<Q',params.labels+8)),('<Q',params.value))
 elif mode==20:args(('<Q',params.owner),*pair(params.labels),('<Q',params.value))
 elif mode==21:args(('<Q',params.owner),*pair(params.labels),('<Q',params.options),('<Q',params.count),('<Q',params.value),('<B',params.flag),('<B',params.flag2),('<f',params.field_width))
 elif mode==22:setreg('r8',struct.unpack('<Q',bytes(params.size))[0]);args(*pair(params.labels))
 elif mode==23:setreg('r8',params.next or 0);setreg('r9',params.owner);args(*pair(params.labels),('<B',params.flag))
 elif mode==24:args(*pair(params.labels),('<Q',params.value))
 elif mode==25:setreg('r8',params.next or 0);setreg('r9',params.secondary or 0);args(('<Q',params.value))
 elif mode==26:setreg('r8',params.next or 0);setreg('r9',value('<Q',params.labels));args(('<Q',value('<Q',params.labels+8)),('<Q',params.value))
 elif mode==27:setreg('r8',params.next or 0);setreg('r9',params.flag);args(('<f',params.width),*pair(params.labels),*pair(params.secondary),*pair(params.tertiary),('<Q',params.value),*pair(params.options))
 elif mode in [28,29]:args(*pair(params.labels),*pair(params.secondary),('<Q',params.value),('<h',params.minimum),('<h',params.maximum),('<h',params.step))
 elif mode==30:args(*pair(params.labels),('<Q',params.value))
 error=None
 try:u.emu_start(base+targets[mode],0,count=200000)
 except Exception as ex:error=repr(ex)
 actual=bytes(u.mem_read(arena,capacity));actual=actual[:0x1000]+native[0x1000:0x1200]+actual[0x1200:]
 # Only equivalent immutable empty-string addresses are normalized. No node
 # fields, callback identities, or geometry are omitted from comparison.
 if mode in [17,22,25]:
  offset=node-arena+0x38;old=struct.unpack_from('<Q',actual,offset)[0];new=struct.unpack_from('<Q',native,offset)[0]
  if old!=new and old==base+0x1104fc:
   assert string(old)==b'';original=False;assert string(new)==b'';original=True
   actual=actual[:offset]+struct.pack('<Q',new)+actual[offset+8:]
 compare_return=mode in [0,1,2,3,4,6,7,10,11,12,15,17,18,19,20,21,22,24,27,28,29,30] and not failed
 ok=returned and not unknown and not error and actual==native and events==native_events and native_errors==([['unexpected test callback',failed]] if failed else []) and (not compare_return or fbits(result)==reg('xmm0')&0xffffffff)
 row=dict(id=ident,mode=mode,match=ok,events=len(events),metadata=metadata);rows.append(row);log.write(json.dumps(row)+'\n');log.flush()
 if not ok:
  bad=dict(row,error=error,unknown=list(unknown),last_pc=hex(last_pc),returned=returned,original_failed=failed,native_errors=native_errors,native_result_bits=fbits(result),original_result_bits=reg('xmm0')&0xffffffff,native_events=native_events,original_events=list(events),different_offsets=[i for i,(x,y) in enumerate(zip(actual,native)) if x!=y])
  (a.output/'failures'/(ident+'.json')).write_text(json.dumps(bad,indent=2),encoding='utf-8')
  for suffix,b in [('input',data),('native',native),('original',actual)]:(a.output/'failures'/(ident+'-'+suffix+'.bin')).write_bytes(b)
  raise AssertionError({k:bad[k] for k in ['id','mode','error','unknown','last_pc','different_offsets','native_result_bits','original_result_bits']})
 original=False
 if len(rows)%100==0:print(json.dumps(dict(done=len(rows),mismatches=0,mode=mode)),flush=True)

def setup(index):
 global original,measure_scale,height_bias,validator_result
 original=False;put(arena,rng.randbytes(capacity))
 theme.colors[:]=[rng.getrandbits(32) for _ in range(6)];theme.line_height=[13.0,18.75,1.0,2.0,60][index%5];theme.text_size=[12.0,8,16,24.25,40][index//5%5];theme.row_height=[16,25.5,1.5,60][index//25%4]
 theme.now=[0,10000000,2**63-1,-2**63,-1][index%5];theme.clock_divisor=10000;theme.preset_index=index%3
 measure_scale=[0,.0001,.01,.1,1][index%5];height_bias=[0,.5,.75,1,-2][index//5%5];validator_result=1
 params.position[:]=[rng.uniform(-1000,1000),rng.uniform(-1000,1000)];params.size[:]=[rng.uniform(-20,80),rng.uniform(-20,80)];params.width=[0,1,2,3,10,30,80][index%7];params.field_width=[0,1,2,5,12][index//7%5]
 if index%17==0:params.position[:]=[-0.0,.0]
 params.next=0 if index%3==0 else arena+0x2000;pack(arena+0x2000,'<I',1 if index%3==1 else 2)
 params.owner=arena+0x3000;params.labels=arena+0x4000;params.secondary=arena+0x4100;params.tertiary=arena+0x4200;params.options=arena+0x4300;params.value=arena+0x900;params.count=arena+0xa00;params.callback=validator_pointer;params.capacity=32;params.flag=[0,1,2,255][index%4];params.flag2=index//4%2;params.minimum=-100;params.maximum=[0,100,32767,-32768][index%4];params.step=3
 pack(params.value,'<h',[0,1,255,32767,-32768][index%5]);pack(params.count,'<h',3)
 labels=['','One','Line one\nLine two','One\n','\nLine two','A\nB\nC','Chinese 中文']
 for table in range(4):
  for i in range(3):
   addr=arena+0x5000+table*0x400+i*0x100;pack(arena+0x4000+table*0x100+i*8,'<Q',addr);put(addr,(labels[(index+table+i)%len(labels)]).encode('utf-16-le')+b'\0\0')
 return arena+0x100

for mode in range(17):
 for n in range(240):
  node=setup(n)
  if mode in [0,8] and n%13==0:pack(params.labels+theme.preset_index*8,'<Q',0)
  if mode==10 and n%3==0:params.options=None
  if mode==16:
   count=n%10+1;pack(node+0x20,'<Q',arena+0x7000);pack(node+0x18,'<f',params.width*theme.row_height);pack(node+0x50,'<if',n%count,theme.line_height*1.4+1)
   for i in range(count):
    at=arena+0x7000+i*0x100;pack(at+0x28,'<Q',at+0x100 if i+1<count else 0);pack(at+0x38,'<Q',arena+0x5000+(i%3)*0x100)
  check(mode,node,dict(iteration=n))
for n in range(32):
 node=setup(n);params.capacity=n;params.flag=1;check(6,node,dict(masked_capacity_rejection=n))
for mode in range(17,31):
 for n in range(260):
  node=setup(n);theme.preset_index=n%13
  if mode in [18,22,26] and n%7==0:
   pack(params.labels+(0 if theme.preset_index==0 else 1)*8,'<Q',0)
  if mode==27 and n%3==0:pack(params.options,'<QQ',0,0)
  check(mode,node,dict(iteration=n,language=theme.preset_index))
for count in [11,17,30]:
 node=setup(count);pack(node+0x20,'<Q',arena+0x7000);pack(node+0x18,'<f',params.width*theme.row_height);pack(node+0x50,'<if',0,theme.line_height*1.4+1)
 for i in range(count):
  at=arena+0x7000+i*0x100;pack(at+0x28,'<Q',at+0x100 if i+1<count else 0);pack(at+0x38,'<Q',arena+0x5000+(i%3)*0x100)
 check(16,node,dict(excess_page_rejection=count))
log.close();src=pathlib.Path(__file__).resolve().parent
report=dict(status='PASS',cases=len(rows),mismatches=0,modes={str(m):sum(r['mode']==m for r in rows) for m in targets},measurement_events=sum(r['events'] for r in rows),compared_arena_bytes=len(rows)*capacity,execution_vm=socket.gethostname(),utc=datetime.datetime.now(datetime.timezone.utc).isoformat(),image_sha256=sha,probe_sha256=hashlib.sha256(a.probe.read_bytes()).hexdigest(),source_identity={p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in src.iterdir() if p.is_file()},original_constructor_bodies_executed=True,original_wrapper_bodies_executed=True,language_indices=list(range(13)),empty_string_pointer_normalization=True,original_multiline_helper_executed=True,boundary_models=['font width/ascent','CRT strings and integer formatting'],whole_application=False,original_menu_complete=False)
(a.output/'verification-construction.json').write_text(json.dumps(report,indent=2),encoding='utf-8');print(json.dumps(report),flush=True)
