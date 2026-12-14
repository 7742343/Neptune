"""EB2-only: original native Web Radar routines versus recovered C++.
No network calls: only Win32/WinHTTP, allocator, registry and CRT are boundaries.
The original parsers/status publication/control/HTTP loop execute as instructions.
"""
import argparse,ctypes as C,datetime,hashlib,json,pathlib,random,socket,struct,sys
assert socket.gethostname().upper()=='PC-20260922EB2'
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for name in ('image','probe','output'):p.add_argument('--'+name,type=pathlib.Path,required=True)
a=p.parse_args();a.output.mkdir();raw=a.image.read_bytes()
sha=hashlib.sha256(raw).hexdigest();assert sha=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
base,stack,trap=0x140000000,0x7f000000000,0x7d000000000
storage=C.create_string_buffer(0x23000);arena=(C.addressof(storage)+4095)&~4095;arena_size=0x22000
state=arena+0x1000;active=arena+0x2000
lib=C.CDLL(str(a.probe));lib.web_radar_size.restype=C.c_size_t
lib.web_radar_offset.argtypes=[C.c_uint];lib.web_radar_offset.restype=C.c_size_t
lib.web_radar_construct.argtypes=[C.c_void_p]
run=lib.web_radar_probe;run.argtypes=[C.c_uint,C.c_void_p,C.c_void_p,C.c_void_p,C.c_int];run.restype=C.c_int
mapping=[(0x2a5d0d,1),(0x2a5d0f,1),(0x2a7328,4),(0x2a7330,8),(0x2a7360,120),(0x2a73d8,8),(0x2a73e0,38),(0x2a7410,62),(0x2a744e,12),(0x2a7460,104),(0x2a74d0,104)]
offsets=[lib.web_radar_offset(i) for i in range(len(mapping))]
field={rva:(state+off,size) for (rva,size),off in zip(mapping,offsets)}
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
for addr,size in [(base,(len(raw)+4095)&~4095),(stack,0x100000),(trap,0x1000),(arena,arena_size)]:u.mem_map(addr,size)
u.mem_write(base,raw);u.mem_write(trap,b'\xc3')
nt=struct.unpack_from('<I',raw,0x3c)[0];pd,sz=struct.unpack_from('<II',raw,nt+24+112+24)
ranges={s:e for s,e,_ in struct.iter_unpack('<III',raw[pd:pd+sz])}
ranges.update({0x49900:0x49922,0x49924:0x49946}) # Native leaf routines have no unwind rows.
entries=[0x7333c,0x733a8,0x77380,0x770f4,0xc5fc,0x7329c,0x73308,0x73430]
allowed=[(base+s,base+ranges[s]) for s in entries+[0x49900,0x49924,0xb4ea0,0xb5610,0xb56d8,0xb53f0]]
P,Q,D,I=C.c_void_p,C.c_uint64,C.c_uint32,C.c_int32
specs=[
 ('create',Q,[P]),('launch',Q,[P,D]),('close',None,[P,Q]),('wait',None,[P,Q]),
 ('signal',None,[P,Q]),('store',C.c_bool,[P,P,P,D]),('sleep',None,[P,D]),
 ('allocate',P,[P,Q]),('reallocate',P,[P,P,Q]),('release',None,[P,P]),('error',D,[P]),
 ('open',P,[P,D,P,P,D]),('timeouts',I,[P,I,I,I,I]),('connect',P,[P,P,C.c_uint16,D]),
 ('request',P,[P,P,P,P,P,P,D]),('send',I,[P,P,D,P,D,D,Q]),('receive',I,[P,P]),
 ('headers',I,[P,D,P,P,P,P]),('available',I,[P,P]),('read',I,[P,P,D,P]),('http_close',I,[P])]
external={0x10b238:'create',0x10b1f0:'close',0x10b298:'wait',0x10b1a8:'signal',0x10b1b0:'sleep',0x10b1f8:'error',
 0x10b728:'open',0x10b740:'timeouts',0x10b750:'connect',0x10b738:'request',0x10b720:'send',0x10b718:'receive',
 0x10b710:'headers',0x10b760:'available',0x10b758:'read',0x10b730:'http_close'}
traps={};argc={name:len(types) for name,ret,types in specs}
for index,(slot,name) in enumerate(external.items()):
 address=trap+0x100+index*16;traps[address]=name;u.mem_write(base+slot,struct.pack('<Q',address))
atoi_trap=trap+0x500;u.mem_write(base+0x5eab20,struct.pack('<Q',atoi_trap))
def reg(name):return u.reg_read(getattr(X,'UC_X86_REG_'+name.upper()))
def setreg(name,value):u.reg_write(getattr(X,'UC_X86_REG_'+name.upper()),value&0xffffffffffffffff)
def arguments(n):return [reg(r) for r in ('rcx','rdx','r8','r9')][:n]+[struct.unpack('<Q',u.mem_read(reg('rsp')+0x28+8*i,8))[0] for i in range(max(0,n-4))]
def returned(value=0):
 sp=reg('rsp');setreg('rax',value or 0);setreg('rip',struct.unpack('<Q',u.mem_read(sp,8))[0]);setreg('rsp',sp+8)
def read(pointer,size):return bytes(u.mem_read(pointer,size)) if original else C.string_at(pointer,size)
def write(pointer,data):
 data=bytes(data)
 if original:u.mem_write(pointer,data)
 else:C.memmove(pointer,data,len(data))
def get(rva):
 pointer,size=field[rva];return read(base+rva if original else pointer,size)
def put(rva,data):write(base+rva if original else field[rva][0],data)
def text(pointer,wide=False):
 if not pointer:return None
 step=2 if wide else 1;data=bytearray()
 for index in range(8192):
  b=read(pointer+index*step,step)
  if b==bytes(step):return data.decode('utf-16-le' if wide else 'utf-8',errors='backslashreplace')
  data+=b
 raise AssertionError(('unterminated',hex(pointer)))
def address(pointer):
 if not pointer:return 0
 if arena<=pointer<arena+arena_size:return 'arena+'+hex(pointer-arena)
 return hex(pointer)
ack=raw[0x177518:raw.index(b'\0',0x177518)]
def dispatch(name,args):
 global cursor,sleep_count,request_count,body_cursor,events
 types=next(types for key,result,types in specs if key==name)
 args=[(kind(x or 0).value if kind not in (P,) else x or 0) for kind,x in zip(types,args)]
 if name in ('create','launch','close','wait','signal','store','sleep','allocate','reallocate','release','error'):args=args[1:]
 if name=='create':events.append([name,0,0,0,0]);return scenario.get('event',0x101)
 if name=='launch':events.append([name,args[0]]);return scenario.get('thread',0x102)
 if name=='close':events.append([name,args[0]]);return None
 if name=='wait':
  events.append([name,args[0],0xffffffff]);put(0x2a5d0d,bytes([scenario.get('wait_result',0)&255]));return None
 if name=='signal':events.append([name,args[0]]);return None
 if name=='store':events.append([name,text(args[0]),read(args[1],args[2]).hex(),args[2]]);return scenario.get('store',True)
 if name=='sleep':
  events.append([name,args[0]]);sleep_count+=1
  if sleep_count>=scenario.get('cycles',1):put(0x2a5d0d,b'\x02')
  if sleep_count>8:raise AssertionError('bounded scenario did not stop')
  return None
 if name in ('allocate','reallocate'):
  size=args[-1];pointer=arena+cursor;cursor+=(size+31)&~31
  assert cursor<0x18000
  events.append([name,*([address(args[0])] if name=='reallocate' else []),size,address(pointer)])
  if name=='reallocate':write(pointer,read(args[0],min(size,allocations[args[0]])))
  allocations[pointer]=size;return pointer
 if name=='release':events.append([name,address(args[0])]);return None
 if name=='error':events.append([name]);return 123
 if name=='open':events.append([name,*args]);return 0 if scenario.get('fail')=='open' else 0x301
 if name=='timeouts':events.append([name,*args]);return int(scenario.get('fail')!='timeouts')
 if name=='connect':events.append([name,args[0],text(args[1],True),*args[2:]]);return 0 if scenario.get('fail')=='connect' else 0x302
 if name=='request':
  request_count+=1;body_cursor=0
  accepted=[];i=0
  while True:
   pointer=struct.unpack('<Q',read(args[5]+i*8,8))[0]
   if not pointer:break
   accepted.append(text(pointer,True));i+=1;assert i<8
  events.append([name,args[0],text(args[1],True),text(args[2],True),args[3],args[4],accepted,args[6]])
  return 0 if scenario.get('fail')=='request' else 0x400+request_count
 if name=='send':events.append([name,args[0],text(args[1],True),args[2],read(args[3],args[4]).hex(),*args[4:]]);return int(scenario.get('fail')!='send')
 if name=='receive':events.append([name,*args]);return int(scenario.get('fail')!='receive')
 if name=='headers':
  body=bodies[min(request_count-1,len(bodies)-1)];length=scenario.get('length',len(body))
  events.append([name,args[0],args[1],args[2],struct.unpack('<I',read(args[4],4))[0],args[5]])
  if scenario.get('fail')=='headers':return 0
  write(args[3],struct.pack('<I',length));return 1
 if name=='available':
  body=bodies[min(request_count-1,len(bodies)-1)];count=min(scenario.get('chunk',999),max(0,len(body)-body_cursor))
  events.append([name,args[0],count]);write(args[1],struct.pack('<I',count));return int(scenario.get('fail')!='available')
 if name=='read':
  body=bodies[min(request_count-1,len(bodies)-1)];chunk=body[body_cursor:body_cursor+args[2]]
  if scenario.get('fail')=='read':chunk=b''
  events.append([name,args[0],args[2],chunk.hex()]);write(args[1],chunk);write(args[3],struct.pack('<I',len(chunk)));body_cursor+=len(chunk)
  return int(scenario.get('fail')!='read')
 if name=='http_close':events.append([name,*args]);return 1
 raise AssertionError(name)
callbacks=[]
for name,result,types in specs:
 def callback(*args,_name=name):
  try:return dispatch(_name,args)
  except Exception as ex:callback_errors.append(repr(ex));return 0
 callbacks.append(C.CFUNCTYPE(result,*types)(callback))
api=(C.c_void_p*22)(0,*[C.cast(cb,C.c_void_p).value for cb in callbacks])
def code(emu,pc,size,_):
 global original_returned,last_pc,error
 last_pc=pc
 if pc==trap:original_returned=True;emu.emu_stop();return
 if pc in traps:
  name=traps[pc];system=name in ('create','close','wait','signal','sleep','error')
  args=arguments(argc[name]-(1 if system else 0))
  if name=='create':assert args==[] # API's fixed arguments checked below from registers
  if name=='create':assert arguments(4)==[0,0,0,0]
  if name=='wait':assert arguments(2)[1]==0xffffffff
  returned(dispatch(name,[0]+args if system else args));return
 if pc==base+0xb2308:
  args=arguments(6);assert args[0]==args[1]==args[3]==args[4]==args[5]==0
  which={base+0x770f4:0,base+0x73430:1,base+0xc5fc:2}[args[2]]
  returned(dispatch('launch',[0,which]));return
 if pc==base+0xb2654:returned(dispatch('store',[0,*arguments(3)]));return
 if pc==base+0xb46f0:returned(dispatch('allocate',[0,reg('rcx')]));return
 if pc==base+0xb4e5c:returned(dispatch('reallocate',[0,*arguments(2)]));return
 if pc==base+0xb4dd4:returned(dispatch('release',[0,reg('rcx')]));return
 if pc==base+0x108f80:
  write(reg('rcx'),read(reg('rdx'),reg('r8')));returned(reg('rcx'));return
 if pc==base+0xfee90:returned(len(text(reg('rcx'),True).encode('utf-16-le'))//2);return
 if pc==base+0xff2f0:
  data=text(reg('rdx'),True).encode('utf-16-le')+b'\0\0';write(reg('rcx'),data);returned(reg('rcx'));return
 if pc==base+0x109cb0:
  left=text(reg('rcx'));right=text(reg('rdx'));returned((left>right)-(left<right));return
 if pc==atoi_trap:
  value=text(reg('rcx'));returned(int(value or '0'));return
 if not any(lo<=pc<hi for lo,hi in allowed):error='unexpected '+hex(pc);emu.emu_stop()
u.hook_add(U.UC_HOOK_CODE,code)
rng=random.Random(0x73430);rows=[];log=(a.output/'cases.jsonl').open('w',encoding='utf-8');total_events=0
def check(mode,**plan):
 global original,scenario,bodies,cursor,sleep_count,request_count,body_cursor,events,allocations,callback_errors,original_returned,last_pc,error,total_events
 scenario=plan;bodies=plan.get('bodies',[ack]);original=False
 initial=bytearray(rng.randbytes(arena_size));C.memmove(arena,bytes(initial),arena_size);lib.web_radar_construct(state)
 for (rva,size),off in zip(mapping,offsets):
  if rva not in (0x2a7360,0x2a73e0,0x2a7410,0x2a744e,0x2a7460,0x2a74d0):C.memmove(state+off,bytes(size),size)
 put(0x2a5d0d,bytes([plan.get('control',1)&255]));put(0x2a5d0f,bytes([plan.get('connected',0)]))
 put(0x2a7328,struct.pack('<i',plan.get('old_status',0)));put(0x2a7330,struct.pack('<Q',0x101));put(0x2a73d8,struct.pack('<Q',plan.get('gate',0)))
 put(0x2a73e0,bytes([plan.get('enabled',1)])+plan.get('saved_address',b'127.0.0.1').ljust(31,b'\0')+b'7891\0\0')
 put(0x2a7410,(plan.get('address','127.0.0.1').encode('utf-16-le')+b'\0\0').ljust(62,b'\0'))
 put(0x2a744e,(plan.get('port','7891').encode('utf-16-le')+b'\0\0').ljust(12,b'\0'))
 write(active,bytes([plan.get('active',1)]))
 frame=bytearray()
 for i in range(3):
  pointer=0 if plan.get('fresh',False) else arena+0x4000+i*0x2000
  frame+=struct.pack('<QQQQQ',plan.get('locks',[0,0,0])[i],plan.get('generations',[0,1,2])[i],pointer,4096 if pointer else 0,plan.get('sizes',[0,0,0])[i])
  if pointer:write(pointer,b'{"_":[['+b'\x30'*(80+i)+b'\0')
 put(0x2a7360,frame)
 for j,rva in enumerate((0x2a7460,0x2a74d0)):
  pointers=[]
  for i in range(13):
   pointer=arena+0x18000+j*0x1000+i*128;write(pointer,f'initial-{j}-{i}'.encode('utf-16-le')+b'\0\0');pointers.append(pointer)
  put(rva,struct.pack('<13Q',*pointers))
 seed=C.string_at(arena,arena_size)
 snapshots=[];results=[];traces=[]
 for original in (False,True):
  cursor=0xa000;sleep_count=request_count=body_cursor=0;events=[];allocations={};callback_errors=[]
  if original:
   u.mem_write(arena,seed)
   for (rva,size),off in zip(mapping,offsets):u.mem_write(base+rva,seed[0x1000+off:0x1000+off+size])
   u.mem_write(base+0x2e8203,seed[0x2000:0x2001]);sp=stack+0x80008;u.mem_write(sp,struct.pack('<Q',trap)+bytes(128))
   for r in ('rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15'):setreg(r,0)
   setreg('rsp',sp);setreg('eflags',2);setreg('mxcsr',0x1f80);setreg('rcx',plan.get('status',1));original_returned=False;last_pc=0;error=None
   try:u.emu_start(base+entries[mode],0,count=2000000)
   except Exception as ex:error=repr(ex)
   if not original_returned or error:
    failure={'mode':mode,'plan':repr(plan),'error':error,'last_pc':hex(last_pc),'events':events}
    (a.output/'failure.json').write_text(json.dumps(failure,indent=2));raise AssertionError(failure)
   results.append(C.c_int32(reg('rax')&0xffffffff).value if mode in (3,4,5,7) else 0)
  else:results.append(run(mode,state,api,active,plan.get('status',1)))
  snapshot=[get(rva).hex() for rva,size in mapping[:9]]
  snapshot.extend([[text(v,True) for v in struct.unpack('<13Q',get(rva))] for rva in (0x2a7460,0x2a74d0)])
  snapshot.append(read(arena+0x4000,0x14000).hex());snapshots.append(snapshot);traces.append(events)
  assert not callback_errors,callback_errors
 ok=snapshots[0]==snapshots[1] and results[0]==results[1] and traces[0]==traces[1]
 row={'id':len(rows),'mode':mode,'plan':{k:(repr(v) if k in ('bodies','saved_address') else v) for k,v in plan.items()},'match':ok,'events':len(traces[0])};rows.append(row);log.write(json.dumps(row,ensure_ascii=False)+'\n');total_events+=len(traces[0])
 if not ok:
  failure={'case':row,'results':results,'changed_fields':[i for i,(x,y) in enumerate(zip(*snapshots)) if x!=y],'native_events':traces[0],'original_events':traces[1]}
  for i,side in enumerate(('native','original')):(a.output/(side+'-snapshot.json')).write_text(json.dumps(snapshots[i],ensure_ascii=False))
  (a.output/'failure.json').write_text(json.dumps(failure,ensure_ascii=False,indent=2));raise AssertionError(failure)
 if len(rows)%100==0:print(json.dumps({'done':len(rows),'events':total_events}),flush=True)
for old in (-1,0,1,2,3,4,5,99):
 for new in (-2147483648,-1,0,1,2,3,4,5,6,2147483647):check(1,old_status=old,status=new,connected=rng.choice([0,1,7]))
for event in (0,0x101,0xffffffff):
 for old in (0,1,3,5):check(0,old_status=old,event=event,gate=0xffffffffffffffff)
hosts=['','localhost','127.0.0.1','https://a:443/path',' HTTP://a:81/ ','https://a','a-','a..b','192.168.1.2:0','a:65536','中文','a'*30,'a'*31]
for connected in (0,1,2):
 for gate in (0,1,2,0xffffffffffffffff):
  for host in hosts:
   if len(host)>30:continue
   check(2,connected=connected,gate=gate,address=host,port=rng.choice(['7891','0','01','65535','65536','']),thread=rng.choice([0,0x102]))
for mode in (3,4,5,6):
 for c in (0,1,255):
  for result in (0,1,2,3,127,128,255):check(mode,connected=c,enabled=c,wait_result=result,gate=0x1234,thread=rng.choice([0,0x102]),store=False)
for failure in ('open','timeouts','connect','request','send','receive','headers','available','read'):
 for host in (b'localhost',b'https://localhost',b'HTTP://localhost'):
  for control in (-1,0,1,2):check(7,fail=failure,saved_address=host,control=control,fresh=True)
for body in (b'',ack,ack+b'\n',b'{"code":200}',b'x'*100):
 for host in (b'localhost',b'https://localhost'):
  for chunk in (1,7,1000):check(7,bodies=[body],saved_address=host,chunk=chunk,fresh=True)
check(7,bodies=[b'bad',ack],saved_address=b'HTTPS://localhost',fresh=True,cycles=2)
for _ in range(160):
 check(7,active=rng.choice([0,1,255]),control=rng.choice([0,1,2,255]),locks=[rng.choice([0,1,2,3]) for _ in range(3)],generations=[rng.choice([0,1,2,2**63,2**64-1]) for _ in range(3)],sizes=[rng.choice([0,17,35]) for _ in range(3)],cycles=rng.randrange(1,4),bodies=[rng.choice([ack,b'bad'])],saved_address=rng.choice([b'localhost',b'https://localhost',b'a\xffzb']))
log.close();report={'status':'PASS','cases':len(rows),'mismatches':0,'events':total_events,'execution_vm':socket.gethostname(),'image_sha256':sha,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'original_routines':[hex(x) for x in entries],'source_identity':{x.name:hashlib.sha256(x.read_bytes()).hexdigest() for x in pathlib.Path(__file__).parent.iterdir() if x.is_file()},'boundaries':['Win32 thread/event/sleep','WinHTTP exact argument and byte events','registry writer','heap allocation/reallocation/release','CRT memcpy/wcslen/wcscpy/strcmp/atoi'],'network_contacted':False,'real_game_or_whole_application':False}
(a.output/'verification.json').write_text(json.dumps(report,indent=2));print(json.dumps(report),flush=True)
