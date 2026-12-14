"""EB2 original B1AB0/B1CB8/B51C4 versus recovered source; no network/device changes."""
import argparse,collections,ctypes as C,datetime,hashlib,json,pathlib,random,socket,struct,sys
assert socket.gethostname().upper()=='PC-20260922EB2'
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for n in ['image','probe','output']:p.add_argument('--'+n,type=pathlib.Path,required=True)
a=p.parse_args();a.output.mkdir(exist_ok=False);raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
base,stack,arg,trap,heap=0x140000000,0x7f000000000,0x7e000000000,0x7d000000000,0x7c000000000
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
for addr,size in [(base,(len(raw)+4095)&~4095),(stack,0x100000),(arg,4096),(trap,4096),(heap,16384)]:u.mem_map(addr,size)
u.mem_write(base,raw);u.mem_write(trap,b'\xcc'*4096)
slots=[0x10b7f0,0x10b040,0x10b048,0x10b838,0x10b7e8,0x10b460,0x10b3f8,0x10b1f0]
for i,rva in enumerate(slots):u.mem_write(base+rva,struct.pack('<Q',trap+16*(i+1)))
for i,rva in enumerate([0xeb155,0xeb15b,0xeb161]):
 assert raw[rva:rva+2]==b'\xff\x25';slot=rva+6+struct.unpack_from('<i',raw,rva+2)[0];u.mem_write(base+slot,struct.pack('<Q',trap+16*(i+9)))
starts=[0xb1ab0,0xb1cb8,0xb51c4];allowed=[(0xb1ab0,0xb1cb5),(0xb1cb8,0xb1dec),(0xb51c4,0xb5286),(0xfee90,0xfefe0),(0xeb155,0xeb167)]
c={};events=[];returned=False;process_index=0;entries=collections.Counter();isa_bridge=collections.Counter()
def reg(n):return u.reg_read(getattr(X,'UC_X86_REG_'+n.upper()))
def setreg(n,v):u.reg_write(getattr(X,'UC_X86_REG_'+n.upper()),v)
def ret(v):
 sp=reg('rsp');dest=struct.unpack('<Q',u.mem_read(sp,8))[0];setreg('rax',v&((1<<64)-1));setreg('rsp',sp+8);setreg('rip',dest)
def extra(n):return struct.unpack('<Q',u.mem_read(reg('rsp')+40+n*8,8))[0]
def write(addr,fmt,*v):u.mem_write(addr,struct.pack(fmt,*v))
def hook(uc,pc,size,_):
 global returned,process_index
 rva=pc-base
 if rva==0xfef02:
  assert bytes(uc.mem_read(pc,4))==bytes.fromhex('c5ed750a')
  lhs=reg('ymm2').to_bytes(32,'little');rhs=bytes(uc.mem_read(reg('rdx'),32))
  result=b''.join(b'\xff\xff' if lhs[i:i+2]==rhs[i:i+2] else b'\0\0' for i in range(0,32,2))
  setreg('ymm1',int.from_bytes(result,'little'));setreg('rip',pc+4);isa_bridge['vpcmpeqw']+=1;return
 if rva==0xfef06:
  assert bytes(uc.mem_read(pc,4))==bytes.fromhex('c5fdd7c1')
  value=reg('ymm1').to_bytes(32,'little');setreg('eax',sum((v>>7)<<i for i,v in enumerate(value)));setreg('rip',pc+4);isa_bridge['vpmovmskb']+=1;return
 if rva==0xfef14:
  assert bytes(uc.mem_read(pc,3))==bytes.fromhex('c5f877')
  for i in range(16):setreg('ymm'+str(i),reg('ymm'+str(i))&((1<<128)-1))
  setreg('rip',pc+3);isa_bridge['vzeroupper']+=1;return
 if pc==trap:returned=True;uc.emu_stop();return
 if rva in starts+[0xfee90]:entries[hex(rva)]+=1
 if rva==0xb46f0:
  assert reg('rcx')==16384;events.append('allocate:16384');uc.mem_write(heap,bytes(16384));ret(0 if c['flags']&4 else heap);return
 off=pc-trap
 if off==16:assert reg('rcx')==2;events.append('pton:2');write(reg('r8'),'<I',c['target']);ret(c['pton']);return
 if off==32:
  assert reg('rcx')==2 and reg('rdx')==reg('r8')==0;ptr=reg('r9');events.append('adapters:'+('fill' if ptr else 'query')+':2:0');write(extra(0),'<I',16384)
  if ptr and not c['second']:
   for i,(speed,desc,addresses) in enumerate(c['adapters']):
    p=ptr+i*4096;write(p+8,'<Q',p+4096 if i+1<len(c['adapters']) else 0);write(p+0xb8,'<Q',speed);write(p+0x40,'<Q',p+512);uc.mem_write(p+512,desc.encode('utf-16le')+b'\0\0');write(p+0x18,'<Q',p+1024 if addresses else 0)
    for j,(family,ip,prefix) in enumerate(addresses):
     node=p+1024+j*256;sa=node+128;write(node+8,'<Q',node+256 if j+1<len(addresses) else 0);write(node+0x10,'<QI',sa,16);write(node+0x38,'<B',prefix);write(sa,'<HHI',family,0,ip)
  ret(c['second'] if ptr else c['first']);return
 if off==48:
  ptr=reg('rcx');assert reg('r8')==1 and reg('r9')==2 and extra(0)==1 and extra(1)==0
  events.append('udp:'+('fill' if ptr else 'query')+':1:2:1:0');write(reg('rdx'),'<I',16384)
  if ptr and not c['second']:uc.mem_write(ptr,struct.pack('<I',len(c['udp']))+b''.join(struct.pack('<III',*row) for row in c['udp']))
  ret(c['second'] if ptr else c['first']);return
 if off==64:
  v=reg('rcx')&0xffffffff;events.append('net32:'+str(v));ret(int.from_bytes(v.to_bytes(4,'little'),'big'));return
 if off==80:
  v=reg('rcx')&0xffff;events.append('net16:'+str(v));ret(int.from_bytes(v.to_bytes(2,'little'),'big'));return
 if off==96:
  assert reg('rcx')==reg('rdx')==0 and extra(2)==extra(3)==0;length=reg('r9')&0xffffffff;ptr=extra(0);cap=extra(1)&0xffffffff;events.append('narrow:'+('fill' if ptr else 'query')+f':{length}:{cap}')
  result=c['fill'] if ptr else c['query']
  if ptr and result:
   data=bytes(uc.mem_read(reg('r8'),length*2))[::2];uc.mem_write(ptr,data[:cap])
  ret(length if result<0 else result);return
 if off==112:assert reg('r8')==heap;events.append('release');ret(1);return
 if off==128:assert reg('rcx')==c['snapshot'];events.append('close:'+str(c['snapshot']));ret(1);return
 if off==144:assert reg('rcx')==2 and reg('rdx')==0;events.append('snapshot:2:0');ret(c['snapshot']);return
 if off in [160,176]:
  assert reg('rcx')==c['snapshot'] and struct.unpack('<I',uc.mem_read(reg('rdx'),4))[0]==0x238
  first=off==160;events.append('first' if first else 'next');process_index=0 if first else process_index+1
  if process_index>=len(c['processes']):ret(0);return
  pid,name=c['processes'][process_index];write(reg('rdx')+8,'<I',pid);uc.mem_write(reg('rdx')+0x2c,name.encode('utf-16le')+b'\0\0');ret(1);return
 assert any(lo<=rva<hi for lo,hi in allowed),hex(pc)
u.hook_add(U.UC_HOOK_CODE,hook)
def original(case):
 global c,events,returned,process_index
 c=case;events=[];returned=False;process_index=0;u.mem_write(arg,b'192.168.2.188\0');u.mem_write(arg+64,b'\xa5'*64);write(arg+128,'<Q',c['speed'])
 for n in ['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:setreg(n,0)
 sp=stack+0x80008;setreg('rsp',sp);setreg('eflags',0x202);write(sp,'<Q',trap)
 if c['mode']==0:setreg('rcx',0 if c['flags']&1 else arg);setreg('rdx',0 if c['flags']&2 else arg+64);setreg('r8',c['capacity']);setreg('r9',arg+128)
 if c['mode']==1:setreg('rcx',0 if c['flags']&1 else arg);setreg('rdx',c['port'])
 if c['mode']==2:setreg('rcx',c['pid']);setreg('rdx',c['hash'])
 try:u.emu_start(base+starts[c['mode']],0,count=100000)
 except Exception as exc:
  failure={'index':index,'mode':c['mode'],'pc':hex(reg('rip')),'bytes':bytes(u.mem_read(reg('rip'),16)).hex(),'error':str(exc),'events':events}
  (a.output/'execution-error.json').write_text(json.dumps(failure,indent=2),encoding='utf8');print(json.dumps(failure),flush=True);raise
 assert returned,hex(reg('rip'))
 return {'return':reg('rax')&(0xffffffff if c['mode']==1 else 255),'description':bytes(u.mem_read(arg+64,64)).hex(),'speed':struct.unpack('<Q',u.mem_read(arg+128,8))[0],'events':events.copy()}
rng=random.Random(0x4849504e)
def default(mode):return dict(mode=mode,flags=0,capacity=64,port=1234,pton=1,target=0xbc02a8c0,first=111 if mode==0 else 122,second=0,query=-1,fill=-1,speed=rng.getrandbits(64),snapshot=123,pid=99,hash=0,adapters=[(100000000,'USB adapter',[(2,0x0102a8c0,24)])],udp=[(0xbc02a8c0,0xd204,99)],processes=[(99,'example.exe')])
def namehash(s):
 v=0
 for ch in s:v=(v*131+ord(ch))&0xffffffff
 return v
cases=[]
for prefix in [0,1,8,16,24,31,32,33,255]:
 for same in [False,True]:
  for pattern in range(15):
   c=default(0);c['adapters']=[(100000000,'USB adapter',[(2,c['target'] if same else 0x0102a8c0,prefix)])]
   if pattern==1:c['flags']=1
   if pattern==2:c['flags']=2
   if pattern==3:c['flags']=4
   if pattern==4:c['capacity']=0
   if pattern==5:c['pton']=0
   if pattern==6:c['first']=0
   if pattern==7:c['second']=5
   if pattern==8:c['capacity']=11
   if pattern==9:c['query']=0
   if pattern==10:c['fill']=0
   if pattern==11:c['adapters'].insert(0,(1000,'no match',[(23,c['target'],24),(2,0x01020304,32)]))
   if pattern==12:c['adapters'][0]=(10000,'',[(2,c['target'],32)]);c['adapters'].append((20000,'second',[(2,c['target'],32)]))
   if pattern==13:c['adapters'][0]=(10000,'x'*64,[(2,c['target'],32)]);c['adapters'].append((20000,'second',[(2,c['target'],32)]))
   if pattern==14:c['adapters']=[(10000,'empty',[]),(20000,'next',[(2,c['target'],32)])]
   cases.append(c)
for target in [0,0x0100007f,0xbc02a8c0,0x01020304]:
 for local in [0,0x0100007f,0xbc02a8c0,0x01020304]:
  for pattern in range(10):
   c=default(1);c['target']=target;c['udp']=[(local,0xd204,99),(target,0xd204,123)]
   if pattern==1:c['flags']=1
   if pattern==2:c['port']=0
   if pattern==3:c['pton']=-1
   if pattern==4:c['first']=5
   if pattern==5:c['second']=5
   if pattern==6:c['flags']=4
   if pattern==7:c['udp']=[]
   if pattern==8:c['port']=4321
   if pattern==9:c['udp'].insert(0,(target,0xd204|0x12340000,234))
   cases.append(c)
for handle in [0,1,123,0xffffffffffffffff]:
 for pid in [0,1,99,100]:
  for hashvalue in [0,1,namehash('example.exe'),namehash('Example.exe')]:
   for pattern in range(3):
    c=default(2);c.update(snapshot=handle,pid=pid,hash=hashvalue)
    if pattern==1:c['processes']=[(99,''),(1,'Example.exe'),(99,'example.exe')]
    if pattern==2:c['processes']=[]
    cases.append(c)
lib=C.CDLL(str(a.probe));probe=lib.host_info_probe;probe.argtypes=[C.c_void_p,C.c_size_t,C.c_void_p,C.c_size_t];probe.restype=C.c_int;out=C.create_string_buffer(32768);rows=[];failures=[];total_events=0
def text(s):return struct.pack('<I',len(s))+s.encode('ascii')
for index,c in enumerate(cases):
 binary=struct.pack('<5Ii3IiiQQII',0x4849504e,c['mode'],c['flags'],c['capacity'],c['port'],c['pton'],c['target'],c['first'],c['second'],c['query'],c['fill'],c['speed'],c['snapshot'],c['pid'],c['hash'])
 binary+=struct.pack('<I',len(c['adapters']))+b''.join(struct.pack('<Q',speed)+text(desc)+struct.pack('<I',len(addrs))+b''.join(struct.pack('<III',*v) for v in addrs) for speed,desc,addrs in c['adapters'])
 binary+=struct.pack('<I',len(c['udp']))+b''.join(struct.pack('<III',*row) for row in c['udp'])+struct.pack('<I',len(c['processes']))+b''.join(struct.pack('<I',pid)+text(name) for pid,name in c['processes'])
 buf=C.create_string_buffer(binary);rc=probe(buf,len(binary),out,len(out));assert rc==0,(index,rc);actual=json.loads(out.value);expected=original(c);ok=actual==expected;rows.append({'id':index,'mode':c['mode'],'match':ok});total_events+=len(expected['events'])
 if not ok:
  failures.append({'id':index,'actual':actual,'expected':expected});(a.output/f'{index}.bin').write_bytes(binary)
  if len(failures)>=3:break
 if index%200==0:print('cases',index+1,'mismatches',len(failures),flush=True)
root=pathlib.Path(__file__).parents[1];files=[p for name in ['device_host_info','process_lookup'] for p in (root/name).iterdir() if p.is_file()]
report={'status':'FAIL' if failures else 'PASS','cases':len(rows),'planned_cases':len(cases),'mismatches':len(failures),'events':total_events,'modes':dict(collections.Counter(r['mode'] for r in rows)),'original_function_entries':dict(entries),'execution_vm':socket.gethostname(),'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'source_identity':{p.relative_to(root).as_posix():hashlib.sha256(p.read_bytes()).hexdigest() for p in files},'boundaries':['Win32 network adapter and UDP table data','IPv4 parsing and byte order','WideCharToMultiByte','heap allocation/free','Toolhelp process enumeration'],'original_wcslen_executed':True,'whole_application':False,'physical_device':False}
report['isa_bridge']={'counts':dict(isa_bridge),'scope':'Exact three AVX2 instruction semantics in wcslen; no CPU-feature or sample byte modification; other original wcslen control flow executed'}
for name,obj in [('runs.json',rows),('failures.json',failures),('verification-host-info.json',report)]:
 (a.output/name).write_text(json.dumps(obj,indent=2)+'\n',encoding='utf-8',newline='\n')
print(json.dumps({k:v for k,v in report.items() if k!='source_identity'}),flush=True)
if failures:raise SystemExit(1)
