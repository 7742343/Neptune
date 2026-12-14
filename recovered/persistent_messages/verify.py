"""EB2 original message producer instructions versus reconstructed C++."""
import argparse,collections,ctypes as C,datetime,hashlib,json,pathlib,random,socket,struct,sys
assert socket.gethostname().upper()=='PC-20260922EB2'
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for n in ['image','probe','output']:p.add_argument('--'+n,type=pathlib.Path,required=True)
a=p.parse_args();a.output.mkdir(exist_ok=False);raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
base,stack,arg,heap,trap=0x140000000,0x7f000000000,0x7e000000000,0x7c000000000,0x7d000000000
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
for ptr,size in [(base,(len(raw)+4095)&~4095),(stack,0x100000),(arg,0x10000),(heap,0x20000),(trap,4096)]:u.mem_map(ptr,size)
u.mem_write(base,raw);u.mem_write(trap,b'\xcc'*4096)
for i,rva in enumerate([0x10b198,0x10b1a0]):u.mem_write(base+rva,struct.pack('<Q',trap+16*(i+1)))
allowed=[(0xa918c,0xa9254),(0xaa32c,0xaa416),(0xf4f40,0xf4fc0),(0xab798,0xb1510)]
events=[];allocations=[];returned=False;current={};entries=collections.Counter()
def reg(n):return u.reg_read(getattr(X,'UC_X86_REG_'+n.upper()))
def setreg(n,v):u.reg_write(getattr(X,'UC_X86_REG_'+n.upper()),v&((1<<64)-1))
def ret(value):
 sp=reg('rsp');dest=struct.unpack('<Q',u.mem_read(sp,8))[0];setreg('rax',value);setreg('rsp',sp+8);setreg('rip',dest)
def hook(uc,pc,size,_):
 global returned
 rva=pc-base
 if rva in [0xa918c,0xa91ec,0xaa32c,0xb0cd8]:entries[hex(rva)]+=1
 if pc==trap:returned=True;uc.emu_stop();return
 if rva==0xb46f0:
  n=reg('rcx');assert n<=8192;ptr=heap+len(allocations)*8192;allocations.append((ptr,n));uc.mem_write(ptr,bytes([current['fill']])*n);events.append('allocate:'+str(n));ret(ptr);return
 if rva==0x108f80:
  dest,src,n=reg('rcx'),reg('rdx'),reg('r8');assert n<=8192;uc.mem_write(dest,bytes(uc.mem_read(src,n)));ret(dest);return
 if rva==0xb270c:events.append('clock:'+str(current['clock']));ret(current['clock']);return
 if pc in [trap+16,trap+32]:
  assert reg('rcx')==base+0x2e8e30;events.append(('enter:' if pc==trap+16 else 'leave:')+str(bytes(uc.mem_read(base+0x2e8200,1))[0]));ret(0);return
 if not any(lo<=rva<hi for lo,hi in allowed):raise AssertionError('unknown pc '+hex(pc))
u.hook_add(U.UC_HOOK_BLOCK,hook)
lib=C.CDLL(str(a.probe));fn=lib.messages_probe;fn.argtypes=[C.c_void_p,C.c_size_t,C.c_void_p,C.c_size_t];fn.restype=C.c_int
rng=random.Random(0xa918c);cases=[]
def add(mode,text,args=(),**kw):
 c=dict(mode=mode,text=text,args=list(args),kind=rng.choice([0,1,2,255]),seconds=rng.choice([-2147483648,-1,0,1,5,2147483647]),confirmation=rng.choice([0,1,255]),choice=rng.choice([-1,0,1,2]),clock=rng.choice([-100000,0,1,10000000,0x7fffffffffffffff]),fill=rng.choice([0,0xcd,0xff]),active=rng.choice([0,1,255]),previous=rng.choice([0,0x123456780]),accept=rng.choice([0,0x623400]),cancel=rng.choice([0,0x623500]));c.update(kw);cases.append(c)
for text in ['', 'hello', '原始设备提示\n第二行', '% not formatted\x00tail','a'*3000]:
 for seconds in [-1,0,1,17]:add(0,text,seconds=seconds)
for table in [0x118620,0x116980,0x178700,0x1785f0]:
 for i in range(13):
  address=struct.unpack_from('<Q',raw,table+i*8)[0]-base;end=address
  while raw[end:end+2]!=b'\0\0':end+=2
  text=raw[address:end].decode('utf-16le');assert '%' not in text
  add(1,text);add(2,text)
for _ in range(300):
 value=rng.getrandbits(32);negative=rng.randrange(-2000000000,2000000000)
 args=[negative&((1<<64)-1),value,value,rng.getrandbits(64),rng.randrange(32,0xd7ff)]
 for mode in [1,2]:add(mode,'value=%d unsigned=%u hex=%08x wide=%llu character=%c',args)
def payload(c):
 text=(c['text']+'\0').encode('utf-16le')
 return struct.pack('<IIiIiqBBQQQI',c['mode'],c['kind'],c['seconds'],c['confirmation'],c['choice'],c['clock'],c['fill'],c['active'],c['previous'],c['accept'],c['cancel'],len(text))+text+struct.pack('<I',len(c['args']))+b''.join(struct.pack('<Q',v) for v in c['args'])
def original(c):
 global current,returned
 current=c;events.clear();allocations.clear();returned=False;u.mem_write(stack,bytes(0x100000));u.mem_write(arg,bytes(0x10000));sp=stack+0x80008
 for n in ['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:setreg(n,0)
 setreg('rsp',sp);setreg('eflags',0x202);setreg('gs_base',arg+0xf000);u.mem_write(arg+0xf010,struct.pack('<Q',stack));u.mem_write(sp,struct.pack('<Q',trap));u.mem_write(arg,(c['text']+'\0').encode('utf-16le'));u.mem_write(base+0x2e7ff8,struct.pack('<Q',c['previous']));u.mem_write(base+0x2e8200,bytes([c['active']]))
 if c['mode']==0:
  start=base+0xaa32c;setreg('rcx',arg);setreg('rdx',len(c['text'].encode('utf-16le'))//2);setreg('r8',c['kind']);setreg('r9',c['seconds']);extra=[c['confirmation'],c['accept'],c['cancel'],c['choice']&0xffffffff]
 elif c['mode']==1:
  start=base+0xa918c;setreg('rcx',c['kind']);setreg('rdx',arg);args=c['args']+[0,0];setreg('r8',args[0]);setreg('r9',args[1]);extra=args[2:]
 else:
  start=base+0xa91ec;setreg('rcx',c['seconds']);setreg('rdx',c['accept']);setreg('r8',c['cancel']);setreg('r9',c['choice']);extra=[arg]+c['args']
 for i,v in enumerate(extra):u.mem_write(sp+40+i*8,struct.pack('<Q',v))
 u.emu_start(start,0,count=10000000);assert returned and reg('rsp')==sp+8 and len(allocations)==2
 ptr,n=allocations[0];assert n==80 and struct.unpack('<Q',u.mem_read(base+0x2e7ff8,8))[0]==ptr
 node=bytearray(u.mem_read(ptr,80));text_ptr=struct.unpack_from('<Q',node)[0];assert text_ptr==allocations[1][0];node[:8]=bytes(8)
 return dict(node=node.hex(),text=bytes(u.mem_read(text_ptr,allocations[1][1])).hex(),active=bytes(u.mem_read(base+0x2e8200,1))[0],events=list(events))
failures=[];runs=[];event_count=0
for i,c in enumerate(cases):
 expected=original(c);data=payload(c);out=C.create_string_buffer(65536);code=fn(data,len(data),out,len(out));assert code==0,(i,code);actual=json.loads(out.value)
 if actual!=expected:failures.append(dict(index=i,input=c,expected=expected,actual=actual))
 event_count+=len(events);runs.append(dict(index=i,mode=c['mode'],text_bytes=len(bytes.fromhex(expected['text'])),pass_=actual==expected))
 if i%100==0:print('cases',i+1,'mismatches',len(failures),flush=True)
 if len(failures)>=4:break
root=pathlib.Path(__file__).resolve().parent.parent
identity={p.relative_to(root).as_posix():hashlib.sha256(p.read_bytes()).hexdigest() for folder in ['persistent_messages','text_format'] for p in (root/folder).iterdir() if p.is_file()}
report=dict(status='PASS' if not failures and len(runs)==len(cases) else 'FAIL',cases=len(runs),planned_cases=len(cases),mismatches=len(failures),events=event_count,original_function_entries=dict(entries),image_sha256=digest,probe_sha256=hashlib.sha256(a.probe.read_bytes()).hexdigest(),source_identity=identity,execution_vm=socket.gethostname(),utc=datetime.datetime.now(datetime.timezone.utc).isoformat(),boundaries=['allocator success and fill bytes','CRT memcpy byte semantics','B270C clock input','critical-section scheduling'],whole_application=False,ui_consumer=False)
for name,obj in [('verification-messages.json',report),('runs.json',runs),('failures.json',failures)]: (a.output/name).write_text(json.dumps(obj,ensure_ascii=False,indent=2)+'\n',encoding='utf-8',newline='\n')
print(json.dumps({k:v for k,v in report.items() if k!='source_identity'}),flush=True)
raise SystemExit(bool(failures))
