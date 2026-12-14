"""Verified EB2 only: native startup selection/options vs recovered source."""
import argparse,ctypes as C,hashlib,json,pathlib,random,socket,struct,sys
if socket.gethostname().upper()!='PC-20260922EB2':raise SystemExit('Verified EB2 only')
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for n in ('image','probe','output'):p.add_argument('--'+n,type=pathlib.Path,required=True)
a=p.parse_args();a.output.mkdir(exist_ok=False)
raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
B,S,H=0x140000000,0x7f000000000,0x7e000000000
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
for ad,n in ((B,(len(raw)+4095)&~4095),(S,0x100000),(H,0x10000)):u.mem_map(ad,n)
u.mem_write(B,raw)
lib=C.CDLL(str(a.probe))
class Record(C.Structure):_fields_=[('name',C.c_char*40),('size',C.c_uint32),('data',C.c_uint8*32)]
lib.startup_preferred.argtypes=[C.c_void_p];lib.startup_preferred.restype=C.c_uint32
lib.startup_choices.argtypes=[C.c_uint32,C.c_void_p,C.c_void_p,C.c_uint32]
lib.startup_options.argtypes=[C.c_void_p,C.c_void_p,C.c_uint32]
names=[0x137648,0x137660,0x137680,0x1376a8,0x1376c0,0x1376e0,0x137708,0x137720,0x137740,0x137760,0x137780,0x1377a0,0x1377d0]
support=sum(raw[0x11f414+16*i]<<i for i in range(13))
fields=[(0x28eff4,'I'),(0x28eff2,'B'),(0x2e82a4,'H'),(0x2e82a6,'H'),(0x2e82a8,'H'),(0x2e8680,'H'),(0x2e8682,'H'),(0x2e8684,'H'),(0x2e82aa,'H'),(0x2e82ac,'H'),(0x2e82ae,'H'),(0x2e82b0,'H')]
rng=random.Random(0xcde9)
mode=0;stop=0;values={};events=[];unknown=[];stopped=False
def reg(n):return u.reg_read(getattr(X,'UC_X86_REG_'+n.upper()))
def sr(n,v):u.reg_write(getattr(X,'UC_X86_REG_'+n.upper()),v)
def put(r,f,*v):u.mem_write(B+r,struct.pack('<'+f,*v))
def get(r,f):return struct.unpack('<'+f,u.mem_read(B+r,struct.calcsize('<'+f)))
def ret(v=0):
 sp=reg('rsp');dest=struct.unpack('<Q',u.mem_read(sp,8))[0];sr('rax',v&0xffffffffffffffff);sr('rsp',sp+8);sr('rip',dest)
def text(ad,wide=False):
 z=bytearray();step=2 if wide else 1
 while True:
  b=bytes(u.mem_read(ad,step))
  if not any(b):return z.decode('utf-16le' if wide else 'ascii')
  z+=b;ad+=step
regions=[(0xce9e,0xd64c),(0xd64c,0xd7b3),(0xdfbc,0xe00b),(0xe075,0xe0c8),(0xe133,0xe2d0),(0xce2d,0xce91)]
def code(uc,pc,n,_):
 global stopped
 r=pc-B
 if r==stop:stopped=True;uc.emu_stop();return
 if r==0xb2468:events.append(('erase',text(reg('rcx'))));ret();return
 if r==0xb2580:
  key=text(reg('rcx'));cap=reg('r8')&0xffffffff;exact=reg('r9')&255;data=values.get(key)
  ok=data is not None and len(data)<=cap and (not exact or len(data)==cap)
  events.append(('read',key,cap,exact,ok))
  if ok:u.mem_write(reg('rdx'),data)
  ret(int(ok));return
 if r==0x108f80:u.mem_write(reg('rcx'),bytes(u.mem_read(reg('rdx'),reg('r8'))));ret(reg('rcx'));return
 if r==0x109620:u.mem_write(reg('rcx'),bytes([reg('rdx')&255])*reg('r8'));ret(reg('rcx'));return
 if mode==5 and r==0xfee90:ret(len(text(reg('rcx'),True)));return
 lo,hi=regions[mode]
 if not(lo<=r<hi or mode==5 and 0xff1f0<=r<0xff224):unknown.append(hex(r));uc.emu_stop()
u.hook_add(U.UC_HOOK_CODE,code)
def run(which,setting_values):
 global mode,stop,values,stopped
 mode=which;stop=regions[which][1];values=setting_values;events.clear();unknown.clear();stopped=False
 for n in ['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:sr(n,0)
 sr('rsp',S+0x80000);sr('rbp',S+0x80080);sr('r15',1);sr('r12',2 if which<2 or which==5 else B);sr('eflags',2)
 if which==1:sr('rcx',B+0x137bd8)
 if which==5:sr('rsi',H)
 u.emu_start(B+regions[which][0],B+stop,count=100000)
 assert (stopped or reg('rip')==B+stop) and not unknown,(which,unknown,hex(reg('rip')-B))
 return list(events)
def records(data):
 out=(Record*len(data))()
 for v,(k,b) in zip(out,data.items()):v.name=k.encode();v.size=len(b);v.data[:len(b)]=b
 return out
def native_state(state):
 for i,(r,f) in enumerate(fields):put(r,f,state[i])
 put(0x2e8270,'13i',*state[16:29]);put(0x2e8208,'13Q',*[B+n for n in names])
def read_state(state):
 out=state.copy()
 for i,(r,f) in enumerate(fields):out[i]=get(r,f)[0]
 out[16:29]=get(0x2e8270,'13I');out[29]=sum((p!=B+n)<<i for i,(p,n) in enumerate(zip(get(0x2e8208,'13Q'),names)));out[30]=support
 return out
counts={};failures=[]
def record(kind,before,expected,actual):
 counts[kind]=counts.get(kind,0)+1
 if expected!=actual:failures.append({'kind':kind,'before':before,'expected':expected,'actual':actual})
codes=['zh','en','vi','ko','ru','pt','th','tr','es','de','fr','ms','ja']
lists=['','unknown','EN-us','zH-cn','zhx','z','en_US']+[c for c in codes]+[c+'-XX' for c in codes]+['XX\0'+c+'-YY' for c in codes]
for _ in range(120):lists.append('\0'.join(rng.choices(codes+['ZZ','e','VI-vn','x'],k=rng.randrange(1,7))))
for s in lists:
 b=(s+'\0\0').encode('utf-16le');u.mem_write(H,b);put(0x28eff4,'I',1);run(5,{})
 buf=C.create_string_buffer(b);record('preferred',s,get(0x28eff4,'I')[0],lib.startup_preferred(buf))
for which in range(4):
 for i in range(160):
  state=[0]*32;state[0]=i%13;state[1]=rng.randrange(2);state[2:12]=[13,i%13,rng.randrange(65536),20,rng.randrange(20),rng.randrange(65536),rng.randrange(65536),rng.randrange(65536),rng.randrange(65536),rng.randrange(65536)]
  state[16:29]=list(range(13));state[30]=support
  if which in (2,3):rng.shuffle(state[16:29])
  data={}
  if which==1:
   for key in ['lang_index_v5','menu_style_index','menu_hotkey','exit_hotkey']:
    if rng.randrange(3):data[key]=rng.randbytes(rng.choice([1,2,2,2,3]))
  native_state(state);run(which,data);expected=read_state(state)
  packet=(C.c_uint32*32)(*state);rec=records(data);lib.startup_choices(which,packet,rec,len(rec))
  record('choices_'+str(which),{'state':state,'values':{k:b.hex() for k,b in data.items()}},expected,list(packet))
option_fields=[(22,0x2e8687,1),(23,0x2e86bc,1),(24,0x2e86be,1),(25,0x2e86c0,1),(26,0x2e86c6,1),(28,0x2e8790,2),(30,0x2e86c2,2),(36,0x2e86c8,1)]
keys={'custom_resolution_enable':1,'custom_resolution':22,'topmost_window':1,'transparent_window':1,'monitor_index':2,'draw_fps':1,'fps_limit':2,'muti_processor':1}
for _ in range(200):
 before=bytearray(rng.randbytes(40));u.mem_write(B+0x2e869e,bytes(before[:22]));data={}
 for key,n in keys.items():
  if rng.randrange(3):data[key]=rng.randbytes(rng.choice([n,max(0,n-1),n+1]))
 run(4,data);expected=bytearray(before);expected[:22]=u.mem_read(B+0x2e869e,22)
 for at,r,n in option_fields:expected[at:at+n]=u.mem_read(B+r,n)
 packet=(C.c_uint8*40).from_buffer_copy(before);rec=records(data);lib.startup_options(packet,rec,len(rec))
 record('render_options',{'before':before.hex(),'values':{k:b.hex() for k,b in data.items()}},expected.hex(),bytes(packet).hex())
result={'status':'PASS' if not failures else 'FAIL','checks':sum(counts.values()),'mismatches':len(failures),'groups':counts,'original_cpu':True,'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'font_pipeline_tested_separately':True,'whole_application':False}
(a.output/'summary.json').write_text(json.dumps(result,indent=2));(a.output/'failures.json').write_text(json.dumps(failures[:20],indent=2));print(json.dumps(result));raise SystemExit(bool(failures))
