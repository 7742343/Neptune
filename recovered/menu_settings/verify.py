"""EB2-only differential execution: 7A0CC, EAFC8, 69DF8 and 1500.

External OS/notification/registry calls and allocation/memset are boundaries.
The real original cache invalidation loops are executed, not replaced.
"""
import argparse,ctypes as C,datetime,hashlib,json,pathlib,random,socket,struct,sys
assert socket.gethostname().upper()=='PC-20260922EB2'
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for name in ['image','probe','output']:p.add_argument('--'+name,type=pathlib.Path,required=True)
a=p.parse_args();a.output.mkdir(exist_ok=False)
raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
base,arena,stack,trap=0x140000000,0x7e000000000,0x7f000000000,0x7d000000000
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
for address,size in [(base,(len(raw)+4095)&~4095),(arena,0x100000),(stack,0x100000),(trap,4096)]:u.mem_map(address,size)
u.mem_write(base,raw);u.mem_write(trap,b'\xc3'*4096)
allowed=[(0x7a0cc,0x7a3b6),(0xeafc8,0xeafeb),(0x69df8,0x69e92),(0x1500,0x1590)]
events=[];returned=False;unknown=[];allocations=0
def reg(name):return u.reg_read(getattr(X,'UC_X86_REG_'+name.upper()))
def setreg(name,value):u.reg_write(getattr(X,'UC_X86_REG_'+name.upper()),value)
def pack(rva,fmt,*values):u.mem_write(base+rva,struct.pack(fmt,*values))
def scalar(rva,fmt):return struct.unpack(fmt,u.mem_read(base+rva,struct.calcsize(fmt)))[0]
def ret(value=0):
 sp=reg('rsp');dest=struct.unpack('<Q',u.mem_read(sp,8))[0];setreg('rax',value);setreg('rsp',sp+8);setreg('rip',dest)
def wide(address):
 result=bytearray()
 for i in range(4096):
  v=bytes(u.mem_read(address+i*2,2))
  if v==b'\0\0':return result.hex()
  result+=v
 raise AssertionError('Unterminated string')
language_messages=set(struct.unpack_from('<13Q',raw,0x1e5420))
def code(uc,pc,size,_):
 global returned,allocations
 rva=pc-base
 if pc==trap:returned=True;uc.emu_stop();return
 if pc in [trap+16,trap+32]:
  flags=f"{scalar(0x2e86cc,'I')}:{scalar(0x2e86c8,'B')}"
  if pc==trap+16:events.append(f"wait:{reg('rcx')}:{reg('rdx')&0xffffffff}:{flags}");ret(0)
  else:events.append(f"close:{reg('rcx')}:{flags}");ret(1)
  return
 if rva==0xb2654:
  name=bytes(uc.mem_read(reg('rcx'),80)).split(b'\0')[0].decode('ascii');value=bytes(uc.mem_read(reg('rdx'),reg('r8'))).hex()
  events.append('registry:'+name+':'+value);ret(1);return
 if rva==0xa77a0:events.append('toast:'+wide(reg('rcx'))+':'+wide(reg('rdx')));ret();return
 if rva==0xa918c:
  fmt=reg('rdx');events.append('popup:'+str(reg('rcx')&0xffffffff)+':'+wide(fmt)+':'+('' if fmt in language_messages else wide(reg('r8'))));ret();return
 if rva==0xb46f0:
  n=reg('rcx');assert n==0xc000,n
  dest=arena+0x60000+allocations*0x10000;allocations+=1;uc.mem_write(dest,b'\xa5'*n);events.append('allocate:'+str(n));ret(dest);return
 if rva==0x109620:
  dest,n=reg('rcx'),reg('r8');uc.mem_write(dest,bytes([reg('rdx')&255])*n);ret(dest);return
 if not any(lo<=rva<hi for lo,hi in allowed):unknown.append(hex(rva));uc.emu_stop()
u.hook_add(U.UC_HOOK_CODE,code)
def run(start):
 global events,returned,unknown,allocations
 events=[];returned=False;unknown=[];allocations=0
 for r in ['rax','rbx','rdx','rsi','rdi','r8','r9','r10','r11','r12','r13','r14','r15','rbp']:setreg(r,0)
 setreg('rcx',arena+0x100);setreg('rsp',stack+0x90000-8);setreg('eflags',0x202)
 u.mem_write(stack+0x90000-8,struct.pack('<Q',trap));u.emu_start(base+start,0,count=100000)
 assert returned and not unknown,(returned,unknown,hex(reg('rip')))
 return reg('rax')&255
def cache_descriptor(rva):
 sentinel=base+rva+8
 label=lambda value:0x555 if value==base+0x10bad0 else value
 first=lambda value:0x555 if value==sentinel else value
 return [int(scalar(rva,'Q')!=0),scalar(rva+13,'B'),label(scalar(rva+32,'Q')),label(scalar(rva+40,'Q')),first(scalar(rva+56,'Q')),first(scalar(rva+64,'Q'))]
def original(c):
 v=c['selections'];f=c['flags'];pack(0x2e82a6,'6H',v[0],v[1],*v[4:]);pack(0x2e8682,'2H',*v[2:4])
 for rva,n in zip([0x28eff2,0x2e81f0,0x2e8207,0x2e86c8,0x28eff3,0x2e86d8],f):pack(rva,'B',n)
 pack(0x2e86cc,'I',c['enabled']);pack(0x2e86d0,'Q',0x1234);pack(0x2e86e0,'Q',0x5678)
 u.mem_write(arena+0x10,bytes(f[6:8]));u.mem_write(arena+0x100,struct.pack('<3Q',0,arena+0x10,arena+0x11))
 pack(0x28eff4,'I',c['language']);pack(0x2e8270,'13i',*c['map'])
 for i,value in enumerate(c['support']):pack(0x11f414+i*16,'B',value)
 for i,rva in enumerate([0x2a7538,0x286ff0]):
  address=arena+0x20000+i*0x10000
  if c['warm'][i]:u.mem_write(address,bytes(0xc000))
  u.mem_write(base+rva,bytes(72));pack(rva,'Q',address if c['warm'][i] else 0);pack(rva+13,'B',7)
  for delta,value in [(32,0x111),(40,0x222),(56,0x333),(64,0x444)]:pack(rva+delta,'Q',value)
 pack(0x10b298,'Q',trap+16);pack(0x10b1f0,'Q',trap+32)
 result=run(0x7a0cc)
 values=bytes(u.mem_read(base+0x2e82a6,4))+bytes(u.mem_read(base+0x2e8682,4))+bytes(u.mem_read(base+0x2e82aa,8))
 return {'selections':values.hex(),'force':scalar(0x2e8207,'B'),'producer_mode':scalar(0x2e86c8,'B'),'enabled':scalar(0x2e86cc,'I'),'changed':bytes(u.mem_read(arena+0x10,2)).hex(),'rebuild':result,'caches':[cache_descriptor(r) for r in [0x2a7538,0x286ff0]],'events':events.copy()}
lib=C.CDLL(str(a.probe));probe=lib.settings_probe;probe.argtypes=[C.c_void_p,C.c_size_t,C.c_void_p,C.c_size_t];probe.restype=C.c_int
cache_probe=lib.cache_probe;cache_probe.argtypes=probe.argtypes;cache_probe.restype=C.c_int
output=C.create_string_buffer(32768);rng=random.Random(0x4e505354);rows=[];failures=[]
def check(c,case_id):
 binary=struct.pack('<II8H8BI13i13B2B',0x534e5054,c['language'],*c['selections'],*c['flags'],c['enabled'],*c['map'],*c['support'],*c['warm'])
 inp=C.create_string_buffer(binary);status=probe(inp,len(binary),output,len(output));assert status==0,(case_id,status)
 actual=json.loads(output.value);expected=original(c);ok=actual==expected
 rows.append({'id':case_id,'match':ok,'events':len(expected['events'])})
 if not ok:
  failures.append({'id':case_id,'expected':expected,'actual':actual});(a.output/(case_id+'.bin')).write_bytes(binary)
  if len(failures)>10:raise AssertionError(failures[-1])
def initial(language):
 return {'language':language,'selections':[0,0,0,0,0x2d,0x2d,0x23,0x23],'flags':[0,0,0,0,0,0,4,5],'enabled':0x12345678,'map':list(range(13)),'support':[raw[0x11f414+i*16] for i in range(13)],'warm':[0,0]}
choices=list(range(256))+[256,257,511,1024,32766,32767,32768,32769,65534,65535]
for language in range(13):
 for n in range(96):
  c=initial(language);v=c['selections'];v[:2]=[language,(language+n%13)%13];v[2:4]=[n%20,(n+int(n%3==0))%20]
  v[5]=rng.choice(choices);v[7]=rng.choice(choices)
  c['flags']=[n%2,(n//2)%2,n%3,n%4,(n//4)%4,n%3,4,5];c['warm']=[(n//2)%2,(n//3)%2]
  rng.shuffle(c['map']);check(c,f'language-{language}-{n}')
 print('language',language,'cases',len(rows),'mismatches',len(failures),flush=True)
for n in choices+[rng.randrange(65536) for _ in range(1024)]:
 c=initial(n%13);c['selections'][4:]=[n^1,n,(65535-n)^1,65535-n];c['flags'][1]=(n//2)%2;c['flags'][2]=n%3
 check(c,'key-'+str(len(rows)))

# Compare every byte of both original cache reset implementations.
cache_rows=[];cache_out=C.create_string_buffer(1033*48)
for mode in [1,2]:
 for case in range(32):
  warm=case%2;sentinel=bytearray(rng.randbytes(48));struct.pack_into('<QQQ',sentinel,24,0x111,0x222,0x333)
  nodes=bytearray(rng.randbytes(1032*48))
  for n in range(1032):
   nodes[n*48+4]=rng.randrange(3);struct.pack_into('<QQQ',nodes,n*48+24,rng.randrange(0x10000),rng.randrange(0x10000),0)
  for bucket,start in [(0,1024),(17,1027),(1023,1030)]:struct.pack_into('<Q',nodes,bucket*48+40,start+1)
  for first,last in [(1024,1027),(1027,1030),(1030,1032)]:
   for n in range(first,last-1):struct.pack_into('<Q',nodes,n*48+40,n+2)
  binary=struct.pack('<II',mode,warm)+sentinel+nodes;inp=C.create_string_buffer(binary)
  status=cache_probe(inp,len(binary),cache_out,len(cache_out));assert status==0,status
  rva=0x2a7538 if mode==1 else 0x286ff0;address=arena+0x20000
  original_nodes=bytearray(nodes)
  for n in range(1032):
   index=struct.unpack_from('<Q',original_nodes,n*48+40)[0]
   if index:struct.pack_into('<Q',original_nodes,n*48+40,address+(index-1)*48)
  u.mem_write(address,bytes(original_nodes));pack(rva,'Q',address if warm else 0);u.mem_write(base+rva+8,bytes(sentinel));pack(rva+56,'Q',0x333);pack(rva+64,'Q',0x444)
  run(0x69df8 if mode==1 else 0x1500)
  assert scalar(rva+56,'Q')==base+rva+8 and scalar(rva+64,'Q')==base+rva+8
  result=bytearray(u.mem_read(base+rva+8,48))+bytearray(u.mem_read(scalar(rva,'Q'),0xc000))+bytearray(u.mem_read(address+0xc000,8*48))
  for off in [24,32]:
   if struct.unpack_from('<Q',result,off)[0]==base+0x10bad0:struct.pack_into('<Q',result,off,0x555)
  for n in range(1,1033):
   ptr=struct.unpack_from('<Q',result,n*48+40)[0]
   if ptr:struct.pack_into('<Q',result,n*48+40,(ptr-address)//48+1)
  actual=cache_out.raw;ok=actual==result;cache_rows.append({'mode':mode,'warm':warm,'id':case,'match':ok})
  if not ok:
   failures.append({'id':f'cache-{mode}-{case}','byte_offsets':[i for i,(x,y) in enumerate(zip(result,actual)) if x!=y][:32]})
   (a.output/f'cache-{mode}-{case}-input.bin').write_bytes(binary);(a.output/f'cache-{mode}-{case}-expected.bin').write_bytes(result);(a.output/f'cache-{mode}-{case}-actual.bin').write_bytes(actual)
root=pathlib.Path(__file__).parents[1];files=[]
for folder in ['menu_settings','object_name_cache']:files.extend(p for p in (root/folder).iterdir() if p.is_file())
files.extend(root/p for p in ['ui_render/key_names.hpp','display_runtime/display_runtime.cpp','display_runtime/display_runtime.hpp'])
report={'status':'FAIL' if failures else 'PASS','settings_cases':len(rows),'cache_cases':len(cache_rows),'mismatches':len(failures),'events':sum(r['events'] for r in rows),'cache_bytes_compared':len(cache_rows)*1033*48,'languages':13,'execution_vm':socket.gethostname(),'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'source_identity':{p.relative_to(root).as_posix():hashlib.sha256(p.read_bytes()).hexdigest() for p in files},'original_functions':['7A0CC','EAFC8','69DF8','1500'],'boundaries':['registry write','toast/popup enqueue arguments','WaitForSingleObject','CloseHandle','allocation','memset'],'whole_application':False}
for name,data in [('runs.json',rows),('cache-runs.json',cache_rows),('failures.json',failures),('verification-settings.json',report)]:
 (a.output/name).write_text(json.dumps(data,indent=2)+'\n',encoding='utf-8',newline='\n')
print(json.dumps(report),flush=True)
if failures:raise SystemExit(1)
