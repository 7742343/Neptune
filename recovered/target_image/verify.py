"""EB2 source comparison against retained original 45A8 CPU observations."""
import argparse,ctypes as C,datetime,hashlib,json,pathlib,socket,struct,zipfile
assert socket.gethostname().upper()=='PC-20260922EB2'
p=argparse.ArgumentParser()
for key in ['archive','probe','output']:p.add_argument('--'+key,type=pathlib.Path,required=True)
a=p.parse_args();assert not a.output.exists()
Read=C.CFUNCTYPE(C.c_int32,C.c_uint64,C.c_uint32,C.c_uint64,C.c_void_p,C.c_uint32,C.POINTER(C.c_uint32),C.c_uint64)
class State(C.Structure):_fields_=[('text_limit',C.c_uint64),('data_limit',C.c_uint64),*[(n,C.c_uint32) for n in ['text_rva','text_size','data_rva','data_size','timestamp']]]
class Memory(C.Structure):_fields_=[('handle',C.c_uint64),('pid',C.c_uint32),('read',Read)]
lib=C.CDLL(str(a.probe));lib.target_image_probe.argtypes=[C.POINTER(State),C.POINTER(Memory),C.c_uint64,C.c_void_p];lib.target_image_probe.restype=C.c_int32
rows=[];errors=[]
with zipfile.ZipFile(a.archive) as z:
 for name in sorted(z.namelist()):
  if not name.endswith('.case.json'):continue
  desc=json.loads(z.read(name));scenario=desc['case'];result_name=name.removesuffix('.case.json')+'.json'
  original=json.loads(z.read(result_name));assert original['state']['stop']=='returned' and not original['error']
  state=State()
  if scenario['old']:state=State(0x123456789abcdef0,0xabcdef0123456789,0x55667788,0x99aabbcc,0x10203040,0x50607080,0xabcdef01)
  calls=[];payload=bytes.fromhex(scenario['bytes']);page=C.create_string_buffer(4096)
  @Read
  def read(handle,pid,address,dest,n,count,flags):
   calls.append([handle,pid,address,n,bool(count),flags])
   if address!=scenario['base'] or n!=4096:errors.append([name,'unexpected read',calls[-1]]);return 0
   size=min(n,scenario['count'])
   if scenario['status'] and size:C.memmove(dest,payload[:size],size)
   count[0]=scenario['count'];return scenario['status']
  memory=Memory(0x12340000,1234,read)
  result=lib.target_image_probe(C.byref(state),C.byref(memory),scenario['base'],page)
  expected=C.c_int32(int(original['registers']['rax'],0)&0xffffffff).value
  data=original['inspected_values'];actual=C.string_at(C.byref(state),32).hex();timestamp=struct.pack('<I',state.timestamp).hex()
  expected_calls=[]
  for event in original['state']['events']:
   if not any(n.endswith('!VMMDLL_MemReadEx') for n in event.get('names',[])):continue
   r=event['registers'];v=event['stack_arguments'];expected_calls.append([int(r['rcx'],0),int(r['rdx'],0)&0xffffffff,int(r['r8'],0),int(v[0],0)&0xffffffff,bool(int(v[1],0)),int(v[2],0)])
  differences=[]
  if result!=expected:differences.append(['return',expected,result])
  if actual!=data['0x28dc48:32']:differences.append(['section_state',data['0x28dc48:32'],actual])
  if timestamp!=data['0x28f074:4']:differences.append(['timestamp',data['0x28f074:4'],timestamp])
  if calls!=expected_calls:differences.append(['calls',expected_calls,calls])
  rows.append({'name':scenario['name'],'result':result,'differences':differences})
mismatches=sum(bool(x['differences']) for x in rows)
report={'status':'PASS' if not mismatches and not errors else 'FAIL','scope':'Complete 45A8 C++ vs original CPU; synthetic PE function inputs, not actual game/hardware/application acceptance',
 'cases':len(rows),'mismatches':mismatches,'errors':errors,'results':rows,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'utc':datetime.datetime.now(datetime.timezone.utc).isoformat()}
a.output.write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2));raise SystemExit(0 if report['status']=='PASS' else 1)
