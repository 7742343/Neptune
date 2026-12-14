"""EB2 differential tests of native window creation, rebuild drain and options.
The original login-only layout is deliberately outside this local-source task.
"""
import argparse,ctypes as C,datetime,hashlib,json,pathlib,random,socket,struct,sys
assert socket.gethostname().upper()=='PC-20260922EB2'
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for name in ['image','probe','output']:p.add_argument('--'+name,type=pathlib.Path,required=True)
a=p.parse_args();a.output.mkdir(exist_ok=False);raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
base,arena,stack,trap=0x140000000,0x7e000000000,0x7f000000000,0x7d000000000
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
for addr,n in [(base,(len(raw)+4095)&~4095),(arena,0x10000),(stack,0x100000),(trap,4096)]:u.mem_map(addr,n)
u.mem_write(base,raw);u.mem_write(arena,b'Neptune\0');u.mem_write(trap,b'\xc3'*4096)
allowed=[(0xa485d,0xa48b4),(0xa48be,0xa4942),(0xa4dd6,0xa5035),(0xb57a8,0xb5888)]
regions=[(0x2e8680,104),(0x2e8788,32),(0x5e8ee0,16)]
callbacks={name:trap+(i+1)*16 for i,name in enumerate(['destroy','peek','translate','dispatch','icon','register','error','create','layered','extend'])};reverse={v:k for k,v in callbacks.items()}
def reg(name):return u.reg_read(getattr(X,'UC_X86_REG_'+name.upper()))
def setreg(name,value):u.reg_write(getattr(X,'UC_X86_REG_'+name.upper()),value)
def scalar(addr,fmt):return struct.unpack('<'+fmt,u.mem_read(addr,struct.calcsize('<'+fmt)))[0]
def pack(rva,fmt,*v):u.mem_write(base+rva,struct.pack('<'+fmt,*v))
def ret(value=0):
 sp=reg('rsp');dest=scalar(sp,'Q');setreg('rax',value&0xffffffffffffffff);setreg('rsp',sp+8);setreg('rip',dest)
def narrow(addr):return bytes(u.mem_read(addr,64)).split(b'\0')[0].decode('ascii')
def wide(addr):
 out=bytearray()
 for i in range(100):
  v=bytes(u.mem_read(addr+2*i,2))
  if v==b'\0\0':return bytes(out)
  out+=v
 raise AssertionError('unterminated')
events=[];case={};returned=False;error=0;next_message=0;unknown=[]
def callback(name):
 global next_message
 if name=='destroy':assert reg('rcx')==0x5566;events.append('destroy');ret(case['b'])
 elif name=='peek':
  assert reg('rdx')==reg('r8')==reg('r9')==0 and scalar(reg('rsp')+0x28,'I')==1
  if next_message==case['count']:events.append('peek:none');ret(0)
  else:
   message=[0x100,0x12,0x201][next_message%3];next_message+=1;buf=bytearray(48);struct.pack_into('<I',buf,8,message);u.mem_write(reg('rcx'),bytes(buf));events.append('peek:'+str(message));ret(1)
 elif name in ['translate','dispatch']:events.append(name+':'+str(scalar(reg('rcx')+8,'I')));ret(1)
 elif name=='icon':assert reg('rcx')==0x3344 and reg('rdx')==101;events.append('icon:101');ret(0x8899)
 elif name=='register':
  fields=struct.unpack('<IIQii7Q',u.mem_read(reg('rcx'),80))
  assert fields[:10]==(80,3,base+0xa6650,0,0,0x3344,0x8899,0,0,0) and narrow(fields[10])=='Neptune' and fields[11]==0,fields
  events.append('register:80:3:Neptune');ret(case['a'])
 elif name=='error':events.append('error:'+str(case['b']));ret(case['b'])
 elif name=='create':
  sp=reg('rsp');values=[scalar(sp+off,'i') for off in [0x28,0x30,0x38,0x40]]
  assert narrow(reg('rdx'))==narrow(reg('r8'))=='Neptune' and reg('r9d')==0x90000000
  assert [scalar(sp+off,'Q') for off in [0x48,0x50,0x58,0x60]]==[0,0,0x3344,0]
  events.append('create:'+str(reg('ecx'))+':'+':'.join(map(str,values)));ret(0x5566 if case['success'] else 0)
 elif name=='layered':assert reg('rcx')==0x5566;events.append(f"layered:{reg('edx')}:{reg('r8')&255}:{reg('r9d')}");ret(0)
 elif name=='extend':assert reg('rcx')==0x5566;events.append('extend:'+':'.join(map(str,struct.unpack('<4i',u.mem_read(reg('rdx'),16)))));ret(0x80004005)
 else:raise AssertionError(name)
def code(uc,pc,size,_):
 global returned,error
 rva=pc-base
 if rva in [0xa48b4,0xa4942,0xa5035]:returned=True;uc.emu_stop();return
 if pc in reverse:callback(reverse[pc]);return
 if rva==0xa45bc:error=reg('rcx')&255;events.append(f"fail:{error}:{reg('edx')}");returned=True;uc.emu_stop();return
 if rva==0x1099c0:
  n=reg('r8');assert n==20;left,right=bytes(uc.mem_read(reg('rcx'),n)),bytes(uc.mem_read(reg('rdx'),n));ret(next((a-b for a,b in zip(left,right) if a!=b),0));return
 if rva==0xff2f0:
  dest=reg('rcx');uc.mem_write(dest,wide(reg('rdx'))+b'\0\0');ret(dest);return
 if rva==0xad968:
  assert wide(reg('rdx')).decode('utf-16-le')=='%dx%d';value=f"{C.c_int32(reg('r8d')).value}x{C.c_int32(reg('r9d')).value}";assert len(value)<=10
  uc.mem_write(reg('rcx'),value.encode('utf-16-le')+b'\0\0');ret(len(value));return
 if not any(lo<=rva<hi for lo,hi in allowed):unknown.append(hex(rva));uc.emu_stop()
u.hook_add(U.UC_HOOK_CODE,code)
for rva,name in [(0x10b6f8,'destroy'),(0x10b6b8,'peek'),(0x10b6a8,'translate'),(0x10b6b0,'dispatch'),(0x10b608,'icon'),(0x10b6d0,'register'),(0x10b1f8,'error'),(0x10b700,'create'),(0x10b6f0,'layered'),(0x10b918,'extend')]:pack(rva,'Q',callbacks[name])
def original(c):
 global case,events,returned,error,next_message,unknown
 case=c;events=[];returned=False;error=0;next_message=0;unknown=[]
 for r in ['rax','rbx','rcx','rdx','rdi','rsi','r8','r9','r10','r11']:setreg(r,0)
 setreg('r12',1);setreg('r13',0);setreg('r14',8);setreg('r15',arena);setreg('rbp',stack+0x80000);setreg('rsp',stack+0x70000);setreg('eflags',0x202);setreg('mxcsr',0x1f80);setreg('xmm14',(1<<128)-1)
 u.mem_write(stack+0x70000,bytes(512));u.mem_write(stack+0x7ff00,bytes(1024));u.mem_write(stack+0x80078,struct.pack('<Q',0x3344));u.mem_write(stack+0x800a0,struct.pack('<Q',arena));pack(0x28f028,'Q',0x3344);pack(0x2e7fa0,'Q',0x5566);pack(0x2e81f0,'B',0)
 if c['mode']=='create':
  at=0
  for rva,n in regions:u.mem_write(base+rva,c['binary'][at:at+n]);at+=n
  width,height,x,y=struct.unpack_from('<4i',c['binary'],152);pack(0x2e87c0,'4i',x,y,C.c_int32(x+width).value,C.c_int32(y+height).value);start=0xa4dd6
 elif c['mode']=='register':start=0xa48be
 else:pack(0x2e7fa0,'Q',0x5566 if c['a'] else 0);start=0xa485d
 u.emu_start(base+start,0,count=20000);assert returned and not unknown,(returned,unknown,hex(reg('rip')))
 out={'handle':scalar(base+0x2e7fa0,'Q'),'error':error,'events':events.copy()}
 if c['mode']=='create':out['bytes']=b''.join(bytes(u.mem_read(base+rva,n)) for rva,n in regions).hex()
 return out
lib=C.CDLL(str(a.probe));create=lib.window_create_probe;create.argtypes=[C.c_void_p,C.c_size_t,C.c_void_p,C.c_size_t];create.restype=C.c_int
manage=lib.window_management_probe;manage.argtypes=[C.c_uint32,C.c_uint32,C.c_uint32,C.c_uint32,C.c_void_p,C.c_size_t];manage.restype=C.c_int
output=C.create_string_buffer(32768);rows=[];failures=[];rng=random.Random(0x57494e44)
def check(c,identifier):
 if c['mode']=='create':buf=C.create_string_buffer(c['binary']);rc=create(buf,len(c['binary']),output,len(output))
 else:rc=manage(int(c['mode']=='close'),c['a'],c['b'],c['count'],output,len(output))
 assert rc==0,(identifier,rc);actual=json.loads(output.value);expected=original(c);ok=actual==expected
 rows.append({'id':identifier,'mode':c['mode'],'match':ok,'events':len(expected['events'])})
 if not ok:
  failures.append({'id':identifier,'expected':expected,'actual':actual})
  if c['mode']=='create':(a.output/(identifier+'.bin')).write_bytes(c['binary'])
  if len(failures)>=8:finish();raise AssertionError('Eight differential mismatches')
def finish():
 report={'status':'FAIL' if failures else 'PASS','cases':len(rows),'mismatches':len(failures),'events':sum(r['events'] for r in rows),'create_cases':sum(r['mode']=='create' for r in rows),'execution_vm':socket.gethostname(),'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'source_identity':{p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in pathlib.Path(__file__).parent.iterdir() if p.is_file()},'original_inline_regions':['A485D..A48B4','A48BE..A4942','A4DD6..A5035'],'original_resolution_parser_executed':True,'boundaries':['Win32/DWM window APIs','memcmp/UTF-16 strcpy','two-integer resolution formatting (formatter separately verified)','render initialization failure'],'whole_application':False}
 for name,value in [('runs.json',rows),('failures.json',failures),('verification-render-window.json',report)]:
  (a.output/name).write_text(json.dumps(value,indent=2)+'\n',encoding='utf-8',newline='\n')
 print(json.dumps(report),flush=True)
resolutions=['0000x0000','1920x1080','800x600','bad','','99x100','400x100','401x100','100x150','100x151','800 600','800x600!','10000x100']
for index in range(416):
 b=bytearray(rng.randbytes(172));resolution=resolutions[index%len(resolutions)];data=(resolution+'\0').encode('utf-16-le');b[30:30+len(data)]=data;b[8:12]=b'A\0\0\0'
 for off in [7,60,62,64,70]:b[off]=rng.choice([0,1,2,128,255])
 for off in [52,54,66]:struct.pack_into('<H',b,off,rng.choice([0,60,100,1080,1920,32767,32768,65535]))
 struct.pack_into('<I',b,132,rng.choice([0,60,144,32768,65535,0x12340090]));struct.pack_into('<I',b,136,rng.choice([0,1,2,0xffffffff]))
 width,height=[(1920,1080),(640,480),(0,0),(99,99),(-1,100),(3840,2160),(800,0),(800,-20)][index%8]
 success=int(index%11!=0);struct.pack_into('<4iI',b,152,width,height,rng.choice([-1920,0,123,2147483647]),rng.choice([-1080,0,45]),success)
 check({'mode':'create','binary':bytes(b),'success':success},'create-'+str(index))
for atom in [0,1,65535]:
 for error_code in [0,5,1410,0xffffffff]:check({'mode':'register','a':atom,'b':error_code,'count':0},f'register-{atom}-{error_code}')
for present in [0,1]:
 for success in [0,1]:
  for count in [0,1,2,3]:check({'mode':'close','a':present,'b':success,'count':count},f'close-{present}-{success}-{count}')
finish()
if failures:raise SystemExit(1)
