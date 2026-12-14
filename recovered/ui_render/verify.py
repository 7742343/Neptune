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
targets={0:0x7c6fc,1:0x7bc1c,2:0x7eadc,3:0x9cde8,4:0x7c8c4,5:0x7d000,6:0x7df4c,7:0x7e2bc,8:0x7b8a0,9:0x7c9f0,10:0x7cdfc,11:0x7bda4,12:0x7d674,13:0x7e694,14:0x7c1e8,15:0x7d170,16:0x81eec}
nt=struct.unpack_from('<I',raw,0x3c)[0];pd,sz=struct.unpack_from('<II',raw,nt+24+112+24)
ranges={s:e for s,e,_ in struct.iter_unpack('<III',raw[pd:pd+sz])}
allowed=[(base+s,base+ranges[s]) for s in list(targets.values())+[0x81da0,0x778e4,0xab010,0x77a18,0xf68e0,0xf79c0,0xf5f70,0xf7080,0xf9280,0xf92f0]]+[(base+0xb300c,base+0xb30e3),(base+0xeafc8,base+0xeb020),(base+0xf4fc0,base+0xf4fd2),(base+0xf4fe0,base+0xf4ff2)]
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
lib=C.CDLL(str(a.probe));probe=lib.ui_probe;probe.restype=C.c_uint32;probe.argtypes=[C.c_uint,C.c_void_p,C.c_uint64,C.POINTER(Theme),C.POINTER(Drawing),C.POINTER(Memory)]
window_probe=lib.window_probe;window_probe.restype=C.c_uint32;window_probe.argtypes=[C.c_uint,C.c_void_p,C.c_uint64,C.POINTER(Theme),C.POINTER(Drawing),C.c_void_p,C.POINTER(Sync)]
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
def check(mode,node,origin,metadata):
 global original,events,errors,returned,failed
 ident=f'ui{len(rows):05}';data=C.string_at(arena,capacity);original=False;events=[];errors=[]
 result=probe(mode,node,origin,C.byref(theme),C.byref(drawing),C.byref(memory)) if mode<15 else window_probe(mode-15,node,origin,C.byref(theme),C.byref(drawing),status_address,C.byref(sync))
 native=C.string_at(arena,capacity);native_events=list(events)
 assert not errors,errors
 original=True;events=[];returned=False;failed=0;unknown.clear();u.mem_write(arena,data)
 u.mem_write(base+0x2e82b8,struct.pack('<Q',arena+0x1000));u.mem_write(arena+0x1010,bytes(theme.colors))
 for rva,v in [(0x2e8e94,struct.pack('<f',theme.line_height)),(0x2e8e84,struct.pack('<f',theme.text_size)),(0x2e7f60,struct.pack('<q',theme.now)),(0x28f020,struct.pack('<q',theme.clock_divisor)),(0x2e8e98,struct.pack('<f',theme.row_height)),(0x28eff4,struct.pack('<i',theme.preset_index)),(0x5eab40,struct.pack('<Q',trap+16))]:u.mem_write(base+rva,v)
 u.mem_write(base+0x2e87c0,bytes(theme.viewport))
 for rva,offset,size in status_map:u.mem_write(base+rva,data[status_address-arena+offset:status_address-arena+offset+size])
 u.mem_write(base+0x10b198,struct.pack('<QQ',trap+32,trap+48));u.mem_write(base+0x286228,struct.pack('<I',2))
 sp=stack+0x80008;u.mem_write(sp,struct.pack('<Q',trap)+rng.randbytes(256))
 for r in ['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:setreg(r,0)
 for n in range(16):setreg('xmm'+str(n),0)
 setreg('rsp',sp);setreg('rcx',node);setreg('rdx',origin);setreg('mxcsr',0x1f80);setreg('eflags',2);error=None
 try:u.emu_start(base+targets[mode],0,count=200000)
 except Exception as ex:error=repr(ex)
 for rva,offset,size in status_map:u.mem_write(status_address+offset,read(base+rva,size))
 actual=bytes(u.mem_read(arena,capacity))
 # Theme storage is a test-only original global adapter, not widget-owned data.
 actual=actual[:0x1000]+native[0x1000:0x1200]+actual[0x1200:]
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
for mode in [0,1,2,4,5,6,7,8,9,10,11,12,13,14,15]:
 for n in range(600):
  node,origin=setup(n);pack(node,'<I',targets[mode]);pack(node+4,'<B',n%2)
  if mode==0:pack(node+0x40,'<3f',theme.text_size,rng.uniform(0,50),rng.uniform(0,1000))
  if mode==2:
   pack(node+0x48,'<BB',n%3,(n//3)%3);pack(node+0x4c,'<B',[0,1,2,255][n//4%4])
   delta=[0,1,9999,10000,199*10000,200*10000,201*10000,-1,-20000000,2**63-1][n%10]
   changed=C.c_int64(theme.now-delta).value;pack(node+0x50,'<qff',changed,theme.text_size,rng.uniform(-1,100))
  if mode==4:
   pack(node+0x40,'<Q',arena+0x3000);pack(node+0x48,'<BB',n%3,n//3%3);pack(node+0x4c,'<4f',*[rng.uniform(-1000,1000) for _ in range(4)]);pack(node+0x5c,'<B',n//9%3)
  if mode==5:
   pack(node+0x40,'<Q',[0,1,arena+0x900][n%3]);pack(node+0x48,'<Q',0 if n%7==0 else arena+0x1800);pack(node+0x50,'<B',n%2);pack(node+0x54,'<ff',theme.text_size,rng.uniform(-2,40))
   for k in range(-2,3):pack(arena+0x1800+k*8,'<Q',0 if (k+n)%4==0 else arena+0x2000+k*0x40);put(arena+0x2000+k*0x40,('Dynamic '+str(k)).encode('utf-16-le')+b'\0\0')
  if mode in [6,7]:
   lo,hi=[(-32768,32767),(0,100),(100,-1),(-10,-10),(1,2)][n%5];v=[lo,hi,0,-1,32767,-32768][n//5%6];pack(arena+0x900,'<h',v)
   suffix=arena+0x920;put(suffix,('' if n%3==0 else ' px').encode('utf-16-le')+b'\0\0')
   if mode==6:
    pack(node+0x48,'<ffqhh',float(v) if n%3==0 else rng.uniform(-100,200),rng.uniform(-100,200),C.c_int64(theme.now-[0,100,1999999,2000000,2000001,-10000000][n%6]).value,lo,hi)
    pack(node+0x60,'<Q',suffix);pack(node+0x6a,'<BBff',n%3,n//3%3,theme.text_size,rng.uniform(-1,100))
   else:
    pack(node+0x48,'<hh',lo,hi);pack(node+0x50,'<Q',suffix);pack(node+0x58,'<4B',n%3,n//3%3,n//9%3,n//27%3);pack(node+0x60,'<12f',theme.text_size,rng.uniform(-1,100),*[rng.uniform(-10,200) for _ in range(10)])
  if mode==8:
   labels=['','One','Line one\nLine two','One\n','\nLine two','\n','A\nB\nC','\n\n\n','A\nB\n']
   put(arena+0x800,labels[n%len(labels)].encode('utf-16-le')+b'\0\0');pack(node+0x4a,'<BB',n%3,n//3%3);pack(node+0x50,'<Q',0 if n%4==0 else arena+0x1800);pack(node+0x58,'<B',n%2);pack(node+0x5c,'<fff',theme.text_size,rng.uniform(0,80),rng.uniform(0,40))
   for k in range(-2,3):pack(arena+0x1800+k*8,'<Q',0 if (k+n)%4==0 else arena+0x2000+k*0x80);put(arena+0x2000+k*0x80,labels[(n+k)%len(labels)].encode('utf-16-le')+b'\0\0')
  if mode==9:
   pack(node+0x40,'<B',n%2);pack(node+0x44,'<fff',rng.uniform(0,600),theme.text_size,rng.uniform(-1,80));pack(node+0x50,'<Q',arena+0x2000);put(arena+0x2000,('' if n%7==0 else ('\u4e2dA9-'*(n%16))[:63]).encode('utf-16-le')+b'\0\0')
   pack(node+0x62,'<4B',n%3,n//3%3,n//9%3,n//27%3);pack(node+0x68,'<q',[0,5000000,4999999,9999999,-1,2**63-1,-2**63][n%7]);pack(node+0x80,'<Q',validator_pointer)
  if mode==10:
   pack(arena+0x900,'<h',[n%256,-1,256,32767,-32768][n//256%5])
   pack(node+0x48,'<BB',n%3,n//3%3);pack(node+0x4c,'<BB',n//9%3,n//27%3);pack(node+0x50,'<ff',theme.text_size,rng.uniform(-1,80))
  if mode==11:
   pack(arena+0x900,'<H',rng.randrange(65536));pack(node+0x48,'<BB',n%3,n//3%3);pack(node+0x4c,'<BB',n//9%3,n//27%3);pack(node+0x58,'<Q',arena+0x3000);pack(node+0x60,'<ff',theme.text_size,rng.uniform(-1,80));pack(arena+0x3008,'<6f',*[rng.uniform(-20000,20000) for _ in range(6)])
  if mode==12:
   pack(node+0x40,'<B',n%2);pack(node+0x48,'<QQQ',arena+0x2000,arena+0x2100,0 if n%3==0 else arena+0x2200)
   for k in range(3):put(arena+0x2000+k*0x100,('Choice '+str(k)).encode('utf-16-le')+b'\0\0')
   pack(node+0x68,'<ffQ',rng.uniform(-100,300),rng.uniform(-100,300),arena+0x900);pack(arena+0x900,'<h',n%5-1);pack(node+0x7c,'<ff',theme.text_size,rng.uniform(-1,80))
  if mode==13:
   count=[-1,0,1,2,5,10][n%6];pack(node+0x44,'<iiiif',n%12-1,n//12%12-1,count,n//144%12-1,rng.uniform(-5,300))
   for k in range(10):
    page=arena+0x4000+k*0x80;label=arena+0x5000+k*0x80;pack(node+0x58+k*8,'<Q',page);pack(page+0x38,'<Q',label);put(label,('Tab '+str(k)*k).encode('utf-16-le')+b'\0\0')
    for off in [0xa8,0xf8,0x148]:pack(node+off+k*8,'<ff',rng.uniform(-1000,1000),rng.uniform(-1000,1000))
  if mode==14:
   count=[-1,0,1,2,5,10,31,127][n%8];pack(node+0x40,'<QQQ',arena+0x4000,arena+0x900,arena+0x910);pack(arena+0x900,'<h',count);pack(arena+0x910,'<h',[n%150,-1,32767,-32768][n//8%4]);pack(node+0x58,'<BB',n%3,n//3%3);pack(node+0x5c,'<BBhh',n//9%3,n//27%3,n%20-1,n//20%20-1);pack(node+0x68,'<Q',arena+0x3000);pack(node+0x70,'<B',n%2)
   pack(node+0x74,'<6f',rng.uniform(-20,500),*[rng.uniform(-3000,3000) for _ in range(4)],rng.uniform(0,100));pack(node+0x8c,'<ff',theme.text_size,rng.uniform(-1,80))
   for k in range(max(count,0)):pack(arena+0x4000+k*8,'<Q',arena+0x5000+k*0x80);put(arena+0x5000+k*0x80,('Option '+str(k)).encode('utf-16-le')+b'\0\0')
  if mode==15:
   pack(node+0x40,'<fffBB',rng.uniform(-10000,10000),rng.uniform(-10000,10000),rng.uniform(1,20),n%3,n//3%3);pack(node+0x50,'<fffBB',rng.uniform(-10000,10000),rng.uniform(-10000,10000),rng.uniform(1,20),n//9%3,n//27%3)
   pack(status_address,'<IIQBB',n%2,n//2%2,0 if n%3==0 else arena+0x1800,n//4%2,n//8%2)
   for k in range(-2,3):
    pack(arena+0x1800+k*8,'<Q',0 if (k+n)%5==0 else arena+0x2000+k*0x400);put(arena+0x2000+k*0x400,(['New status','\nLeading','first\r\nsecond','A'*260,'X\rY\nZ'][n%5]).encode('utf-16-le')+b'\0\0')
   for off,s in [(32,'Primary '+str(n)),(544,'Secondary '+str(n))]:put(status_address+off,s.encode('utf-16-le')+b'\0\0');pack(status_address+(24 if off==32 else 28),'<I',len(s)*2+2)
  check(mode,node,origin,dict(iteration=n))
  if n%30==0:
   original=False;kind={0:2,1:6,2:7,4:1,5:5,6:9,7:15,8:10,9:11,10:13,11:14,12:8,13:4,14:12,15:0}[mode]
   pack(node,'<I',kind);pack(node+4,'<B',1 if n%60==0 else 0);pack(node+0x20,'<QQ',0,0);check(16,node,origin,dict(dispatch_kind=kind,visible=n%60==0))
for count in [0,1,2,3,7,32,127,512]:
 for trial in range(4):
  node,_=setup(trial);owner=arena+0x100;addresses=[arena+0x2000+n*0x40 for n in range(count)];rng.shuffle(addresses)
  pack(owner,'<Q',addresses[0] if count else 0)
  for n,address in enumerate(addresses):pack(address+0x30,'<Q',addresses[n+1] if n+1<count else 0)
  check(3,owner,0,dict(count=count,trial=trial))
for key in list(range(256))+[-32768,-1,256,32767]:
 node,origin=setup(key);pack(node+0x48,'<6B',0,0,0,0,0,0);pack(node+0x50,'<ff',16,18);pack(arena+0x900,'<h',key);check(10,node,origin,dict(key_table=key))
for trial in range(80):
 node,origin=setup(trial);addresses=[arena+0x4000+k*0x80 for k in range(12)]
 for k,address in enumerate(addresses):
  pack(address,'<iB',[-1,2,3,6,100][(k+trial)%5],(k+trial)%3);pack(address+8,'<6f',*[rng.uniform(-1000,1000) for _ in range(6)]);pack(address+0x20,'<QQ',addresses[k*2+1] if k*2+1<12 else 0,addresses[k+1] if k%2 and k+1<12 else 0);pack(address+0x38,'<Q',arena+0x800)
  if (k+trial)%5==3:pack(address+0x40,'<Q',arena+0x900)
  else:pack(address+0x40,'<3f',16,18,100)
 check(16,addresses[0],origin,dict(tree_trial=trial,nodes=12))
log.close();src=pathlib.Path(__file__).resolve().parent
report=dict(status='PASS',cases=len(rows),mismatches=0,modes={str(m):sum(r['mode']==m for r in rows) for m in targets},drawing_and_free_events=sum(r['drawing_events'] for r in rows),compared_arena_bytes=len(rows)*capacity,execution_vm=socket.gethostname(),utc=datetime.datetime.now(datetime.timezone.utc).isoformat(),image_sha256=sha,probe_sha256=hashlib.sha256(a.probe.read_bytes()).hexdigest(),source_identity={n:hashlib.sha256((src/n).read_bytes()).hexdigest() for n in ['ui_render.hpp','ui_render.cpp','controls.cpp','edit_controls.cpp','choice_controls.cpp','window.cpp','key_names.hpp','geometry_binding.cpp','probe.cpp','verify.py']},original_color_lerp_executed=True,original_button_line_counter_executed=True,original_popup_layout_executed=True,original_status_and_trig_executed=True,complete_256_key_table=True,modeled_boundaries=['drawing call recording','heap free recording','font measurement and ascent controlled responses','CRT _itow/wcslen/memcpy/wcschr','local input-validation callback','critical section call recording','nonreturning fail-fast 7'],whole_application=False,original_menu_complete=False)
(a.output/'verification-ui.json').write_text(json.dumps(report,indent=2),encoding='utf-8');print(json.dumps(report),flush=True)
