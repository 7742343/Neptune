"""EB2-only original KmNet packet producers, send lifecycle and reply parser."""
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
starts=[0xc158,0xc1a4,0xc1e0,0xc220,0xc268,0xc2a4,0xc2d0,0xbad4,0xb1f28,0x8454]
allowed=[(0xc158,0xc30d),(0xbad4,0xbaf5),(0xb1f28,0xb1f95),(0x8454,0x8483),(0xab9c,0xac01),(0xb270c,0xb2732)]
for rva,off in [(0x10b7d0,16),(0x10b220,32)]:u.mem_write(base+rva,struct.pack('<Q',trap+off))
entries=collections.Counter();events=[];c={};returned=False
def reg(n):return u.reg_read(getattr(X,'UC_X86_REG_'+n.upper()))
def setreg(n,v):u.reg_write(getattr(X,'UC_X86_REG_'+n.upper()),v)
def put(rva,fmt,*v):u.mem_write(base+rva,struct.pack(fmt,*v))
def get(rva,fmt):return struct.unpack(fmt,u.mem_read(base+rva,struct.calcsize(fmt)))[0]
def signed(v,n=64):return (v+(1<<(n-1)))%(1<<n)-(1<<(n-1))
def ret(value):
 sp=reg('rsp');pc=struct.unpack('<Q',u.mem_read(sp,8))[0];setreg('rax',value&((1<<64)-1));setreg('rsp',sp+8);setreg('rip',pc)
def hook(uc,pc,size,_):
 global returned
 rva=pc-base
 if pc==trap:returned=True;uc.emu_stop();return
 if rva in starts+[0xab9c,0xb270c]:entries[hex(rva)]+=1
 if pc==trap+16:
  to,size=struct.unpack('<QI',uc.mem_read(reg('rsp')+0x28,12));n=reg('r8')&0xffffffff
  events.append(f"send:{reg('rcx')}:{n}:{reg('r9')}:{size}:{bytes(uc.mem_read(reg('rdx'),n)).hex()}:{bytes(uc.mem_read(to,size)).hex()}:{get(0x28dcf8,'q')}:{get(0x28dc86,'B')}");ret(c['send_result']);return
 if pc==trap+32:events.append(f"counter:{c['ticks']}");uc.mem_write(reg('rcx'),struct.pack('<q',c['ticks']));ret(1);return
 if rva==0x109620:
  assert reg('rcx')==base+0x28e140 and reg('rdx')==0 and reg('r8')==56
  uc.mem_write(reg('rcx'),bytes(56));ret(reg('rcx'));return
 assert any(lo<=rva<hi for lo,hi in allowed),hex(pc)
u.hook_add(U.UC_HOOK_CODE,hook)
def original(case):
 global c,returned,events
 c=case;returned=False;events=[]
 u.mem_write(base+0x28e130,c['packet']);put(0x28dd0c,'I',c['mask']);put(0x28dc86,'B',c['awaiting']);put(0x28dcf8,'q',c['sent_at']);put(0x209108,'Q',c['socket']);u.mem_write(base+0x28e110,c['destination']);put(0x28f020,'q',c['divisor']);u.mem_write(arg,c['uuid']);u.mem_write(arg+128,c['reply'])
 for n in ['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:setreg(n,0)
 sp=stack+0x80008;setreg('rsp',sp);setreg('eflags',0x202);u.mem_write(sp,struct.pack('<Q',trap)+b'\0'*128)
 x,y=c['x'],c['y']
 if c['mode'] in [0,8]:x,y=arg,c['limit']
 if c['mode']==9:x,y=arg+128,c['length']&0xffffffff
 setreg('rcx',x);setreg('rdx',y);u.emu_start(base+starts[c['mode']],0,count=100000);assert returned,hex(reg('rip'))
 return {'return':reg('rax')&0xffffffff if c['mode']==8 else signed(reg('rax'),32),'packet':bytes(u.mem_read(base+0x28e130,72)).hex(),'mask':get(0x28dd0c,'I'),'awaiting':get(0x28dc86,'B'),'sent_at':get(0x28dcf8,'q'),'events':events.copy()}
rng=random.Random(0x4b4d504e)
uuids=[b'',b'0',b'0x',b'0X',b'0x1234ABCD',b'25ABDBB2',b'66666666',b'fffffffff',b'0x123456789abcdef',b'-1',b' abc',b'123g567',b'12\x8034',b'abcdefABCDEF']
def default(mode):
 packet=bytearray(rng.randbytes(72));struct.pack_into('<I',packet,8,rng.choice([0,1,0x7fffffff,0xffffffff]))
 return {'mode':mode,'packet':bytes(packet),'mask':rng.getrandbits(32),'awaiting':rng.choice([0,1,2,255]),'sent_at':rng.randrange(-2**63,2**63),'socket':rng.getrandbits(64),'destination':rng.randbytes(16),'divisor':rng.choice([1,3,10000,1000000,-10000]),'ticks':rng.randrange(-2**63,2**63),'send_result':rng.choice([-1,-2,0,1,16,72]),'x':rng.choice([0,1,255,256,32767,32768,65535,65536,0xffffffff]),'y':rng.choice([0,1,32767,32768,65535,0xffffffff]),'limit':0,'uuid':rng.choice(uuids).ljust(64,b'\0'),'reply':rng.randbytes(64),'length':16}
cases=[]
for mode in range(8):
 for n in range(128):cases.append(default(mode))
for uuid in uuids:
 for limit in [0,1,2,3,4,8,16,2**64-1]:
  c=default(8);c.update(uuid=uuid.ljust(64,b'\0'),limit=limit);cases.append(c)
for length in [-2147483648,-1,0,1,3,4,5,15,16,17,32,64]:
 for variant in range(8):
  c=default(9);reply=bytearray(c['reply']);c['length']=length
  if variant&1:reply[0:4]=bytes(4)
  if variant&2:reply[8:12]=c['packet'][8:12]
  if variant&4:reply[12:16]=c['packet'][12:16]
  c['reply']=bytes(reply);cases.append(c)
lib=C.CDLL(str(a.probe));probe=lib.kmnet_probe;probe.argtypes=[C.c_void_p,C.c_size_t,C.c_void_p,C.c_size_t];probe.restype=C.c_int;output=C.create_string_buffer(65536)
rows=[];failures=[];total_events=0
for index,c in enumerate(cases):
 binary=struct.pack('<II',0x4b4d504e,c['mode'])+c['packet']+struct.pack('<IBqQ',c['mask'],c['awaiting'],c['sent_at'],c['socket'])+c['destination']+struct.pack('<qqiIIQ',c['divisor'],c['ticks'],c['send_result'],c['x'],c['y'],c['limit'])+c['uuid']+c['reply']+struct.pack('<i',c['length'])
 data=C.create_string_buffer(binary);rc=probe(data,len(binary),output,len(output));assert rc==0,(index,rc)
 actual=json.loads(output.value);expected=original(c);ok=actual==expected;total_events+=len(expected['events']);rows.append({'id':index,'mode':c['mode'],'match':ok})
 if not ok:
  failures.append({'id':index,'different_keys':[k for k in actual if actual[k]!=expected[k]],'actual':actual,'expected':expected});(a.output/f'{index}.bin').write_bytes(binary)
  if len(failures)>=3:break
 if index%200==0:print('cases',index+1,'mismatches',len(failures),flush=True)
root=pathlib.Path(__file__).parents[1];files=[p for name in ['device_kmnet','device_datagram'] for p in (root/name).iterdir() if p.is_file()]+[root/'device_movement/device_movement.hpp']
report={'status':'FAIL' if failures else 'PASS','cases':len(rows),'planned_cases':len(cases),'mismatches':len(failures),'events':total_events,'packet_bytes_compared':len(rows)*72,'modes':dict(collections.Counter(row['mode'] for row in rows)),'original_function_entries':dict(entries),'execution_vm':socket.gethostname(),'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'source_identity':{p.relative_to(root).as_posix():hashlib.sha256(p.read_bytes()).hexdigest() for p in files},'boundaries':['sendto','QueryPerformanceCounter','CRT memset 56-byte clear'],'whole_application':False,'physical_device':False}
for name,obj in [('runs.json',rows),('failures.json',failures),('verification-kmnet.json',report)]:
 (a.output/name).write_text(json.dumps(obj,indent=2)+'\n',encoding='utf-8',newline='\n')
print(json.dumps({k:v for k,v in report.items() if k!='source_identity'}),flush=True)
if failures:raise SystemExit(1)
