"""Original A9254 modal renderer, inputs, countdown and destruction vs C++. EB2 only."""
import argparse,collections,ctypes as C,datetime,hashlib,json,pathlib,random,socket,struct,sys
assert socket.gethostname().upper()=='PC-20260922EB2'
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for n in ['image','probe','output']:p.add_argument('--'+n,type=pathlib.Path,required=True)
a=p.parse_args();a.output.mkdir(exist_ok=False);(a.output/'failures').mkdir()
raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest();assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
base,stack,trap=0x140000000,0x7f000000000,0x7d000000000
capacity=0x20000;storage=C.create_string_buffer(capacity+4096);arena=(C.addressof(storage)+4095)&~4095
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
for address,size in [(base,(len(raw)+4095)&~4095),(stack,0x100000),(trap,4096),(arena,capacity)]:u.mem_map(address,size)
u.mem_write(base,raw);u.mem_write(trap,b'\xcc'*4096)
nt=struct.unpack_from('<I',raw,0x3c)[0];pd,sz=struct.unpack_from('<II',raw,nt+24+112+24)
ranges={s:e for s,e,_ in struct.iter_unpack('<III',raw[pd:pd+sz])}
starts=[0xa9254,0xa8ff4,0x782bc,0xeafec,0xeb098,0xf68e0,0xf79c0,0xf5f70,0xf7080,0xf9280,0xf92f0]
allowed=[(base+s,base+ranges[s]) for s in starts]+[(base+lo,base+hi) for lo,hi in [(0xe9e80,0xe9f0c),(0xeafec,0xeb020),(0xf4fc0,0xf4ff2),(0xab798,0xb1510)]]
events=[];errors=[];original=False;returned=False;last_pc=0;unknown=[];rows=[];lock_depth=0;entries=collections.Counter()
keys_addr=arena+0x11000;state_addr=arena+0x12000
key_map=[(0x5eafd0,0),(0x5eb010,64),(0x5eb050,128),(0x5eb0d0,192)]
def read(at,n):return bytes(u.mem_read(at,n)) if original else C.string_at(at,n)
def put(at,data):
 if original:u.mem_write(at,data)
 else:C.memmove(at,data,len(data))
def pack(at,fmt,*v):put(at,struct.pack(fmt,*v))
def value(fmt,at):return struct.unpack(fmt,read(at,struct.calcsize(fmt)))[0]
def fbits(v):return struct.unpack('<I',struct.pack('<f',v))[0]
def string(at,units=None):
 data=bytearray()
 for i in range(4096 if units is None else units):
  c=read(at+i*2,2)
  if c==b'\0\0':return bytes(data)
  data+=c
 if units is not None:return bytes(data)
 raise AssertionError('unterminated string')
RECT=C.CFUNCTYPE(None,C.c_void_p,C.c_void_p,C.c_void_p,C.c_uint32,C.c_float,C.c_uint16)
CIRCLE=C.CFUNCTYPE(None,C.c_void_p,C.c_void_p,C.c_float,C.c_uint32,C.c_int32)
TEXT=C.CFUNCTYPE(None,C.c_void_p,C.c_void_p,C.c_uint32,C.c_float,C.c_void_p,C.c_uint16)
TEXT_N=C.CFUNCTYPE(None,C.c_void_p,C.c_void_p,C.c_uint32,C.c_float,C.c_void_p,C.c_int32,C.c_uint16)
MEASURE=C.CFUNCTYPE(C.c_float,C.c_void_p,C.c_float,C.c_void_p,C.c_uint64)
POLY=C.CFUNCTYPE(None,C.c_void_p,C.c_void_p,C.c_uint32)
LOCK=C.CFUNCTYPE(None,C.c_void_p);ALLOC=C.CFUNCTYPE(C.c_void_p,C.c_void_p,C.c_size_t);FREE=C.CFUNCTYPE(None,C.c_void_p,C.c_void_p);CLOCK=C.CFUNCTYPE(C.c_int64,C.c_void_p);ACTION=C.CFUNCTYPE(None)
ASYNC=C.CFUNCTYPE(C.c_int16,C.c_void_p,C.c_int32);CURSOR=C.CFUNCTYPE(C.c_bool,C.c_void_p,C.c_void_p)
@RECT
def rectangle(_,lo,hi,color,radius,flags):events.append(['rectangle',read(lo,8).hex(),read(hi,8).hex(),color,fbits(radius),flags])
@CIRCLE
def circle(_,at,radius,color,segments):events.append(['circle',read(at,8).hex(),fbits(radius),color,segments])
@TEXT_N
def text_n(_,at,color,size,label,n,flags):events.append(['text',read(at,8).hex(),color,fbits(size),string(label,None if n==0 else n//2-1).hex(),n,flags])
@TEXT
def text(_,at,color,size,label,flags):text_n(None,at,color,size,label,0,flags)
@MEASURE
def measure(_,size,label,units):
 data=string(label,units or None);result=C.c_float((sum(data)+len(data)*23)*size*measure_scale).value
 events.append(['measure',fbits(size),data.hex(),units,fbits(result)]);return result
@POLY
def quad(_,at,color):events.append(['quad',read(at,32).hex(),color])
def state():return (value('<Q',base+0x2e7ff8),value('<B',base+0x2e8200),value('<B',base+0x2e8206)) if original else (value('<Q',state_addr),value('<B',state_addr+8),value('<B',state_addr+9))
@LOCK
def enter(_):
 global lock_depth
 lock_depth+=1;events.append(['enter',lock_depth])
@LOCK
def leave(_):
 global lock_depth
 lock_depth-=1;events.append(['leave',lock_depth])
@ALLOC
def allocate(_,n):errors.append('unexpected allocation');return 0
@FREE
def release(_,at):events.append(['free',at-arena,list(state()),lock_depth])
@CLOCK
def clock(_):events.append(['clock',clock_now]);return clock_now
@ACTION
def accept():events.append(['accept',list(state()),lock_depth])
@ACTION
def cancel():events.append(['cancel',list(state()),lock_depth])
@ASYNC
def async_state(_,key):events.append(['async',key,async_values.get(key,0)]);return C.c_int16(async_values.get(key,0)).value
@CURSOR
def cursor(_,at):events.append(['cursor',cursor_xy]);pack(at,'<ii',*cursor_xy);return True
class Theme(C.Structure):_fields_=[('colors',C.c_uint32*6),('line_height',C.c_float),('text_size',C.c_float),('now',C.c_int64),('clock_divisor',C.c_int64),('row_height',C.c_float),('preset_index',C.c_int32),('viewport',C.c_int32*4)]
class Drawing(C.Structure):_fields_=[('user',C.c_void_p),('rectangle',RECT),('outline',C.c_void_p),('circle',CIRCLE),('text',TEXT),('text_n',TEXT_N),('measure',MEASURE),('font_height',C.c_void_p),('fail_fast',C.c_void_p),('circle_outline',C.c_void_p),('line',C.c_void_p),('triangle',C.c_void_p),('quad',POLY)]
class Api(C.Structure):_fields_=[('user',C.c_void_p),('allocate',ALLOC),('release',FREE),('clock',CLOCK),('enter',LOCK),('leave',LOCK)]
class Keys(C.Structure):_fields_=[('data',C.c_uint8*256),('user',C.c_void_p),('async_state',ASYNC)]
class Settings(C.Structure):_fields_=[('target_mouse',C.c_int32*2),('scale',C.c_float*2),('target_origin',C.c_int32*2),('local_mode_a',C.c_uint8),('local_mode_b',C.c_uint8),('animated_cursor',C.c_uint8),('reserved',C.c_uint8)]
class System(C.Structure):_fields_=[('user',C.c_void_p),('iconic',C.c_void_p),('sleep',C.c_void_p),('cursor',CURSOR),('foreground',C.c_void_p)]
theme=Theme();drawing=Drawing(None,rectangle,None,circle,text,text_n,measure,None,None,None,None,None,quad)
api=Api(None,allocate,release,clock,enter,leave);keys=Keys.from_address(keys_addr);settings=Settings();system=System(None,None,None,cursor,None)
accept_ptr=C.cast(accept,C.c_void_p).value;cancel_ptr=C.cast(cancel,C.c_void_p).value
for page in {accept_ptr&~4095,cancel_ptr&~4095}:u.mem_map(page,4096);u.mem_write(page,b'\xcc'*4096)
lib=C.CDLL(str(a.probe));probe=lib.message_ui_probe;probe.restype=None
probe.argtypes=[C.c_void_p,C.POINTER(Api),C.POINTER(Settings),C.POINTER(System),C.c_void_p,C.POINTER(Theme),C.POINTER(Drawing),C.c_int32,C.c_uint8]
def reg(n):return u.reg_read(getattr(X,'UC_X86_REG_'+n.upper()))
def setreg(n,v):u.reg_write(getattr(X,'UC_X86_REG_'+n.upper()),v&((1<<64)-1))
def ret():sp=reg('rsp');dest=value('<Q',sp);setreg('rsp',sp+8);setreg('rip',dest)
def floating(n):return struct.unpack('<f',struct.pack('<I',reg('xmm'+str(n))&0xffffffff))[0]
def hook(emu,pc,size,_):
 global returned,last_pc
 last_pc=pc;rva=pc-base;sp=reg('rsp')
 if rva in starts+[0xe9e80,0xeafec,0xb0cd8]:entries[hex(rva)]+=1
 if pc==trap:returned=True;emu.emu_stop();return
 if pc==accept_ptr:accept();ret();return
 if pc==cancel_ptr:cancel();ret();return
 if pc in [trap+32,trap+48]:
  assert reg('rcx')==base+0x2e8e30;(enter if pc==trap+32 else leave)(None);ret();return
 if pc==trap+0x100:setreg('rax',async_state(None,C.c_int32(reg('rcx')).value)&0xffff);ret();return
 if pc==trap+0x220:setreg('rax',int(cursor(None,reg('rcx'))));ret();return
 if rva==0xb270c:setreg('rax',clock(None));ret();return
 if rva==0xb4dd4:release(None,reg('rcx'));ret();return
 if rva==0xfaeec:
  data=string(reg('rcx'));needle=struct.pack('<H',reg('rdx')&0xffff);offset=next((i for i in range(0,len(data),2) if data[i:i+2]==needle),None);setreg('rax',0 if offset is None else reg('rcx')+offset);ret();return
 if rva==0xa1d20:rectangle(None,reg('rcx'),reg('rdx'),reg('r8')&0xffffffff,floating(3),value('<H',sp+40));ret();return
 if rva==0xa08b0:circle(None,reg('rcx'),floating(1),reg('r8')&0xffffffff,C.c_int32(reg('r9')).value);ret();return
 if rva==0xa1c5c:events.append(['quad',b''.join(read(reg(r),8) for r in ['rcx','rdx','r8','r9']).hex(),value('<I',sp+40)]);ret();return
 if rva==0xa2450:
  assert reg('r8')&0xffffffff==reg('r9')&0xffffffff==0;text_n(None,reg('rcx'),reg('rdx')&0xffffffff,value('<f',sp+40),value('<Q',sp+48),value('<i',sp+56),value('<H',sp+64));ret();return
 if rva==0xa2d1c:
  assert value('<B',sp+40)==reg('r9')==0;setreg('xmm0',fbits(measure(None,floating(0),reg('rdx'),reg('r8'))));ret();return
 if not any(lo<=pc<hi for lo,hi in allowed):unknown.append(hex(pc));emu.emu_stop()
u.hook_add(U.UC_HOOK_BLOCK,hook)
def check(metadata):
 global original,events,errors,returned,lock_depth
 original=False;before=C.string_at(arena,capacity);events=[];errors=[];lock_depth=0
 probe(state_addr,C.byref(api),C.byref(settings),C.byref(system),keys_addr,C.byref(theme),C.byref(drawing),language,escape_blocked)
 native=C.string_at(arena,capacity);native_events=list(events);assert not errors and lock_depth==0,errors
 original=True;events=[];returned=False;lock_depth=0;unknown.clear();u.mem_write(arena,before)
 u.mem_write(base+0x2e82b8,struct.pack('<Q',arena+0x1000));u.mem_write(arena+0x1010,bytes(theme.colors))
 for rva,data in [(0x2e8e94,struct.pack('<f',theme.line_height)),(0x2e8e84,struct.pack('<f',theme.text_size)),(0x2e7f60,struct.pack('<q',theme.now)),(0x28f020,struct.pack('<q',theme.clock_divisor)),(0x2e8e98,struct.pack('<f',theme.row_height)),(0x28eff4,struct.pack('<i',language)),(0x2e87c0,bytes(theme.viewport)),(0x2e8e58,bytes(settings.target_mouse)),(0x2e87b8,bytes(settings.scale)),(0x2e8794,bytes(settings.target_origin)),(0x28dc93,bytes([settings.animated_cursor])),(0x5ea969,bytes([escape_blocked]))]:u.mem_write(base+rva,data)
 for rva,offset in key_map:u.mem_write(base+rva,before[0x11000+offset:0x11000+offset+64])
 for rva,off in [(0x10b620,0x100),(0x10b690,0x220),(0x10b198,32),(0x10b1a0,48)]:u.mem_write(base+rva,struct.pack('<Q',trap+off))
 for rva,off,n in [(0x2e7ff8,0,8),(0x2e8200,8,1),(0x2e8206,9,1)]:u.mem_write(base+rva,before[0x12000+off:0x12000+off+n])
 sp=stack+0x80008;u.mem_write(sp,struct.pack('<Q',trap)+bytes(256))
 for r in ['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:setreg(r,0)
 for i in range(16):u.reg_write(getattr(X,'UC_X86_REG_XMM'+str(i)),0)
 setreg('rsp',sp);setreg('mxcsr',0x1f80);setreg('eflags',2);error=None
 try:u.emu_start(base+0xa9254,0,count=1500000)
 except Exception as ex:error=repr(ex)
 for rva,offset in key_map:u.mem_write(keys_addr+offset,read(base+rva,64))
 for rva,off,n in [(0x2e7ff8,0,8),(0x2e8200,8,1),(0x2e8206,9,1)]:u.mem_write(state_addr+off,read(base+rva,n))
 actual=bytearray(u.mem_read(arena,capacity));actual[0x1000:0x1100]=native[0x1000:0x1100];actual=bytes(actual)
 ok=returned and not error and not unknown and not lock_depth and actual==native and events==native_events
 row=dict(index=len(rows),match=ok,metadata=metadata,events=len(events));rows.append(row)
 if not ok:
  bad=dict(row,error=error,unknown=unknown,last_pc=hex(last_pc),returned=returned,native_events=native_events,original_events=list(events),different_offsets=[i for i,(x,y) in enumerate(zip(actual,native)) if x!=y])
  (a.output/'failures'/f'{len(rows):05}.json').write_text(json.dumps(bad,indent=2)+'\n',encoding='utf-8')
  for name,b in [('input',before),('native',native),('original',actual)]:(a.output/'failures'/f'{len(rows):05}-{name}.bin').write_bytes(b)
  raise AssertionError({k:v for k,v in bad.items() if k not in ['native_events','original_events','different_offsets']}|{'different_offsets':bad['different_offsets'][:20]})
 original=False
 if len(rows)%100==0:print('cases',len(rows),'mismatches 0',flush=True)
 return list(events)
rng=random.Random(0xa9254)
def setup(index,kind=0,seconds=0,confirmation=0,choice=0,content='Original message\n第二行'):
 global original,measure_scale,clock_now,language,escape_blocked,cursor_xy,async_values
 original=False;C.memset(arena,0,capacity);keys.user=None;keys.async_state=async_state;language=index%13;escape_blocked=index//13%2
 theme.colors[:]=[rng.getrandbits(32) for _ in range(6)];theme.line_height=[13,18,22.25][index%3];theme.text_size=[12,16,20][index%3];theme.row_height=[16,25,30.5][index%3];theme.now=10000000+index*163211;theme.clock_divisor=10000;theme.viewport[:]=[index%41-20,index%37-18,900,700]
 settings.target_origin[:]=[0,0];settings.scale[:]=[1,1];settings.animated_cursor=index%2;settings.target_mouse[:]=[-500,-500];cursor_xy=[-500,-500];async_values={};measure_scale=.002
 node=arena+0x100;text_at=arena+0x3000;data=(content+'\0').encode('utf-16le');put(text_at,data);pack(node,'<QIB',text_at,len(data),kind)
 pack(node+0x20,'<i',seconds);pack(node+0x28,'<q',10000000);pack(node+0x30,'<B',confirmation);pack(node+0x34,'<iQQQ',choice,accept_ptr,cancel_ptr,0);pack(state_addr,'<QBB',node,1,0);clock_now=10000000
 return node
for i in range(3):
 setup(i);pack(state_addr,'<QBB',0,[0,1,255][i],0);check(dict(mode='empty'))
contents=['','single line','Line 1\n第二行\n\nLine 4','\nlead\ntrail\n','x'*60]
for i in range(260):
 node=setup(i,kind=i%3,seconds=[0,-1,1,5][i//3%4],confirmation=i//12%2,choice=i//24%3,content=contents[i%len(contents)])
 clock_now=10000000+[0,9999999,10000000,49999999,50000000,60000000,-10000000][i//8%7]
 if i%19==0:pack(node+0xd,'<18B',*[rng.randrange(2) for _ in range(18)])
 check(dict(mode='layout',index=i))
for i in range(234):
 node=setup(i,kind=i%3,seconds=2 if i//3%2 else 0,confirmation=1,choice=i//6%2,content=contents[i%len(contents)]);clock_now=40000000 if i//12%2 else 10000000
 initial=check(dict(mode='hover-sequence',index=i,step='layout'))
 shapes=[v for v in initial if v[0]=='rectangle'][2:];circle_event=next(v for v in initial if v[0]=='circle')
 if i%4==0:point=struct.unpack('<ff',bytes.fromhex(circle_event[1]))
 elif shapes:
  box=shapes[-1 if i%4==2 else 0];lo=struct.unpack('<ff',bytes.fromhex(box[1]));hi=struct.unpack('<ff',bytes.fromhex(box[2]));point=[(lo[j]+hi[j])*0.5 for j in range(2)]
 else:point=(-500,-500)
 for step in range(4):
  target=[round(point[j])+theme.viewport[j] for j in range(2)];source=i//4%3
  settings.target_mouse[:]=target if source in [0,2] else [-500,-500];cursor_xy=target if source in [1,2] else [-500,-500]
  pressed=step in [1,2]
  for k in range(3):pack(keys_addr+k*64,'<B',4 if pressed and source in [0,2] else 0)
  async_values[1]=0x8000 if pressed and source in [1,2] else 0
  if i%4==3:async_values[27]=0x8000 if pressed else 0
  check(dict(mode='hover-sequence',index=i,step=step,point=point,source=source))
report=dict(status='PASS',cases=len(rows),mismatches=0,events=sum(r['events'] for r in rows),original_function_entries=dict(entries),execution_vm=socket.gethostname(),utc=datetime.datetime.now(datetime.timezone.utc).isoformat(),image_sha256=digest,probe_sha256=hashlib.sha256(a.probe.read_bytes()).hexdigest(),whole_application=False,physical_device=False,boundaries=['font measurement and drawing consumers','clock input','CRT wcschr','Win32 cursor and async key state','critical section and free','application callbacks'],original_message_control_flow_and_keys_executed=True)
root=pathlib.Path(__file__).resolve().parent.parent
report['source_identity']={p.relative_to(root).as_posix():hashlib.sha256(p.read_bytes()).hexdigest() for module in ['persistent_messages','text_format','ui_render','ui_interaction','ui_overlays','graphics_math'] for p in (root/module).iterdir() if p.is_file() and p.suffix in ['.hpp','.cpp','.txt','.py']}
for name,obj in [('verification-message-ui.json',report),('runs.json',rows)]: (a.output/name).write_text(json.dumps(obj,ensure_ascii=False,indent=2)+'\n',encoding='utf-8',newline='\n')
print(json.dumps({k:v for k,v in report.items() if k!='source_identity'}),flush=True)
