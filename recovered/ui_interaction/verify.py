"""EB2-only instruction differential for original input consumers and state machines.

Original hit tests, key filtering, character scan, capture reset, dispatch and
handlers execute, not helper models. Only Win32 input/window/clipboard APIs and
the application-specific button callback are controlled boundaries.
"""
import argparse,ctypes as C,datetime,hashlib,json,pathlib,random,socket,struct,sys
if socket.gethostname().upper()!='PC-20260922EB2':raise SystemExit('Verified EB2 only')
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for n in ['image','probe','output']:p.add_argument('--'+n,type=pathlib.Path,required=True)
p.add_argument('--group',choices=['all','keys','controls','edit','tree'],default='all')
a=p.parse_args();a.output.mkdir(exist_ok=False);(a.output/'failures').mkdir()
raw=a.image.read_bytes();image_sha=hashlib.sha256(raw).hexdigest();assert image_sha=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
base,stack,trap=0x140000000,0x7f000000000,0x7d000000000
capacity=0x20000;storage=C.create_string_buffer(capacity+4096);arena=(C.addressof(storage)+4095)&~4095
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
for address,size in [(base,(len(raw)+4095)&~4095),(stack,0x100000),(trap,4096),(arena,capacity)]:u.mem_map(address,size)
u.mem_write(base,raw);u.mem_write(trap,b'\xc3'*4096)
targets=[0xe9e80,0xeb098,0xeafec,0xeaf78,0xea8a4,0x81a84,0x81c28,0x81814,0x815d0,0x81a0c,0x81ca0,0x81e70,0x9d270,0x9e520,0x9d1b8,0x9df8c,0x9e040,0x9e1f4,0x9e420,0x9d694,0x9d558,0x9d344,0x9d990,0x9d728,0x9daf4,0x9ce18]
nt=struct.unpack_from('<I',raw,0x3c)[0];pd,sz=struct.unpack_from('<II',raw,nt+24+112+24);ranges={s:e for s,e,_ in struct.iter_unpack('<III',raw[pd:pd+sz])}
leaves={0xe9e80:0xe9f0c,0x81a0c:0x81a84,0x81ca0:0x81d21,0xb1a60:0xb1aad}
allowed=[(base+s,base+ranges.get(s,leaves.get(s,0))) for s in targets+[0xb1a60]]
assert all(lo<hi for lo,hi in allowed)
runtime_addr=arena+0x11000;keys_addr=arena+0x10000
runtime_map=[(0x2e87d0,0,1),(0x2e87d1,1,1),(0x2e8200,2,1),(0x2e87d8,8,8),(0x2e87e0,16,8),(0x2e81f0,24,1),(0x2e8204,25,1),(0x2e8206,26,1),(0x2e8df8,28,2),(0x2e8dfa,30,2),(0x2e87c0,32,16)]
key_map=[(0x5eafd0,0),(0x5eb010,64),(0x5eb050,128),(0x5eb0d0,192)]
rng=random.Random(0x4e45504b);events=[];original=False;returned=False;last_pc=0;unknown=[];rows=[];async_values=[0]*256;async_toggle=False
def read(address,n):return bytes(u.mem_read(address,n)) if original else C.string_at(address,n)
def put(address,data):
 if original:u.mem_write(address,data)
 else:C.memmove(address,data,len(data))
def pack(address,fmt,*v):put(address,struct.pack(fmt,*v))
def value(fmt,address):return struct.unpack(fmt,read(address,struct.calcsize(fmt)))[0]
def point(x,y):return struct.unpack('<Q',struct.pack('<ff',x,y))[0]
def signed16(n):return C.c_int16(n).value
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
button_ptr=C.cast(activate,C.c_void_p).value;u.mem_map(button_ptr&~4095,4096);u.mem_write(button_ptr,b'\xc3')
class Theme(C.Structure):_fields_=[('colors',C.c_uint32*6),('line_height',C.c_float),('text_size',C.c_float),('now',C.c_int64),('clock_divisor',C.c_int64),('row_height',C.c_float),('preset_index',C.c_int32),('viewport',C.c_int32*4)]
class Keys(C.Structure):_fields_=[('data',C.c_uint8*256),('user',C.c_void_p),('async_state',ASYNC)]
class Platform(C.Structure):_fields_=[('user',C.c_void_p),('minimize',MINIMIZE),('move',MOVE),('paste',PASTE)]
theme=Theme();keys=Keys.from_address(keys_addr);platform=Platform(None,minimize,move,paste)
lib=C.CDLL(str(a.probe));probe=lib.interaction_probe;probe.restype=C.c_int32;probe.argtypes=[C.c_uint,C.c_void_p,C.c_uint64,C.c_uint,C.c_void_p,C.c_void_p,C.POINTER(Theme),C.POINTER(Platform)]
def reg(n):return u.reg_read(getattr(X,'UC_X86_REG_'+n.upper()))
def setreg(n,v):u.reg_write(getattr(X,'UC_X86_REG_'+n.upper()),v)
def ret():sp=reg('rsp');dest=value('<Q',sp);setreg('rsp',sp+8);setreg('rip',dest)
def code(emu,pc,size,_):
 global returned,last_pc
 last_pc=pc
 if pc==trap:returned=True;emu.emu_stop();return
 if pc==trap+16:setreg('rax',async_state(None,C.c_int32(reg('rcx')).value)&0xffff);ret();return
 if pc==trap+32:
  assert [reg(r) for r in ['rcx','rdx','r8','r9']]==[0x55667788,0x112,0xf020,0]
  minimize(None);setreg('rax',0);ret();return
 if pc==trap+48:
  assert reg('rcx')==0x55667788 and reg('rdx')==0
  assert [value('<I',reg('rsp')+off) for off in [0x28,0x30,0x38]]==[0,0,5]
  move(None,C.c_int32(reg('r8')).value,C.c_int32(reg('r9')).value);setreg('rax',1);ret();return
 if pc==button_ptr:activate();ret();return
 if pc==base+0xfee90:
  ptr=reg('rcx');n=0
  while value('<H',ptr+n*2):n+=1
  setreg('rax',n);ret();return
 if pc==base+0xb2e00:paste(None,reg('rcx'),reg('rdx'));ret();return
 if not any(lo<=pc<hi for lo,hi in allowed):unknown.append(hex(pc));emu.emu_stop()
u.hook_add(U.UC_HOOK_CODE,code)
log=(a.output/'cases.jsonl').open('w',encoding='utf-8')
def check(mode,node,bits,source,metadata):
 global original,events,returned
 ident=f'input{len(rows):06}';original=False;data=C.string_at(arena,capacity);events=[]
 result=probe(mode,node,bits,source,keys_addr,runtime_addr,C.byref(theme),C.byref(platform));native=C.string_at(arena,capacity);native_events=list(events)
 original=True;events=[];returned=False;unknown.clear();u.mem_write(arena,data)
 for rva,off,size in runtime_map:u.mem_write(base+rva,data[0x11000+off:0x11000+off+size])
 for rva,off in key_map:u.mem_write(base+rva,data[0x10000+off:0x10000+off+64])
 for rva,b in [(0x2e8e94,struct.pack('<f',theme.line_height)),(0x2e8e98,struct.pack('<f',theme.row_height)),(0x2e7f60,struct.pack('<q',theme.now)),(0x2e7fa0,struct.pack('<Q',0x55667788)),(0x10b620,struct.pack('<Q',trap+16)),(0x10b688,struct.pack('<Q',trap+32)),(0x10b6e8,struct.pack('<Q',trap+48))]:u.mem_write(base+rva,b)
 sp=stack+0x80008;u.mem_write(sp,struct.pack('<Q',trap)+rng.randbytes(256))
 for r in ['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:setreg(r,0)
 for n in range(16):setreg('xmm'+str(n),0)
 setreg('rsp',sp);setreg('rcx',node);setreg('rdx',bits);setreg('r8',source);setreg('mxcsr',0x1f80);setreg('eflags',2)
 if mode<=2:setreg('rcx',bits)
 if mode in [3,4]:setreg('rcx',base+([0xeb098,0xe9e80,0xeafec][source]))
 error=None
 try:u.emu_start(base+targets[mode],0,count=500000)
 except Exception as ex:error=repr(ex)
 for rva,off,size in runtime_map:u.mem_write(runtime_addr+off,read(base+rva,size))
 for rva,off in key_map:u.mem_write(keys_addr+off,read(base+rva,64))
 actual=bytes(u.mem_read(arena,capacity));original_result=None
 if mode in [0,1,2,9,10]:original_result=reg('rax')&255
 elif mode in [3,4,5,7]:original_result=signed16(reg('rax'))
 elif mode in [6,8]:original_result=C.c_int32(reg('rax')).value
 ok=returned and not unknown and not error and actual==native and events==native_events and (original_result is None or result==original_result)
 row=dict(id=ident,mode=mode,match=ok,events=len(events),metadata=metadata);rows.append(row);log.write(json.dumps(row)+'\n');log.flush()
 if not ok:
  bad=dict(row,error=error,unknown=list(unknown),last_pc=hex(last_pc),returned=returned,native_result=result,original_result=original_result,native_events=native_events,original_events=list(events),different_offsets=[i for i,(x,y) in enumerate(zip(actual,native)) if x!=y])
  (a.output/'failures'/(ident+'.json')).write_text(json.dumps(bad,indent=2),encoding='utf-8')
  for suffix,b in [('input',data),('native',native),('original',actual)]:(a.output/'failures'/(ident+'-'+suffix+'.bin')).write_bytes(b)
  raise AssertionError(bad)
 original=False
 if len(rows)%500==0:print(json.dumps(dict(done=len(rows),mismatches=0,mode=mode)),flush=True)
def setup(index):
 global original,async_values,async_toggle
 original=False;put(arena,rng.randbytes(capacity));keys.user=None;keys.async_state=async_state
 C.memset(runtime_addr,0,48)
 pack(runtime_addr+24,'<BBB',index%2,1,0);pack(runtime_addr+32,'<4i',-10,20,900,700)
 theme.line_height=[1,12.25,18,60][index%4];theme.row_height=[2.5,20,27.125,80][index%4];theme.now=[0,10000000,10000001,-1,-10000001,2**63-1,-2**63][index%7]
 async_values=[0]*256;async_values[1]=[0,0x8000,0x8001,1][index%4];async_toggle=index%13==0
 for key in rng.sample(range(2,255),index%5):async_values[key]=rng.choice([0x8000,0x8001,1,0x7fff])
 # Coherent samples for key 1 exercise both sources on the same click sequence.
 for i in range(4):pack(keys_addr+i*64,'<B',4 if index%3 else 0)
 return arena+0x100
def node_setup(mode,index,node):
 kind={5:8,6:4,7:12,8:14,9:13,10:0,12:6,13:7,14:10,15:8,16:9,17:15,18:4,19:1,20:12,21:14,22:13,23:11,24:0}.get(mode,2)
 pack(node,'<iB',kind,1);pack(node+8,'<6f',0,0,10.25,20.5,200.5,40.25);pack(node+0x20,'<QQQ',0,0,0)
 pack(node+0x40,'<Q',arena+0x900);pack(arena+0x900,'<h',index%4)
 state_values=[0,1,2,255];flags=[state_values[(index//(4**i))%4] for i in range(4)]
 if kind==6:pack(node+0x48,'<4B',*flags)
 if kind==7:pack(node+0x48,'<4B',*flags)
 if kind==10:pack(node+0x40,'<Q',button_ptr);pack(node+0x48,'<4B',*flags)
 if kind==8:
  pack(node+0x40,'<B',index%2);pack(node+0x58,'<Q',0 if index%3==0 else arena+0x920);pack(node+0x64,'<3f',20.5,40.25,31.125);pack(node+0x70,'<Q',arena+0x900);pack(node+0x78,'<4B',*flags)
 if kind==9:
  lo,hi=[(-32768,32767),(0,100),(100,-1),(-10,-10),(1,2)][index%5];pack(node+0x58,'<hhh',lo,hi,[1,2,5,0,-3,32767,-32768][index%7]);pack(node+0x68,'<4B',*flags)
 if kind==15:
  pack(node+0x48,'<hhh',-100,100,[1,2,50,-1,32767,-32768][index%6]);pack(node+0x58,'<8B',*(flags*2));pack(node+0x68,'<8f',0,60,40 if index%3==0 else 160,200,0,0,33,40)
 if kind==4:
  pack(node+0x40,'<4B',*flags);pack(node+0x4c,'<ii',3,index%3)
  for i in range(3):
   page=arena+0x3000+i*0x100;pack(node+0x58+i*8,'<Q',page);pack(page,'<iB',2,i==index%3);pack(page+0x20,'<QQQ',arena+0x4000+i*0x100,0,0)
   child=arena+0x4000+i*0x100;pack(child,'<iB',12 if i%2==0 else 14,1);pack(child+0x20,'<QQQ',0,0,0)
   pack(node+0xa8+i*8,'<ff',float(i*60),0);pack(node+0x148+i*8,'<ff',float(i*60+60),25)
  pack(runtime_addr,'<BB',1,1);pack(runtime_addr+8,'<QQ',arena+0x4000+(index%3)*0x100,arena+0x4000+((index+1)%3)*0x100)
 if kind==1:pack(node+0x48,'<BB',*flags[:2])
 if kind==12:
  pack(node+0x48,'<QQ',arena+0x920,arena+0x900);pack(arena+0x920,'<h',[0,1,7,19,50][index%5]);pack(node+0x58,'<6B',*(flags+[index%2,index//2%2]));pack(node+0x68,'<Q',arena+0x3000);pack(node+0x74,'<5f',60,10.25,20.5,210.75,45.5)
  pack(arena+0x3000+0xca,'<hhh',4,3,3);pack(arena+0x3000+0xf2,'<hhh',3,4,2)
 if kind in [13,14]:
  pack(node+0x48,'<6B',*(flags+[index%2,index//2%2]))
  if kind==14:pack(node+0x68,'<BB',index%2,index//2%2)
 if kind==11:
  pack(node+0x50,'<QQ',arena+0xa00,32);put(arena+0xa00,('Input42' if index%3 else '').encode('utf-16-le')+b'\0\0');pack(node+0x60,'<6Bh',*(flags+[index%2,index//2%2]),[0,8,65][index%3])
  pack(node+0x68,'<qqq',0,C.c_int64(theme.now-[0,1,2000000,2000001,-1,2**63-1][index%6]).value,C.c_int64(theme.now-[0,2000001][index%2]).value)
  for key in [0x10,0x56,0x11,2,8,0x31]:async_values[key]=0x8000 if (index+key)%7==0 else 0
 if kind==0:
  pack(node+0x40,'<ff',190.25,30.5);pack(node+0x48,'<f4B',10,*flags);pack(node+0x50,'<ff',160.25,30.5);pack(node+0x58,'<f4B',10,*flags);pack(node+0x60,'<6B',*(flags+[index%2,index//2%2]));pack(node+0x68,'<4f',12.5,22.5,11.75,21.75)
 return kind
if a.group in ['all','keys']:
 for mode in range(3):
  for n,key in enumerate(list(range(-3,260))+[-2147483648,2147483647]*8):
   node=setup(n);check(mode,node,key&0xffffffffffffffff,0,dict(key=key))
 for mode in [3,4]:
  for source in ([0,1] if mode==3 else [0,1,2]):
   for n in range(550):
    node=setup(n);async_values=[0]*256;C.memset(keys_addr,0,256)
    selected=[n%256] if n<512 else rng.sample(range(1,255),n%8)
    if n>=256:selected.append(16)
    for key in selected:
     async_values[key]=0x8000
     for i in range(4):pack(keys_addr+i*64+(key>>2),'<B',value('<B',keys_addr+i*64+(key>>2))|(1<<((key&3)*2)))
    check(mode,node,0,source,dict(keys=selected,source=source))
if a.group in ['all','keys']:
 for key in range(1,255):
  for bits in range(16):
   node=setup(key+bits);mask=1<<((key&3)*2);offset=key>>2
   for i in range(4):
    old=value('<B',keys_addr+i*64+offset);pack(keys_addr+i*64+offset,'<B',(old&~mask)|(mask if bits&(1<<i) else 0))
   check(0,node,key,0,dict(key=key,three_samples_and_previous=bits))
groups={'controls':list(range(5,11))+list(range(12,20)),'edit':list(range(20,25))}
for group,modes in groups.items():
 if a.group not in ['all',group]:continue
 for mode in modes:
  for n in range(700):
   node=setup(n);kind=node_setup(mode,n,node);source=n%2
   choices=[(10.25,20.5),(210.75,60.75),(15,25),(200,30),(170,35),(100,50),(100,70),(20,100),(-1,-1),(0,0),(210.751,20),(10.249,20),(rng.uniform(-100,800),rng.uniform(-200,1000))]
   x,y=choices[n%len(choices)]
   if kind==8:
    choices2=[(12,20.5+theme.row_height),(70,20.5+theme.row_height*2),(200,20.5+theme.row_height),(100,20.5+theme.row_height)];x,y=choices2[n%4] if n%3 else (x,y)
   if kind==9 and n%3:x,y=(10.25+(n%101)*2,20.5+theme.line_height*1.5)
   if kind==14 and n%3:x,y=(180+(n%11)*theme.line_height*2.2,20.5+(n%13)*theme.line_height)
   check(mode,node,point(x,y),source,dict(index=n,point=[x,y],source=source,kind=kind))
if a.group in ['all','tree']:
 for mode in [11,25]:
  for n in range(500):
   node=setup(n);nodes=[arena+0x5000+i*0x200 for i in range(9)];node=nodes[0]
   # Exact nested tree and next siblings, including hidden and unknown kinds.
   choices=[12,13,16,17,19,20,21,22,24]
   for i,address in enumerate(nodes):
    node_setup(choices[(n+i)%len(choices)],n+i,address)
    pack(address+4,'<B',0 if (n+i)%7==0 else 1)
    pack(address+0x20,'<QQQ',0,0,0)
   for parent,child in [(0,1),(2,4),(5,7)]:pack(nodes[parent]+0x20,'<Q',nodes[child])
   for left,right in [(0,8),(1,2),(2,3),(4,5),(5,6)]:pack(nodes[left]+0x28,'<Q',nodes[right])
   if n%5==0:pack(nodes[3],'<i',[-1,3,16,99][n%4])
   pack(runtime_addr,'<BBB',n%2,n//2%2,n//4%2);pack(runtime_addr+8,'<QQ',nodes[n%9],nodes[(n+1)%9])
   check(mode,node if n%31 else 0,point(15+(n%4)*55,25+(n%5)*15),n%2,dict(index=n,nodes=9))
if a.group in ['all','controls','edit']:
 for mode in list(range(12,25)):
  if a.group=='controls' and mode>=20:continue
  if a.group=='edit' and mode<20:continue
  for source in [0,1]:
   for sequence in range(6):
    node=setup(sequence);kind=node_setup(mode,sequence,node)
    # Continue from the previous native state; compare original state after each frame.
    for frame,(x,y,held) in enumerate([(-30,-30,0),(30,30,1),(30,30,1),(30,30,0),(30,30,1),(32,30,1),(80,30,1),(180,30,1),(180,30,0),(180,30,1),(180,30,0),(-30,-30,0)]):
     async_toggle=False;async_values=[0]*256;async_values[1]=0x8000 if held else 0
     for i in range(3):pack(keys_addr+i*64,'<B',(value('<B',keys_addr+i*64)&~4)|(4 if held else 0))
     if kind==8:y=20.5+theme.row_height*1.5
     if kind==9:y=20.5+theme.line_height*1.5
     if kind==13:x=200
     if kind==14:x=200
     theme.now=C.c_int64(theme.now+1000000).value
     check(mode,node,point(x,y),source,dict(sequence=sequence,frame=frame,source=source))
log.close()
report=dict(status='PASS',group=a.group,cases=len(rows),mismatches=0,modes={str(i):sum(r['mode']==i for r in rows) for i in sorted({r['mode'] for r in rows})},api_and_callback_events=sum(r['events'] for r in rows),compared_arena_bytes=len(rows)*capacity,execution_vm=socket.gethostname(),utc=datetime.datetime.now(datetime.timezone.utc).isoformat(),image_sha256=image_sha,probe_sha256=hashlib.sha256(a.probe.read_bytes()).hexdigest(),source_identity={p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in pathlib.Path(__file__).parent.iterdir() if p.is_file()},ui_header_sha256=hashlib.sha256((pathlib.Path(__file__).parent.parent/'ui_render/ui_render.hpp').read_bytes()).hexdigest(),original_helpers_executed=True,boundary_models=['GetAsyncKeyState controlled result and exact call order','button callback with recorded side effect','SendMessageA/SetWindowPos recording','clipboard boundary controlled UTF-16 payload','wcslen'],whole_application=False,original_menu_complete=False)
(a.output/'verification-interaction.json').write_text(json.dumps(report,indent=2),encoding='utf-8',newline='\n');print(json.dumps(report,indent=2),flush=True)
