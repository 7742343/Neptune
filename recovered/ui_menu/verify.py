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
p.add_argument('--iterations',type=int,default=1)
p.add_argument('--modes',type=int,nargs='+',default=[5,1,2,3,4,0])
p.add_argument('--local-policy',action='store_true',help='Compare the original menu plus the explicitly declared local-marks UI delta')
a=p.parse_args();a.output.mkdir(exist_ok=False);(a.output/'failures').mkdir()
raw=a.image.read_bytes();sha=hashlib.sha256(raw).hexdigest()
assert sha=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
base,stack,trap=0x140000000,0x7f000000000,0x7d000000000
capacity=0x800000;storage=C.create_string_buffer(capacity+4096);arena=(C.addressof(storage)+4095)&~4095
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
for address,size in [(base,(len(raw)+4095)&~4095),(stack,0x100000),(trap,4096),(arena,capacity)]:u.mem_map(address,size)
u.mem_write(base,raw);u.mem_write(trap,b'\xc3'*4096)
targets={0:0x7f2b4,1:0x7f51c,2:0x7f644,3:0x7f888,4:0x7fbec,5:0x7fe0c,6:0x7fee4,7:0x800f4,8:0x80354,9:0x804f4,10:0x806d0,11:0x80b18,12:0x80e8c,13:0x812c0,14:0x812f0,15:0x813a0,16:0x7b70c,17:0x7f258,18:0x7f4b0,19:0x7f5e0,20:0x7f814,21:0x7fb4c,22:0x7fda8,23:0x7fe7c,24:0x802a8,25:0x80314,26:0x80490,27:0x80978,28:0x80dac,29:0x811e0,30:0x81564}
nt=struct.unpack_from('<I',raw,0x3c)[0];pd,sz=struct.unpack_from('<II',raw,nt+24+112+24)
ranges={s:e for s,e,_ in struct.iter_unpack('<III',raw[pd:pd+sz])}
leaves={0x7fe0c:0x7fee4,0x812c0:0x812ee,0x812f0:0x813a0}
allowed=[(base+r,base+ranges.get(r,leaves.get(r,0))) for r in list(targets.values())+[0x81da0,0x8322c,0x91520,0x8a570,0x989c0,0x84860,0x820ac]]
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
 for i in range(units or 12000):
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
def allocate(_,size):
 global cursor
 address=arena+cursor;cursor+=(size+15)&~15
 assert cursor<0x100000
 allocations.append((address,size));events.append(['allocate',address-arena,size]);return address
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


metadata=json.loads((pathlib.Path(__file__).parent/'recovery_map.json').read_text(encoding='utf-8'))
ACTION=C.CFUNCTYPE(None);RESOLVE=C.CFUNCTYPE(C.c_void_p,C.c_void_p,C.c_uint32,C.c_size_t)
action_rvas=[int(r,16) for r in metadata['actions']];validator_rvas=[int(r,16) for r in metadata['validators']]
callback_ids={};callbacks=[]
def action(r):events.append(['business_boundary',r])
def make_action(r):
 @ACTION
 def f():action(r)
 callbacks.append(f);callback_ids[C.cast(f,C.c_void_p).value]=base+r;return f
def make_validator(r):
 @VALIDATE
 def f(p):events.append(['validator_boundary',r,string(p).hex()]);return 1
 callbacks.append(f);callback_ids[C.cast(f,C.c_void_p).value]=base+r;return f
class Actions(C.Structure):_fields_=[(name,ACTION) for name in metadata['actions'].values()]
class Validators(C.Structure):_fields_=[(name,VALIDATE) for name in metadata['validators'].values()]
class Point(C.Structure):_fields_=[('x',C.c_float),('y',C.c_float)]
class Bindings(C.Structure):_fields_=[('user',C.c_void_p),('resolve',RESOLVE)]
@RESOLVE
def resolve(_,rva,size):
 assert 0x280000<=rva<0x5f0000 and rva+size<0x5f0000
 binding_calls.add(rva);return arena+0x100000+(rva-0x280000)
class Menu(C.Structure):_fields_=[('root',C.c_void_p),('tail',C.c_void_p),('theme',Theme),('center',Point),('drawing',Drawing),('memory',Memory),('bindings',Bindings),('actions',Actions),('validators',Validators)]
menu=Menu();menu.drawing=drawing;menu.memory=memory;menu.bindings=Bindings(None,resolve)
menu.actions=Actions(*(make_action(r) for r in action_rvas));menu.validators=Validators(*(make_validator(r) for r in validator_rvas))
lib=C.CDLL(str(a.probe));probe=lib.menu_probe;probe.restype=None;probe.argtypes=[C.c_uint,C.POINTER(Menu),C.c_void_p,Point,Point,C.c_void_p,C.c_char]
lib.menu_size.restype=C.c_size_t;assert lib.menu_size()==C.sizeof(Menu),(lib.menu_size(),C.sizeof(Menu))
menu_targets={0:0x8322c,1:0x91520,2:0x8a570,3:0x989c0,4:0x84860,5:0x820ac}

def reg(n):return u.reg_read(getattr(X,'UC_X86_REG_'+n.upper()))
def setreg(n,v):u.reg_write(getattr(X,'UC_X86_REG_'+n.upper()),v)
def ret():sp=reg('rsp');dest=value('<Q',sp);setreg('rsp',sp+8);setreg('rip',dest)
def floating(n):return struct.unpack('<f',struct.pack('<I',reg('xmm'+str(n))&0xffffffff))[0]
def code(emu,pc,size,_):
 global returned,last_pc,failed
 last_pc=pc
 if pc==trap:returned=True;emu.emu_stop();return
 if pc==base+0xb46f0:setreg('rax',allocate(None,reg('rcx')));ret();return
 if pc-base in action_rvas:action(pc-base);ret();return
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

ptr_specs={0:{0x38:'text'},1:{0x38:'text',0x40:'pointer'},2:{0x38:'text'},3:{0x38:'text'},
 4:{},5:{0x38:'text',0x40:'pointer',0x48:'pointer'},6:{0x38:'text',0x40:'pointer'},7:{0x38:'text',0x40:'pointer'},
 8:{0x38:'text',0x48:'text',0x50:'text',0x58:'text',0x70:'pointer'},9:{0x38:'text',0x40:'pointer',0x60:'text'},
 10:{0x38:'text',0x40:'callback',0x50:'pointer'},11:{0x38:'text',0x50:'pointer',0x80:'callback'},
 12:{0x38:'text',0x40:'options',0x48:'count',0x50:'pointer',0x68:'pointer'},
 13:{0x38:'text',0x40:'pointer'},14:{0x38:'text',0x40:'pointer',0x58:'pointer'},15:{0x38:'text',0x40:'pointer',0x50:'text'}}
def normalize(nodes,is_original):
 global original
 original=is_original;result=[]
 for address,size in nodes:
  b=bytearray(read(address,size));kind=struct.unpack_from('<i',b)[0];fields={}
  for offset,t in ptr_specs[kind].items():
   ptr=struct.unpack_from('<Q',b,offset)[0]
   if not ptr:continue
   if t=='text':key=('text',string(ptr))
   elif t=='callback':key=('callback',ptr if is_original else callback_ids.get(ptr,ptr))
   elif t=='options':
    count_ptr=struct.unpack_from('<Q',b,0x48)[0];n=value('<h',count_ptr)
    # Dynamic option arrays are state bindings. Immutable arrays are compared
    # by the exact number of UTF-16 entries exposed to their original consumer.
    if (is_original and base+0x280000<=ptr<base+0x5f0000) or (not is_original and arena+0x100000<=ptr<arena+0x470000):
     key=('state',ptr-base if is_original else ptr-arena-0x100000+0x280000)
    else:key=('options',tuple(string(value('<Q',ptr+i*8)) for i in range(n)))
   elif t=='count' and ((is_original and ptr-base in [int(r,16) for r in metadata['counts']]) or (not is_original and not arena<=ptr<arena+capacity)):
    key=('constant_count',value('<h',ptr))
   else:
    if is_original and base+0x280000<=ptr<base+0x5f0000:key=('state',ptr-base)
    elif not is_original and arena+0x100000<=ptr<arena+0x470000:key=('state',ptr-arena-0x100000+0x280000)
    else:key=('pointer',ptr)
   token=pointer_keys.setdefault(key,len(pointer_keys)+1)
   struct.pack_into('<Q',b,offset,token);fields[hex(offset)]=str(key) if t=='text' else key
  result.append(dict(address=address-arena,kind=kind,size=size,data=b.hex(),fields=fields))
 return result

def setup(n):
 global original,events,errors,cursor,allocations,measure_scale,height_bias,binding_calls
 original=False;C.memset(arena,0x5a,capacity);cursor=0x4000;allocations=[];events=[];errors=[];binding_calls=set()
 C.memset(arena+0x100000,0,0x370000)
 for r,types in metadata['bindings'].items():
  r=int(r,16);address=arena+0x100000+r-0x280000
  if types==['float']:pack(address,'<f',[8.,16.,24.,32.][n%4])
  elif types==['std::uint8_t']:pack(address,'<B',n%2)
  elif types in [['std::int16_t'],['std::uint16_t']]:pack(address,'<h',n%7+1)
  elif types==['char16_t']:put(address,('Local'+str(n)).encode('utf-16-le')+b'\0\0')
  else:
   assert types==['const char16_t*'],(hex(r),types)
   for i in range(13):pack(address+8*i,'<Q',arena+0x3000)
 put(arena+0x3000,'Dynamic'.encode('utf-16-le')+b'\0\0')
 theme.colors[:]=[0xff000000+i for i in range(6)];theme.line_height=[13.,18.75,10.][n%3];theme.text_size=[12.,16.,8.][n%3];theme.row_height=[16.,25.5,12.][n%3]
 theme.now=123456789+n;theme.clock_divisor=10000;theme.preset_index=n%13;menu.theme=theme;menu.center=Point(960.25,540.75)
 menu.root=arena+0x2000;menu.tail=arena+0x2200;pack(menu.root,'<I',0);pack(menu.tail,'<I',2);pack(menu.tail+0x30,'<Q',0)
 measure_scale=[.0001,.0003,.002][n%3];height_bias=[.25,.5,.75][n%3]
 page=arena+0x2400;pack(page,'<I',2);return page

def local_marks_policy(nodes):
 # Oracle-only policy projection after the complete original constructor ran.
 # No code bytes, algorithm, other widget or allocation is changed.
 def bound(kind,rva):
  found=[addr for addr,size in nodes if value('<i',addr)==kind and value('<Q',addr+0x40)==base+rva]
  assert len(found)==1,(kind,hex(rva),found)
  return found[0]
 threshold=bound(9,0x2a6220);black=bound(14,0x2a6222)
 white=bound(14,0x2a6224);shared=bound(14,0x2a6226)
 panels=[addr for addr,size in nodes if value('<i',addr)==2 and value('<Q',addr+0x20)==threshold]
 assert len(panels)==1
 panel=panels[0];help_node=value('<Q',panel+0x28)
 threshold_help=value('<Q',threshold+0x28)
 assert value('<i',help_node)==value('<i',threshold_help)==1
 assert value('<Q',threshold_help+0x28)==black
 assert value('<Q',black+0x28)==white and value('<Q',white+0x28)==shared
 old=string(value('<Q',help_node+0x38)).decode('utf-16-le')
 assert ('服务器' in old if theme.preset_index==0 else 'remote server' in old)
 text=('在全局段位列表中点击黑名单、白名单或清除。\n名单按玩家标识保存在本机，重启后自动恢复。\n玩家改名不影响已有标记。\n本地版不连接账号服务器，不提供服务器共享名单。' if theme.preset_index==0 else
       'Click blacklist, whitelist or clear in the AllRank list.\nMarks are saved on this PC by player identifier and restored on restart.\nChanging a player name does not remove the mark.\nThis local version does not use account servers or shared server lists.')
 u.mem_write(trap+0x800,text.encode('utf-16-le')+b'\0\0')
 u.mem_write(panel+0x20,struct.pack('<Q',black));u.mem_write(white+0x28,bytes(8))
 u.mem_write(help_node+0x38,struct.pack('<Q',trap+0x800))
 return {'hidden_server_widgets':3,'retained_personal_controls':2,'pointer_deltas':3}

for n in range(a.iterations):
 for mode in a.modes:
  page=setup(n);snapshot=C.string_at(arena,capacity);initial_root,initial_tail=menu.root,menu.tail
  ident=f'menu{len(rows):04}';position=Point(.75,1.25);size=Point(12.25,8.75);next_node=arena+0x2800
  probe(mode,C.byref(menu),page,position,size,next_node,bytes([n%2]))
  native_events=list(events);native_nodes=list(allocations);native_cursor=cursor;native_root,native_tail=menu.root,menu.tail
  pointer_keys={};native=normalize(native_nodes,False);native_page=read(page,0x50);native_sentinel=read(initial_tail,0x38)
  native_errors=list(errors);native_binding_calls=sorted(binding_calls)
  original=True;cursor=0x4000;allocations=[];events=[];errors=[];returned=False;failed=0;unknown.clear();u.mem_write(arena,snapshot)
  u.mem_write(base+0x280000,snapshot[0x100000:0x470000])
  for rva,v in [(0x2e8e94,struct.pack('<f',theme.line_height)),(0x2e8e84,struct.pack('<f',theme.text_size)),(0x2e7f60,struct.pack('<q',theme.now)),(0x28f020,struct.pack('<q',theme.clock_divisor)),(0x2e8e98,struct.pack('<f',theme.row_height)),(0x28eff4,struct.pack('<i',theme.preset_index)),(0x5eab40,struct.pack('<Q',trap+16)),(0x5e8ef0,struct.pack('<Q',initial_tail)),(0x5e8ef8,struct.pack('<Q',initial_root)),(0x2e8e70,bytes(menu.center))]:u.mem_write(base+rva,v)
  sp=stack+0x80008;u.mem_write(sp,struct.pack('<Q',trap)+bytes(256))
  for r in ['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:setreg(r,0)
  for i in range(16):setreg('xmm'+str(i),0)
  setreg('rsp',sp);setreg('mxcsr',0x1f80);setreg('eflags',2);setreg('rcx',page)
  if mode==5:
   setreg('rcx',struct.unpack('<Q',bytes(position))[0]);setreg('rdx',struct.unpack('<Q',bytes(size))[0]);setreg('r8',page);setreg('r9',next_node);u.mem_write(sp+0x28,bytes([n%2]))
  error=None
  try:u.emu_start(base+menu_targets[mode],0,count=3000000)
  except Exception as ex:error=repr(ex)
  actual_nodes=list(allocations)
  policy=local_marks_policy(actual_nodes) if a.local_policy and mode in [0,1] and returned and not unknown and not error else None
  actual=normalize(actual_nodes,True) if returned and not unknown and not error else []
  actual_root=value('<Q',base+0x5e8ef8);actual_tail=value('<Q',base+0x5e8ef0)
  # Page 5 additionally initializes the caller's Panel, whose title is static.
  if mode==5:
   page_new=normalize([(page,0x50)],False);page_old=normalize([(page,0x50)],True);page_ok=page_new==page_old
  else:page_ok=read(page,0x50)==native_page
  ok=returned and not unknown and not error and not failed and not native_errors and not errors and actual==native and native_events==events and native_nodes==actual_nodes and native_cursor==cursor and (actual_root,actual_tail)==(native_root,native_tail) and page_ok and read(initial_tail,0x38)==native_sentinel
  row=dict(id=ident,mode=mode,language=theme.preset_index,variant=n%2,nodes=len(actual_nodes),events=len(events),node_bytes=sum(size for _,size in actual_nodes),match=ok,local_policy=policy);rows.append(row);log.write(json.dumps(row)+'\n');log.flush()
  if not ok:
   bad=dict(row,error=error,unknown=unknown,last_pc=hex(last_pc),returned=returned,failed=failed,native_errors=native_errors,errors=errors,page_ok=page_ok,native_root=native_root,actual_root=actual_root,native_tail=native_tail,actual_tail=actual_tail,native_nodes=native,actual_nodes=actual,native_events=native_events,actual_events=events,binding_calls=native_binding_calls)
   (a.output/'failures'/(ident+'.json')).write_text(json.dumps(bad,ensure_ascii=False,indent=2),encoding='utf-8');raise AssertionError({k:bad[k] for k in ['id','mode','error','unknown','last_pc','page_ok']})
  print(json.dumps(row),flush=True)
log.close();src=pathlib.Path(__file__).parent
report=dict(status='PASS',cases=len(rows),mismatches=0,nodes=sum(r['nodes'] for r in rows),events=sum(r['events'] for r in rows),node_bytes=sum(r['node_bytes'] for r in rows),languages=sorted({r['language'] for r in rows}),execution_vm=socket.gethostname(),utc=datetime.datetime.now(datetime.timezone.utc).isoformat(),image_sha256=sha,probe_sha256=hashlib.sha256(a.probe.read_bytes()).hexdigest(),source_identity={p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in src.iterdir() if p.is_file()},original_menu_builders_executed=True,original_constructor_bodies_executed=True,boundary_models=['font measurement/ascent','allocation','five default/config initialization consumers; separately recovered','CRT'],callback_bindings_preserved=True,whole_application=False,business_callbacks_end_to_end=False)
report['local_policy']=a.local_policy
report['local_policy_cases']=sum(r['local_policy'] is not None for r in rows)
(a.output/'verification-menu.json').write_text(json.dumps(report,indent=2),encoding='utf-8');print(json.dumps(report),flush=True)
