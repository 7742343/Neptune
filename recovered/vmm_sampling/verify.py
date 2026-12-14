"""EB2 only: complete original E7B74 and original RNG vs compiled source.
Only VMM/LC, Sleep, diagnostic sink and __chkstk are explicit boundaries.
This is differential unit input, not a DMA fixture or actual device validation.
"""
import argparse,ctypes as C,datetime,hashlib,json,pathlib,random,socket,struct,sys
assert socket.gethostname().upper()=='PC-20260922EB2'
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for key in ('image','probe','output'):p.add_argument('--'+key,type=pathlib.Path,required=True)
a=p.parse_args();a.output.mkdir();raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
B,S,H,T=0x140000000,0x7f000000000,0x7e000000000,0x7d000000000
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
for addr,size in ((B,(len(raw)+4095)&~4095),(S,0x20000),(H,0x100000),(T,0x1000)):u.mem_map(addr,size)
u.mem_write(B,raw);u.mem_write(T,b'\xcc'*4096)
def get(addr,fmt):return struct.unpack('<'+fmt,u.mem_read(addr,struct.calcsize('<'+fmt)))
def put(addr,fmt,*args):u.mem_write(addr,struct.pack('<'+fmt,*args))
def reg(n):return u.reg_read(getattr(X,'UC_X86_REG_'+n.upper()))
def setreg(n,v):u.reg_write(getattr(X,'UC_X86_REG_'+n.upper()),v)
def ret(value=None):
 sp=reg('rsp');dest=get(sp,'Q')[0];setreg('rsp',sp+8);setreg('rip',dest)
 if value is not None:setreg('rax',value&0xffffffffffffffff)
slots={'map':0x5eadc0,'vmm_free':0x5eb288,'get':0x5eb290,'set':0x5eb298,'command':0x5eb258,'leech_free':0x5eb160,'read':0x5eb188,'sleep':0x10b1b0}
names={T+0x100+i*16:name for i,name in enumerate(slots)}
Map=C.CFUNCTYPE(C.c_int32,C.c_uint64,C.POINTER(C.c_void_p));Free=C.CFUNCTYPE(None,C.c_void_p)
Get=C.CFUNCTYPE(C.c_int32,C.c_uint64,C.c_uint64,C.POINTER(C.c_uint64));Set=C.CFUNCTYPE(C.c_int32,C.c_uint64,C.c_uint64,C.c_uint64)
Command=C.CFUNCTYPE(C.c_int32,C.c_uint64,C.c_uint64,C.c_uint32,C.c_void_p,C.POINTER(C.c_void_p),C.POINTER(C.c_uint32))
Read=C.CFUNCTYPE(C.c_int32,C.c_uint64,C.c_uint64,C.c_uint32,C.c_void_p);Sleep=C.CFUNCTYPE(None,C.c_uint32)
Notice=C.CFUNCTYPE(None,C.c_void_p,C.c_uint32,C.c_uint32,C.c_uint32)
class Api(C.Structure):_fields_=[('map',Map),('vmm_free',Free),('get',Get),('set',Set),('command',Command),('leech_free',Free),('read',Read),('sleep',Sleep),('user',C.c_void_p),('notice',Notice)]
lib=C.CDLL(str(a.probe));lib.vmm_sampling_probe.argtypes=[C.c_uint64,C.POINTER(C.c_uint64),C.c_uint32,C.POINTER(C.c_uint32),C.POINTER(Api)]
lib.vmm_sampling_probe.restype=C.c_uint32;lib.vmm_sampling_format.argtypes=[C.c_uint32];lib.vmm_sampling_format.restype=C.c_char_p;lib.vmm_sampling_suffix.restype=C.c_char_p
format_rvas=[0x1f8618,0x1f8670,0x1f86a0,0x1f8718,0x1f8760]
for i,rva in enumerate(format_rvas):assert lib.vmm_sampling_format(i)==raw[rva:raw.index(0,rva)]
assert lib.vmm_sampling_suffix()==raw[0x1f8658:raw.index(0,0x1f8658)]
base_range=[(0x1000000,0x200000)]
def scenario(name,**kw):
 out=dict(name=name,maps=[(1,base_range)],set_ok=1,command=True,command_ok=1,lc_ranges=base_range,lc_size=None,leech_free=True,read=True,read_mode=0,get_ok=1,leech=0xabcde000)
 out.update(kw);return out
scenarios=[scenario('initial'),scenario('ignored-initial-return',maps=[(0,base_range)]),scenario('no-read',read=False),scenario('read-all-fail',read_mode=2),scenario('read-half-fail',read_mode=1),scenario('read-get-fails',get_ok=0),scenario('read-null-handle',leech=0),scenario('zero-range',maps=[(1,[(0x1000000,0)])]),scenario('below-16mb',maps=[(1,[(0x100000,0x100000)])]),scenario('unaligned',maps=[(1,[(0x1000001,0x10ff)])]),scenario('zero-span',maps=[(1,[(1,0xffffffffffffffff)])]),scenario('gaps',maps=[(1,[(0x1000001,4095),(0x1800000,0x2000),(0x100000000,0x3000)])])]
for i in range(1,5):scenarios.append(scenario('retry-'+str(i),maps=[(0,None)]*i+[(1,base_range)]))
scenarios += [scenario('empty-header',maps=[(1,[]),(1,base_range)]),scenario('retry-failed-with-output',maps=[(0,None),(0,base_range),(1,base_range)]),scenario('truncate',maps=[(1,[(0x1000000+i*0x10000,0 if i%8==0 else 0x8000) for i in range(80)])])]
for name,extra in [('lc',{}),('no-command',{'command':False}),('no-lc-free',{'leech_free':False}),('lc-get-fails',{'get_ok':0}),('lc-null',{'leech':0}),('lc-command-fails',{'command_ok':0}),('lc-small',{'lc_size':23}),('lc-tail',{'lc_size':25}),('lc-empty',{'lc_ranges':[]}),('lc-zero',{'lc_ranges':[(0,0)]}),('lc-truncate',{'lc_ranges':[(0x1000000+i*0x10000,0x8000) for i in range(70)]}),('refresh-stops',{'set_ok':0})]:
 scenarios.append(scenario(name,maps=[(0,None)],**extra))
class Environment:
 def __init__(self,s,native=False):self.s=s;self.native=native;self.events=[];self.map_index=0;self.buffers=[];self.allocated={};self.next=H+0x1000
 def alloc(self,data):
  if self.native:
   buf=C.create_string_buffer(data);self.buffers.append(buf);address=C.addressof(buf)
  else:address=self.next;self.next=(address+len(data)+4095)&~4095;u.mem_write(address,data)
  self.allocated[address]=len(self.allocated)+1;return address
 def mapped(self):
  index=self.map_index;self.map_index+=1;ok,rs=self.s['maps'][min(index,len(self.s['maps'])-1)]
  self.events.append(['map',ok,rs]);data=None
  if rs is not None:data=bytes(24)+struct.pack('<II',len(rs),0)+b''.join(struct.pack('<QQ',*r) for r in rs)
  return ok,self.alloc(data) if data is not None else 0
 def free(self,kind,address):self.events.append([kind,self.allocated[address]])
 def config_get(self,handle,option):
  assert handle==0x12340000 and option==0x4000001000000000
  self.events.append(['get',option,self.s['get_ok'],self.s['leech']]);return self.s['get_ok'],self.s['leech']
 def config_set(self,handle,option,value):
  assert handle==0x12340000 and option==0x2003000500000000 and value==1
  self.events.append(['set',option,value,self.s['set_ok']]);return self.s['set_ok']
 def command(self,handle,option,size,data):
  assert handle==self.s['leech'] and option==0x4000040000000000 and size==0 and not data
  rows=self.s['lc_ranges'];buf=b''.join(struct.pack('<QQQ',r[0],r[1],0x55) for r in rows)
  size=len(buf) if self.s['lc_size'] is None else self.s['lc_size'];buf=buf.ljust(size,b'\x77')
  address=self.alloc(buf or b'\0');self.events.append(['command',option,size,self.s['command_ok']]);return self.s['command_ok'],address,size
 def read(self,handle,address,size):
  assert handle==self.s['leech'] and size==4096
  ok=1 if self.s['read_mode']==0 else int(bool((address>>12)&1)) if self.s['read_mode']==1 else 0
  self.events.append(['read',address,size,ok]);return ok
 def notice(self,kind,a,b):self.events.append(['notice',kind,a,b])
env=None;stopped=False;unknown=[]
def code(uc,pc,size,_):
 global stopped
 r=pc-B
 if pc==T:stopped=True;uc.emu_stop();return
 if r==0xf4f40:ret();return
 if r==0xb3f1c:
  kind=format_rvas.index(reg('rcx')-B);first=reg('rdx')&0xffffffff if kind!=4 else 0;second=reg('r8')&0xffffffff if kind in (0,3) else int(reg('r8')==B+0x1f8658) if kind==1 else 0
  env.notice(kind,first,second);ret();return
 name=names.get(pc)
 if name=='map':
  assert reg('rcx')==0x12340000
  ok,address=env.mapped();put(reg('rdx'),'Q',address);ret(ok);return
 if name in ('vmm_free','leech_free'):env.free(name,reg('rcx'));ret();return
 if name=='get':
  ok,value=env.config_get(reg('rcx'),reg('rdx'))
  if ok:put(reg('r8'),'Q',value)
  ret(ok);return
 if name=='set':ret(env.config_set(reg('rcx'),reg('rdx'),reg('r8')));return
 if name=='command':
  ok,address,n=env.command(reg('rcx'),reg('rdx'),reg('r8'),reg('r9'));out,count=get(reg('rsp')+0x28,'QQ');put(out,'Q',address);put(count,'I',n);ret(ok);return
 if name=='read':ret(env.read(reg('rcx'),reg('rdx'),reg('r8')));return
 if name=='sleep':env.events.append(['sleep',reg('rcx')]);ret();return
 if 0xe7b74<=r<0xe7fca or 0xb4e40<=r<0xb4e59:return
 unknown.append(hex(pc));uc.emu_stop()
u.hook_add(U.UC_HOOK_CODE,code)
checks=0;event_count=0
for case in scenarios:
 for wanted in (0,7):
  for seed in (0,0xfedcba98):
   env=Environment(case);stopped=False;unknown=[]
   u.mem_write(S,b'\0'*0x20000);u.mem_write(H,b'\0'*0x100000)
   for n in ('rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15'):setreg(n,0)
   for addr,name in names.items():put(B+slots[name],'Q',0 if name in ('read','command','leech_free') and not case[name] else addr)
   sp=S+0x18000;setreg('rsp',sp);put(sp,'Q',T);setreg('rcx',H);setreg('rdx',wanted);setreg('eflags',2)
   output_initial=b'\xa5'*512;u.mem_write(H,output_initial);put(B+0x28f038,'Q',0x12340000);put(B+0x5ea9e0,'I',seed)
   u.emu_start(B+0xe7b74,0,count=500000)
   assert stopped and not unknown,(case['name'],unknown,hex(reg('rip')))
   expected=(reg('rax')&0xffffffff,get(B+0x5ea9e0,'I')[0],bytes(u.mem_read(H,512)),env.events)
   native=Environment(case,True)
   @Map
   def map_api(h,out):
    assert h==0x12340000
    ok,address=native.mapped();out[0]=address;return ok
   @Free
   def vmm_free(address):native.free('vmm_free',address)
   @Free
   def leech_free(address):native.free('leech_free',address)
   @Get
   def get_api(h,opt,out):
    ok,value=native.config_get(h,opt)
    if ok:out[0]=value
    return ok
   @Set
   def set_api(h,opt,value):return native.config_set(h,opt,value)
   @Command
   def command_api(h,opt,n,data,out,size):
    ok,address,count=native.command(h,opt,n,data);out[0]=address;size[0]=count;return ok
   @Read
   def read_api(h,addr,size,out):return native.read(h,addr,size)
   @Sleep
   def sleep_api(ms):native.events.append(['sleep',ms])
   @Notice
   def notice_api(_,code,a,b):native.notice(code,a,b)
   api=Api(map_api,vmm_free,get_api,set_api,command_api if case['command'] else Command(),leech_free if case['leech_free'] else Free(),read_api if case['read'] else Read(),sleep_api,None,notice_api)
   output=(C.c_uint64*64).from_buffer_copy(output_initial);state=C.c_uint32(seed)
   count=lib.vmm_sampling_probe(0x12340000,output,wanted,C.byref(state),C.byref(api))
   got=(count,state.value,bytes(output),native.events);checks+=1;event_count+=len(expected[3])
   if expected!=got:
    failure={'case':case,'wanted':wanted,'seed':seed,'expected':[expected[0],expected[1],expected[2].hex(),expected[3]],'actual':[got[0],got[1],got[2].hex(),got[3]]}
    (a.output/'mismatch.json').write_text(json.dumps(failure,indent=2));raise AssertionError((case['name'],wanted,seed))
result={'status':'PASS','cases':checks,'scenarios':len(scenarios),'mismatches':0,'api_events':event_count,'original_ranges':['E7B74..E7FCA','B4E40..B4E59'],'original_rng_executed':True,'diagnostic_formats_byte_identical':True,'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'boundaries':['VMM and LC API inputs/results','Sleep','diagnostic sink','__chkstk stack commitment'],'physical_dma':False,'whole_application':False,'execution_vm':socket.gethostname(),'utc':datetime.datetime.now(datetime.timezone.utc).isoformat()}
(a.output/'verification.json').write_text(json.dumps(result,indent=2));print(json.dumps(result),flush=True)
