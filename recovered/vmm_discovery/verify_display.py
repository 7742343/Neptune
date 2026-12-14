"""EB2 original DC098/C0574/C7740 versus source. API/allocator/log inputs are explicit.
No target process, registry, device, original server or host execution is used.
"""
import argparse,ctypes as C,datetime,hashlib,json,pathlib,random,socket,struct,sys,time
assert socket.gethostname().upper()=='PC-20260922EB2'
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for key in ('case','probe','patterns','output'):p.add_argument('--'+key,type=pathlib.Path,required=True)
p.add_argument('--start',type=int,default=0);p.add_argument('--count',type=int,default=10000)
a=p.parse_args();assert not a.output.exists()
raw=(a.case/'capture-01/mapped_image.bin').read_bytes();digest=hashlib.sha256(raw).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
B,S,H,T=0x140000000,0x7f000000000,0x7e000000000,0x7d000000000
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
for base,size in [(B,(len(raw)+4095)&~4095),(S,0x10000),(H,0x100000),(T,4096)]:u.mem_map(base,size)
u.mem_write(B,raw)
# Reuse the retained import-resolver/PEB environment from the successful C9AE0
# snapshot observation. These are evidence inputs, never production bytes.
pages={}
for directory in ['external-module-pages','protected-probe-short4','protected-probe-first1-final-budget','protected-probe-first1-live-private']:
 for file in (a.case/directory).glob('*.bin'):
  try:address=int(file.name.split('.')[0],16)
  except ValueError:continue
  data=file.read_bytes()
  if len(data)!=4096:continue
  if address in pages:assert pages[address]==data
  else:pages[address]=data;u.mem_map(address,4096);u.mem_write(address,data)
u.reg_write(X.UC_X86_REG_GS_BASE,0x3ec000)
names=['VMMDLL_MemReadEx','VMMDLL_Map_GetModuleFromNameU','VMMDLL_Map_GetEATU','VMMDLL_Map_GetIATU','VMMDLL_MemFree','RegGetValueA','RegSetKeyValueA','RegDeleteKeyValueA']
apis={};aliases={}
for module in json.loads((a.case/'module-exports-01.json').read_text()):
 for entry in module['exports']:
  for name in entry['names']:
   if name in names:apis[name]=int(entry['va'],16);aliases[int(entry['va'],16)]=name
assert set(apis)==set(names)
for page in set(x&~4095 for x in aliases):
 if page not in pages:u.mem_map(page,4096)
# These are external API boundaries, not original business instructions.
# Give Unicorn a decodable terminal instruction: a zero-filled imported page
# can make TB translation cross its end before UC_HOOK_CODE dispatches.
# The hook below still supplies each explicit scenario's API result and effects.
for address in aliases:
 assert not B<=address<B+len(raw)
 u.mem_write(address,b'\xc3')
Read=C.CFUNCTYPE(C.c_int32,C.c_uint64,C.c_uint32,C.c_uint64,C.c_void_p,C.c_uint32,C.POINTER(C.c_uint32),C.c_uint64)
Map=C.CFUNCTYPE(C.c_int32,C.c_uint64,C.c_uint32,C.c_char_p,C.POINTER(C.c_void_p),C.c_uint32)
Symbols=C.CFUNCTYPE(C.c_int32,C.c_uint64,C.c_uint32,C.c_char_p,C.POINTER(C.c_void_p))
Free=C.CFUNCTYPE(None,C.c_void_p);Allocate=C.CFUNCTYPE(C.c_void_p,C.c_void_p,C.c_uint32);Release=C.CFUNCTYPE(None,C.c_void_p,C.c_void_p)
Log=C.CFUNCTYPE(None,C.c_void_p,C.c_char_p,C.c_uint32,C.c_uint32,C.c_bool,C.c_int32)
Get=C.CFUNCTYPE(C.c_int32,C.c_void_p,C.c_int32,C.c_char_p,C.c_void_p,C.POINTER(C.c_uint32))
Set=C.CFUNCTYPE(C.c_int32,C.c_void_p,C.c_int32,C.c_char_p,C.c_void_p,C.c_uint32)
class Memory(C.Structure):_fields_=[('handle',C.c_uint64),('pid',C.c_uint32),('read',Read)]
class Registry(C.Structure):_fields_=[('context',C.c_void_p),('attributes',C.c_void_p),('get',Get),('set',Set),('delete',C.c_void_p),('create',C.c_void_p),('close',C.c_void_p)]
class State(C.Structure):_fields_=[('build',C.c_int32),('features',C.c_uint32),('session',C.c_uint64),('unknown',C.c_uint32*2),('reported',C.c_uint32*2),('cached',C.c_uint8)]
class Environment(C.Structure):_fields_=[('memory',Memory),('module',Map),('exports',Symbols),('imports',Symbols),('free',Free),('context',C.c_void_p),('allocate',Allocate),('release',Release),('log',Log),('registry',Registry)]
class DisplayEnvironment(C.Structure):_fields_=[('calls',Environment),('log_display',C.c_void_p)]
lib=C.CDLL(str(a.probe));lib.display_probe.argtypes=[C.POINTER(C.c_uint64)]+[C.POINTER(C.c_int32)]*3+[C.POINTER(State),C.POINTER(DisplayEnvironment)];lib.display_probe.restype=C.c_int32
crt=C.CDLL('msvcrt.dll');crt.memchr.argtypes=[C.c_void_p,C.c_int,C.c_size_t];crt.memchr.restype=C.c_void_p
MODULES=['win32kbase.sys','win32kfull.sys'];BASES=[0xffff902312340000,0xffff902423450000]
def reg(name):return u.reg_read(getattr(X,'UC_X86_REG_'+name.upper()))
def put(name,value):u.reg_write(getattr(X,'UC_X86_REG_'+name.upper()),value)
def readstr(address):return bytes(u.mem_read(address,128)).split(b'\0')[0].decode('ascii')
def return_to_caller(value=0):
 sp=reg('rsp');dest=struct.unpack('<Q',u.mem_read(sp,8))[0];put('rax',value&0xffffffffffffffff);put('rsp',sp+8);put('rip',dest)
events=[[],[]];allocations=[{},{}];kept=[];errors=[];cursor=H+0x10000;scenario={};native_scans=[]
def allocation(mode,label,data):
 global cursor
 if mode==0:
  pointer=cursor;cursor+=(len(data)+0xfff)&~0xfff;assert cursor<H+0x100000;u.mem_write(pointer,bytes(data))
 else:
  buffer=C.create_string_buffer(bytes(data),len(data));kept.append(buffer);pointer=C.addressof(buffer)
 allocations[mode][pointer]=label;return pointer
def write(mode,address,data):
 if mode==0:u.mem_write(address,bytes(data))
 else:C.memmove(address,bytes(data),len(data))
def module_map(mode,handle,pid,name,out,flags):
 flags&=0xffffffff;events[mode].append(['module',handle,pid,name,flags]);index=MODULES.index(name)
 if index not in scenario['modules']:return 0
 blob=scenario['modules'][index];pointer=allocation(mode,'module:'+name,struct.pack('<QQII',BASES[index],BASES[index]+0x100, len(blob),0))
 write(mode,out,struct.pack('<Q',pointer));return 1
def symbols(mode,handle,pid,name,out,imports):
 key='imports' if imports else 'exports';events[mode].append([key,handle,pid,name]);entries=scenario.get(key)
 if entries is None:return 0
 pointer=allocation(mode,key,b'\0'*0x400);data=bytearray(0x400);struct.pack_into('<I',data,0x2c if imports else 0x44,len(entries))
 for index,(symbol,address) in enumerate(entries):
  entry=(0x30 if imports else 0x48)+index*(0x38 if imports else 0x28);textpos=0x200+index*64
  struct.pack_into('<Q',data,entry,address);struct.pack_into('<Q',data,entry+(8 if imports else 0x18),pointer+textpos)
  encoded=symbol.encode()+b'\0';data[textpos:textpos+len(encoded)]=encoded
 write(mode,pointer,data);write(mode,out,struct.pack('<Q',pointer));return 1
def memread(mode,handle,pid,address,dest,n,count,flags):
 n&=0xffffffff;events[mode].append(['read',handle,pid,address,n,bool(count),flags]);assert flags==0
 data=None
 for index,blob in scenario['modules'].items():
  if address==BASES[index] and n<=len(blob):data=bytes(blob[:n]);break
 if data is None:
  for start,blob in scenario.get('reads',{}).items():
   if start<=address and address+n<=start+len(blob):data=bytes(blob[address-start:address-start+n]);break
 if data is None and n==8 and not count:data=struct.pack('<Q',scenario.get('pointer_value',0xabcddcba12340000))
 assert data is not None,(hex(address),n)
 write(mode,dest,data)
 if count:write(mode,C.addressof(count.contents) if mode else count,struct.pack('<I',scenario.get('counts',{}).get(address,n)))
 return 0 if scenario.get('read_failure')==n or scenario.get('fail_address')==address else 1

def regget(mode,name,dest,size_pointer):
 size=struct.unpack('<I',u.mem_read(size_pointer,4))[0] if mode==0 else C.cast(size_pointer,C.POINTER(C.c_uint32))[0]
 events[mode].append(['get',name,bool(dest),size]);assert name=='DMADisplayData'
 data=scenario.get('cache')
 if data is None:return 2
 write(mode,size_pointer,struct.pack('<I',len(data)))
 if dest:
  if size<len(data):return 234
  write(mode,dest,data)
 return 0
def regset(mode,name,data):events[mode].append(['set',name,data.hex()]);return scenario.get('set_status',0)
def regdelete(mode,name):
 events[mode].append(['delete',name]);assert name in ['DMADispInfo','DMAoffsetPrimarayMonitor','DMAoffsetMonitorRectA','DMAoffsetMonitorRectB'];return scenario.get('delete_status',2)

def free(mode,pointer):events[mode].append(['free',allocations[mode].pop(pointer)])
def heap(mode,size):
 events[mode].append(['allocate',size]);return allocation(mode,'heap',b'\0'*max(1,size))
def release(mode,pointer):events[mode].append(['release',allocations[mode].pop(pointer)])
def log(mode,name,timestamp,offset,relative,indirect,build):events[mode].append(['log',name,timestamp,offset,bool(relative),bool(indirect),C.c_int32(build).value])
def original(uc,pc,size,_):
 if pc==B+0xb91bc:native_scans.append('self-test');return
 if pc in [B+0xc0574,B+0xc7740]:native_scans.append(hex(pc-B));return
 api=aliases.get(pc);sp=reg('rsp');stack=lambda n:struct.unpack('<'+'Q'*n,u.mem_read(sp+0x28,n*8))
 if api=='VMMDLL_Map_GetModuleFromNameU':value=module_map(0,reg('rcx'),reg('rdx')&0xffffffff,readstr(reg('r8')),reg('r9'),stack(1)[0])
 elif api in ['VMMDLL_Map_GetEATU','VMMDLL_Map_GetIATU']:value=symbols(0,reg('rcx'),reg('rdx')&0xffffffff,readstr(reg('r8')),reg('r9'),api=='VMMDLL_Map_GetIATU')
 elif api=='VMMDLL_MemReadEx':value=memread(0,reg('rcx'),reg('rdx')&0xffffffff,reg('r8'),reg('r9'),*stack(3))
 elif api=='VMMDLL_MemFree':free(0,reg('rcx'));value=0
 elif api=='RegGetValueA':
  typ,dest,count=stack(3);value=regget(0,readstr(reg('r8')),dest,count)
 elif api=='RegDeleteKeyValueA':value=regdelete(0,readstr(reg('r8')))
 elif api=='RegSetKeyValueA':
  dest,n=stack(2);value=regset(0,readstr(reg('r8')),bytes(u.mem_read(dest,n&0xffffffff)))
 elif pc==B+0xb46f0:value=heap(0,reg('rcx')&0xffffffff)
 elif pc==B+0xb4dd4:release(0,reg('rcx'));value=0
 elif pc==B+0x1c660:
  relative,indirect,build=stack(3);log(0,readstr(reg('rdx')),reg('r8')&0xffffffff,reg('r9')&0xffffffff,readstr(relative)=='true',readstr(indirect)=='true',build);value=0
 elif pc==B+0x109620:
  # Known CRT memset; the captured AVX implementation exceeds Unicorn's ISA.
  destination,count=reg('rcx'),reg('r8');assert count<0x100000
  buffer=C.create_string_buffer(count);C.memset(buffer,reg('rdx')&255,count)
  u.mem_write(destination,buffer.raw);value=destination
 elif pc==B+0x109aa0:
  # Actual guest CRT memchr on a copy of exactly the requested emulated span.
  start,count=reg('rcx'),reg('r8');assert count<0x100000
  buffer=C.create_string_buffer(bytes(u.mem_read(start,count)),count)
  pointer=crt.memchr(buffer,reg('rdx')&255,count);value=start+pointer-C.addressof(buffer) if pointer else 0
 else:raise AssertionError(hex(pc))
 return_to_caller(value)
for pc in list(aliases)+[B+x for x in [0xb46f0,0xb4dd4,0x1c660,0xb91bc,0xc0574,0xc7740,0x109620,0x109aa0]]:u.hook_add(U.UC_HOOK_CODE,original,begin=pc,end=pc)
def guarded(function):
 def call(*args):
  try:return function(*args)
  except Exception as ex:errors.append(repr(ex));return 0
 return call
@Read
@guarded
def source_read(h,p,ad,d,n,c,f):return memread(1,h,p,ad,d,n,c,f)
@Map
@guarded
def source_map(h,p,name,out,f):return module_map(1,h,p,name.decode(),C.addressof(out.contents),f)
@Symbols
@guarded
def source_exports(h,p,name,out):return symbols(1,h,p,name.decode(),C.addressof(out.contents),False)
@Symbols
@guarded
def source_imports(h,p,name,out):return symbols(1,h,p,name.decode(),C.addressof(out.contents),True)
@Free
@guarded
def source_free(pointer):free(1,pointer)
@Allocate
@guarded
def source_allocate(context,size):return heap(1,size)
@Release
@guarded
def source_release(context,pointer):release(1,pointer)
@Log
@guarded
def source_log(context,name,timestamp,offset,relative,build):raise AssertionError('keyboard log called by display source')
DisplayLog=C.CFUNCTYPE(None,C.c_void_p,C.c_char_p,C.c_uint32,C.c_uint32,C.c_bool,C.c_bool,C.c_int32)
@DisplayLog
@guarded
def display_log(context,name,timestamp,offset,relative,indirect,build):log(1,name.decode(),timestamp,offset,relative,indirect,build)
@Get
@guarded
def source_get(context,area,name,dest,size):assert area==0;return regget(1,name.decode(),dest,C.addressof(size.contents))
@Set
@guarded
def source_set(context,area,name,data,n):assert area==0;return regset(1,name.decode(),C.string_at(data,n))
Delete=C.CFUNCTYPE(C.c_int32,C.c_void_p,C.c_int32,C.c_char_p)
@Delete
@guarded
def source_delete(context,area,name):assert area==0;return regdelete(1,name.decode())

environment=Environment(Memory(0x12340000,0x80001700,source_read),source_map,source_exports,source_imports,source_free,None,source_allocate,source_release,source_log,Registry(None,None,source_get,source_set,C.cast(source_delete,C.c_void_p),None,None))
environment=DisplayEnvironment(environment,C.cast(display_log,C.c_void_p))
lib.display_table_probe.argtypes=[C.c_uint32];lib.display_table_probe.restype=C.c_void_p
for which,(rva,n) in enumerate([(0x1ea8f0,754),(0x1ecc50,613)]):assert C.string_at(lib.display_table_probe(which),n*12)==raw[rva:rva+n*12]

def module(timestamp=0x10203040):
 b=bytearray(b'\x90'*4096);struct.pack_into('<I',b,0x3c,0xf0);struct.pack_into('<I',b,0xf0,0x4550);struct.pack_into('<I',b,0xf8,timestamp);return b
cases=[];patterns=json.loads(a.patterns.read_text())['patterns']
fields=[3,3,3,3,3,3,3,3,3,26,25,34,23,28,27,25,21,21,30,17,16,19,3,3,3,3,3,18,16,12,12,14,12]
for row in patterns:
 f,index=row['function'],row['index']
 if f not in ['000dc098','000c0574','000c7740']:continue
 for variant in range(3):
  is_session=f!='000dc098';which=0 if f=='000c0574' or (f=='000dc098' and index<19) else 1
  data=module();at=0x200+variant*0x100;pattern=bytes.fromhex(row['decoded']);data[at:at+len(pattern)]=pattern
  if is_session:
   field=([28,3,3,3,6,3] if which else [3,3,36,3,42,28])[index]
   struct.pack_into('<i',data,at+field,-0x120 if variant==1 else 0x1234)
  else:
   field=fields[index];target=0x100 if variant==1 else 0xc00
   struct.pack_into('<i',data,at+field,target-at-field-4);struct.pack_into('<Q',data,target,0xffff8000aabbcc00)
  if variant==2:
   anchor=next(i for i,m in enumerate(row['mask']) if m=='x');data[at+anchor]^=1
  cases.append({'name':f'{f}:{index}:{variant}','modules':{which:data},'build':26100 if is_session else 19045,'features':0x8000 if variant==1 else 0,'session':0xfffff00012340000 if is_session else 0,'expect_match':variant!=2,'pattern':True})
for which,(rva,n) in enumerate([(0x1ea8f0,754),(0x1ecc50,613)]):
 rows=list(struct.iter_unpack('<IIBBH',raw[rva:rva+n*12]))
 for relative in [0,1]:
  for indirect in [0,1]:
   row=next((r for r in rows if bool(r[2])==bool(relative) and bool(r[3])==bool(indirect) and r[1]),None)
   if row:
    for session in [0,0xfffff00012340000]:cases.append({'name':f'preset:{which}:{relative}:{indirect}:{session:x}','modules':{which:module(row[0])},'build':19045,'session':session})
for build in [-2147483648,-1,0,0x27ff,0x2800,0x3839,0x383a,0x3fab,0x3fac,0x42ed,0x42ee,0x65f3,0x65f4,2147483647]:
 for flags in [0,0x8000]:cases.append({'name':f'no-match:{build}:{flags}','modules':{0:module(),1:module()},'build':build,'features':flags,'session':0xfffff00012340000})
 cases.append({'name':f'offsets:{build}','modules':{},'build':build,'exports':[('gpDispInfo',0xffff9000aabbccdd)]})
for key in ['exports','imports']:
 for entries in [[],[('gpDispInfo',0)],[('not_the_symbol',17),('gpDispInfo',0xffff9000aabbccdd)],[('gpDispInfo',0),('gpDispInfo',0xffff9000aabbccdd)]]:
  cases.append({'name':f'{key}:{len(cases)}','modules':{},'build':19045,key:entries})
for cache in [None,b'',b'abcd',b'12345678',bytes(19),bytes(20),struct.pack('<QIII',0xffff9000aabbccdd,0x12345678,0x87654321,0xfedcba98),bytes(21)]:
 cases.append({'name':f'cache:{cache!r}','modules':{},'build':19045,'cached':1,'cache':cache})
for n in [1024,4096]:cases.append({'name':f'read-failure:{n}','modules':{0:module(),1:module()},'build':19045,'read_failure':n})
# Function symbol decoding uses exact original prefix bytes, not assembled helpers.
symbol_base=0xffff900045670000
for symbol,kind in [('GetDispInfo','rip'),('GetDispInfo','session'),('UserGetHDEV','rip'),('UserGetHDEV','rip-long'),('UserGetHDEV','session')]:
 for variant in range(8):
  blob=bytearray(b'\x90'*64);session=0xfffff00012340000
  if kind=='session':
   blob[:4]=raw[0x1f7430:0x1f7434];blob[16:19]=raw[0x1f7438:0x1f743b];struct.pack_into('<i',blob,19,-0x120 if variant==1 else 0x1234)
   if symbol=='GetDispInfo':blob[23:28]=raw[0x1f743c:0x1f7441]
   else:blob[23:26]=raw[0x1f744c:0x1f744f];blob[27:32]=raw[0x1f743c:0x1f7441]
  else:
   blob[:3]=raw[0x1f742c:0x1f742f];struct.pack_into('<i',blob,3,-0x120 if variant==1 else 0x1234)
   if symbol=='GetDispInfo':blob[7]=0xc3
   elif kind=='rip':blob[7:11]=raw[0x1f7444:0x1f7448]
   else:blob[7:10]=raw[0x1f744c:0x1f744f];blob[11]=0xc3
  case={'name':f'symbol:{symbol}:{kind}:{variant}','modules':{},'build':26100 if kind=='session' else 19045,'session':session,'exports':[(symbol,symbol_base)],'reads':{symbol_base:blob},'expect_match':variant in [0,1]}
  if variant==2:blob[0]^=1
  if variant==3:case['counts']={symbol_base:0}
  if variant==4:case['fail_address']=symbol_base
  if variant==5:case['counts']={symbol_base+16:0,symbol_base+11:0}
  if variant==6:case['session']=0
  if variant==7:case['imports']=case.pop('exports')
  cases.append(case)
# Preserve first EAT function when IAT has another, and fall back to HDEV after failed GetDispInfo.
good=raw[0x1f742c:0x1f742f]+struct.pack('<i',0x1234)+raw[0x1f7444:0x1f7448]
cases.append({'name':'symbol-order:fallback','modules':{},'build':19045,'exports':[('GetDispInfo',symbol_base)],'imports':[('GetDispInfo',symbol_base+0x100),('UserGetHDEV',symbol_base+0x200)],'reads':{symbol_base:bytes(8),symbol_base+0x100:bytes(8),symbol_base+0x200:good},'expect_match':True})
for which in [0,1]:
 case=dict(next(r for r in cases if r['name']==f'000dc098:{0 if which==0 else 19}:0'));case['name']=f'report-dedup:{which}';case['reported']=[0x10203040]*2;cases.append(case)
selected=cases[a.start:a.start+a.count];results=[];started=time.monotonic()
for number,scenario in enumerate(selected,a.start):
 events=[[],[]];allocations=[{},{}];kept.clear();errors.clear();cursor=H+0x10000;native_scans.clear()
 for name in ['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:put(name,0)
 u.mem_write(S,b'\xa5'*0x10000);u.mem_write(H,b'\0'*0x100000);put('rsp',S+0x8008);u.mem_write(S+0x8008,struct.pack('<Q',T));put('rcx',H);put('rdx',H+8);put('r8',H+12);put('r9',H+16)
 build=scenario['build'];features=scenario.get('features',0);session=scenario.get('session',0);cached=scenario.get('cached',0)
 unknown=[0x12345678,0x789abcde];reported=scenario.get('reported',[0x55555555,0x66666666]);initial=(0x1029384756abcdef,0x76543210,-123,0x54321076)
 for rva,fmt,values in [(0x28f038,'Q',[0x12340000]),(0x5eb124,'I',[0x80001700]),(0x5eb128,'iI',[build,features]),(0x5eb348,'Q',[session]),(0x5eb398,'II',unknown),(0x5eb7f0,'II',reported),(0x5eb11f,'B',[cached]),(0x5eb7d0,'QB',[0,0]),(0x5eb3c0,'QI',[0,0])]:u.mem_write(B+rva,struct.pack('<'+fmt,*values))
 u.mem_write(H,struct.pack('<Qiii',*initial))
 try:u.emu_start(B+0xdc098,T,count=5000000)
 except Exception as error:
  failure={'status':'NATIVE_BOUNDARY','case':scenario['name'],'number':number,'error':repr(error),'error_text':str(error),'errno':getattr(error,'errno',None),'pc':hex(reg('rip')),'api':aliases.get(reg('rip')),'bytes':bytes(u.mem_read(reg('rip'),32)).hex(),'registers':{n:hex(reg(n)) for n in ['rax','rcx','rdx','rsp','r8','r9']},'events':events[0],'native_scans':native_scans}
  a.output.write_text(json.dumps(failure,indent=2));print(json.dumps(failure));raise SystemExit(2)
 assert reg('rip')==T,(scenario['name'],hex(reg('rip')))
 native=(reg('rax')&255,struct.unpack('<Qiii',u.mem_read(H,20)),list(struct.unpack('<II',u.mem_read(B+0x5eb398,8))),list(struct.unpack('<II',u.mem_read(B+0x5eb7f0,8))))
 state=State(build,features,session,(C.c_uint32*2)(*unknown),(C.c_uint32*2)(*reported),cached);output=C.c_uint64(initial[0]);offsets=[C.c_int32(v) for v in initial[1:]]
 result=lib.display_probe(C.byref(output),*(C.byref(v) for v in offsets),C.byref(state),C.byref(environment));actual=(result,(output.value,*(v.value for v in offsets)),list(state.unknown),list(state.reported))
 if errors or actual!=native or events[0]!=events[1] or any(allocations):
  failure={'status':'FAIL','case':scenario['name'],'number':number,'errors':errors,'source':actual,'original':native,'original_events':events[0],'source_events':events[1],'allocations':allocations}
  a.output.write_text(json.dumps(failure,indent=2));print(json.dumps(failure));raise SystemExit(1)
 if scenario.get('expect_match'):assert result==1,(scenario['name'],'synthetic intended pattern did not match')
 results.append({'case':scenario['name'],'return':result,'events':len(events[0]),'native_scans':list(native_scans)})
report={'status':'PASS','cases':len(results),'total_available':len(cases),'start':a.start,'mismatches':0,'events':sum(r['events'] for r in results),'original_self_test_executions':sum(r['native_scans'].count('self-test') for r in results),'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'scope':'Original native algorithm and literal-signature normalized C++; explicit API/allocator/log boundaries and real guest CRT memset/memchr; no real hardware acceptance','whole_application':False,'seconds':time.monotonic()-started,'results':results,'utc':datetime.datetime.now(datetime.timezone.utc).isoformat()}
a.output.write_text(json.dumps(report,indent=2));print(json.dumps({k:v for k,v in report.items() if k!='results'}))
