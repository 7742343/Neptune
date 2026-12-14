"""EB2-only serial I/O state machine; Win32 completions are explicit inputs."""
import argparse,collections,ctypes as C,datetime,hashlib,json,pathlib,random,socket,struct,sys
assert socket.gethostname().upper()=='PC-20260922EB2'
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for name in ['image','probe','output']:p.add_argument('--'+name,type=pathlib.Path,required=True)
a=p.parse_args();a.output.mkdir(exist_ok=False);raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
base,stack,arg,trap=0x140000000,0x7f000000000,0x7e000000000,0x7d000000000
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
for addr,size in [(base,(len(raw)+4095)&~4095),(stack,0x100000),(arg,4096),(trap,4096)]:u.mem_map(addr,size)
u.mem_write(base,raw);u.mem_write(trap,b'\xcc'*4096);u.mem_write(arg,b'\\\\.\\COM7\0');u.mem_write(arg+128,bytes(range(17)))
names=['open','event','setup','timeouts','get','set','purge','write','read','error','result','cancel','close','counter','parse']
iat=[0x10b1d8,0x10b238,0x10b240,0x10b260,0x10b248,0x10b258,0x10b250,0x10b218,0x10b1e8,0x10b1f8,0x10b228,0x10b230,0x10b1f0,0x10b220]
for i,rva in enumerate(iat):u.mem_write(base+rva,struct.pack('<Q',trap+16*(i+1)))
starts=[0x95c4,0x944c,0xa90c,0x9534];allowed=[(0x95c4,0x976c),(0x944c,0x94fc),(0xa90c,0xab79),(0x9534,0x95c3),(0xb270c,0xb2732)]
entries=collections.Counter();events=[];c={};returned=False;ti=ri=oi=last_error=0
def reg(n):return u.reg_read(getattr(X,'UC_X86_REG_'+n.upper()))
def setreg(n,v):u.reg_write(getattr(X,'UC_X86_REG_'+n.upper()),v)
def put(rva,fmt,*v):u.mem_write(base+rva,struct.pack(fmt,*v))
def get(rva,fmt):return struct.unpack(fmt,u.mem_read(base+rva,struct.calcsize(fmt)))[0]
def snapshot():return f"{get(0x28dc86,'B')}:{get(0x28dc87,'B')}:{get(0x28dd08,'i')}:{get(0x28e198,'I')}"
def ret(value):
 sp=reg('rsp');pc=struct.unpack('<Q',u.mem_read(sp,8))[0];setreg('rax',value&((1<<64)-1));setreg('rsp',sp+8);setreg('rip',pc)
def extra(index):return struct.unpack('<Q',u.mem_read(reg('rsp')+0x28+index*8,8))[0]
def data_at(ptr,n):return bytes(u.mem_read(ptr,n)).hex()
def hook(uc,pc,size,_):
 global returned,ti,ri,oi,last_error
 rva=pc-base
 if pc==trap:returned=True;uc.emu_stop();return
 if rva in starts+[0xb270c]:entries[hex(rva)]+=1
 off=pc-trap
 if not (16<=off<=240 and off%16==0):assert any(lo<=rva<hi for lo,hi in allowed),hex(pc);return
 name=names[off//16-1];handle=get(0x209450,'Q')
 if name=='open':
  assert bytes(uc.mem_read(reg('rcx'),9))==b'\\\\.\\COM7\0' and reg('rdx')==0xc0000000 and reg('r8')==reg('r9')==0 and extra(0)&0xffffffff==3 and extra(2)==0
  events.append(f"open:{extra(1)&0xffffffff}:{data_at(base+0x28e1e0,32)}:"+snapshot());ret(c['open_handle']);return
 if name=='event':assert reg('rcx')==reg('rdx')==reg('r8')==reg('r9')==0;events.append('event');ret(c['event_handle']);return
 if name in ['setup','timeouts','get','set','purge','write','read','result','cancel']:assert reg('rcx')==handle,(name,reg('rcx'),handle)
 if name=='setup':assert reg('rdx')==reg('r8')==1024;events.append('setup');ret(c['results'][0]);return
 if name=='timeouts':events.append('timeouts:'+data_at(reg('rdx'),20));ret(c['results'][1]);return
 if name=='get':events.append('get:'+data_at(reg('rdx'),28));uc.mem_write(reg('rdx'),c['dcb']);ret(c['results'][2]);return
 if name=='set':events.append('set:'+data_at(reg('rdx'),28));ret(c['results'][3]);return
 if name=='purge':assert reg('rdx')==15;events.append('purge:15');ret(c['results'][4]);return
 if name=='write':
  assert reg('r8')==17 and extra(0)==base+0x28e1e0;events.append('write:'+data_at(reg('rdx'),17)+':'+snapshot());uc.mem_write(reg('r9'),struct.pack('<I',c['write_count']));last_error=c['write_error'];ret(c['results'][5]);return
 if name=='read':
  assert ri<len(c['reads']),'read inputs exhausted';result,count,error=c['reads'][ri];ri+=1;received=get(0x28dd08,'i')
  assert reg('rdx')==base+0x28dd10+received and reg('r8')==1023-received and reg('r9')==base+0x28e198 and extra(0)==base+0x28e1e0 and count<=reg('r8')
  events.append(f"read:{reg('r8')}:"+snapshot());uc.mem_write(reg('rdx'),bytes((0x39+i*11)&255 for i in range(count)));uc.mem_write(reg('r9'),struct.pack('<I',count));last_error=error;ret(result);return
 if name=='error':events.append(f'error:{last_error}');ret(last_error);return
 if name=='result':
  assert reg('rdx')==base+0x28e1e0 and oi<len(c['completions']);result,count,error=c['completions'][oi];oi+=1;read=reg('r8')==base+0x28e198
  events.append(f"result:{reg('r9')&0xffffffff}:{'read' if read else 'local'}:"+snapshot())
  if read:
   received=get(0x28dd08,'i');assert count<=1023-received;uc.mem_write(base+0x28dd10+received,bytes((0x39+i*11)&255 for i in range(count)))
  uc.mem_write(reg('r8'),struct.pack('<I',count));last_error=error;ret(result);return
 if name=='cancel':assert reg('rdx')==base+0x28e1e0;events.append('cancel:'+snapshot());ret(0);return
 if name=='close':events.append(f"close:{reg('rcx')}:"+snapshot());ret(0);return
 if name=='counter':assert ti<len(c['times']),'clock inputs exhausted';value=c['times'][ti];ti+=1;events.append(f'counter:{value}');uc.mem_write(reg('rcx'),struct.pack('<q',value));ret(1);return
 if name=='parse':
  n=reg('rdx')&0xffffffff;events.append(f'parse:{n}:'+data_at(reg('rcx'),n)+':'+snapshot());ret(-1 if c['reject']>0 and n>=c['reject'] else int(c['accept']>0 and n>=c['accept']));return
 raise AssertionError(name)
u.hook_add(U.UC_HOOK_CODE,hook)
def original(case):
 global c,returned,events,ti,ri,oi,last_error
 c=case;returned=False;events=[];ti=ri=oi=last_error=0
 put(0x209450,'Q',c['serial']);put(0x28dc86,'BB',c['awaiting'],c['pending']);put(0x28dd08,'i',c['received']);put(0x28dcf8,'qq',c['sent_at'],c['interval']);put(0x28e198,'I',c['transferred']);put(0x28f020,'q',c['divisor']);u.mem_write(base+0x28e1e0,c['overlapped']);u.mem_write(base+0x28dd10,c['bytes'])
 for n in ['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:setreg(n,0)
 sp=stack+0x80008;setreg('rsp',sp);setreg('eflags',0x202);u.mem_write(sp,struct.pack('<Q',trap)+b'\0'*128)
 if c['mode']==0:setreg('rcx',arg);setreg('rdx',c['baud']);setreg('r8',c['use_overlapped']&0xffffffff)
 if c['mode']==1:setreg('rcx',arg+128);setreg('rdx',17)
 if c['mode']==2:setreg('rcx',c['wait']);setreg('rdx',trap+240)
 u.emu_start(base+starts[c['mode']],0,count=100000);assert returned,hex(reg('rip'))
 return {'return':0 if c['mode']==3 else C.c_int32(reg('rax')).value,'serial':get(0x209450,'Q'),'pending':get(0x28dc87,'B'),'awaiting':get(0x28dc86,'B'),'received':get(0x28dd08,'i'),'sent_at':get(0x28dcf8,'q'),'interval':get(0x28dd00,'q'),'transferred':get(0x28e198,'I'),'overlapped':data_at(base+0x28e1e0,32),'bytes':data_at(base+0x28dd10,1024),'events':events.copy()}
rng=random.Random(0x5352504e)
def default(mode):return {'mode':mode,'wait':1,'pending':0,'awaiting':1,'serial':0x123456789,'overlapped':rng.randbytes(24)+struct.pack('<Q',0x4321),'bytes':rng.randbytes(1024),'received':0,'sent_at':0,'interval':0,'transferred':91,'baud':rng.choice([9600,115200,4000000]),'use_overlapped':1,'open_handle':0x5678,'event_handle':0x7890,'results':[1]*6,'write_count':17,'write_error':997,'dcb':rng.randbytes(28),'accept':1,'reject':0,'divisor':10000,'times':[0,500001],'reads':[(1,3,0)],'completions':[(1,3,0)]}
cases=[]
for use in [0,1,-1,2]:
 for failure in range(8):
  for n in range(4):
   c=default(0);c.update(use_overlapped=use,pending=255,received=42,interval=999,awaiting=255)
   if failure==1:c['open_handle']=(1<<64)-1
   elif failure==2:c['event_handle']=0
   elif failure>=3:c['results'][failure-3]=0
   cases.append(c)
for write_ok in [0,1,2]:
 for error in [0,5,997]:
  for complete in [0,1,2]:
   for count in [0,16,17,18]:
    c=default(1);c.update(received=19,awaiting=0,pending=2,write_error=error,completions=[(complete,count,5)],times=[rng.randrange(-2**63,2**63)]);c['results'][5]=write_ok;cases.append(c)
for wait in [0,1,2,255]:
 for previous in [0,2,1000]:
  for pattern in range(19):
   c=default(2);c.update(wait=wait,received=previous,accept=previous+2,times=[0,500000,500001])
   if pattern==0:c.update(awaiting=0)
   elif pattern==1:c.update(awaiting=0,interval=200,times=[100,199,200])
   elif pattern==2:c.update(interval=200,times=[100,200])
   elif pattern==3:c.update(received=1023)
   elif pattern==4:c.update(reads=[(0,0,5)])
   elif pattern==5:c.update(reads=[(0,0,997)],completions=[(0,0,5)])
   elif pattern==6:c.update(reads=[(0,0,997)])
   elif pattern==7:c.update(pending=1,completions=[(0,0,5)])
   elif pattern==8:c.update(pending=255,completions=[(0,0,996),(1,3,0)])
   elif pattern==9:c.update(pending=1)
   elif pattern==10:c.update(reject=previous+1)
   elif pattern==11:c.update(accept=0,reads=[(1,3,0)],times=[500001])
   elif pattern==12:c.update(accept=0,reads=[(1,0,0)]*3)
   elif pattern==13:c.update(interval=200,times=[200,100,199,200])
   elif pattern==14:c.update(interval=-1,times=[0,0])
   elif pattern==15:c.update(reads=[(1,1,0),(1,2,0)])
   elif pattern==16:c.update(reads=[(0,0,997)],completions=[(1,3,0)],reject=previous+3)
   elif pattern==17:c.update(pending=1,completions=[(1,3,0)],accept=previous+1)
   elif pattern==18:c.update(sent_at=-2**63,times=[-2**63],reads=[(1,0,0),(1,3,0)])
   cases.append(c)
for handle in [0,0x1234,(1<<64)-1]:
 for pending in [0,1,255]:
  for event in [0,0x5678]:
   c=default(3);c.update(serial=handle,pending=pending,overlapped=c['overlapped'][:24]+struct.pack('<Q',event));cases.append(c)
lib=C.CDLL(str(a.probe));probe=lib.serial_probe;probe.argtypes=[C.c_void_p,C.c_size_t,C.c_void_p,C.c_size_t];probe.restype=C.c_int;output=C.create_string_buffer(65536)
rows=[];failures=[];total_events=0
for index,c in enumerate(cases):
 binary=struct.pack('<II3BQ',0x5352504e,c['mode'],c['wait'],c['pending'],c['awaiting'],c['serial'])+c['overlapped']+c['bytes']+struct.pack('<iqqIIiQQ6iII',c['received'],c['sent_at'],c['interval'],c['transferred'],c['baud'],c['use_overlapped'],c['open_handle'],c['event_handle'],*c['results'],c['write_count'],c['write_error'])+c['dcb']+struct.pack('<iiqI',c['accept'],c['reject'],c['divisor'],len(c['times']))+b''.join(struct.pack('<q',v) for v in c['times'])+b''.join(struct.pack('<I',len(c[name]))+b''.join(struct.pack('<iII',*v) for v in c[name]) for name in ['reads','completions'])
 data=C.create_string_buffer(binary);rc=probe(data,len(binary),output,len(output));assert rc==0,(index,rc,output.value.decode(errors='replace'))
 actual=json.loads(output.value);expected=original(c);ok=actual==expected;total_events+=len(expected['events']);rows.append({'id':index,'mode':c['mode'],'match':ok})
 if not ok:
  failures.append({'id':index,'different_keys':[k for k in actual if actual[k]!=expected[k]],'actual':actual,'expected':expected});(a.output/f'{index}.bin').write_bytes(binary)
  if len(failures)>=3:break
 if index%200==0:print('cases',index+1,'mismatches',len(failures),flush=True)
root=pathlib.Path(__file__).parents[1];files=[p for name in ['device_serial','device_datagram'] for p in (root/name).iterdir() if p.is_file()]+[root/'device_movement/device_movement.hpp']
report={'status':'FAIL' if failures else 'PASS','cases':len(rows),'planned_cases':len(cases),'mismatches':len(failures),'events':total_events,'buffer_bytes_compared':len(rows)*1056,'modes':dict(collections.Counter(row['mode'] for row in rows)),'original_function_entries':dict(entries),'execution_vm':socket.gethostname(),'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'source_identity':{p.relative_to(root).as_posix():hashlib.sha256(p.read_bytes()).hexdigest() for p in files},'boundaries':['Win32 file/serial/overlapped APIs','QueryPerformanceCounter','device-specific incremental reply parser'],'whole_application':False,'physical_device':False}
for name,obj in [('runs.json',rows),('failures.json',failures),('verification-serial.json',report)]:
 (a.output/name).write_text(json.dumps(obj,indent=2)+'\n',encoding='utf-8',newline='\n')
print(json.dumps({k:v for k,v in report.items() if k!='source_identity'}),flush=True)
if failures:raise SystemExit(1)
