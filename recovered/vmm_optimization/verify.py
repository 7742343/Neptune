"""EB2 E920C original protected CPU code versus compiled reconstruction.
Explicit boundary inputs: VMM, sampler (independently verified), allocation,
QPC and diagnostics. These are not live DMA or application acceptance.
"""
import argparse,ctypes as C,datetime,hashlib,json,pathlib,socket,struct,subprocess,sys
assert socket.gethostname().upper()=='PC-20260922EB2'
p=argparse.ArgumentParser()
for key in ('case','observer','probe','output'):p.add_argument('--'+key,type=pathlib.Path,required=True)
p.add_argument('--start',type=int,default=0);p.add_argument('--limit',type=int,default=99)
a=p.parse_args();a.output.mkdir(exist_ok=True,parents=True)
B=0x140000000;OPTION=0x4000000f00000000;HANDLE=0x12340000;SCATTER=0x1234567800
def scenario(name,**changes):
 d=dict(name=name,get_ok=1,previous=7,sampled=29,steps=[1000,1000],failed=[],retained=None);d.update(changes);return d
scenarios=[
 scenario('get-failed',get_ok=0,previous=0,sampled=0,retained='vmm-optimize-getfail-01.json'),
 scenario('sample-short',previous=3,sampled=28,retained='vmm-optimize-short-01.json'),
 scenario('balanced',previous=0,retained='vmm-optimize-observe-07.json'),
 scenario('null-scatter',previous=3,failed=['Scatter_Initialize'],retained='vmm-optimize-initfail-01.json'),
 scenario('low-speeds',steps=[2000000,999999],retained='vmm-optimize-low-speed-01.json'),
 scenario('ignored-api-failures',steps=[1499,2001],failed=['ConfigSet','Scatter_PrepareEx','Scatter_ExecuteRead','Scatter_Clear'],retained='vmm-optimize-api-fail-01.json'),
 scenario('sample-empty',sampled=0),scenario('sample-one',sampled=1),
 scenario('threshold-below',steps=[100000,57999]),
 scenario('threshold-equal-rounded',steps=[100000,58000]),
 scenario('threshold-above',steps=[100000,59000]),
 scenario('mode0-faster',steps=[1000,2000]),
]
Get=C.CFUNCTYPE(C.c_int32,C.c_uint64,C.c_uint64,C.POINTER(C.c_uint64));Set=C.CFUNCTYPE(C.c_int32,C.c_uint64,C.c_uint64,C.c_uint64)
Init=C.CFUNCTYPE(C.c_uint64,C.c_uint64,C.c_uint32,C.c_uint32)
Prepare=C.CFUNCTYPE(C.c_int32,C.c_uint64,C.c_uint64,C.c_uint32,C.c_void_p,C.POINTER(C.c_uint32))
Execute=C.CFUNCTYPE(C.c_int32,C.c_uint64);Clear=C.CFUNCTYPE(C.c_int32,C.c_uint64,C.c_uint32,C.c_uint32);Close=C.CFUNCTYPE(None,C.c_uint64)
Alloc=C.CFUNCTYPE(C.c_void_p,C.c_void_p,C.c_size_t);Free=C.CFUNCTYPE(None,C.c_void_p,C.c_void_p)
Sample=C.CFUNCTYPE(C.c_uint32,C.c_void_p,C.c_uint64,C.POINTER(C.c_uint64),C.c_uint32)
Clock=C.CFUNCTYPE(C.c_int64,C.c_void_p);Wait=C.CFUNCTYPE(None,C.c_void_p,C.c_uint32);Notice=C.CFUNCTYPE(None,C.c_void_p,C.c_uint32,C.c_double,C.c_uint32)
class Api(C.Structure):
 _fields_=[('get',Get),('set',Set),('initialize',Init),('prepare',Prepare),('execute',Execute),('clear',Clear),('close',Close),('user',C.c_void_p),('allocate',Alloc),('release',Free),('sample',Sample),('clock',Clock),('wait',Wait),('notice',Notice)]
lib=C.CDLL(str(a.probe));lib.vmm_optimization_probe.argtypes=[C.c_uint64,C.POINTER(C.c_float),C.POINTER(Api)];lib.vmm_optimization_probe.restype=C.c_uint32
lib.vmm_optimization_format.argtypes=[C.c_uint32];lib.vmm_optimization_format.restype=C.c_char_p
raw=(a.case/'capture-01/mapped_image.bin').read_bytes();formats=[lib.vmm_optimization_format(i).decode() for i in range(4)]
for f in formats:assert f.encode()+b'\0' in raw
def bits(value):return struct.pack('<d',value).hex()
def fbits(value):return struct.pack('<f',value).hex()
def token(allocations,address):
 if not address:return None
 for ident,(base,size) in enumerate(allocations,1):
  if base<=address<base+size:return [ident,address-base]
 raise AssertionError(('unknown pointer',hex(address),allocations))
def original_events(d):
 assert d['state']['stop']=='returned' and not d['state']['fault'] and not d['error'],d['state']['stop']
 out=[];allocations=[]
 for e in d['state']['events']:
  names=e.get('names',[]);kind=e.get('kind');r={k:int(v,16) for k,v in e.get('registers',{}).items()}
  if kind=='E920C-entry':continue
  if kind=='E7B74-explicit-boundary':out.append(['sample',HANDLE,token(allocations,int(e['output'],16)),e['wanted'],e['result']]);continue
  if kind=='diagnostic':
   notice=formats.index(e['format']);value=float(r['rdx']) if notice==0 else struct.unpack('<d',struct.pack('<Q',r['rdx']))[0]
   out.append(['notice',notice,bits(value),r['r8'] if notice==0 else 0]);continue
  if names==['recorded allocation']:
   size=int(e['argument'],16);address=int(e['result'],16);allocations.append((address,size));out.append(['allocate',size,len(allocations)]);continue
  if names==['recorded release']:out.append(['release',token(allocations,int(e['argument'],16))]);continue
  if any(n.endswith('!QueryPerformanceCounter') for n in names):
   parent=int(e['stack_arguments'][1],16)
   if parent==B+0xb1520:out.append(['wait',2000])
   elif not B+0xb1510<=parent<B+0xb153c:out.append(['clock',e['explicit_boundary_qpc']//1000])
   continue
  if 'vmm.dll!VMMDLL_ConfigGet' in names:
   model=e['explicit_boundary_model'];out.append(['get',r['rcx'],r['rdx'],model['result'],int(model['output'],16) if model['result'] else None]);continue
  if 'vmm.dll!VMMDLL_ConfigSet' in names:out.append(['set',r['rcx'],r['rdx'],r['r8'],e['explicit_boundary_return']]);continue
  if 'vmm.dll!VMMDLL_Scatter_Initialize' in names:out.append(['initialize',r['rcx'],r['rdx']&0xffffffff,r['r8']&0xffffffff,e['explicit_boundary_return']]);continue
  if 'vmm.dll!VMMDLL_Scatter_PrepareEx' in names:out.append(['prepare',r['rcx'],r['rdx'],r['r8']&0xffffffff,token(allocations,r['r9']),int(e['stack_arguments'][0],16),e['explicit_boundary_return']]);continue
  if 'vmm.dll!VMMDLL_Scatter_ExecuteRead' in names:out.append(['execute',r['rcx'],e['explicit_boundary_return']]);continue
  if 'vmm.dll!VMMDLL_Scatter_Clear' in names:out.append(['clear',r['rcx'],r['rdx']&0xffffffff,r['r8']&0xffffffff,e['explicit_boundary_return']]);continue
  if 'vmm.dll!VMMDLL_Scatter_CloseHandle' in names:out.append(['close',r['rcx']]);continue
  raise AssertionError(('unhandled event',e))
 writes=[e for e in d['state']['writes'] if e['rva']=='0x28f050']
 assert writes and writes[0]['value']=='0x0'
 return out,int(d['registers']['rax'],16)&0xffffffff,struct.pack('<I',int(writes[-1]['value'],16)).hex()
class Source:
 def __init__(self,s):self.s=s;self.events=[];self.allocations=[];self.buffers=[];self.qpc=1000000;self.mode=0
 def result(self,name):return int(name not in self.s['failed'])
 def get(self,h,o,p):
  if self.s['get_ok']:p[0]=self.s['previous']
  self.events.append(['get',h,o,self.s['get_ok'],self.s['previous'] if self.s['get_ok'] else None]);return self.s['get_ok']
 def set(self,h,o,v):self.mode=v;r=self.result('ConfigSet');self.events.append(['set',h,o,v,r]);return r
 def initialize(self,h,p,f):r=SCATTER if self.result('Scatter_Initialize') else 0;self.events.append(['initialize',h,p,f,r]);return r
 def prepare(self,h,p,n,b,read):r=self.result('Scatter_PrepareEx');self.events.append(['prepare',h,p,n,token(self.allocations,b),C.cast(read,C.c_void_p).value or 0,r]);return r
 def execute(self,h):r=self.result('Scatter_ExecuteRead');self.events.append(['execute',h,r]);return r
 def clear(self,h,p,f):r=self.result('Scatter_Clear');self.events.append(['clear',h,p,f,r]);return r
 def close(self,h):self.events.append(['close',h])
 def allocate(self,_,n):
  b=C.create_string_buffer(b'\xa5'*n,n);self.buffers.append(b);address=C.addressof(b);self.allocations.append((address,n));self.events.append(['allocate',n,len(self.allocations)]);return address
 def release(self,_,p):self.events.append(['release',token(self.allocations,p)])
 def sample(self,_,h,p,n):
  for i in range(self.s['sampled']):p[i]=0x1000000+i*0x10000
  self.events.append(['sample',h,token(self.allocations,C.addressof(p.contents)),n,self.s['sampled']]);return self.s['sampled']
 def clock(self,_):self.qpc+=self.s['steps'][self.mode];value=self.qpc//1000;self.events.append(['clock',value]);return value
 def wait(self,_,n):self.qpc+=40000000;self.events.append(['wait',n])
 def notice(self,_,kind,value,second):self.events.append(['notice',kind,bits(value),second])
 def run(self):
  callbacks=[Get(self.get),Set(self.set),Init(self.initialize),Prepare(self.prepare),Execute(self.execute),Clear(self.clear),Close(self.close)]
  callbacks2=[Alloc(self.allocate),Free(self.release),Sample(self.sample),Clock(self.clock),Wait(self.wait),Notice(self.notice)]
  api=Api(*callbacks,None,*callbacks2);speed=C.c_float(-123.5);result=lib.vmm_optimization_probe(HANDLE,C.byref(speed),C.byref(api));return self.events,result,fbits(speed.value)
records=[];events=0
for s in scenarios[a.start:a.start+a.limit]:
 path=a.case/s['retained'] if s['retained'] else a.output/(s['name']+'-original.json')
 if not path.exists():
  cmd=[sys.executable,'-B','-X','utf8',str(a.observer),str(a.case),str(path),'--target','0xe920c','--model-heap','--model-scatter','--segments','8','--sample-count',str(s['sampled']),'--get',f'{OPTION:#x}:{s["get_ok"]}:{s["previous"]}','--qpc-step',str(s['steps'][0]),'--qpc-step-mode1',str(s['steps'][1])]
  for f in s['failed']:cmd+=['--fail-api',f]
  run=subprocess.run(cmd,capture_output=True,text=True,timeout=80)
  (a.output/(s['name']+'-observer.log')).write_text(run.stdout+'\n'+run.stderr)
  assert run.returncode==0,(s['name'],run.stderr)
 original=json.loads(path.read_text());expected=original_events(original);source=Source(s);actual=source.run()
 if actual!=expected:
  detail={'scenario':s,'source':actual,'original':expected}
  (a.output/(s['name']+'-mismatch.json')).write_text(json.dumps(detail,indent=2))
  first=next((i for i,(x,y) in enumerate(zip(actual[0],expected[0])) if x!=y),None)
  print(json.dumps({'name':s['name'],'first_event_difference':first,'event_source':actual[0][first] if first is not None else None,'event_original':expected[0][first] if first is not None else None,'results':[actual[1:],expected[1:]]}),flush=True)
  raise AssertionError(s['name'])
 events+=len(actual[0]);records.append({'name':s['name'],'events':len(actual[0]),'result':actual[1],'speed_bits':actual[2],'original_path':str(path),'original_sha256':hashlib.sha256(path.read_bytes()).hexdigest()})
 print(json.dumps(records[-1]),flush=True)
report={'status':'PASS','scope':'E920C original protected CPU versus compiled source, explicit external input boundaries; not hardware or full application acceptance','cases':len(records),'api_events':events,'mismatches':0,'original_image_sha256':hashlib.sha256(raw).hexdigest(),'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'records':records,'utc':datetime.datetime.now(datetime.timezone.utc).isoformat()}
(a.output/f'verification-{a.start}.json').write_text(json.dumps(report,indent=2));print(json.dumps({k:v for k,v in report.items() if k!='records'}))
