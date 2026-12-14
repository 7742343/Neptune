"""Verified EB2: original native InitializeEx retry loop vs recovered C++."""
import argparse,ctypes as C,hashlib,json,pathlib,socket,struct,sys
if socket.gethostname().upper()!='PC-20260922EB2':raise SystemExit('Verified EB2 only')
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for n in ('image','probe','output'):p.add_argument('--'+n,type=pathlib.Path,required=True)
a=p.parse_args();a.output.mkdir(exist_ok=False)
raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest();assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
B,S,H,T=0x140000000,0x7f000000000,0x7e000000000,0x7d000000000
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
for address,size in [(B,(len(raw)+4095)&~4095),(S,0x100000),(H,0x10000),(T,4096)]:u.mem_map(address,size)
u.mem_write(B,raw);u.mem_write(T,b'\xcc'*4096)
def reg(n):return u.reg_read(getattr(X,'UC_X86_REG_'+n.upper()))
def setreg(n,v):u.reg_write(getattr(X,'UC_X86_REG_'+n.upper()),v)
def put(ad,fmt,*v):u.mem_write(ad,struct.pack('<'+fmt,*v))
def get(ad,fmt):return struct.unpack('<'+fmt,u.mem_read(ad,struct.calcsize('<'+fmt)))
def text(ad,wide=False):
 b=bytearray();step=2 if wide else 1
 while True:
  part=bytes(u.mem_read(ad,step))
  if not any(part):return b.decode('utf-16le' if wide else 'ascii')
  b+=part;ad+=step
def ret(value=0):
 sp=reg('rsp');dest=get(sp,'Q')[0];setreg('rax',value);setreg('rsp',sp+8);setreg('rip',dest)
slots={name:get(B+rva,'Q')[0] for name,rva in [('init',0x5eb268),('free',0x10b2e8),('wait',0x10b298),('close',0x10b1f0)]}
for ad in set(slots.values()):
 try:u.mem_map(ad&~4095,4096)
 except U.UcError:pass
events=[];call=0;scenario=None;stopped=False;unknown=[]
def error_bytes(i):
 kind=(scenario['kind']+i)%3
 out=bytearray(0x50);struct.pack_into('<I',out,0x4c,0 if kind!=2 else len('device error '+str(i)))
 out+=('device error '+str(i)+'\0').encode('utf-16le')
 return kind,out
def code(uc,pc,size,_):
 global call,stopped
 r=pc-B
 if r==0xf1c8:stopped=True;uc.emu_stop();return
 if pc==slots['init']:
  values=[text(v) for v in get(reg('rdx'),'Q'*reg('rcx'))]
  old_error=get(reg('r8'),'Q')[0];events.append(['initialize',values,bool(old_error),get(B+0x28f038,'Q')[0]])
  if call<scenario['failures']:
   kind,data=error_bytes(call);u.mem_write(H+0x8000,bytes(data));put(reg('r8'),'Q',H+0x8000 if kind else 0);value=0
  else:value=0x123456789a
  call+=1;ret(value);return
 if pc==slots['free']:events.append(['free']);ret();return
 if r==0xa91ec:
  assert reg('rcx')==5 and reg('rdx')==B+0xc640 and reg('r8')==B+0xc65c and reg('r9')==1
  events.append(['retry',text(get(reg('rsp')+0x28,'Q')[0],True)]);ret();return
 if pc==slots['wait']:
  assert reg('rcx')==0x12345 and reg('rdx')&0xffffffff==0xffffffff
  events.append(['wait']);put(B+0x28eff4,'I',(scenario['language']+call)%13);ret();return
 if pc==slots['close']:
  assert reg('rcx')==0x12345
  events.append(['close']);ret();return
 if r==0xb4dd4:ret();return
 allowed=[(0xf0dd,0xf1c8),(0xad968,0xad991),(0xb0cd8,0xb1510),(0xac0b8,0xac1a8),(0xac290,0xac380),(0xac444,0xac524),(0xabe94,0xabfd8),(0xaba88,0xabd6a)]
 if not any(lo<=r<hi for lo,hi in allowed):unknown.append(hex(pc));uc.emu_stop()
u.hook_add(U.UC_HOOK_CODE,code)
Init=C.CFUNCTYPE(C.c_uint64,C.c_void_p,C.c_uint32,C.POINTER(C.c_char_p),C.POINTER(C.c_void_p))
Free=C.CFUNCTYPE(None,C.c_void_p,C.c_void_p);Retry=C.CFUNCTYPE(None,C.c_void_p,C.c_void_p);Void=C.CFUNCTYPE(None,C.c_void_p)
class Api(C.Structure):_fields_=[('user',C.c_void_p),('initialize',Init),('free',Free),('retry',Retry),('wait',Void),('close',Void)]
lib=C.CDLL(str(a.probe));lib.vmm_initialize_probe.argtypes=[C.POINTER(C.c_uint64),C.POINTER(C.c_uint32),C.c_char_p,C.c_uint32,C.POINTER(Api)]
directory=r'D:\Neptune test';failures=[];checks=0
for language in range(13):
 for count in range(6):
  for kind in range(3):
   for mmap in [0,1]:
    scenario={'language':language,'failures':count,'kind':kind,'mmap':mmap};call=0;events.clear();unknown.clear();stopped=False
    u.mem_write(S+0x70000,b'\0'*0x20000);u.mem_write(H,b'\0'*0x10000)
    for n in ['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:setreg(n,0)
    sp=S+0x80000;bp=sp+0x100;setreg('rsp',sp);setreg('rbp',bp);setreg('rsi',7+2*mmap);setreg('r12',B);setreg('r15',1);setreg('eflags',2)
    args=['','-device','fpga','-norefresh','-arch','x64','-disable-symbols']+(['-memmap',directory+'\\mmap.txt'] if mmap else [])
    ptrs=[]
    for i,value in enumerate(args):ptr=H+i*512;u.mem_write(ptr,value.encode()+b'\0');ptrs.append(ptr)
    put(bp+0x60,'Q'*len(args),*ptrs);put(B+0x28eff4,'I',language);put(B+0x28f038,'Q',0x7777);put(B+0x28f088,'Q',0x12345)
    u.emu_start(B+0xf0dd,0,count=1000000)
    assert stopped and not unknown,(scenario,unknown,hex(reg('rip')))
    original=list(events);native=[];counter=[0];buffers=[];handle=C.c_uint64(0x7777);lang=C.c_uint32(language)
    @Init
    def init(_,argc,argv,error):
     i=counter[0];native.append(['initialize',[argv[n].decode() for n in range(argc)],bool(error[0]),handle.value]);counter[0]+=1
     if i<count:
      typ,data=error_bytes(i);buf=C.create_string_buffer(bytes(data));buffers.append(buf);error[0]=C.addressof(buf) if typ else None;return 0
     return 0x123456789a
    @Free
    def release(_,_error):native.append(['free'])
    @Retry
    def retry(_,message):native.append(['retry',C.wstring_at(message)])
    @Void
    def wait(_):native.append(['wait']);lang.value=(language+counter[0])%13
    @Void
    def close(_):native.append(['close'])
    api=Api(None,init,release,retry,wait,close);lib.vmm_initialize_probe(C.byref(handle),C.byref(lang),directory.encode(),mmap,C.byref(api));checks+=1
    if original!=native or handle.value!=get(B+0x28f038,'Q')[0] or lang.value!=get(B+0x28eff4,'I')[0]:failures.append({'scenario':scenario,'original':original,'source':native})
result={'status':'PASS' if not failures else 'FAIL','checks':checks,'mismatches':len(failures),'native_original_range':'F0DD..F1C8','original_formatter_executed':True,'all_13_languages':True,'live_language_after_retry':True,'argument_counts':[7,9],'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'physical_dma':False,'whole_application':False}
(a.output/'summary.json').write_text(json.dumps(result,indent=2));(a.output/'failures.json').write_text(json.dumps(failures[:10],indent=2));print(json.dumps(result));raise SystemExit(bool(failures))
