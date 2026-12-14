"""EB2-only B378 request/configuration differential; no real device or registry."""
import argparse,ctypes as C,datetime,hashlib,json,pathlib,random,socket,struct,sys
assert socket.gethostname().upper()=='PC-20260922EB2'
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for name in ['image','probe','output']:p.add_argument('--'+name,type=pathlib.Path,required=True)
a=p.parse_args();a.output.mkdir(exist_ok=False);raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
base,stack,trap=0x140000000,0x7f000000000,0x7d000000000
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
for addr,size in [(base,(len(raw)+4095)&~4095),(stack,0x100000),(trap,4096)]:u.mem_map(addr,size)
u.mem_write(base,raw);u.mem_write(trap,b'\xcc'*4096)
allowed=[(0xb378,0xb57a),(0xb57c,0xb5a6),(0xb5a8,0xb69c),(0xac04,0xac2b),(0x9534,0x95c3),(0xb1d8,0xb23b),(0xad968,0xad989),(0xaba88,0xabd6a),(0xabe94,0xabfd8),(0xac0b8,0xac1a8),(0xac290,0xac380),(0xac444,0xac524),(0xb0cd8,0xb1510)]
events=[];returned=False;c={};unknown=[]
def reg(n):return u.reg_read(getattr(X,'UC_X86_REG_'+n.upper()))
def setreg(n,v):u.reg_write(getattr(X,'UC_X86_REG_'+n.upper()),v)
def pack(rva,fmt,*v):u.mem_write(base+rva,struct.pack(fmt,*v))
def get(rva,fmt):return struct.unpack(fmt,u.mem_read(base+rva,struct.calcsize(fmt)))[0]
def snapshot():return f"{get(0x209458,'B')}:{get(0x28e200,'Q')}:{get(0x28dc94,'H')}"
def ret(value=0):
 sp=reg('rsp');pc=struct.unpack('<Q',u.mem_read(sp,8))[0];setreg('rax',value);setreg('rsp',sp+8);setreg('rip',pc)
def hook(uc,pc,size,_):
 global returned
 rva=pc-base
 if pc==trap:returned=True;uc.emu_stop();return
 if pc==trap+16:events.append(f"close:{reg('rcx')}:"+snapshot());ret(0);return
 if rva==0xb2580:
  key=bytes(uc.mem_read(reg('rcx'),32)).split(b'\0')[0].decode();assert key=='kmboxnet_data' and reg('r8')==33 and reg('r9')&255==1
  events.append('read:kmboxnet_data:33:1:'+snapshot())
  if c['found']:uc.mem_write(reg('rdx'),c['registry'])
  ret(c['found']);return
 if rva==0xb2308:
  assert reg('rcx')==reg('rdx')==0 and reg('r8')==base+0x8418
  assert struct.unpack('<I',uc.mem_read(reg('rsp')+0x28,4))[0]==0 and struct.unpack('<Q',uc.mem_read(reg('rsp')+0x30,8))[0]==0
  events.append(f"launch:{reg('r9')}:"+snapshot());ret(c['handle']);return
 if not any(lo<=rva<hi for lo,hi in allowed):unknown.append(hex(rva));uc.emu_stop()
u.hook_add(U.UC_HOOK_CODE,hook)
def original(case):
 global events,returned,c,unknown
 events=[];returned=False;c=case;unknown=[]
 pack(0x209458,'B',c['first']);pack(0x28e200,'Q',c['lock']);pack(0x28dc92,'BBH',c['connected'],c['testing'],c['value']);pack(0x28e2d8,'I',c['index'])
 u.mem_write(base+0x28e208,c['saved']);u.mem_write(base+0x28e230,c['fields']);u.mem_write(base+0x28e2e0,b'\xa5'*(13*256))
 pack(0x28e270,'13Q',*(base+0x28e2e0+i*256+c['index']*128 for i in range(13)))
 pack(0x28dcb8,'7Q',*([0]*7));pack(0x209108,'Q',2**64-1);pack(0x209450,'Q',2**64-1);pack(0x28e1f8,'Q',0);pack(0x10b1f0,'Q',trap+16)
 for name in ['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:setreg(name,0)
 sp=stack+0x80008;setreg('rsp',sp);setreg('mxcsr',0x1f80);setreg('eflags',0x202);u.mem_write(sp,struct.pack('<Q',trap)+b'\0'*128)
 u.emu_start(base+0xb378,0,count=1000000);assert returned and not unknown,(unknown,hex(reg('rip')))
 reset=list(struct.unpack('<7Q',u.mem_read(base+0x28dcb8,56)))==[base+0xb370]+[base+0xc3c4]*6
 return {'first':get(0x209458,'B'),'lock':get(0x28e200,'Q'),'value':get(0x28dc94,'H'),'connected':get(0x28dc92,'B'),'testing':get(0x28dc93,'B'),'index':get(0x28e2d8,'I'),'reset':int(reset),'saved':bytes(u.mem_read(base+0x28e208,33)).hex(),'fields':bytes(u.mem_read(base+0x28e230,62)).hex(),'buffers':bytes(u.mem_read(base+0x28e2e0,13*256)).hex(),'events':events.copy()}
rng=random.Random(0x4e504352)
def saved():
 return rng.randbytes(2)+b''.join(bytes(rng.choice([1,31,32,46,48,57,65,126,127,128,129,255]) for _ in range(n-2))+b'\0\0' for n in [16,6,9])
def fields():
 return b''.join(struct.pack('<'+'H'*n,*(rng.choice([0,1,31,32,46,48,65,126,127,128,255,256,0xd800,0x4e2d]) for _ in range(n-1)),0) for n in [16,6,9])
lib=C.CDLL(str(a.probe));probe=lib.connection_probe;probe.argtypes=[C.c_void_p,C.c_size_t,C.c_void_p,C.c_size_t];probe.restype=C.c_int;out=C.create_string_buffer(20000)
rows=[];failures=[];total_events=0
for first in [0,1,2,255]:
 for found in [0,1]:
  for lock in [0,1,2,3,1<<63,(1<<64)-1]:
   for n in range(8):
    c={'first':first,'found':found,'lock':lock,'connected':rng.randrange(3),'testing':rng.randrange(3),'value':0x10f,'index':n%2,'handle':0 if n%2 else 0x1234,'saved':saved(),'fields':fields(),'registry':saved()}
    binary=struct.pack('<I4BQHIQ',0x434e5054,c['first'],c['found'],c['connected'],c['testing'],c['lock'],c['value'],c['index'],c['handle'])+c['saved']+c['fields']+c['registry']
    data=C.create_string_buffer(binary);rc=probe(data,len(binary),out,len(out));assert rc==0,rc
    actual=json.loads(out.value);expected=original(c);ok=actual==expected;ident=f'{first}-{found}-{lock}-{n}';total_events+=len(expected['events']);rows.append({'id':ident,'match':ok})
    if not ok:
     failures.append({'id':ident,'different_keys':[k for k in actual if actual[k]!=expected[k]],'actual':actual,'expected':expected});(a.output/(ident+'.bin')).write_bytes(binary)
    if len(failures)>=3:raise AssertionError(failures)
 print('first',first,'cases',len(rows),'mismatches',len(failures),flush=True)
root=pathlib.Path(__file__).parents[1];files=[p for name in ['device_connection','device_movement','graphics_math','text_format'] for p in (root/name).iterdir() if p.is_file()]
report={'status':'FAIL' if failures else 'PASS','cases':len(rows),'mismatches':len(failures),'events':total_events,'configuration_bytes_compared':len(rows)*95,'status_buffer_bytes_compared':len(rows)*3328,'execution_vm':socket.gethostname(),'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'source_identity':{p.relative_to(root).as_posix():hashlib.sha256(p.read_bytes()).hexdigest() for p in files},'original_request_disconnect_dispatch_reset_and_format_executed':True,'boundaries':['registry binary read helper','thread scheduling','CloseHandle'],'whole_application':False,'device_connection_worker_recovered':False}
for name,obj in [('runs.json',rows),('failures.json',failures),('verification-request.json',report)]:
 (a.output/name).write_text(json.dumps(obj,indent=2)+'\n',encoding='utf-8',newline='\n')
print(json.dumps({k:v for k,v in report.items() if k!='source_identity'}),flush=True)
if failures:raise SystemExit(1)
