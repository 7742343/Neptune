"""Private EB2 oracle for A6398..A64E1, A6544..A6640 and 81D1C.

No original code is embedded in the recovered runtime. Original instructions
are executed here only, with explicit Win32/COM/QPC/notification boundaries.
"""
import argparse,ctypes as C,datetime,hashlib,json,pathlib,random,socket,struct,sys
assert socket.gethostname().upper()=='PC-20260922EB2'
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for name in ['image','probe','output']:p.add_argument('--'+name,type=pathlib.Path,required=True)
a=p.parse_args();a.output.mkdir(exist_ok=False)
raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
base,arena,stack,trap=0x140000000,0x7e000000000,0x7f000000000,0x7d000000000
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
for addr,n in [(base,(len(raw)+4095)&~4095),(arena,0x10000),(stack,0x100000),(trap,4096)]:u.mem_map(addr,n)
u.mem_write(base,raw);u.mem_write(trap,b'\xc3'*4096)
allowed=[(0xa6398,0xa64e1),(0x77888,0x77893),(0xa6544,0xa6640),(0x81d1c,0x81d9e)]
names=['rect','iconic','present','yield','reason','create','release','wait','peek','translate','dispatch','quit']
callbacks={name:trap+16*(i+1) for i,name in enumerate(names)}
reverse_callbacks={v:k for k,v in callbacks.items()}
def reg(name):return u.reg_read(getattr(X,'UC_X86_REG_'+name.upper()))
def setreg(name,value):u.reg_write(getattr(X,'UC_X86_REG_'+name.upper()),value)
def pack(rva,fmt,*values):u.mem_write(base+rva,struct.pack('<'+fmt,*values))
def scalar(addr,fmt):return struct.unpack('<'+fmt,u.mem_read(addr,struct.calcsize('<'+fmt)))[0]
def ret(value=0):
 sp=reg('rsp');dest=scalar(sp,'Q');setreg('rax',value&0xffffffffffffffff);setreg('rsp',sp+8);setreg('rip',dest)
def wide(addr):
 out=bytearray()
 for i in range(1024):
  value=bytes(u.mem_read(addr+2*i,2))
  if value==b'\0\0':return out.hex()
  out+=value
 raise AssertionError('unterminated notification')
case={};events=[];returned=False;lost=False;presented=False;status=0;ticks=0;creates=0;waits=0;next_message=0;unknown=[]
def callback(name):
 global presented,status,ticks,creates,waits,next_message
 if name=='rect':
  assert reg('rcx')==0x1234 and bytes(u.mem_read(reg('rdx'),16))==bytes(16)
  events.append('rect');u.mem_write(reg('rdx'),struct.pack('<4i',*case['rect']));ret(1)
 elif name=='iconic':events.append('iconic');ret(case['iconic'])
 elif name=='present':
  assert reg('rcx')==arena+0x100;events.append(f"present:{reg('edx')}:{reg('r8d')}");presented=True;status=case['status'];ret(status)
 elif name=='yield':events.append('yield');ret(1)
 elif name=='reason':events.append('reason:'+str(case['reason']));ret(case['reason'])
 elif name=='create':
  assert [reg(x) for x in ['rcx','rdx','r8','r9']]==[0,1,0,0]
  sp=reg('rsp');assert scalar(sp+0x28,'Q')==0 and scalar(sp+0x30,'I')==0 and scalar(sp+0x38,'I')==7
  assert scalar(sp+0x48,'Q')==scalar(sp+0x50,'Q')==0
  value=0x887a0005 if creates<case['fail_count'] else 0;creates+=1
  pointer=arena+0x500 if case['returned_device'] else 0;u.mem_write(scalar(sp+0x40,'Q'),struct.pack('<Q',pointer))
  events.append('create:'+str(value)+':'+str(case['returned_device']));ret(value)
 elif name=='release':events.append('release');ret(0)
 elif name=='wait':
  assert reg('rcx')==reg('rdx')==0;waits+=1;events.append(f"wait:{reg('r8d')}:{reg('r9d')}:{scalar(reg('rsp')+0x28,'I')}");ret(0)
 elif name=='peek':
  assert reg('rdx')==reg('r8')==reg('r9')==0 and scalar(reg('rsp')+0x28,'I')==1
  if next_message>=len(case['messages']) or case['messages'][next_message][0]!=waits:events.append('peek:none');ret(0)
  else:
   _,message,wparam,lparam=case['messages'][next_message];next_message+=1;data=bytearray(48);struct.pack_into('<I',data,8,message);struct.pack_into('<Qq',data,16,wparam,lparam);u.mem_write(reg('rcx'),bytes(data));events.append(f'peek:{message}:{wparam}');ret(1)
 elif name in ['translate','dispatch']:events.append(name+':'+str(scalar(reg('rcx')+8,'I')));ret(1)
 elif name=='quit':events.append('quit:'+str(C.c_int32(reg('ecx')).value));ret()
 else:raise AssertionError(name)
def code(uc,pc,size,_):
 global returned,lost,ticks
 rva=pc-base
 if rva==0xa5342 or (case['mode']=='pacing' and rva==0xa6544) or (case['mode']=='recovery' and rva==0xa46f0):
  returned=True;lost=case['mode']=='pacing' and rva==0xa6544;uc.emu_stop();return
 if pc in reverse_callbacks:callback(reverse_callbacks[pc]);return
 if rva==0xeb0b9:callback('create');return
 if rva==0xb270c:
  value,active=case['ticks'][ticks];ticks+=1;events.append('ticks:'+str(value));pack(0x2e8203,'B',active);ret(value);return
 if rva==0xa64a3:events.append('pause')
 if rva==0xa77a0:
  events.append('notice:'+wide(reg('rcx'))+':'+str(reg('edx'))+':'+str(reg('r8d')));ret();return
 if not any(lo<=rva<hi for lo,hi in allowed):unknown.append(hex(rva));uc.emu_stop()
u.hook_add(U.UC_HOOK_CODE,code)
for rva,name in [(0x10b698,'rect'),(0x10b6e0,'iconic'),(0x10b360,'yield'),(0x10b6d8,'wait'),(0x10b6b8,'peek'),(0x10b6a8,'translate'),(0x10b6b0,'dispatch'),(0x10b6c8,'quit')]:pack(rva,'Q',callbacks[name])
for obj,table,slot,name in [(0x100,0x1000,0x40,'present'),(0x300,0x2000,0x138,'reason'),(0x500,0x3000,0x10,'release')]:
 u.mem_write(arena+obj,struct.pack('<Q',arena+table));u.mem_write(arena+table+slot,struct.pack('<Q',callbacks[name]))
def original(c):
 global case,events,returned,lost,presented,status,ticks,creates,waits,next_message,unknown
 case=c;events=[];returned=False;lost=False;presented=False;status=0;ticks=creates=waits=next_message=0;unknown=[]
 for r in ['rax','rbx','rcx','rdx','rdi','rsi','r8','r9','r10','r11','r14','r15']:setreg(r,0)
 setreg('r12',1);setreg('r13',0);setreg('rbp',stack+0x80000);setreg('rsp',stack+0x70000);setreg('eflags',0x202)
 u.mem_write(stack+0x7ff00,bytes(512));u.mem_write(stack+0x70000,bytes(512));pack(0x2e7fa0,'Q',0x1234);pack(0x2d8cc8,'Q',arena+0x100)
 if c['mode']=='pacing':
  pack(0x2e86c2,'h',c['limit']);pack(0x2e87a4,'I',c['maximum']);pack(0x5eb11d,'B',c['timing']);pack(0x28dc93,'B',c['fast']);pack(0x2e8203,'B',c['active']);pack(0x2e7f68,'q',c['completed']);pack(0x5ea9c8,'q',c['last']);start=0xa6398
 else:
  setreg('esi',c['status']);pack(0x2d8cb8,'Q',arena+0x300 if c['device'] else 0);pack(0x5ea968,'B',c['warp']);pack(0x2e81f0,'B',0);pack(0x28eff4,'I',c['language']);start=0xa6544
 u.emu_start(base+start,0,count=100000)
 assert returned and not unknown,(returned,unknown,hex(reg('rip')),c)
 if c['mode']=='recovery':return {'events':events.copy()}
 return {'presented':int(presented),'lost':int(lost),'status':status,'last':scalar(base+0x5ea9c8,'q'),'active':scalar(base+0x2e8203,'B'),'events':events.copy()}
lib=C.CDLL(str(a.probe));out=C.create_string_buffer(65536);probes={}
for name in ['pacing','recovery']:
 f=getattr(lib,name+'_probe');f.argtypes=[C.c_void_p,C.c_size_t,C.c_void_p,C.c_size_t];f.restype=C.c_int;probes[name]=f
rows=[];failures=[];rng=random.Random(0x5441494c)
def check(c,identifier):
 if c['mode']=='pacing':
  binary=struct.pack('<hH4Bqq4iII',c['limit'],c['maximum'],c['timing'],c['fast'],c['active'],c['iconic'],c['completed'],c['last'],*c['rect'],c['status'],len(c['ticks']))
  for time,active in c['ticks']:binary+=struct.pack('<qB',time,active)
 else:
  binary=struct.pack('<II4BII',c['status'],c['reason'],c['device'],c['warp'],c['returned_device'],c['language'],c['fail_count'],len(c['messages']))
  for message in c['messages']:binary+=struct.pack('<IIQq',*message)
 buf=C.create_string_buffer(binary);rc=probes[c['mode']](buf,len(binary),out,len(out));assert rc==0,(identifier,rc,c)
 actual=json.loads(out.value);expected=original(c);ok=expected==actual;rows.append({'id':identifier,'mode':c['mode'],'match':ok,'events':len(expected['events'])})
 if not ok:
  failures.append({'id':identifier,'input':c,'expected':expected,'actual':actual});(a.output/(identifier+'.bin')).write_bytes(binary)
  if len(failures)>=8:finish();raise AssertionError('Eight differential mismatches')
def finish():
 report={'status':'FAIL' if failures else 'PASS','pacing_cases':sum(r['mode']=='pacing' for r in rows),'recovery_cases':sum(r['mode']=='recovery' for r in rows),'mismatches':len(failures),'events':sum(r['events'] for r in rows),'execution_vm':socket.gethostname(),'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'source_identity':{p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in pathlib.Path(__file__).parent.iterdir() if p.is_file()},'original_inline_regions':['A6398..A64E1','A6544..A6640'],'original_helpers':['77888','81D1C'],'boundaries':['GetClientRect','IsIconic','Present','SwitchToThread','B270C clock value (separately verified)','GetDeviceRemovedReason','D3D11CreateDevice/Release','message APIs','notification enqueue'],'whole_application':False}
 for name,value in [('runs.json',rows),('failures.json',failures),('verification-render-tail.json',report)]:
  (a.output/name).write_text(json.dumps(value,indent=2)+'\n',encoding='utf-8',newline='\n')
 print(json.dumps(report),flush=True)
limits=[-32768,-1,0,1,59,60,61,1000,1001,32767]
maxima=[0,60,144,32767,32768,65535]
for limit in limits:
 for maximum in maxima:
  for flags in range(16):
   timing,fast,active,iconic=[(flags>>i)&1 for i in range(4)]
   if limit==0 and limit>C.c_int16(maximum).value and timing and not fast:continue
   c={'mode':'pacing','limit':limit,'maximum':maximum,'timing':timing,'fast':fast,'active':active,'iconic':iconic,'completed':10000000,'last':10000000,'rect':[0,0,1920,1080],'status':rng.choice([0,0x887a0005,0x887a0006,0x887a0007,0x887a0020,0x087a0001,0x80004005]),'ticks':[(10000001,1-active),(10000002,2),(10000003,0),(30000000,active)]}
   check(c,'pacing-'+str(len(rows)))
for rect in [[0,0,0,0],[0,0,0,1080],[0,0,1920,0],[10,20,-100,-100],[-2147483648,0,2147483647,100],[2147483647,0,-2147483648,100],[-100,-200,100,200]]:
 for flags in range(8):
  c={'mode':'pacing','limit':2000,'maximum':60,'timing':flags&1,'fast':(flags>>1)&1,'active':(flags>>2)&1,'iconic':0,'completed':10000000,'last':10000000,'rect':rect,'status':0,'ticks':[(10000001,0),(20000000,1)]};check(c,'rectangle-'+str(len(rows)))
for complete,last in [(20000000,10000000),(-9223372036854775800,9223372036854775000),(10000000,10000001)]:
 c={'mode':'pacing','limit':32767,'maximum':60,'timing':1,'fast':0,'active':1,'iconic':0,'completed':complete,'last':last,'rect':[0,0,100,100],'status':0,'ticks':[(C.c_int64(last+10000000).value,0)]};check(c,'counter-wrap-'+str(len(rows)))
for language in range(13):
 for failed in [0,1,2,29,30,31]:
  for shape in range(4):
   messages=[]
   if shape==1:messages=[(1,0x100,65,0),(1,0x101,65,0)]
   if shape==2:messages=[(1,0x12,0xffffffff,0)]
   if shape==3:messages=[(1,0x100,66,0),(2,0x12,17,0)]
   c={'mode':'recovery','language':language,'status':0x887a0005 if shape&1 else 0x887a0007,'reason':0x887a0006,'device':shape&1,'warp':int(failed==31),'returned_device':(shape>>1)&1,'fail_count':failed,'messages':messages}
   check(c,'recovery-'+str(language)+'-'+str(failed)+'-'+str(shape))
finish()
if failures:raise SystemExit(1)
