"""EB2 8C8C: original formatter, validators, candidate order and writeback."""
import argparse,collections,ctypes as C,datetime,hashlib,json,pathlib,random,socket,struct,sys
assert socket.gethostname().upper()=='PC-20260922EB2'
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for name in ['image','probe','output']:p.add_argument('--'+name,type=pathlib.Path,required=True)
a=p.parse_args();a.output.mkdir(exist_ok=False);raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest();assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
base,stack,arg,trap=0x140000000,0x7f000000000,0x7e000000000,0x7d000000000
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
for address,size in [(base,(len(raw)+4095)&~4095),(stack,0x100000),(arg,0x10000),(trap,4096)]:u.mem_map(address,size)
u.mem_write(base,raw);u.mem_write(trap,b'\xcc'*4096)
names=[]
for pointer in struct.unpack_from('<27Q',raw,0x209030):
 offset=pointer-base;names.append(raw[offset:raw.index(0,offset)].decode('ascii'))
keys=['kmbox_history_'+n for n in names[1:7]];assert list(raw[0x11eaa0:0x11eaa6])==[1,2,3,4,5,6]
allowed=[(0x8c8c,0x8fb4),(0xb5334,0xb53f0),(0xb5584,0xb5610),(0xab798,0xb1510)]
entries=collections.Counter();c={};events=[];returned=False;attempts=0
def reg(n):return u.reg_read(getattr(X,'UC_X86_REG_'+n.upper()))
def setreg(n,v):u.reg_write(getattr(X,'UC_X86_REG_'+n.upper()),v)
def data(ptr):return bytes(u.mem_read(ptr,256)).split(b'\0')[0]
def ret(value):
 sp=reg('rsp');pc=struct.unpack('<Q',u.mem_read(sp,8))[0];setreg('rax',value&((1<<64)-1));setreg('rsp',sp+8);setreg('rip',pc)
def hook(uc,pc,size,_):
 global returned,attempts
 rva=pc-base
 if pc==trap:returned=True;uc.emu_stop();return
 if rva in [0x8c8c,0xb5334,0xb5584,0xad944,0xb045c]:entries[hex(rva)]+=1
 if rva==0xbaf8:
  events.append('connect:'+':'.join(data(reg(n)).hex() for n in ['rcx','rdx','r8']));assert attempts<8
  index=attempts;attempts+=1;u.mem_write(base+0x28dc94,struct.pack('<H',c['types'][index]));ret(c['returns'][index]);return
 if rva==0xb2580:
  key=data(reg('rcx')).decode('ascii');assert key in keys and reg('r8')==33 and reg('r9')&255==1
  events.append('read:'+key+':33:1');index=keys.index(key)
  if c['found'][index]:uc.mem_write(reg('rdx'),c['history'][index])
  ret(c['found'][index]);return
 if rva==0xb2654:
  key=data(reg('rcx')).decode('ascii');assert reg('r8')==33;events.append('write:'+key+':'+bytes(uc.mem_read(reg('rdx'),33)).hex());ret(c['write_success']);return
 if rva==0x109be0:uc.mem_write(reg('rcx'),data(reg('rdx'))+b'\0');ret(reg('rcx'));return
 if rva==0x109cb0:
  left,right=data(reg('rcx')),data(reg('rdx'));ret((left>right)-(left<right));return
 if rva==0x109620:uc.mem_write(reg('rcx'),bytes([reg('rdx')&255])*reg('r8'));ret(reg('rcx'));return
 if rva==0x108f80:uc.mem_write(reg('rcx'),bytes(uc.mem_read(reg('rdx'),reg('r8'))));ret(reg('rcx'));return
 if rva==0x109d30:ret(len(data(reg('rcx'))));return
 assert any(lo<=rva<hi for lo,hi in allowed),hex(pc)
u.hook_add(U.UC_HOOK_CODE,hook)
def original(case):
 global c,events,returned,attempts
 c=case;events=[];returned=False;attempts=0
 for n in ['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:setreg(n,0)
 sp=stack+0x80008;setreg('rsp',sp);setreg('eflags',0x202);u.mem_write(sp,struct.pack('<Q',trap)+bytes(128));u.mem_write(sp-0x1b8,c['scratch']);u.mem_write(arg,c['ip']+c['port']+c['uuid'])
 u.mem_write(base+0x28e208,c['saved']);u.mem_write(base+0x28e230,c['fields']);u.mem_write(base+0x28dc94,struct.pack('<H',c['status']));setreg('rdx',arg);setreg('r8',arg+16);setreg('r9',arg+22)
 u.emu_start(base+0x8c8c,0,count=1000000);assert returned,hex(reg('rip'))
 return {'return':reg('rax')&255,'status':struct.unpack('<H',u.mem_read(base+0x28dc94,2))[0],'saved':bytes(u.mem_read(base+0x28e208,33)).hex(),'fields':bytes(u.mem_read(base+0x28e230,62)).hex(),'record':bytes(u.mem_read(sp-0x1b8,33)).hex(),'events':events.copy()}
rng=random.Random(0x4e484953)
def record(ip=b'192.168.3.7',port=b'2222',uuid=b'12345678',flag=1):
 b=bytearray(rng.randbytes(33));b[0]=flag
 for offset,size,text in [(2,16,ip),(18,6,port),(24,9,uuid)]:assert len(text)<size;b[offset:offset+len(text)+1]=text+b'\0'
 return bytes(b)
def default():return dict(status=0x700,returns=[-1]*8,types=[rng.randrange(27) for _ in range(8)],found=[1]*6,write_success=1,ip=b'192.168.2.6'.ljust(16,b'\0'),port=b'1234'.ljust(6,b'\0'),uuid=b'AB12CD34'.ljust(9,b'\0'),history=[record(ip=f'192.168.3.{i+1}'.encode()) for i in range(6)],saved=rng.randbytes(33),fields=rng.randbytes(62),scratch=rng.randbytes(33))
cases=[]
for type in range(27):
 for result in [0,1,7]:
  c=default();c['returns'][0]=result;c['types'][0]=type;c['write_success']=type%2;cases.append(c)
for pattern in range(16):
 for success in range(-1,7):
  for result in [0,1]:
   c=default()
   if success>=0:c['returns'][success]=result
   if pattern==1:c['ip']=b''.ljust(16,b'\0')
   if pattern==2:c['port']=b'0'.ljust(6,b'\0')
   if pattern==3:c['found']=[0]*6
   if pattern==4:c['history']=[record(flag=0) for _ in range(6)]
   if pattern==5:c['history']=[record(ip=b'999.1.2.3') for _ in range(6)]
   if pattern==6:c['history']=[record(ip=b'192.168.2.6',port=b'1234',uuid=b'AB12CD34') for _ in range(6)]
   if pattern==7:c['history']=[record() for _ in range(6)]
   if pattern==8:c['history']=[record(ip=f'192.168.3.{i%2}'.encode()) for i in range(6)]
   if pattern==9:c['history']=[record(ip=f'192.168.3.{i+1}'.encode(),flag=255) for i in range(6)]
   if pattern==10:c['history']=[record(port=b'0') for _ in range(6)]
   if pattern==11:c['history']=[record(uuid=b'A\x80B\x01~') for _ in range(6)]
   if pattern==12:c['write_success']=0
   if pattern==13:c['found']=[0,0,0,0,0,1]
   if pattern==14:c['history'][0]=record(ip=b'255.255.255.255',port=b'65535')
   if pattern==15:c['history']=[record(port=b'\x80123') for _ in range(6)]
   cases.append(c)
lib=C.CDLL(str(a.probe));probe=lib.network_history_probe;probe.argtypes=[C.c_void_p,C.c_size_t,C.c_void_p,C.c_size_t];probe.restype=C.c_int;out=C.create_string_buffer(65536);rows=[];failures=[];total_events=0
for index,c in enumerate(cases):
 binary=struct.pack('<H8i8B6BB',c['status'],*c['returns'],*c['types'],*c['found'],c['write_success'])+c['ip']+c['port']+c['uuid']+b''.join(c['history'])+c['saved']+c['fields']+c['scratch']
 buf=C.create_string_buffer(binary);rc=probe(buf,len(binary),out,len(out));assert rc==0,(index,rc);actual=json.loads(out.value)
 try:expected=original(c)
 except Exception as exc:
  (a.output/'execution-error.json').write_text(json.dumps({'index':index,'pc':hex(reg('rip')),'error':str(exc),'events':events},indent=2),encoding='utf8');raise
 ok=actual==expected;rows.append({'id':index,'match':ok,'result':expected['return']});total_events+=len(expected['events'])
 if not ok:
  failures.append({'id':index,'different_keys':[k for k in actual if actual[k]!=expected[k]],'actual':actual,'expected':expected});(a.output/f'{index}.bin').write_bytes(binary)
  if len(failures)>=3:break
 if index%100==0:print('cases',index+1,'mismatches',len(failures),flush=True)
root=pathlib.Path(__file__).parents[1];files=[f for n in ['device_network_history','device_history','device_connection'] for f in (root/n).iterdir() if f.is_file()]+[root/'device_movement/device_movement.hpp',root/'device_movement/device_labels.hpp']
report={'status':'FAIL' if failures else 'PASS','cases':len(rows),'planned_cases':len(cases),'mismatches':len(failures),'events':total_events,'original_function_entries':dict(entries),'execution_vm':socket.gethostname(),'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'source_identity':{f.relative_to(root).as_posix():hashlib.sha256(f.read_bytes()).hexdigest() for f in files},'boundaries':['registry read/write results','already recovered BAF8 connect return/type results','CRT byte/string operations','explicit incoming stack tails'],'original_format_validators_and_history_flow_executed':True,'whole_application':False,'physical_device':False}
for name,obj in [('runs.json',rows),('failures.json',failures),('verification-network-history.json',report)]:
 (a.output/name).write_text(json.dumps(obj,indent=2)+'\n',encoding='utf8',newline='\n')
print(json.dumps({k:v for k,v in report.items() if k!='source_identity'}),flush=True)
if failures:raise SystemExit(1)
