"""EB3-only B5288 snapshot-loop / C++ differential checks; no original EXE run."""
import argparse,datetime,hashlib,json,pathlib,random,socket,struct,subprocess,sys
if socket.gethostname().upper()!='PC-20260922EB3':raise SystemExit('Verified EB3 only')
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser();p.add_argument('--mapped-image',type=pathlib.Path,required=True);p.add_argument('--probe',type=pathlib.Path,required=True);p.add_argument('--output',type=pathlib.Path,required=True);a=p.parse_args()
a.output.mkdir(parents=True,exist_ok=False)
b=a.mapped_image.read_bytes();digest=hashlib.sha256(b).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
base=0x140000000;stack=0x7f000000000;trap=0x7d000000000
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
u.mem_map(base,0x110000);u.mem_write(base,b[:0x110000]);u.mem_map(base+0x286000,0x1000);u.mem_write(base+0x286000,b[0x286000:0x287000])
u.mem_map(stack,0x10000);u.mem_map(trap,0x1000);u.mem_write(trap,b'\xcc'*0x1000)
for thunk,off in [(0xeb155,0x100),(0xeb15b,0x200),(0xeb161,0x300)]:
 assert b[thunk:thunk+2]==b'\xff\x25'
 slot=thunk+6+struct.unpack_from('<i',b,thunk+2)[0];u.mem_write(base+slot,struct.pack('<Q',trap+off))
u.mem_write(base+0x10b1f0,struct.pack('<Q',trap+0x400))
nonvolatile=['rbx','rbp','rsi','rdi','r12','r13','r14','r15'];regs={n:getattr(X,'UC_X86_REG_'+n.upper()) for n in nonvolatile}
markers={n:0xA500000000000000+i*0x10001 for i,n in enumerate(nonvolatile)}
state={};calls=[];finished=[];unexpected_writes=[]
def ret(value):
 sp=u.reg_read(X.UC_X86_REG_RSP);dest=struct.unpack('<Q',u.mem_read(sp,8))[0]
 u.reg_write(X.UC_X86_REG_RAX,value&0xffffffffffffffff);u.reg_write(X.UC_X86_REG_RSP,sp+8);u.reg_write(X.UC_X86_REG_RIP,dest)
def validate(handle,entry):
 assert handle==state['case']['handle'];size=struct.unpack('<I',u.mem_read(entry,4))[0];assert size==0x238
 if state.get('entry'):assert state['entry']==entry
 state['entry']=entry;return size
def fill(entry):
 item=state['case']['entries'][state['index']];name=item['name'];assert len(name)<=259
 u.mem_write(entry+8,struct.pack('<I',item['pid']))
 u.mem_write(entry+0x2c,b'\xcd'*520)
 u.mem_write(entry+0x2c,struct.pack('<'+'H'*(len(name)+1),*name,0))
def block(emu,address,size,user):
 c=state['case'];rcx=u.reg_read(X.UC_X86_REG_RCX);rdx=u.reg_read(X.UC_X86_REG_RDX)
 if address==trap+0x100:
  assert rcx==2 and rdx==0;calls.append(f'create:{rcx}:{rdx}');ret(c['handle'])
 elif address==trap+0x200:
  size=validate(rcx,rdx);calls.append(f'first:{rcx}:{size}');state['index']=0
  v=c['first_result'] if c['entries'] else 0
  if v:fill(rdx)
  ret(v)
 elif address==trap+0x300:
  size=validate(rcx,rdx);calls.append(f'next:{rcx}:{size}');state['index']+=1;state['next_count']+=1
  v=c['next_result'] if state['index']<len(c['entries']) and state['next_count']<=c['next_limit'] else 0
  if v:fill(rdx)
  ret(v)
 elif address==trap+0x400:assert rcx==c['handle'];calls.append(f'close:{rcx}');ret(c['close_result'])
 elif address==trap+0xf00:finished.append(True);u.emu_stop()
 else:raise AssertionError(('Unknown trap',hex(address)))
def write(emu,access,address,size,value,user):
 if not stack<=address<stack+0x10000:unexpected_writes.append((hex(address),size))
u.hook_add(U.UC_HOOK_BLOCK,block,begin=trap,end=trap+0xfff)
u.hook_add(U.UC_HOOK_MEM_WRITE,write)
def namehash(name):
 h=0
 for unit in name:
  if not unit:break
  h=(h*131+unit)&0xffffffff
 return h
cases=[]
def add(id,entries,expected,**kw):
 c=dict(id=id,entries=[dict(pid=pid,name=name) for pid,name in entries],expected=expected,handle=0x123456,first_result=1,next_result=1,close_result=1,next_limit=1000);c.update(kw);cases.append(c)
ascii=lambda s:list(map(ord,s))
A=ascii('target.exe');B=ascii('other.exe');H=namehash(A)
add('snapshot_null',[(101,A)],H,handle=0)
add('snapshot_invalid',[(101,A)],H,handle=0xffffffffffffffff)
add('snapshot_minus_two',[(101,A)],H,handle=0xfffffffffffffffe)
add('empty_snapshot',[],H)
add('first_failure',[(101,A)],H,first_result=0)
add('first_negative_bool',[(101,A)],H,first_result=-7)
add('no_match',[(101,B),(202,ascii('TARGET.EXE'))],H)
add('match_first',[(101,A),(202,B)],H)
add('match_second',[(101,B),(202,A),(303,A)],H)
add('match_last',[(101,B),(202,B),(303,A)],H)
add('first_hash_collision',[(101,[1,132]),(202,[2,1])],263)
add('pid_zero_match',[(0,A),(202,A)],H)
add('next_failure',[(101,B),(202,A)],H,next_result=0)
add('next_negative_bool',[(101,B),(202,A)],H,next_result=-1)
add('next_early_failure',[(101,B),(202,B),(303,A)],H,next_limit=1)
add('close_failure_match',[(101,A)],H,close_result=0)
add('close_failure_no_match',[(101,B)],H,close_result=0)
add('empty_name_hash_zero',[(101,[]),(202,A)],0)
add('zero_hash_not_wildcard',[(101,A),(202,B)],0)
add('empty_name_nonzero_target',[(101,[]),(202,A)],H)
add('embedded_nul',[(101,A+[0]+[0xffff,0xd800])],H)
for i,n in enumerate([[0x7fff],[0x8000],[0xffff],[0xd800],[0xdc00],[0xd83d,0xde00],[0x6d4b,0x8bd5]+ascii('.exe'),[0xffff]*259,ascii('a')*259]):add(f'wide_{i}',[(1000+i,n)],namehash(n))
rng=random.Random(0xB5288)
for i in range(40):
 entries=[(10000+i*4+j,[rng.randrange(1,65536) for _ in range(rng.choice([1,2,15,16,17,31,32,33,64,127,259]))]) for j in range(rng.randrange(1,5))]
 target=namehash(entries[rng.randrange(len(entries))][1]) if i%3 else rng.randrange(2**32)
 add(f'random_{i:02d}',entries,target)
lines=[]
for c in cases:
 fields=[c['id'],str(c['expected']),str(c['handle']),str(c['first_result']),str(c['next_result']),str(c['close_result']),str(c['next_limit']),str(len(c['entries']))]
 for item in c['entries']:fields +=[str(item['pid']),''.join(f'{x:04x}' for x in item['name']) or '_']
 lines.append(' '.join(fields))
(a.output/'inputs.txt').write_text('\n'.join(lines)+'\n',encoding='ascii')
run=subprocess.run([str(a.probe)],input='\n'.join(lines)+'\n',text=True,capture_output=True,check=True)
(a.output/'cpp.jsonl').write_text(run.stdout,encoding='utf-8');cpp={x['id']:x for x in map(json.loads,run.stdout.splitlines())};assert len(cpp)==len(cases)
original=[];errors=[]
for cpu_dispatch in [0,1]:
 u.mem_write(base+0x286228,struct.pack('<I',cpu_dispatch))
 for c in cases:
  state.clear();state.update(case=c,index=0,next_count=0);calls.clear();finished.clear();unexpected_writes.clear()
  u.mem_write(stack,b'\xcc'*0x10000);sp=stack+0x8008;u.mem_write(sp,struct.pack('<Q',trap+0xf00))
  for n,v in markers.items():u.reg_write(regs[n],v)
  u.reg_write(X.UC_X86_REG_RSP,sp);u.reg_write(X.UC_X86_REG_RCX,c['expected']);u.reg_write(X.UC_X86_REG_EFLAGS,0x202)
  u.emu_start(base+0xb5288,0,count=100000,timeout=2000000)
  assert finished,('budget_or_unknown_exit',c['id'],hex(u.reg_read(X.UC_X86_REG_RIP)))
  assert not unexpected_writes,unexpected_writes
  assert u.reg_read(X.UC_X86_REG_RSP)==sp+8
  assert all(u.reg_read(regs[n])==v for n,v in markers.items())
  got=dict(id=c['id'],pid=u.reg_read(X.UC_X86_REG_RAX)&0xffffffff,calls=list(calls));original.append(dict(cpu_dispatch=cpu_dispatch,**got))
  if got!=cpp[c['id']]:errors.append(dict(cpu_dispatch=cpu_dispatch,original=got,recovered=cpp[c['id']]))
assert bytes(u.mem_read(base+0xb5288,0xab))==b[0xb5288:0xb5333]
assert bytes(u.mem_read(base+0xfee90,0x150))==b[0xfee90:0xfefe0]
(a.output/'original.json').write_text(json.dumps(original,indent=2),encoding='utf-8')
sources={f.name:hashlib.sha256(f.read_bytes()).hexdigest() for f in pathlib.Path(__file__).parent.iterdir() if f.suffix in ['.cpp','.hpp','.py','.ps1','.txt']}
report=dict(status='FAIL' if errors else 'PASS',input_cases=len(cases),original_comparisons=len(original),checks=len(original)*4,mismatches=errors,source_sha256=sources,image_sha256=digest,original_ranges=['0xB5288..0xB5333','0xFEE90 strlen helper original scalar/SSE2 dispatch'],external_models=['CreateToolhelp32Snapshot','Process32FirstW','Process32NextW','CloseHandle'],observations=['PID result','API call order/arguments','RSP and nonvolatile ABI','no non-stack native writes'],scope='Original function and strlen code untouched; IAT only replaced in private emulation image, CPU dispatch set to 0/1 as explicit environment input',unverified=['AVX2 helper dispatch','concurrent snapshot changes','malformed unterminated names','whole application'],guest=socket.gethostname(),utc=datetime.datetime.now(datetime.timezone.utc).isoformat())
(a.output/'verification.json').write_text(json.dumps(report,indent=2),encoding='utf-8');print(json.dumps(report,indent=2));sys.exit(bool(errors))
