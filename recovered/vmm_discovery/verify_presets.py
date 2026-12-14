"""EB2-only E75F8/E7B10 original CPU differential; explicit API boundary inputs."""
import argparse,ctypes as C,datetime,hashlib,json,pathlib,random,socket,struct,sys
assert socket.gethostname().upper()=='PC-20260922EB2'
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for key in ('case','probe','output'):p.add_argument('--'+key,type=pathlib.Path,required=True)
a=p.parse_args();assert not a.output.exists()
raw=(a.case/'capture-01/mapped_image.bin').read_bytes();digest=hashlib.sha256(raw).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
B,S,H,T=0x140000000,0x7f000000000,0x7e000000000,0x7d000000000
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
for base,size in [(B,(len(raw)+4095)&~4095),(S,0x10000),(H,0x10000),(T,4096)]:u.mem_map(base,size)
u.mem_write(B,raw)
apis={}
for module in json.loads((a.case/'module-exports-01.json').read_text()):
 for e in module['exports']:
  for name in e['names']:
   if name in ['VMMDLL_MemReadEx','VMMDLL_ProcessGetInformation']:apis[name]=int(e['va'],16)
for page in set(x&~4095 for x in apis.values()):u.mem_map(page,4096)
Read=C.CFUNCTYPE(C.c_int32,C.c_uint64,C.c_uint32,C.c_uint64,C.c_void_p,C.c_uint32,C.POINTER(C.c_uint32),C.c_uint64)
Information=C.CFUNCTYPE(C.c_int32,C.c_uint64,C.c_uint32,C.c_void_p,C.POINTER(C.c_uint64))
class Memory(C.Structure):_fields_=[('handle',C.c_uint64),('pid',C.c_uint32),('read',Read)]
class Preset(C.Structure):_fields_=[('timestamp',C.c_uint32),('offset',C.c_uint32),('relative',C.c_uint8),('flag9',C.c_uint8),('reserved',C.c_uint16)]
assert C.sizeof(Preset)==12
lib=C.CDLL(str(a.probe))
lib.module_preset_probe.argtypes=[C.POINTER(Memory),C.c_uint64,C.POINTER(Preset),C.c_uint32,C.POINTER(C.c_uint8),C.POINTER(C.c_uint8),C.POINTER(C.c_uint32)]
lib.module_preset_probe.restype=C.c_uint32
lib.preset_table_probe.argtypes=[C.c_uint32];lib.preset_table_probe.restype=C.c_void_p
lib.process_match_probe.argtypes=[C.c_uint64,C.c_uint32,C.c_uint64,Information];lib.process_match_probe.restype=C.c_int32
tables=[raw[0x1ee910:0x1ee910+754*12],raw[0x1f0c70:0x1f0c70+613*12]]
for which,blob in enumerate(tables):assert C.string_at(lib.preset_table_probe(which),len(blob))==blob
def reg(name):return u.reg_read(getattr(X,'UC_X86_REG_'+name.upper()))
def put(name,value):u.reg_write(getattr(X,'UC_X86_REG_'+name.upper()),value)
native_events=[];source_events=[];errors=[];scenario={}
def original(uc,pc,size,_):
 if pc==apis['VMMDLL_MemReadEx']:
  n,count,flags=struct.unpack('<3Q',u.mem_read(reg('rsp')+0x28,24));n&=0xffffffff
  native_events.append(['read',reg('rcx'),reg('rdx')&0xffffffff,reg('r8'),n,bool(count),flags])
  assert n==1024 and count==0
  u.mem_write(reg('r9'),scenario['header'])
 elif pc==apis['VMMDLL_ProcessGetInformation']:
  header=bytes(u.mem_read(reg('r8'),10));count=struct.unpack('<Q',u.mem_read(reg('r9'),8))[0]
  native_events.append(['info',reg('rcx'),reg('rdx')&0xffffffff,header.hex(),count])
  u.mem_write(reg('r8')+0x88,struct.pack('<Q',scenario['eprocess']))
  u.mem_write(reg('r9'),struct.pack('<Q',scenario['size']))
 else:return
 sp=reg('rsp');destination=struct.unpack('<Q',u.mem_read(sp,8))[0]
 put('rax',scenario['ok']&0xffffffff);put('rsp',sp+8);put('rip',destination)
for address in apis.values():u.hook_add(U.UC_HOOK_CODE,original,begin=address,end=address)
def guarded(function):
 def call(*args):
  try:return function(*args)
  except Exception as ex:errors.append(repr(ex));return 0
 return call
@Read
@guarded
def read(handle,pid,address,dest,n,count,flags):
 source_events.append(['read',handle,pid,address,n,bool(count),flags]);assert n==1024 and not count
 C.memmove(dest,scenario['header'],1024);return scenario['ok']
@Information
@guarded
def information(handle,pid,buffer,size):
 source_events.append(['info',handle,pid,C.string_at(buffer,10).hex(),size[0]])
 C.memmove(buffer+0x88,struct.pack('<Q',scenario['eprocess']),8);size[0]=scenario['size'];return scenario['ok']
def setup():
 native_events.clear();source_events.clear();errors.clear()
 for name in ['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:put(name,0)
 u.mem_write(S,b'\xa5'*0x10000);u.mem_write(H,b'\xa5'*0x10000)
 put('rsp',S+0x8008);u.mem_write(S+0x8008,struct.pack('<Q',T))
 u.mem_write(B+0x28f038,struct.pack('<Q',0x12340000));u.mem_write(B+0x5eb124,struct.pack('<I',0x80001700))
def execute(rva):
 u.emu_start(B+rva,T,count=20000);assert reg('rip')==T,(hex(rva),hex(reg('rip')))
def header(timestamp,pe=0xf0,signature=0x4550):
 data=bytearray(1024);struct.pack_into('<I',data,0x3c,pe)
 if pe<=0x3f4:struct.pack_into('<I',data,pe,signature);struct.pack_into('<I',data,pe+8,timestamp)
 return bytes(data)
cases=[]
for which,blob in enumerate(tables):
 for index in range(len(blob)//12):
  ts=struct.unpack_from('<I',blob,index*12)[0];cases.append((f'table{which}:{index}',blob,header(ts),1))
synthetic=struct.pack('<IIBBH',0x11223344,0xffffffff,3,255,0x8a9b)+struct.pack('<IIBBH',0x11223344,17,0,1,0)
cases.extend([
 ('first-duplicate',synthetic,header(0x11223344),1),('api-failure',synthetic,header(0x11223344),0),
 ('api-negative-success',synthetic,header(0x11223344),-1),('empty-table',b'',header(0x11223344),1),
 ('unknown',synthetic,header(0x55667788),1),('zero-timestamp',synthetic,header(0),1),
 ('matched-zero-offset',struct.pack('<IIBBH',17,0,255,8,0),header(17),1),
 ('wrong-signature',synthetic,header(0x11223344,signature=0x4551),1)])
for pe in [0,4,0x40,0x3f3,0x3f4,0x3f5,0x400,0xffffffff]:cases.append((f'lfanew:{pe:x}',synthetic,header(0x11223344,pe),1))
for name,blob,data,ok in cases:
 scenario={'header':data,'ok':ok};setup();u.mem_write(H+0x4000,blob or b'\0'*12)
 put('rcx',H+0x100);put('rdx',H+0x200);put('r8',0xffff9023cb960000);put('r9',H+0x4000)
 u.mem_write(S+0x8008+0x28,struct.pack('<4Q',len(blob)//12,H,H+1,H+4))
 execute(0xe75f8);expected=(reg('rax')&0xffffffff,bytes(u.mem_read(H,2)),struct.unpack('<I',u.mem_read(H+4,4))[0])
 table=(Preset*max(1,len(blob)//12)).from_buffer_copy(blob or b'\0'*12)
 relative=C.c_uint8(0xa5);flag9=C.c_uint8(0xa5);unknown=C.c_uint32(0xa5a5a5a5);memory=Memory(0x12340000,0x80001700,read)
 actual=lib.module_preset_probe(C.byref(memory),0xffff9023cb960000,table,len(blob)//12,C.byref(relative),C.byref(flag9),C.byref(unknown))
 observed=(actual,bytes([relative.value,flag9.value]),unknown.value)
 assert not errors and source_events==native_events and observed==expected,(name,errors,source_events,native_events,observed,expected)
rng=random.Random(0xe7b10)
for index in range(96):
 value=rng.getrandbits(64);expected=value if index%2 else value^1
 scenario={'eprocess':value,'ok':[0,1,-1][index%3],'size':[448,0,1,65536][index%4]};setup()
 pid=rng.getrandbits(32);put('rcx',pid);put('rdx',expected);execute(0xe7b10);result=reg('rax')&255
 actual=lib.process_match_probe(0x12340000,pid,expected,information)
 assert not errors and source_events==native_events and actual==result,(index,errors,source_events,native_events,actual,result)
report={'status':'PASS','module_offset_cases':len(cases),'process_match_cases':96,'preset_rows':1367,'mismatches':0,'original_native_execution':True,'table_bytes_identical':True,'api_boundaries_explicit':True,'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'whole_application':False,'utc':datetime.datetime.now(datetime.timezone.utc).isoformat()}
a.output.write_text(json.dumps(report,indent=2));print(json.dumps(report))
