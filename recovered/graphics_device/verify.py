"""EB2-only original GPU lifecycle differential test.

The COM/system boundary is modeled with exact semantic descriptors and event
ordering. 7AEA0 is executed through sampler creation, stopping before A3954;
the remainder and actual D3D objects are covered by the real GPU probe.
Uninitialized original descriptor padding/disabled stencil masks are excluded.
"""
import argparse,ctypes as C,hashlib,json,pathlib,random,socket,struct,sys
assert socket.gethostname().upper()=='PC-20260922EB2'
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for n in ['image','probe','output']:p.add_argument('--'+n,type=pathlib.Path,required=True)
a=p.parse_args();a.output.mkdir(exist_ok=False);(a.output/'failures').mkdir()
raw=a.image.read_bytes();image_sha=hashlib.sha256(raw).hexdigest();assert image_sha=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
base,stack,trap=0x140000000,0x7f000000000,0x7d000000000
storage=C.create_string_buffer(0x41000);arena=(C.addressof(storage)+4095)&~4095
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64);u.mem_map(base,(len(raw)+4095)&~4095);u.mem_write(base,raw);u.mem_map(stack,0x10000);u.mem_map(trap,4096);u.mem_map(arena,0x40000)
lib=C.CDLL(str(a.probe));probe=lib.device_probe;probe.restype=C.c_uint64;probe.argtypes=[C.c_uint32]+[C.c_uint64]*6
mask=(1<<64)-1;rng=random.Random(2026111331);original=False;events=[];callback_errors=[];counts={};scenario={};returned=False;pipeline_done=False;unknown=[];last_pc=0
objects=['device','context','swap','target','vertex_shader','pixel_shader','layout','projection','blend','depth','raster','texture','view','sampler','vertices','indices','factory','adapter','backbuffer','new_vertices','new_indices']
ptrs={name:arena+0x20000+k*0x400 for k,name in enumerate(objects)};names={v:k for k,v in ptrs.items()}
def read(addr,n):return bytes(u.mem_read(addr,n)) if original else C.string_at(addr,n)
def write(addr,data):
 if original:u.mem_write(addr,bytes(data))
 else:C.memmove(addr,bytes(data),len(data))
def qword(addr):return struct.unpack('<Q',read(addr,8))[0]
def putq(addr,value):write(addr,struct.pack('<Q',value))
def cstring(addr):
 b=bytearray()
 for k in range(128):
  ch=read(addr+k,1)
  if ch==b'\0':return b.decode('ascii')
  b+=ch
 raise ValueError('Unterminated API semantic')
def label(addr):return names.get(addr,hex(addr))
def record(name,*values):events.append([name,*values])
def result(name,out=0,obj=None):
 fail=scenario.get('fail_at')==name
 if out and (not fail or scenario.get('write_failure',True)):putq(out,0 if fail else ptrs[obj])
 return 0x80004005 if fail else 0
def handle(name,args):
 counts[name]=counts.get(name,0)+1
 if name=='release':record(name,label(args[0]));return 0
 if name=='free':record(name,hex(args[0]));return 0
 if name=='create_factory':
  record(name,read(args[0],16).hex());status=result(name,args[1],'factory')
  if scenario.get('factory_null'):putq(args[1],0)
  return status
 if name=='enum_adapter':
  record(name,args[1]&0xffffffff,args[2]&0xffffffff,read(args[3],16).hex());status=result(name,args[4],'adapter')
  if scenario.get('adapter_null'):putq(args[4],0)
  return status
 if name=='adapter_desc':record(name,label(args[0]));write(args[1],bytes(304));return scenario.get('desc_status',0)
 if name=='create_device':
  record(name,label(args[0]),args[1]&0xffffffff,args[2],args[3]&0xffffffff,read(args[4],16).hex(),args[5]&0xffffffff,args[6]&0xffffffff,read(args[7],72).hex())
  statuses=scenario.get('device_results',[0]);status=statuses[min(counts[name]-1,len(statuses)-1)]
  if status==0 or scenario.get('write_failure',True):
   for ptr,obj in [(args[8],'swap'),(args[9],'device'),(args[11],'context')]:putq(ptr,0 if status else ptrs[obj])
  if status==0:write(args[10],struct.pack('<I',scenario.get('feature_level',0xb100)))
  return status
 if name=='wait':record(name,args[0]&0xffffffff,args[1],args[2]&0xffffffff,args[3]&0xffffffff,args[4]&0xffffffff);return 0
 if name=='peek':
  record(name,args[1],args[2]&0xffffffff,args[3]&0xffffffff,args[4]&0xffffffff)
  if counts[name]==1 and scenario.get('message') is not None:
   message=scenario['message'];data=bytearray(48);struct.pack_into('<QI4xQQIiiI',data,0,0x11223344,message,0x8877,0x3344,123,7,8,0);write(args[0],data);return 1
  return 0
 if name in ['translate','dispatch']:record(name,read(args[0],48).hex());return 1
 if name=='quit':record(name,args[0]&0xffffffff);return 0
 if name=='get_buffer':record(name,args[1]&0xffffffff,read(args[2],16).hex());return result(name,args[3],'backbuffer')
 if name=='target':record(name,label(args[1]),args[2]);return result(name,args[3],'target')
 if name in ['vertex_shader','pixel_shader']:record(name,read(args[1],args[2]).hex(),args[3]);return result(name,args[4],name)
 if name=='layout':
  items=[]
  for k in range(args[2]&0xffffffff):
   at=args[1]+32*k;items.append([cstring(qword(at)),*struct.unpack('<6I',read(at+8,24))])
  record(name,items,read(args[3],args[4]).hex());return result(name,args[5],'layout')
 if name=='buffer':
  desc=read(args[1],24);size,usage,bind,access,misc,stride=struct.unpack('<6I',desc);obj={1:'new_vertices',2:'new_indices',4:'projection'}[bind]
  payload=None
  if args[2]:payload=[*struct.unpack('<2I',read(args[2]+8,8)),read(qword(args[2]),size).hex()]
  record(name,desc.hex(),payload);return result(obj,args[3],obj)
 if name in ['blend','depth','raster','sampler']:
  size={'blend':264,'depth':52,'raster':40,'sampler':52}[name];desc=bytearray(read(args[1],size))
  if name=='blend':desc[37:40]=b'\0'*3
  if name=='depth':desc[16:20]=b'\0'*4
  record(name,desc.hex());return result(name,args[2],name)
 if name=='texture':record(name,read(args[1],44).hex(),args[2]);return result(name,args[3],'texture')
 if name=='view':record(name,label(args[1]),read(args[2],16).hex());return result(name,args[3],'view')
 if name=='unbind_vertices':record(name,args[1]&0xffffffff,args[2]&0xffffffff,label(qword(args[3])),struct.unpack('<I',read(args[4],4))[0],struct.unpack('<I',read(args[5],4))[0]);return 0
 if name=='unbind_indices':record(name,label(args[1]),args[2]&0xffffffff,args[3]&0xffffffff);return 0
 if name=='map':
  role='vertices' if label(args[1]) in ['vertices','new_vertices'] else 'indices';record(name,label(args[1]),*[v&0xffffffff for v in args[2:5]])
  if scenario.get('map_fail')==role:return 0x80004005
  write(args[5],struct.pack('<QII',arena+(0x10000 if role=='vertices' else 0x14000),123,456));return 0
 if name=='unmap':record(name,label(args[1]),args[2]&0xffffffff);return 0
 if name in ['ia_layout','rs_state']:record(name,label(args[1]));return 0
 if name=='topology':record(name,args[1]&0xffffffff);return 0
 if name in ['vs_cb','ps_srv','ps_sampler']:record(name,args[1]&0xffffffff,args[2]&0xffffffff,label(qword(args[3])));return 0
 if name in ['vs_shader','hs_shader','ds_shader','gs_shader','ps_shader']:record(name,label(args[1]),args[2],args[3]&0xffffffff);return 0
 if name=='so_targets':record(name,args[1]&0xffffffff,args[2],args[3]);return 0
 if name in ['viewports','scissors']:record(name,args[1]&0xffffffff,read(args[2],24 if name=='viewports' else 16).hex());return 0
 if name=='om_targets':record(name,args[1]&0xffffffff,label(qword(args[2])),args[3]);return 0
 if name=='clear':record(name,label(args[1]),read(args[2],16).hex());return 0
 if name=='om_blend':record(name,label(args[1]),args[2],args[3]&0xffffffff);return 0
 if name=='om_depth':record(name,label(args[1]),args[2]&0xffffffff);return 0
 if name=='draw_indexed':record(name,*[v&0xffffffff for v in args[1:4]]);return 0
 raise RuntimeError(('Unexpected boundary',name,args))
callbacks=[];addresses={};mapped=set()
def callback(name,argc=6):
 @C.CFUNCTYPE(C.c_uint64,*([C.c_uint64]*argc))
 def call(*args):
  try:return handle(name,args)
  except Exception as ex:callback_errors.append([name,repr(ex)]);return 0x80004005
 addr=C.cast(call,C.c_void_p).value;callbacks.append(call);addresses[addr]=(name,argc);page=addr&~4095
 if page not in mapped:u.mem_map(page,4096);u.mem_write(page,b'\xc3'*4096);mapped.add(page)
 return addr
cb={name:callback(name,12 if name=='create_device' else 6) for name in ['release','free','create_factory','enum_adapter','adapter_desc','create_device','wait','peek','translate','dispatch','quit','get_buffer','target','vertex_shader','pixel_shader','layout','buffer','blend','depth','raster','sampler','texture','view','unbind_vertices','unbind_indices']}
submit_slots={0x70:'map',0x78:'unmap',0x88:'ia_layout',0xc0:'topology',0x38:'vs_cb',0x58:'vs_shader',0x1e0:'hs_shader',0x200:'ds_shader',0xb8:'gs_shader',0x128:'so_targets',0x158:'rs_state',0x160:'viewports',0x168:'scissors',0x40:'ps_srv',0x48:'ps_shader',0x50:'ps_sampler',0x108:'om_targets',0x190:'clear',0x118:'om_blend',0x120:'om_depth',0x60:'draw_indexed'}
for name in submit_slots.values():cb[name]=callback(name)
C.memset(arena,0,0x40000)
for name,addr in ptrs.items():putq(addr,addr+16);putq(addr+16+0x10,cb['release'])
for obj,mapping in [('device',{0x18:'buffer',0x28:'texture',0x38:'view',0x48:'target',0x58:'layout',0x60:'vertex_shader',0x78:'pixel_shader',0xa0:'blend',0xa8:'depth',0xb0:'raster',0xb8:'sampler'}),('context',{0x90:'unbind_vertices',0x98:'unbind_indices'}),('swap',{0x48:'get_buffer'}),('factory',{0xe8:'enum_adapter'}),('adapter',{0x40:'adapter_desc'})]:
 for slot,name in mapping.items():putq(ptrs[obj]+16+slot,cb[name])
for slot,name in submit_slots.items():putq(ptrs['context']+16+slot,cb[name])
u.mem_write(arena+0x20000,C.string_at(arena+0x20000,0x10000))
for k,name in enumerate(['create_factory','create_device','wait','peek','translate','dispatch','quit']):putq(arena+0x9600+8*k,cb[name])
@C.CFUNCTYPE(None,C.c_void_p,C.c_void_p)
def release_memory(user,pointer):handle('free',[pointer])
memory=(C.c_uint64*4)(0,0,C.cast(release_memory,C.c_void_p).value,0);C.memmove(arena+0x9700,memory,32)
# Test inputs are captured shader bytes only; production receives rebuilt HLSL.
write(arena+0x18000,raw[0x20ae50:0x20b1a0]);write(arena+0x19000,raw[0x20b1a0:0x20b424]);write(arena+0x9500,struct.pack('<4Q',arena+0x18000,0x350,arena+0x19000,0x284))
u.mem_write(arena+0x9400,C.string_at(arena+0x9400,0xc000))
def reg(n):return u.reg_read(getattr(X,'UC_X86_REG_'+n.upper()))
def setreg(n,v):u.reg_write(getattr(X,'UC_X86_REG_'+n.upper()),v)
def ret(value):
 sp=reg('rsp');dest=qword(sp);setreg('rax',value&mask);setreg('rsp',sp+8);setreg('rip',dest)
def code(emu,pc,size,user):
 global returned,pipeline_done,last_pc
 last_pc=pc
 if pc==trap:returned=True;emu.emu_stop();return
 if pc==base+0xa6393:returned=True;emu.emu_stop();return
 if pc==base+0x7b612:pipeline_done=True;returned=True;emu.emu_stop();return
 if pc in addresses:
  name,argc=addresses[pc];args=[reg(x) for x in ['rcx','rdx','r8','r9']]+[qword(reg('rsp')+0x28+8*k) for k in range(max(0,argc-4))]
  try:ret(handle(name,args))
  except Exception as ex:callback_errors.append([name,repr(ex)]);emu.emu_stop()
  return
 if pc==base+0x109620:write(reg('rcx'),bytes([reg('rdx')&255])*reg('r8'));ret(reg('rcx'));return
 if pc==base+0x108f80:write(reg('rcx'),read(reg('rdx'),reg('r8')));ret(reg('rcx'));return
 if pc==base+0xb4dd4:ret(handle('free',[reg('rcx')]));return
 if pc==base+0xf99f9:ret(handle('create_factory',[reg('rcx'),reg('rdx')]));return
 if pc==base+0xeb0bf:
  args=[reg(x) for x in ['rcx','rdx','r8','r9']]+[qword(reg('rsp')+0x28+8*k) for k in range(8)];ret(handle('create_device',args));return
 if not (base+0x7aae0<=pc<base+0x7b612 or base+0xa5fba<=pc<base+0xa6393):unknown.append(hex(pc));emu.emu_stop()
u.hook_add(U.UC_HOOK_CODE,code)
def invalid(emu,access,address,size,value,user):
 callback_errors.append(['invalid-memory',access,hex(address),size,hex(reg('rip')),hex(reg('rax')),hex(reg('rcx'))]);return False
u.hook_add(U.UC_HOOK_MEM_INVALID,invalid)
for rva,name in [(0x10b6d8,'wait'),(0x10b6b8,'peek'),(0x10b6a8,'translate'),(0x10b6b0,'dispatch'),(0x10b6c8,'quit')]:u.mem_write(base+rva,struct.pack('<Q',cb[name]))
mapping=[(0,0x2d8c88,40),(40,0x2d8cb0,4),(48,0x2d8cb8,128),(176,0x2d8d48,16),(192,0x5ea968,1),(0x1000,0x2d8d60,0x8008)]
mapping += [(0x100+at,rva,8) for at,rva in [(0,0x2d8d38),(8,0x2e1d70),(16,0x2e1d80),(24,0x2d8d40),(32,0x2e1d78),(40,0x2e1d88),(48,0x2e1d90)]]
rows=[];failures=[];event_count=0
def check(mode,state,config):
 global original,events,counts,scenario,returned,pipeline_done,last_pc,event_count
 scenario=config;state=bytes(state);original=False;events=[];counts={};callback_errors.clear();write(arena,state)
 if mode==2:write(arena+0x9400,struct.pack('<4i',*config.get('rect',[0,0,1920,1080])))
 if mode==4:write(arena+0x10000,b'\xa5'*0x8000);write(arena+0x30000,bytes(range(256))*128)
 args={0:[arena,arena+0x100],1:[arena,arena+0x100,arena+0x1000,arena+0x9700],2:[arena,0x11224488,arena+0x9400,arena+0x9500,arena+0x9600],4:[arena,arena+0x100,config.get('flags',0)]}[mode]
 native=probe(mode,*(args+[0]*(6-len(args))));cpp=read(arena,0x9100);cpp_gpu=read(arena+0x10000,0x8000) if mode==4 else None;cpp_events=list(events);cpp_errors=list(callback_errors)
 original=True;events=[];counts={};callback_errors.clear();returned=False;pipeline_done=False;unknown.clear();write(arena,state)
 for at,rva,n in mapping:write(base+rva,state[at:at+n])
 if mode==2:write(arena+0x9400,struct.pack('<4i',*config.get('rect',[0,0,1920,1080])))
 if mode==4:write(arena+0x10000,b'\xa5'*0x8000);write(arena+0x30000,bytes(range(256))*128)
 sp=stack+0x8008;write(sp,struct.pack('<Q',trap)+bytes(128));setreg('rsp',sp)
 for name in ['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:setreg(name,0)
 for k in range(16):setreg('xmm'+str(k),0)
 setreg('eflags',2);setreg('mxcsr',0x1f80)
 if mode==2:setreg('rcx',args[1]);setreg('rdx',args[2])
 if mode==4:
  setreg('rsp',stack+0x6000);setreg('rbp',stack+0x6800);setreg('r12',1);setreg('r13',0);setreg('rax',0x6666666666666667);setreg('rcx',struct.unpack_from('<Q',state,0x108)[0]);setreg('xmm15',0x3f800000<<96)
  for rva,flag in [(0x2e86be,1),(0x287684,2),(0x2e81f0,4)]:write(base+rva,bytes([bool(config.get('flags',0)&flag)]))
 error=None
 try:u.emu_start(base+{0:0x7acec,1:0x7aae0,2:0x7aea0,4:0xa5fba}[mode],0,count=500000)
 except Exception as ex:error=str(ex)
 for at,rva,n in mapping:write(arena+at,read(base+rva,n))
 result=1 if pipeline_done else reg('rax')&255;observed=read(arena,0x9100)
 gpu_ok=mode!=4 or cpp_gpu==read(arena+0x10000,0x8000)
 good=returned and not unknown and not error and not cpp_errors and not callback_errors and cpp==observed and gpu_ok and cpp_events==events and (mode in [1,4] or native==result)
 row={'id':len(rows),'mode':mode,'scenario':config,'events':len(events),'match':good};rows.append(row);event_count+=len(events)
 if not good:
  bad=dict(row,error=error,unknown=list(unknown),last_pc=hex(last_pc),returned=returned,pipeline_done=pipeline_done,gpu_payload_match=gpu_ok,native=native,original=result,native_errors=cpp_errors,original_errors=list(callback_errors),differences=[k for k,(x,y) in enumerate(zip(cpp,observed)) if x!=y][:32],native_events=cpp_events,original_events=list(events));failures.append(bad)
  if len(failures)<=8:
   for suffix,content in [('input',state),('cpp',cpp),('original',observed)]: (a.output/'failures'/f'{row["id"]:04}-{suffix}.bin').write_bytes(content)
  (a.output/'failures'/f'{row["id"]:04}.json').write_text(json.dumps(bad,indent=2),encoding='utf-8')
 if len(rows)%100==0:print(json.dumps({'done':len(rows),'mismatches':len(failures),'mode':mode}),flush=True)
 original=False
def fresh():return bytearray(b'\xa5'*0x9100)
def state_ptrs(state,values):
 for k,value in enumerate(values):struct.pack_into('<Q',state,48+8*k,value)
for n in range(360):
 state=fresh();state_ptrs(state,[ptrs[name] for name in objects[:16]]);struct.pack_into('<2Q',state,160,ptrs['vertices'] if n%3 else 0,ptrs['indices'] if n%4 else 0)
 vbytes=[0,1,19,20,21,1999,2000,20000,-1,-21][n%10];ibytes=[0,1,3,4,5,1023,4096,8192,-1,-5][n//10%10]
 vc=[0,1,100,1000,2**64-1][n//50%5];ic=[0,1,256,4096,2**64-1][n//70%5];struct.pack_into('<2Q',state,176,vc,ic)
 vb,ib=arena+0x30000,arena+0x38000;struct.pack_into('<6Q',state,0x100,vb,vb+20,vb+vbytes,ib,ib+4,ib+ibytes)
 check(0,state,{'fail_at':[None,'new_vertices','new_indices'][n%3],'write_failure':n%2==0})
for n in range(180):
 state=fresh();state_ptrs(state,[ptrs[name] if (n==0 or rng.randrange(2)) else 0 for name in objects[:16]]);struct.pack_into('<2Q',state,176,rng.getrandbits(64),rng.getrandbits(64))
 struct.pack_into('<6Q',state,0x100,*[rng.randrange(0x10000,0x1000000) if rng.randrange(3) else 0 for _ in range(6)])
 check(1,state,{})
scenarios=[{}, {'factory_null':True},{'adapter_null':True},{'desc_status':0x80004005},*({'fail_at':name,'write_failure':write} for name in ['create_factory','enum_adapter','get_buffer','target','vertex_shader','pixel_shader','layout','projection','blend','depth','raster','texture','view','sampler'] for write in [False,True])]
for hr in [0x887a0005,0x887a0006,0x887a0007,0x887a0020,0x80004005,0x80070057]:
 scenarios += [{'device_results':[hr,0]},{'device_results':[hr]*30+[0]},{'device_results':[hr]*31},{'device_results':[hr,0],'message':0x20},{'device_results':[hr,0],'message':0x12}]
for config in scenarios:
 for rect in [[0,0,1920,1080],[-7680,-2160,-3840,0],[10,20,10,20],[200,300,100,100]]:
  state=fresh();state_ptrs(state,[0]*16);struct.pack_into('<2Q',state,176,0,0);config=dict(config,rect=rect);check(2,state,config)
for n in range(384):
 state=fresh();state_ptrs(state,[ptrs[name] for name in objects[:16]]);vc=[0,1,3,16,63,99][n%6];ic=[0,1,3,15,63,131][n//6%6];vbytes=vc*20+(n%3);ibytes=ic*4+(n%4)
 struct.pack_into('<6Q',state,0x100,arena+0x30000,arena+0x30000+vbytes,arena+0x30000+4000,arena+0x34000,arena+0x34000+ibytes,arena+0x34000+4000)
 struct.pack_into('<2Q',state,176,200 if n%7 else 0,1000 if n%11 else 0);struct.pack_into('<I',state,40,[0x9fff,0xa000,0xa100,0xb000,0xb100,0xffffffff][n//16%6])
 check(4,state,{'flags':n%8,'map_fail':[None,'vertices','indices'][n//8%3],'fail_at':[None,'new_vertices','new_indices'][n//24%3]})
# These stable runtime tables were captured after original initialization.
# Their generating sin/cos/acos functions have their own original-code evidence.
original=False;probe(3,arena+0xa000,0,0,0,0,0);tables=C.string_at(arena+0xa000,12960);expected=raw[0x2e1da0:0x2e4aa0]+raw[0x2e4aa0:0x2e5040]
table_ok=tables==expected
if not table_ok:(a.output/'arc-cpp.bin').write_bytes(tables);(a.output/'arc-reference.bin').write_bytes(expected)
(a.output/'cases.jsonl').write_text(''.join(json.dumps(r)+'\n' for r in rows),encoding='utf-8')
report={'cases':len(rows),'mismatches':len(failures),'modes':{str(k):sum(row['mode']==k for row in rows) for k in [0,1,2,4]},'compared_state_bytes':len(rows)*0x9100,'compared_upload_arena_bytes':384*0x8000,'api_events_compared':event_count,'arc_tables_match':table_ok,'arc_points':1440,'arc_segment_bytes':1440,'arc_differences':sum(x!=y for x,y in zip(tables,expected)),'image_sha256':image_sha,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'source_identity':{p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in pathlib.Path(__file__).resolve().parent.iterdir() if p.is_file()},'execution_vm':socket.gethostname(),'mode2_original_stop_rva':'0x7b612','mode4_original_range':['0xa5fba','0xa6393'],'boundary_models':['COM methods with semantic descriptor/event comparison','CreateDXGIFactory1','D3D11CreateDeviceAndSwapChain','message pump','heap free','memset/memcpy'],'uninitialized_descriptor_bytes_excluded':['blend padding 37..39','disabled stencil masks/padding 16..19','unused SRV union tail 16..23'],'whole_application':False}
(a.output/'verification.json').write_text(json.dumps(report,indent=2),encoding='utf-8');print(json.dumps(report),flush=True);sys.exit(bool(failures) or not table_ok)
