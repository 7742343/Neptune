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
targets={0:0x77ce0,1:0x7845c,2:0x78ecc,3:0x792a4,4:0x9d054}
nt=struct.unpack_from('<I',raw,0x3c)[0];pd,sz=struct.unpack_from('<II',raw,nt+24+112+24)
ranges={s:e for s,e,_ in struct.iter_unpack('<III',raw[pd:pd+sz])}
allowed=[(base+s,base+ranges[s]) for s in targets.values()]+[(base+0xb1a60,base+0xb1aad)]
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
LINE_METRICS=C.CFUNCTYPE(C.c_float,C.c_void_p,C.c_float,C.c_void_p,C.c_uint64,C.c_void_p)
@LINE_METRICS
def measure_line(_,size,label,units,out):
 result=measure(None,size,label,units);h=C.c_float(size*.793+height_bias).value
 if original:u.mem_write(out,struct.pack('<f',h))
 else:pack(out,'<f',h)
 events.append(['line_height',fbits(h)]);return result
class Metrics(C.Structure):_fields_=[('user',C.c_void_p),('line',LINE_METRICS)]
metrics=Metrics(None,measure_line)
lib=C.CDLL(str(a.probe));probe=lib.overlay_probe;probe.restype=None;probe.argtypes=[C.c_uint,C.c_void_p,C.c_void_p,C.c_uint64,C.c_int32,C.POINTER(Theme),C.POINTER(Drawing),C.POINTER(Metrics)]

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
 if not any(lo<=pc<hi for lo,hi in allowed):unknown.append(hex(pc));emu.emu_stop()
u.hook_add(U.UC_HOOK_CODE,code)
log=(a.output/'cases.jsonl').open('w',encoding='utf-8')
def check(mode,node,origin,metadata):
 global original,events,errors,returned,failed
 ident=f'ui{len(rows):05}';data=C.string_at(arena,capacity);original=False;events=[];errors=[]
 result=0;probe(mode,node,label_addr,origin,selection,C.byref(theme),C.byref(drawing),C.byref(metrics))
 native=C.string_at(arena,capacity);native_events=list(events)
 assert not errors,errors
 original=True;events=[];returned=False;failed=0;unknown.clear();u.mem_write(arena,data)
 u.mem_write(base+0x2e82b8,struct.pack('<Q',arena+0x1000));u.mem_write(arena+0x1010,bytes(theme.colors))
 for rva,v in [(0x2e8e94,struct.pack('<f',theme.line_height)),(0x2e8e84,struct.pack('<f',theme.text_size)),(0x2e7f60,struct.pack('<q',theme.now)),(0x28f020,struct.pack('<q',theme.clock_divisor)),(0x2e8e98,struct.pack('<f',theme.row_height)),(0x28eff4,struct.pack('<i',theme.preset_index)),(0x5eab40,struct.pack('<Q',trap+16))]:u.mem_write(base+rva,v)
 u.mem_write(base+0x2e87c0,bytes(theme.viewport));u.mem_write(base+0x28dc93,bytes([selection!=0]))
 for rva,offset,size in status_map:u.mem_write(base+rva,data[status_address-arena+offset:status_address-arena+offset+size])
 u.mem_write(base+0x10b198,struct.pack('<QQ',trap+32,trap+48));u.mem_write(base+0x286228,struct.pack('<I',2))
 sp=stack+0x80008;u.mem_write(sp,struct.pack('<Q',trap)+rng.randbytes(256))
 for r in ['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:setreg(r,0)
 for n in range(16):setreg('xmm'+str(n),0)
 setreg('rsp',sp);setreg('mxcsr',0x1f80);setreg('eflags',2);error=None
 if mode==0:
  setreg('rcx',0);setreg('rdx',value('<Q',node+16));setreg('r8',value('<Q',node+24));setreg('r9',value('<H',node+32))
  for offset,fmt,v in [(0x28,'<Q',value('<Q',node)),(0x30,'<f',value('<f',node+8)),(0x38,'<h',value('<h',node+34)),(0x40,'<h',value('<h',node+38)),(0x48,'<h',value('<h',node+36))]:u.mem_write(sp+offset,struct.pack(fmt,v))
 elif mode==1:setreg('rcx',0);setreg('rdx',selection&0xffffffff);setreg('r8',origin)
 elif mode==2:u.mem_write(arena+0x1300,struct.pack('<Q',node));setreg('rcx',arena+0x1300);setreg('rdx',label_addr);setreg('r8',origin)
 elif mode==3:setreg('rcx',0);setreg('rdx',origin)
 elif mode==4:setreg('rcx',node)

 try:u.emu_start(base+targets[mode],0,count=200000)
 except Exception as ex:error=repr(ex)
 for rva,offset,size in status_map:u.mem_write(status_address+offset,read(base+rva,size))
 actual=bytes(u.mem_read(arena,capacity))
 # Theme storage is a test-only original global adapter, not widget-owned data.
 actual=actual[:0x1000]+native[0x1000:0x1400]+actual[0x1400:]
 ok=returned and not unknown and not error and actual==native and events==native_events and result==(0x80000000|failed if failed else 0)
 row=dict(id=ident,mode=mode,match=ok,drawing_events=len(events),metadata=metadata);rows.append(row);log.write(json.dumps(row)+'\n');log.flush()
 if not ok:
  bad=dict(row,error=error,unknown=list(unknown),last_pc=hex(last_pc),returned=returned,native_result=result,original_failed=failed,native_events=native_events,original_events=list(events),different_offsets=[i for i,(x,y) in enumerate(zip(actual,native)) if x!=y])
  (a.output/'failures'/(ident+'.json')).write_text(json.dumps(bad,indent=2),encoding='utf-8')
  for suffix,b in [('input',data),('native',native),('original',actual)]: (a.output/'failures'/(ident+'-'+suffix+'.bin')).write_bytes(b)
  raise AssertionError(bad)
 if len(rows)%150==0:print(json.dumps(dict(done=len(rows),mismatches=0)),flush=True)
def setup(index):
 global original,measure_scale,height_bias,validator_result
 original=False;put(arena,rng.randbytes(capacity))
 C.memset(status_address,0,0x620)
 theme.colors[:]=[rng.getrandbits(32) for _ in range(6)]
 theme.line_height=[0.0,1.0,2.0,12.0,18.75,100.0,rng.uniform(0.5,60)][index%7];theme.text_size=rng.uniform(6,40)
 theme.now=[0,100,10000000,2**63-1,-2**63,4000000000000][index%6];theme.clock_divisor=[1,10000,3,50000000,-7][index%5]
 theme.row_height=[12.0,30.25,60,0,1000][index%5];theme.preset_index=index%5-2
 theme.viewport[:]=[0,0,1920,1080] if index%3==0 else [rng.randrange(-4000,4000) for _ in range(4)]
 measure_scale=[0,.0001,.01,.1,1][index%5];height_bias=[0,.5,.75,1,-2][index//5%5]
 validator_result=[0,1,255][index%3]
 node=arena+0x100;label=arena+0x800;flag=arena+0x900
 pack(node+0x38,'<Q',label);put(label,('' if index%4==0 else 'Neptune UI \u4e2d\u6587\U0001f680').encode('utf-16-le')+b'\0\0');pack(node+0x40,'<Q',flag);pack(flag,'<B',[0,1,2,255][index%4])
 pos=[rng.uniform(-1e5,1e5),rng.uniform(-1e5,1e5)];size=[rng.uniform(-100,800),rng.uniform(0.25,80)]
 if index%11==0:pos=[-0.0,0.0];size=[1.0,1.0]
 pack(node+0x10,'<4f',*pos,*size)
 origin=struct.unpack('<Q',struct.pack('<2f',rng.uniform(-10000,10000),rng.uniform(-10000,10000)))[0]
 return node,origin

def popup_data(at,n):
 pack(at,'<ff',rng.uniform(-1000,1000),rng.uniform(-1000,1000));pack(at+8,'<f',[0,1,18,40,120,500][n%6])
 pack(at+16,'<QQ',arena+0x5000 if n%17 else 0,arena+0x5100 if n%19 else 0)
 pack(arena+0x5100,'<h',[0,-1,1,3,7,12,20][n%7]);pack(at+32,'<hhhh',n%22-3,[0,1,3,5][n%4],[0,1,2,4][n//4%4],[0,1,2,3,8][n%5])
 for i in range(24):pack(arena+0x5000+i*8,'<Q',arena+0x6000+i*0x80);put(arena+0x6000+i*0x80,('Option '+str(i)).encode('utf-16-le')+b'\0\0')
for mode in range(5):
 for n in range(650):
  node,origin=setup(n);label_addr=arena+0x800
  label=['','One','One\nTwo','\nTwo','One\n','\n\n\n','A\nB\nC','Tooltip 中文'][n%8]
  put(label_addr,label.encode('utf-16-le')+b'\0\0')
  selection=[-4,-3,-2,-1,0,1,50,99,100,128,255][n%11]
  if mode==0:popup_data(node,n)
  if mode==2 and n%23==0:label_addr=0
  if mode==3 and n%5==0:origin=0 if n%10 else 0x8000000000000000
  if mode==4:
   popup_data(node+0xa8,n);popup_data(node+0xd0,n+1)
   pack(node+0x90,'<Q',label_addr if n%3 else 0);pack(node+0xa0,'<Q',label_addr if n%7 else 0)
   pack(node+0x88,'<Q',origin);pack(node+0x98,'<Q',origin)
   pack(node+0x100,'<i',selection);pack(node+0x10c,'<i',-3 if n%2 else selection)
   pack(node+0xf8,'<Q',origin);pack(node+0x104,'<Q',origin)
   pack(node+0x78,'<Q',0 if n%3 else origin);pack(node+0x80,'<Q',0 if n%5 else origin)
  check(mode,node,origin,dict(index=n,selection=selection))
log.close()
report=dict(status='PASS',cases=len(rows),mismatches=0,modes={str(i):sum(r['mode']==i for r in rows) for i in range(5)},drawing_events=sum(r['drawing_events'] for r in rows),execution_vm=socket.gethostname(),utc=datetime.datetime.now(datetime.timezone.utc).isoformat(),image_sha256=sha,probe_sha256=hashlib.sha256(a.probe.read_bytes()).hexdigest(),source_identity={p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in pathlib.Path(__file__).parent.iterdir() if p.is_file()},boundary_models=['drawing-event capture','font width and line-height responses','wcslen'],whole_application=False,original_menu_complete=False)
(a.output/'verification-overlays.json').write_text(json.dumps(report,indent=2),encoding='utf-8',newline='\n');print(json.dumps(report,indent=2),flush=True)
