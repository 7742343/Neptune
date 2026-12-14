"""EB2-only original serial producers and parsers, including real 944C/B045C."""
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
u.mem_write(base,raw);u.mem_write(trap,b'\xcc'*4096)
for i,rva in enumerate([0x10b220,0x10b218,0x10b228,0x10b1f8]):u.mem_write(base+rva,struct.pack('<Q',trap+16*(i+1)))
starts=[0xba50,0xba70,0xba90,0xbaa4,0xbac4,0xc338,0xc3c8,0xc3fc,0xc49c,0xc528,0xc36c,0xc4d0,0xc424,0xc54c,0xba28,0x83cc,0x8400,0x8438]
allowed=[(0xba28,0xbad3),(0xc338,0xc5a1),(0x944c,0x9534),(0x83cc,0x8416),(0x8438,0x8452),(0xab798,0xb1510),(0x1099c0,0x109a87),(0xb270c,0xb2732)]
events=[];entries=collections.Counter();returned=False;c={};write_count=0
def reg(n):return u.reg_read(getattr(X,'UC_X86_REG_'+n.upper()))
def setreg(n,v):u.reg_write(getattr(X,'UC_X86_REG_'+n.upper()),v)
def put(rva,fmt,*v):u.mem_write(base+rva,struct.pack(fmt,*v))
def get(rva,fmt):return struct.unpack(fmt,u.mem_read(base+rva,struct.calcsize(fmt)))[0]
def state():return f"{get(0x28dc86,'B')}:{get(0x28dd08,'i')}:{get(0x28dc87,'B')}"
def ret(value):
 sp=reg('rsp');dest=struct.unpack('<Q',u.mem_read(sp,8))[0];setreg('rax',value&((1<<64)-1));setreg('rsp',sp+8);setreg('rip',dest)
def hook(uc,pc,size,_):
 global returned,write_count
 rva=pc-base
 if pc==trap:returned=True;uc.emu_stop();return
 if rva in starts+[0x944c,0x94fc,0xb045c,0xb270c]:entries[hex(rva)]+=1
 if pc==trap+16:events.append('counter:'+str(c['ticks']));uc.mem_write(reg('rcx'),struct.pack('<q',c['ticks']));ret(1);return
 if pc==trap+32:
  length=reg('r8');assert reg('rcx')==0x2eb2 and length<=64
  events.append('write:'+bytes(uc.mem_read(reg('rdx'),length)).hex()+':'+state());write_count=(length+c['adjust'])&0xffffffff
  uc.mem_write(reg('r9'),struct.pack('<I',write_count));ret(c['write_result']);return
 if pc==trap+48:
  assert reg('rcx')==0x2eb2 and reg('rdx')==base+0x28e1e0
  events.append('complete:'+str(reg('r9'))+':'+state());uc.mem_write(reg('r8'),struct.pack('<I',write_count));ret(c['completion']);return
 if pc==trap+64:events.append('error:'+str(c['error']));ret(c['error']);return
 assert any(lo<=rva<hi for lo,hi in allowed),hex(pc)
u.hook_add(U.UC_HOOK_CODE,hook)
def original(case):
 global c,events,returned
 c=case;events=[];returned=False
 put(0x28dc91,'B',c['buttons']);put(0x28dc86,'BB',c['awaiting'],c['pending']);put(0x28dd08,'i',c['received']);put(0x28dcf8,'qq',c['sent_at'],c['interval']);put(0x28f020,'q',c['divisor']);put(0x209450,'Q',0x2eb2)
 u.mem_write(arg,c['bytes']);u.mem_write(base+0x28e1a0,c['expected']);put(0x28e194,'i',c['expected_length'])
 for name in ['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:setreg(name,0)
 sp=stack+0x80008;setreg('rsp',sp);setreg('eflags',0x202);u.mem_write(sp,struct.pack('<Q',trap)+bytes(128))
 setreg('rcx',arg if c['mode']>=15 else c['x']);setreg('rdx',c['length'] if c['mode']>=15 else c['y'])
 u.emu_start(base+starts[c['mode']],0,count=100000);assert returned,hex(reg('rip'))
 return {'return':C.c_int32(reg('rax')).value,'buttons':get(0x28dc91,'B'),'awaiting':get(0x28dc86,'B'),'pending':get(0x28dc87,'B'),'received':get(0x28dd08,'i'),'sent_at':get(0x28dcf8,'q'),'interval':get(0x28dd00,'q'),'events':events.copy()}
rng=random.Random(0x5343504e)
def default(mode):
 data=rng.randbytes(64)
 return dict(mode=mode,x=0,y=0,buttons=rng.randrange(256),awaiting=rng.randrange(256),pending=rng.randrange(256),received=rng.randrange(1024),sent_at=rng.randrange(-2**63,2**63),interval=rng.randrange(1000),divisor=10000,ticks=rng.randrange(-2**63,2**63),write_result=1,error=997,completion=1,adjust=0,bytes=data,expected=data,length=64,expected_length=64)
cases=[];values=[-32768,-129,-128,-127,-1,0,1,126,127,128,255,256,32767]+[rng.randrange(-32768,32768) for _ in range(11)]
for mode in range(15):
 for x in values:
  for path in range(6):
   c=default(mode);c.update(x=x&0xffffffff,y=rng.choice(values)&0xffffffff)
   if path==1:c.update(write_result=0,error=5)
   if path==2:c.update(write_result=0,error=997)
   if path==3:c.update(completion=0)
   if path==4:c.update(adjust=-1)
   if path==5:c.update(write_result=2,completion=2,divisor=12345)
   cases.append(c)
for value in range(256):
 c=default(16);c['bytes']=bytes([value])+c['bytes'][1:];cases.append(c)
for length in range(65):
 for pattern in range(4):
  c=default(15);c.update(length=length,expected_length=length)
  if pattern==1:c['expected_length']=(length+1)%65
  if pattern==2:c['expected']=bytes([c['expected'][0]^1])+c['expected'][1:]
  if pattern==3 and length:c['expected']=c['expected'][:length-1]+bytes([c['expected'][length-1]^1])+c['expected'][length:]
  cases.append(c)
 for pattern in range(3):
  c=default(17);c['length']=length
  if length>=4 and pattern:c['bytes']=c['bytes'][:length-4]+(b'>>> ' if pattern==1 else b'>> >')+c['bytes'][length:]
  cases.append(c)
lib=C.CDLL(str(a.probe));probe=lib.serial_commands_probe;probe.argtypes=[C.c_void_p,C.c_size_t,C.c_void_p,C.c_size_t];probe.restype=C.c_int;output=C.create_string_buffer(8192)
rows=[];failures=[];total_events=0
for index,c in enumerate(cases):
 binary=struct.pack('<IIII3Bi4qiIii',0x5343504e,c['mode'],c['x'],c['y'],c['buttons'],c['awaiting'],c['pending'],c['received'],c['sent_at'],c['interval'],c['divisor'],c['ticks'],c['write_result'],c['error'],c['completion'],c['adjust'])+c['bytes']+c['expected']+struct.pack('<ii',c['length'],c['expected_length'])
 buf=C.create_string_buffer(binary);rc=probe(buf,len(binary),output,len(output));assert rc==0,(index,rc)
 actual=json.loads(output.value);expected=original(c);ok=actual==expected;total_events+=len(expected['events']);rows.append({'id':index,'mode':c['mode'],'match':ok})
 if not ok:
  failures.append({'id':index,'different_keys':[k for k in actual if actual[k]!=expected[k]],'actual':actual,'expected':expected});(a.output/f'{index}.bin').write_bytes(binary)
  if len(failures)>=3:break
 if index%500==0:print('cases',index+1,'mismatches',len(failures),flush=True)
root=pathlib.Path(__file__).parents[1];files=[p for name in ['device_serial_commands','device_serial','device_datagram'] for p in (root/name).iterdir() if p.is_file()]
report={'status':'FAIL' if failures else 'PASS','cases':len(rows),'planned_cases':len(cases),'mismatches':len(failures),'events':total_events,'modes':dict(collections.Counter(r['mode'] for r in rows)),'original_function_entries':dict(entries),'execution_vm':socket.gethostname(),'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'source_identity':{p.relative_to(root).as_posix():hashlib.sha256(p.read_bytes()).hexdigest() for p in files},'boundaries':['QueryPerformanceCounter','WriteFile','GetLastError','GetOverlappedResult'],'original_ascii_formatter_executed':True,'original_serial_sender_executed':True,'whole_application':False,'physical_device':False}
for name,obj in [('runs.json',rows),('failures.json',failures),('verification-serial-commands.json',report)]:
 (a.output/name).write_text(json.dumps(obj,indent=2)+'\n',encoding='utf-8',newline='\n')
print(json.dumps({k:v for k,v in report.items() if k!='source_identity'}),flush=True)
if failures:raise SystemExit(1)
