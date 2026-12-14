"""EB2-only B0B8/B248/B270C comparison with explicit Winsock and QPC inputs."""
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
api={0x10b7e0:16,0x10b7d8:32,0x10b7b8:48,0x10b7f0:64,0x5eab20:80,0x10b7c0:96,0x10b7c8:112,0x10b7a8:128,0x10b220:144}
for rva,offset in api.items():u.mem_write(base+rva,struct.pack('<Q',trap+offset))
allowed=[(0xb0b8,0xb1d6),(0xb248,0xb36f),(0xb270c,0xb2732)]
entries=collections.Counter();events=[];c={};ti=ri=0;returned=False
def reg(n):return u.reg_read(getattr(X,'UC_X86_REG_'+n.upper()))
def setreg(n,v):u.reg_write(getattr(X,'UC_X86_REG_'+n.upper()),v)
def put(rva,fmt,*v):u.mem_write(base+rva,struct.pack(fmt,*v))
def get(rva,fmt):return struct.unpack(fmt,u.mem_read(base+rva,struct.calcsize(fmt)))[0]
def signed(v,n=64):return (v+(1<<(n-1)))%(1<<n)-(1<<(n-1))
def ret(value):
 sp=reg('rsp');pc=struct.unpack('<Q',u.mem_read(sp,8))[0];setreg('rax',value&((1<<64)-1));setreg('rsp',sp+8);setreg('rip',pc)
def text(ptr,n):return bytes(u.mem_read(ptr,n)).split(b'\0')[0].hex()
def hook(uc,pc,size,_):
 global returned,ti,ri
 rva=pc-base
 if pc==trap:returned=True;uc.emu_stop();return
 if rva in [0xb0b8,0xb248,0xb270c]:entries[hex(rva)]+=1
 off=pc-trap
 if off==16:
  events.append(f"startup:{reg('rcx')&65535}");uc.mem_write(reg('rdx'),struct.pack('<H',c['version']));ret(c['startup']);return
 if off==32:
  events.append(f"socket:{reg('rcx')}:{reg('rdx')}:{reg('r8')}");ret(c['socket_result']);return
 if off==48:
  val=struct.unpack('<I',uc.mem_read(reg('r8'),4))[0];events.append(f"ioctl:{reg('rcx')}:{reg('rdx')&0xffffffff}:{val}");ret(c['ioctl']);return
 if off==64:
  events.append(f"pton:{reg('rcx')}:{text(reg('rdx'),64)}");uc.mem_write(reg('r8'),c['ip_bytes']);ret(c['pton']);return
 if off==80:events.append('port:'+text(reg('rcx'),32));ret(c['port_result']);return
 if off==96:
  val=reg('rcx')&65535;events.append(f'htons:{val}');ret(((val>>8)|(val<<8))&65535);return
 if off==112:
  i=ri;ri+=1;assert i<len(c['receives']),'receive inputs exhausted'
  from_ptr,len_ptr=struct.unpack('<QQ',uc.mem_read(reg('rsp')+0x28,16));length=struct.unpack('<I',uc.mem_read(len_ptr,4))[0]
  events.append(f"receive:{reg('rcx')}:{reg('r8')}:{reg('r9')}:{length}");assert reg('r8')==1024 and length==16
  uc.mem_write(from_ptr,bytes((0x70+i*19+j)&255 for j in range(16)));uc.mem_write(len_ptr,struct.pack('<I',8));n=c['receives'][i][0]
  if n>0:uc.mem_write(reg('rdx'),bytes((0x21+i*29+j*17)&255 for j in range(n)))
  ret(n);return
 if off==128:events.append(f"error:{c['receives'][ri-1][1]}");ret(c['receives'][ri-1][1]);return
 if off==144:
  assert ti<len(c['times']),'clock inputs exhausted';value=c['times'][ti];ti+=1;events.append(f'counter:{value}');uc.mem_write(reg('rcx'),struct.pack('<q',value));ret(1);return
 if off==160:
  n=reg('rdx')&0xffffffff;events.append(f"parse:{n}:{get(0x28dc86,'B')}:{bytes(uc.mem_read(reg('rcx'),n)).hex()}");ret(c['parser']);return
 assert any(lo<=rva<hi for lo,hi in allowed),hex(pc)
u.hook_add(U.UC_HOOK_CODE,hook)
def original(case):
 global c,ti,ri,returned,events
 c=case;ti=ri=0;returned=False;events=[]
 put(0x209108,'Q',c['socket']);put(0x28dc86,'B',c['awaiting']);put(0x28dcf8,'qqi',c['sent_at'],c['interval'],c['received']);put(0x28f020,'q',c['divisor'])
 u.mem_write(base+0x28dd10,c['bytes']);u.mem_write(base+0x28e110,c['destination']);u.mem_write(base+0x28e120,c['source']);u.mem_write(arg,c['ip']);u.mem_write(arg+64,c['port'])
 for n in ['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:setreg(n,0)
 sp=stack+0x80008;setreg('rsp',sp);setreg('eflags',0x202);u.mem_write(sp,struct.pack('<Q',trap)+b'\0'*128)
 setreg('rcx',arg if c['mode']==0 else c['wait']);setreg('rdx',arg+64 if c['mode']==0 else trap+160)
 u.emu_start(base+[0xb0b8,0xb248,0xb270c][c['mode']],0,count=100000);assert returned,hex(reg('rip'))
 return {'return':signed(reg('rax'),64 if c['mode']==2 else 32),'socket':get(0x209108,'Q'),'awaiting':get(0x28dc86,'B'),'sent_at':get(0x28dcf8,'q'),'interval':get(0x28dd00,'q'),'received':get(0x28dd08,'i'),'bytes':bytes(u.mem_read(base+0x28dd10,1024)).hex(),'destination':bytes(u.mem_read(base+0x28e110,16)).hex(),'source':bytes(u.mem_read(base+0x28e120,16)).hex(),'events':events.copy()}
rng=random.Random(0x4447504e)
def default(mode):return {'mode':mode,'wait':0,'awaiting':1,'socket':0x123456789,'sent_at':0,'interval':0,'received':173,'bytes':rng.randbytes(1024),'destination':rng.randbytes(16),'source':rng.randbytes(16),'divisor':10000,'startup':0,'version':0x202,'socket_result':0x12345678,'ioctl':0,'pton':1,'port_result':12345,'parser':0,'ip_bytes':rng.randbytes(4),'ip':b'127.0.0.1\0'.ljust(64,b'\0'),'port':b'12345\0'.ljust(32,b'\0'),'times':[],'receives':[]}
cases=[]
for n in range(128):
 c=default(0);c.update(awaiting=rng.choice([0,1,255]),sent_at=rng.randrange(-1000000,1000000),interval=rng.randrange(-1000000,1000000),startup=rng.choice([0,0,0,10093]),version=rng.choice([0x202,0x202,0x201,0x102,0x302]),socket_result=rng.choice([0,17,0x123456789,(1<<64)-1]),ioctl=rng.choice([0,0,1,-1]),pton=rng.choice([-1,0,1,1]),port_result=rng.choice([-1,0,1,65535,65536,0x7fffffff,-2147483648]));cases.append(c)
# Deliberate all-success variants guarantee each endpoint conversion and reset path.
for value in [-2147483648,-65536,-1,0,1,65535,65536,2147483647]:
 c=default(0);c['port_result']=value;cases.append(c)
for n in range(160):
 c=default(2);c['divisor']=rng.choice([1,3,10000,1000000,-10000]);c['times']=[rng.choice([0,1,-1,2**63-1,-2**63,rng.randrange(-2**63,2**63)])];cases.append(c)
for wait in [0,1,2,255]:
 for awaiting in [0,1,2,255]:
  for pattern in range(11):
   for parser in [-2147483648,-1,0,1,2147483647]:
    c=default(1);c.update(wait=wait,awaiting=awaiting,parser=parser)
    if pattern==0:c.update(interval=200,times=[100,200],receives=[(7,0)])
    elif pattern==1:c.update(interval=200,times=[200,200],receives=[(1024,0)])
    elif pattern==2:c.update(interval=-1,times=[0,0],receives=[(1,0)])
    elif pattern==3:c.update(times=[499999,500000,500001],receives=[(-1,10035)]*3)
    elif pattern==4:c.update(times=[500000],receives=[(-1,10035),(16,0)])
    elif pattern==5:c.update(times=[500001],receives=[(-1,10035)])
    elif pattern==6:c.update(receives=[(-1,10054)])
    elif pattern==7:c.update(receives=[(0,10054)])
    elif pattern==8:c.update(times=[0],receives=[(0,10035),(31,0)])
    elif pattern==9:c.update(interval=200,times=[200,50,199,200],receives=[(127,0)])
    else:c.update(sent_at=-2**63,interval=0,times=[-2**63],receives=[(-1,10035),(511,0)])
    cases.append(c)
lib=C.CDLL(str(a.probe));probe=lib.datagram_probe;probe.argtypes=[C.c_void_p,C.c_size_t,C.c_void_p,C.c_size_t];probe.restype=C.c_int;output=C.create_string_buffer(65536)
rows=[];failures=[];total_events=0
for index,c in enumerate(cases):
 binary=struct.pack('<I3BQqqi',0x4447504e,c['mode'],c['wait'],c['awaiting'],c['socket'],c['sent_at'],c['interval'],c['received'])+c['bytes']+c['destination']+c['source']+struct.pack('<qiHQiiii',c['divisor'],c['startup'],c['version'],c['socket_result'],c['ioctl'],c['pton'],c['port_result'],c['parser'])+c['ip_bytes']+c['ip']+c['port']+struct.pack('<I',len(c['times']))+b''.join(struct.pack('<q',v) for v in c['times'])+struct.pack('<I',len(c['receives']))+b''.join(struct.pack('<ii',*v) for v in c['receives'])
 data=C.create_string_buffer(binary);rc=probe(data,len(binary),output,len(output));assert rc==0,(index,rc,output.value.decode(errors='replace'))
 actual=json.loads(output.value);expected=original(c);ok=actual==expected;total_events+=len(expected['events']);rows.append({'id':index,'mode':c['mode'],'match':ok})
 if not ok:
  failures.append({'id':index,'different_keys':[k for k in actual if actual[k]!=expected[k]],'actual':actual,'expected':expected});(a.output/f'{index}.bin').write_bytes(binary)
  if len(failures)>=3:break
 if index%200==0:print('cases',index+1,'mismatches',len(failures),flush=True)
files=[p for p in pathlib.Path(__file__).parent.iterdir() if p.is_file()];files+=[pathlib.Path(__file__).parents[1]/'device_movement/device_movement.hpp']
report={'status':'FAIL' if failures else 'PASS','cases':len(rows),'planned_cases':len(cases),'mismatches':len(failures),'events':total_events,'state_buffer_bytes_compared':len(rows)*1056,'modes':dict(collections.Counter(row['mode'] for row in rows)),'original_function_entries':dict(entries),'execution_vm':socket.gethostname(),'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'source_identity':{p.relative_to(pathlib.Path(__file__).parents[1]).as_posix():hashlib.sha256(p.read_bytes()).hexdigest() for p in files},'boundaries':['Winsock API calls','atoi callback','QueryPerformanceCounter','device reply parser'],'whole_application':False,'physical_device':False}
for name,obj in [('runs.json',rows),('failures.json',failures),('verification-datagram.json',report)]:
 (a.output/name).write_text(json.dumps(obj,indent=2)+'\n',encoding='utf-8',newline='\n')
print(json.dumps({k:v for k,v in report.items() if k!='source_identity'}),flush=True)
if failures:raise SystemExit(1)
