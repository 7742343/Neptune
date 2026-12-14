"""EB2 BAF8 handshake, classification and binding versus source. APIs are explicit inputs."""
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
api={0x10b7e0:16,0x10b7d8:32,0x10b7b8:48,0x10b7f0:64,0x5eab20:80,0x10b7c0:96,0x10b7c8:112,0x10b7a8:128,0x10b220:144,0x10b7d0:160,0x10b7b0:176}
for rva,offset in api.items():u.mem_write(base+rva,struct.pack('<Q',trap+offset))
allowed=[(0xbaf8,0xc30d),(0xb9e0,0xba1a),(0xb0b8,0xb1d6),(0xb248,0xb36f),(0xb1f28,0xb1f95),(0x8454,0x8483),(0xab9c,0xac2b),(0xbad4,0xbaf5),(0xb5a8,0xb69c),(0xab798,0xb1510),(0xb270c,0xb2732),(0x109d30,0x109dd8),(0x1099c0,0x109a87),(0x109df0,0x109f7c)]
c={};events=[];returned=False;opens=sends=ticks=0;request=b'';entries=collections.Counter()
def reg(n):return u.reg_read(getattr(X,'UC_X86_REG_'+n.upper()))
def setreg(n,v):u.reg_write(getattr(X,'UC_X86_REG_'+n.upper()),v)
def put(rva,fmt,*v):u.mem_write(base+rva,struct.pack(fmt,*v))
def get(rva,fmt):return struct.unpack(fmt,u.mem_read(base+rva,struct.calcsize(fmt)))[0]
def txt(ptr):return bytes(u.mem_read(ptr,128)).split(b'\0')[0].decode('ascii')
def wide(ptr):
 data=bytearray()
 for i in range(4096):
  unit=bytes(u.mem_read(ptr+i*2,2))
  if unit==b'\0\0':return data.hex()
  data.extend(unit)
 raise AssertionError('unterminated text')
def state():return f"{get(0x28dc94,'H')}:{get(0x28dc86,'B')}:{get(0x28dd08,'i')}:{get(0x28dd00,'q')}"
def ret(value):
 sp=reg('rsp');dest=struct.unpack('<Q',u.mem_read(sp,8))[0];setreg('rax',value&((1<<64)-1));setreg('rsp',sp+8);setreg('rip',dest)
identified=set(struct.unpack_from('<13Q',raw,0x113a10))
def hook(uc,pc,size,_):
 global returned,opens,sends,ticks,request
 rva=pc-base
 if pc==trap:returned=True;uc.emu_stop();return
 if rva in [0xbaf8,0xb0b8,0xb248,0xc158,0xc220,0xc1a4,0xc1e0,0xc268,0xc2d0,0xc2a4,0xbad4,0x8454,0xab9c,0xb5a8]:entries[hex(rva)]+=1
 off=pc-trap
 if off==16:
  assert reg('rcx')==0x202;opens+=1;events.append(f'open:{opens}:'+state());uc.mem_write(reg('rdx'),struct.pack('<H',0x202));ret(1 if opens==c['open_fail'] else 0);return
 if off==32:assert (reg('rcx'),reg('rdx'),reg('r8'))==(2,2,17);events.append('socket:'+str(opens));ret(0x2eb0+opens);return
 if off==48:events.append('ioctl');ret(0);return
 if off==64:events.append('pton:'+txt(reg('rdx')));uc.mem_write(reg('r8'),socket.inet_aton(txt(reg('rdx'))));ret(1);return
 if off==80:ret(int(txt(reg('rcx'))));return
 if off==96:v=reg('rcx')&65535;ret(int.from_bytes(v.to_bytes(2,'little'),'big'));return
 if off==112:
  i=sends-1;events.append(f'receive:{i}:'+state())
  if c['receive_fail']==i and c['receive_kind']==0:ret(-1);return
  data=bytearray(request[:16]);length=16
  if c['receive_fail']==i:
   if c['receive_kind']==1:data[8]^=1
   if c['receive_kind']==2:data[:4]=bytes(4);length=4
  uc.mem_write(reg('rdx'),bytes(data[:length]));ret(length);return
 if off==128:events.append('error:10061');ret(10061);return
 if off==144:ticks+=100000;events.append('counter:'+str(ticks));uc.mem_write(reg('rcx'),struct.pack('<q',ticks));ret(1);return
 if off==160:
  i=sends;sends+=1;request=bytes(uc.mem_read(reg('rdx'),reg('r8')));events.append(f'send:{i}:'+request.hex()+':'+state());ret(-1 if c['send_fail']==i else len(request));return
 if off==176:events.append('close:'+str(reg('rcx'))+':'+state());ret(0);return
 if rva==0x109620:
  assert reg('rcx')==base+0x28e140 and reg('rdx')==0 and reg('r8')==56;uc.mem_write(reg('rcx'),bytes(56));ret(reg('rcx'));return
 if rva==0xfec70:
  n=reg('r8');lhs=bytes(uc.mem_read(reg('rcx'),n)).lower();rhs=bytes(uc.mem_read(reg('rdx'),n)).lower();ret((lhs>rhs)-(lhs<rhs));return
 if rva==0xb1ab0:events.append('adapter:'+txt(reg('rcx'))+':'+str(reg('r8')));uc.mem_write(reg('rdx'),c['description']);uc.mem_write(reg('r9'),struct.pack('<Q',c['speed']));ret(c['adapter_found']);return
 if rva==0xb1cb8:events.append('owner:'+txt(reg('rcx'))+':'+str(reg('rdx')&65535));ret(c['owner']);return
 if rva==0xb51c4:events.append('match:'+str(reg('rcx'))+':'+str(reg('rdx')));ret(c['match1'] if reg('rdx')==0x785d7c86 else c['match2']);return
 if rva==0xb5288:events.append('find:'+str(reg('rcx')));ret(c['find']);return
 if rva==0xa77a0:events.append('toast:'+wide(reg('rcx'))+(':'+txt(reg('rdx')) if reg('rcx') in identified else '')+':'+state());ret(0);return
 if rva==0xa918c:events.append('message:'+str(reg('rcx')&255)+':'+wide(reg('rdx'))+':'+state());ret(0);return
 assert any(lo<=rva<hi for lo,hi in allowed),hex(pc)
u.hook_add(U.UC_HOOK_CODE,hook)
def original(case):
 global c,events,returned,opens,sends,ticks,request
 c=case;events=[];returned=False;opens=sends=ticks=0;request=b''
 u.mem_write(arg,c['ip']+c['port']+c['uuid']);u.mem_write(base+0x28e130,c['packet']);put(0x28dd0c,'I',c['mask']);put(0x28dc86,'B',c['awaiting']);put(0x28dd08,'i',c['received']);put(0x28dcf8,'qq',0,c['interval']);put(0x209108,'Q',2**64-1);put(0x209450,'Q',2**64-1);put(0x28e1f8,'Q',0);put(0x28dc87,'B',0);put(0x28f020,'q',10000)
 put(0x28dc92,'BBH',0,0,0x700);put(0x28e2d8,'I',0);put(0x28eff4,'I',c['language']);put(0x2e81f0,'B',c['notification_pending']);u.mem_write(base+0x28e2e0,b'\xa5'*(13*256));u.mem_write(base+0x28e270,bytes(104));put(0x28dcb8,'7Q',base+0xb370,*([base+0xc3c4]*6))
 for n in ['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:setreg(n,0)
 sp=stack+0x80008;setreg('rsp',sp);setreg('eflags',0x202);u.mem_write(sp,struct.pack('<Q',trap)+bytes(128));setreg('rcx',arg);setreg('rdx',arg+16);setreg('r8',arg+24)
 try:u.emu_start(base+0xbaf8,0,count=2000000)
 except Exception as exc:
  q={'index':index,'pc':hex(reg('rip')),'bytes':bytes(u.mem_read(reg('rip'),16)).hex(),'events':events,'error':str(exc)};(a.output/'execution-error.json').write_text(json.dumps(q,indent=2),encoding='utf8');print(json.dumps(q),flush=True);raise
 assert returned,hex(reg('rip'))
 bound=list(struct.unpack('<7Q',u.mem_read(base+0x28dcb8,56)))==[base+x for x in [0xc14c,0xc220,0xc1a4,0xc1e0,0xc268,0xc2d0,0xc310]]
 return {'return':C.c_int32(reg('rax')).value,'status':get(0x28dc94,'H'),'connected':get(0x28dc92,'B'),'buffer_index':get(0x28e2d8,'I'),'buffers':bytes(u.mem_read(base+0x28e2e0,13*256)).hex(),'bound':int(bound),'socket':get(0x209108,'Q'),'awaiting':get(0x28dc86,'B'),'received':get(0x28dd08,'i'),'sent_at':get(0x28dcf8,'q'),'interval':get(0x28dd00,'q'),'packet':bytes(u.mem_read(base+0x28e130,72)).hex(),'mask':get(0x28dd0c,'I'),'events':events.copy()}
rng=random.Random(0x4e4c504e)
def default():return dict(language=0,open_fail=-1,send_fail=-1,receive_fail=-1,receive_kind=0,adapter_found=0,match1=0,match2=0,notification_pending=0,owner=0,find=0,speed=100000000,ip=b'192.168.2.66'.ljust(16,b'\0'),port=b'1234'.ljust(8,b'\0'),uuid=b'AB12CD34'.ljust(32,b'\0'),description=b'Generic ethernet'.ljust(64,b'\0'),packet=rng.randbytes(72),mask=rng.getrandbits(32),awaiting=255,received=37,interval=1337)
cases=[]
for language in range(13):
 for pattern in range(30):
  c=default();c['language']=language
  if pattern==1:c['uuid']=b'123'.ljust(32,b'\0')
  if pattern in [2,3]:c['open_fail']=pattern-1
  if 4<=pattern<12:c['send_fail']=pattern-4
  if 12<=pattern<20:c['receive_fail']=pattern-12;c['receive_kind']=0
  if 20<=pattern<28:c['receive_fail']=pattern-20;c['receive_kind']=1
  if pattern==28:c.update(ip=b'192.168.2.188'.ljust(16,b'\0'),port=b'1000'.ljust(8,b'\0'),uuid=b'25ABDBB2'.ljust(32,b'\0'))
  if pattern==29:c.update(receive_fail=7,receive_kind=2)
  cases.append(c)
 for description in ['Remote NDIS based Internet Sharing Device','UsbNcm Host Device','USB2.0 Ethernet Adapter','USB 2.0 Ethernet Adapter','Generic ethernet']:
  for pattern in range(14):
   c=default();c.update(language=language,adapter_found=1,description=description.encode().ljust(64,b'\0'))
   if pattern==1:c['notification_pending']=1
   if pattern==2:c.update(owner=321,match1=1)
   if pattern==3:c.update(owner=321,match2=1)
   if pattern==4:c.update(owner=321,find=789)
   if pattern==5:c.update(owner=321)
   if pattern==6:c.update(speed=1000000000)
   if pattern==7:c.update(receive_fail=7,receive_kind=1)
   if pattern==8:c.update(ip=b'192.168.2.188'.ljust(16,b'\0'),port=b'1000'.ljust(8,b'\0'),uuid=b'25abdbb2'.ljust(32,b'\0'))
   if pattern==9:c.update(port=b'6666'.ljust(8,b'\0'),uuid=b'66666666'.ljust(32,b'\0'),speed=1000000000)
   if pattern==10:c.update(send_fail=7,speed=1000000000)
   if pattern==11:c.update(send_fail=6)
   if pattern==12:c.update(receive_fail=6,receive_kind=0)
   if pattern==13:c.update(receive_fail=7,receive_kind=2)
   cases.append(c)
lib=C.CDLL(str(a.probe));probe=lib.network_link_probe;probe.argtypes=[C.c_void_p,C.c_size_t,C.c_void_p,C.c_size_t];probe.restype=C.c_int;out=C.create_string_buffer(65536);rows=[];failures=[];total_events=0
for index,c in enumerate(cases):
 binary=struct.pack('<II4i4BIIQ',0x4e4c504e,c['language'],c['open_fail'],c['send_fail'],c['receive_fail'],c['receive_kind'],c['adapter_found'],c['match1'],c['match2'],c['notification_pending'],c['owner'],c['find'],c['speed'])+c['ip']+c['port']+c['uuid']+c['description']+c['packet']+struct.pack('<IBiq',c['mask'],c['awaiting'],c['received'],c['interval'])
 buf=C.create_string_buffer(binary);rc=probe(buf,len(binary),out,len(out));assert rc==0,(index,rc);actual=json.loads(out.value);expected=original(c);ok=actual==expected;rows.append({'id':index,'match':ok,'status':expected['status'],'result':expected['return']});total_events+=len(expected['events'])
 if not ok:
  failures.append({'id':index,'different_keys':[k for k in actual if actual[k]!=expected[k]],'actual':actual,'expected':expected});(a.output/f'{index}.bin').write_bytes(binary)
  if len(failures)>=3:break
 if index%100==0:print('cases',index+1,'mismatches',len(failures),flush=True)
root=pathlib.Path(__file__).parents[1];files=[p for name in ['device_network_link','device_kmnet','device_datagram','device_movement','device_host_info','process_lookup'] for p in (root/name).iterdir() if p.is_file()]
report={'status':'FAIL' if failures else 'PASS','cases':len(rows),'planned_cases':len(cases),'mismatches':len(failures),'events':total_events,'status_values':dict(collections.Counter(r['status'] for r in rows)),'return_values':dict(collections.Counter(r['result'] for r in rows)),'original_function_entries':dict(entries),'execution_vm':socket.gethostname(),'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'source_identity':{p.relative_to(root).as_posix():hashlib.sha256(p.read_bytes()).hexdigest() for p in files},'boundaries':['Winsock and QPC inputs','already recovered network topology/process query results','notification/message producer','CRT memset and ASCII-only strnicmp'],'original_packet_producers_and_reply_parser_executed':True,'whole_application':False,'physical_device':False}
for name,obj in [('runs.json',rows),('failures.json',failures),('verification-network-link.json',report)]:
 (a.output/name).write_text(json.dumps(obj,indent=2)+'\n',encoding='utf8',newline='\n')
print(json.dumps({k:v for k,v in report.items() if k!='source_identity'}),flush=True)
if failures:raise SystemExit(1)
