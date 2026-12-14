"""EB2 8484 history fallback, narrow validators and serial comparator."""
import argparse,collections,ctypes as C,datetime,hashlib,json,pathlib,random,re,socket,struct,sys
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
u.mem_write(base,raw);u.mem_write(trap,b'\xcc'*4096);u.mem_write(base+0x5eab20,struct.pack('<Q',trap+32))
allowed=[(0x8380,0x83d0),(0x8484,0x8694),(0xb5334,0xb53f0),(0xb5584,0xb5610)]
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
 if rva in [0x8380,0x8484,0xb5334,0xb5584]:entries[hex(rva)]+=1
 if pc==trap+16:
  events.append('connect:'+':'.join(data(reg(n)).hex() for n in ['rcx','rdx','r8']));value=c['second_result'] if attempts else c['first_result'];attempts+=1;ret(value);return
 if pc==trap+32:
  m=re.match(rb'\s*([+-]?\d+)',data(reg('rcx')));value=int(m[1]) if m else 0;assert -2**31<=value<2**31;ret(value);return
 if rva==0xb2580:
  key=data(reg('rcx')).decode('ascii');assert reg('r8')==33 and reg('r9')&255==1
  events.append('read:'+key+':33:1')
  if c['found']:uc.mem_write(reg('rdx'),c['history'])
  ret(c['found']);return
 if rva==0xb2654:
  key=data(reg('rcx')).decode('ascii');assert reg('r8')==33;events.append('write:'+key+':'+bytes(uc.mem_read(reg('rdx'),33)).hex());ret(c['write_success']);return
 if rva==0x109be0:
  b=data(reg('rdx'))+b'\0';assert len(b)<=64;uc.mem_write(reg('rcx'),b);ret(reg('rcx'));return
 if rva==0x109cb0:
  left,right=data(reg('rcx')),data(reg('rdx'));ret((left>right)-(left<right));return
 assert any(lo<=rva<hi for lo,hi in allowed),hex(pc)
u.hook_add(U.UC_HOOK_CODE,hook)
def original(case):
 global c,events,returned,attempts
 c=case;events=[];returned=False;attempts=0
 for n in ['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:setreg(n,0)
 sp=stack+0x80008;setreg('rsp',sp);setreg('eflags',0x202);u.mem_write(sp,struct.pack('<Q',trap)+bytes(128));u.mem_write(sp-0x68,c['scratch_read']);u.mem_write(sp-0x40,c['scratch_write'])
 u.mem_write(arg,c['ip']+c['port']+c['credential']);u.mem_write(arg+512,b'kmbox_history_catbox\0');u.mem_write(base+0x28e208,c['saved']);u.mem_write(base+0x28e230,c['fields'])
 mode=c['mode'];entry=0x8484
 if mode==0:
  setreg('rdx',trap+16);setreg('r8',arg+512);setreg('r9',arg);u.mem_write(sp+0x28,struct.pack('<QQ',arg+64,arg+128))
 elif mode in [1,4]:entry=0xb5334;setreg('rcx',arg if mode==1 else 0)
 elif mode in [2,5]:entry=0xb5584;setreg('rcx',arg+64 if mode==2 else 0)
 else:entry=0x8380;setreg('rcx',arg);setreg('rdx',arg+64)
 u.emu_start(base+entry,0,count=100000);assert returned,hex(reg('rip'))
 result=C.c_int32(reg('rax')).value if mode==3 else reg('rax')&255
 return {'return':result,'saved':bytes(u.mem_read(base+0x28e208,33)).hex(),'fields':bytes(u.mem_read(base+0x28e230,62)).hex(),'events':events.copy()}
rng=random.Random(0x48495354)
def record(ip=b'192.168.3.7',port=b'2222',credential=b'12345678',flag=1):
 b=bytearray(rng.randbytes(33));b[0]=flag
 for offset,size,text in [(2,16,ip),(18,6,port),(24,9,credential)]:assert len(text)<size;b[offset:offset+len(text)+1]=text+b'\0'
 return bytes(b)
def default(mode=0):return dict(mode=mode,first_result=-1,second_result=1,found=1,write_success=1,ip=b'192.168.2.6'.ljust(64,b'\0'),port=b'1234'.ljust(64,b'\0'),credential=b'AB12CD34'.ljust(16,b'\0'),history=record(),saved=rng.randbytes(33),fields=rng.randbytes(62),scratch_read=rng.randbytes(33),scratch_write=rng.randbytes(33))
cases=[]
for ip in [b'192.168.2.6',b'',b'01.2.3.4',b'255.255.255.255']:
 for port in [b'1234',b'0',b'0123',b'65535']:
  for first in [-6,-1,0,1,2]:
   for pattern in range(12):
    c=default();c.update(ip=ip.ljust(64,b'\0'),port=port.ljust(64,b'\0'),first_result=first)
    if pattern==1:c['found']=0
    if pattern==2:c['history']=record(flag=0)
    if pattern==3:c['history']=record(ip=b'256.1.2.3')
    if pattern==4:c['history']=record(ip=ip,port=port,credential=b'AB12CD34')
    if pattern==5:c['second_result']=-2
    if pattern==6:c['second_result']=0
    if pattern==7:c['history']=record(port=b'0')
    if pattern==8:c['write_success']=0
    if pattern==9:c['history']=record(credential=b'A\x80B\x01~')
    if pattern==10:c['history']=record(port=b'\x80123')
    if pattern==11:c['history']=record(flag=255)
    cases.append(c)
ips=[b'',b'0.0.0.0',b'255.255.255.255',b'256.1.2.3',b'01.2.3.4',b'1.2.3.',b'1..2.3',b'1.2.3.4.',b'1.2.3.4.5',b'1.2.3.4 ']
ports=[b'',b'0',b'1',b'9',b'01',b'65535',b'65536',b'99999',b'100000',b'123456',b'-1',b'+1']
ips += [b'1.2.3.'+bytes([v]) for v in range(1,256)]
ports += [b'1'+bytes([v])+b'2' for v in range(1,256)]
for mode,inputs,field in [(1,ips,'ip'),(2,ports,'port')]:
 for value in inputs:c=default(mode);c[field]=value.ljust(64,b'\0');cases.append(c)
for left in [b'0',b'1',b'7',b'09',b'10',b'123',b'-1',b'+2',b' 5',b'xyz']:
 for right in [b'0',b'1',b'7',b'09',b'10',b'123',b'-1',b'+2',b' 5',b'xyz']:
  c=default(3);c.update(ip=(b'\\\\.\\COM'+left).ljust(64,b'\0'),port=(b'\\\\.\\COM'+right).ljust(64,b'\0'));cases.append(c)
cases.extend([default(4),default(5)])
lib=C.CDLL(str(a.probe));probe=lib.device_history_probe;probe.argtypes=[C.c_void_p,C.c_size_t,C.c_void_p,C.c_size_t];probe.restype=C.c_int;out=C.create_string_buffer(65536);rows=[];failures=[];total_events=0
for index,c in enumerate(cases):
 binary=struct.pack('<IiiBB',c['mode'],c['first_result'],c['second_result'],c['found'],c['write_success'])+c['ip']+c['port']+c['credential']+c['history']+c['saved']+c['fields']+c['scratch_read']+c['scratch_write']
 buf=C.create_string_buffer(binary);rc=probe(buf,len(binary),out,len(out));assert rc==0,(index,rc);actual=json.loads(out.value)
 try:expected=original(c)
 except Exception as exc:
  (a.output/'execution-error.json').write_text(json.dumps({'index':index,'pc':hex(reg('rip')),'error':str(exc),'events':events},indent=2),encoding='utf8');raise
 ok=actual==expected;rows.append({'id':index,'mode':c['mode'],'match':ok,'result':expected['return']});total_events+=len(expected['events'])
 if not ok:
  failures.append({'id':index,'different_keys':[k for k in actual if actual[k]!=expected[k]],'actual':actual,'expected':expected});(a.output/f'{index}.bin').write_bytes(binary)
  if len(failures)>=3:break
 if index%200==0:print('cases',index+1,'mismatches',len(failures),flush=True)
root=pathlib.Path(__file__).parents[1];files=[f for n in ['device_history','device_connection'] for f in (root/n).iterdir() if f.is_file()]+[root/'device_movement/device_movement.hpp']
report={'status':'FAIL' if failures else 'PASS','cases':len(rows),'planned_cases':len(cases),'mismatches':len(failures),'events':total_events,'modes':dict(collections.Counter(r['mode'] for r in rows)),'original_function_entries':dict(entries),'execution_vm':socket.gethostname(),'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'source_identity':{f.relative_to(root).as_posix():hashlib.sha256(f.read_bytes()).hexdigest() for f in files},'boundaries':['registry read/write results','device-connect return values','CRT strcpy/strcmp and atoi','explicit incoming stack tails'],'original_validators_and_history_flow_executed':True,'whole_application':False,'physical_device':False}
for name,obj in [('runs.json',rows),('failures.json',failures),('verification-device-history.json',report)]:
 (a.output/name).write_text(json.dumps(obj,indent=2)+'\n',encoding='utf8',newline='\n')
print(json.dumps({k:v for k,v in report.items() if k!='source_identity'}),flush=True)
if failures:raise SystemExit(1)
