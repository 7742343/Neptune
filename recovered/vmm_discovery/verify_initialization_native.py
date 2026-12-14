"""EB2 only: complete recovered initializer consumes original VMM/LC snapshot.

Uses the already accepted npfile route, not a new DMA model. Registry writes
are recorded in this test, not applied. All production helper implementations
execute as compiled C++, not callbacks to the original executable.
"""
import argparse,ctypes as C,datetime,hashlib,json,pathlib,socket,struct,sys
assert socket.gethostname().upper()=='PC-20260922EB2'
p=argparse.ArgumentParser()
for key in ['case','probe','original','output']:p.add_argument('--'+key,type=pathlib.Path,required=True)
a=p.parse_args();assert not a.output.exists();sys.path.insert(0,str(a.case))
from snapshot_vmm_reads import Snapshot
P=C.c_void_p;Q=C.c_uint64;I=C.c_uint32
class Registry(C.Structure):_fields_=[(n,P) for n in ['context','attributes','get','set','delete','create','close']]
class Memory(C.Structure):_fields_=[('handle',Q),('pid',I),('read',P)]
class Discovery(C.Structure):_fields_=[('memory',Memory),*[(n,P) for n in ['module','exports','imports','free','context','allocate','release','log']],('registry',Registry)]
class Refresh(C.Structure):_fields_=[('handle',Q),('config',P),('user',P),('failed',P)]
class Operations(C.Structure):_fields_=[(n,P) for n in ['initialize','clear','close','execute','execute_read','prepare_read','prepare_write']]
class Scatter(C.Structure):_fields_=[('optimization',I),('operations',Operations*2),('convert',P)]
class Environment(C.Structure):_fields_=[('discovery',Discovery),('information',P),('refresh',Refresh),('scatter',Scatter),*[(n,P) for n in ['rectangle_read','current_pid','sleep','log_cursor','log_display']]]
assert C.sizeof(Environment)==352
Get=C.CFUNCTYPE(C.c_int32,P,C.c_int32,C.c_char_p,P,C.POINTER(I))
Set=C.CFUNCTYPE(C.c_int32,P,C.c_int32,C.c_char_p,P,I)
Delete=C.CFUNCTYPE(C.c_int32,P,C.c_int32,C.c_char_p)
Allocate=C.CFUNCTYPE(P,P,I);Release=C.CFUNCTYPE(None,P,P)
Preset=C.CFUNCTYPE(None,P,C.c_char_p,I,I,C.c_bool,C.c_int32)
Log=C.CFUNCTYPE(None,P,C.c_char_p,I,I,C.c_bool,C.c_bool,C.c_int32)
Failed=C.CFUNCTYPE(None,P,Q)
Read=C.CFUNCTYPE(C.c_int32,Q,I,Q,P,I,C.POINTER(I),Q)
Information=C.CFUNCTYPE(C.c_int32,Q,I,P,C.POINTER(Q))
Module=C.CFUNCTYPE(C.c_int32,Q,I,C.c_char_p,C.POINTER(P),I)
Init=C.CFUNCTYPE(Q,Q,I,I)
def pointer(fn):return C.cast(fn,P).value
events=[];errors=[];allocated={};logs=[]
crt=C.CDLL('msvcrt.dll');crt.malloc.argtypes=[C.c_size_t];crt.malloc.restype=P;crt.free.argtypes=[P]
@Get
def get(user,area,name,out,size):events.append(['get',name.decode(),bool(out),2,None]);return 2
@Set
def set_value(user,area,name,data,size):events.append(['set',name.decode(),0,C.string_at(data,size).hex()]);return 0
@Delete
def delete(user,area,name):events.append(['delete',name.decode(),2]);return 2
@Allocate
def allocate(user,size):
 address=crt.malloc(size)
 if not address:raise MemoryError(size)
 allocated[address]=size;return address
@Release
def release(user,address):allocated.pop(address);crt.free(address)
@Preset
def preset(user,name,timestamp,offset,relative,build):logs.append(['keyboard',name.decode(),timestamp,offset,bool(relative),build])
@Log
def cursor(user,name,timestamp,offset,relative,flag,build):logs.append(['cursor',name.decode(),timestamp,offset,bool(relative),bool(flag),build])
@Log
def display(user,name,timestamp,offset,relative,flag,build):logs.append(['display',name.decode(),timestamp,offset,bool(relative),bool(flag),build])
@Failed
def failed(user,option):errors.append(['refresh_failed',option])
snapshot=Snapshot(a.case)
@Read
def read(handle,pid,address,out,size,count,flags):
 result=snapshot.read_native(handle,pid,address,out,size,count,flags)
 events.append(['read',pid,address,size,bool(count),flags,result,C.string_at(out,size).hex() if result else None]);return result
@Information
def information(handle,pid,out,size):
 result=snapshot.process_information_native(handle,pid,out,size)
 events.append(['information',pid,result,int.from_bytes(C.string_at(out+0x88,8),'little') if result else None]);return result
@Module
def module(handle,pid,name,out,flags):
 result=snapshot.module_native(handle,pid,name,out,flags)
 events.append(['module',pid,name.decode(),flags,result,C.string_at(out[0],24).hex() if result else None]);return result
@Init
def scatter(handle,pid,flags):
 result=snapshot.scatter_initialize_native(handle,pid,flags)
 if result:snapshot.scatters.add(result)
 events.append(['scatter',pid,flags,bool(result)]);return result or 0
def api(name):return pointer(getattr(snapshot.vmm,name))
e=Environment();e.discovery=Discovery(Memory(snapshot.handle,4,pointer(read)),pointer(module),api('VMMDLL_Map_GetEATU'),api('VMMDLL_Map_GetIATU'),api('VMMDLL_MemFree'),None,pointer(allocate),pointer(release),pointer(preset),Registry(None,None,pointer(get),pointer(set_value),pointer(delete),None,None))
e.information=pointer(information);e.refresh=Refresh(snapshot.handle,api('VMMDLL_ConfigSet'),None,pointer(failed))
e.scatter.operations[0]=Operations(pointer(scatter),api('VMMDLL_Scatter_Clear'),api('VMMDLL_Scatter_CloseHandle'),api('VMMDLL_Scatter_Execute'),api('VMMDLL_Scatter_ExecuteRead'),api('VMMDLL_Scatter_PrepareEx'),api('VMMDLL_Scatter_PrepareWrite'))
e.rectangle_read=pointer(read);e.current_pid=pointer(C.windll.kernel32.GetCurrentProcessId);e.sleep=pointer(C.windll.kernel32.Sleep);e.log_cursor=pointer(cursor);e.log_display=pointer(display)
lib=C.CDLL(str(a.probe));lib.initialization_native_probe.argtypes=[C.POINTER(Q),C.c_char_p,C.POINTER(Environment)];lib.initialization_native_probe.restype=C.c_int32
w=(Q*50)();w[0]=snapshot.handle
raw=(a.case/'capture-01/mapped_image.bin').read_bytes();w[3]=int.from_bytes(raw[0x5eb12c:0x5eb130],'little')
try:
 result=lib.initialization_native_probe(w,b'Neptune1111D.exe',C.byref(e))
finally:snapshot.close()
original=json.loads(a.original.read_text());assert original['state']['stop']=='returned' and original['registers']['rax']=='0x0'
expected_events=[]
for event in original['state']['events']:
 names=event.get('names',[]);regs=event.get('registers',{});args=event.get('stack_arguments',[])
 if 'original_snapshot_read' in event:
  r=event['original_snapshot_read'];expected_events.append(['read',int(regs['rdx'],0)&0xffffffff,int(regs['r8'],0),int(args[0],0)&0xffffffff,int(args[1],0)!=0,int(args[2],0),r['result'],r['data'] if r['result'] else None])
 elif (m:=event.get('explicit_boundary_model')):
  if any(n.endswith('!RegGetValueA') for n in names):expected_events.append(['get',m['value'],int(args[1],0)!=0,m['status'],m['data']])
  elif any(n.endswith('!RegSetKeyValueA') for n in names):expected_events.append(['set',m['value'],m['status'],m['data']])
  elif any(n.endswith('!RegDeleteKeyValueA') for n in names):expected_events.append(['delete',m['value'],m['status']])
# Real map/ProcessInformation/scatter calls are recorded independently; their
# buffer addresses/handle identities are process-local and not compared as data.
comparable=[x for x in events if x[0] in ['read','get','set','delete']]
differences=[]
if comparable!=expected_events:
 first=next((i for i,(x,y) in enumerate(zip(expected_events,comparable)) if x!=y),min(len(comparable),len(expected_events)))
 differences.append(['events',first,len(expected_events),len(comparable),expected_events[max(0,first-1):first+2],comparable[max(0,first-1):first+2]])
globals_expected={}
for key,data in original['final_globals'].items():globals_expected.update({int(key,0)+i:b for i,b in enumerate(bytes.fromhex(data))})
for index,rva,size in [(1,0x5eb124,4),(17,0x5eb128,4),(3,0x5eb12c,4),(18,0x5eb130,4),(4,0x5eaf90,8),(5,0x5eaf98,8),(6,0x5eafa0,8),(7,0x5eafa8,4),(8,0x5eafac,4),(9,0x5eafb0,4),(23,0x5eb348,8)]:
 expected=int.from_bytes(bytes(globals_expected[rva+i] for i in range(size)),'little')
 if w[index]!=expected:differences.append(['global',hex(rva),hex(expected),hex(w[index])])
if result!=0:differences.append(['result',0,result])
if w[2]!=1 or not w[10]:differences.append(['ready/scatter',w[2],bool(w[10])])
if list(w[13:17])!=[0,0,2560,1600]:differences.append(['rectangle',list(w[13:17])])
if allocated:errors.append(['unreleased_allocations',allocated])
report={'status':'PASS' if not differences and not errors else 'FAIL','scope':'Complete compiled initialization and real original VMM/LeechCore on existing read-only snapshot; no original-image callbacks, network, real hardware or whole-application acceptance',
 'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'return':result,'differences':differences,'errors':errors,'words':[hex(x) for x in w],
 'events':events,'comparable_events':len(comparable),'logs':logs,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest()}
a.output.write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k not in ['events','words']},indent=2))
raise SystemExit(0 if report['status']=='PASS' else 1)
