"""EB3-only original protected entry vs recovered arithmetic; no APIs run."""
import datetime,hashlib,json,pathlib,socket,struct,subprocess,sys,time
if socket.gethostname().upper()!='PC-20260922EB3':raise SystemExit('Verified EB3 only')
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
root,probe,out=map(pathlib.Path,sys.argv[1:4]);out.mkdir(exist_ok=False)
b=(root/'capture-01/mapped_image.bin').read_bytes()
assert hashlib.sha256(b).hexdigest()=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
BASE,STACK,ARG=0x140000000,0x7f000000000,0x7e000000000
names={}
for m in json.loads((root/'module-exports-01.json').read_text()):
 for e in m['exports']:
  if e['names']:names[int(e['va'],16)]=m['module']+'!'+e['names'][0]
pages={}
for d in ['external-module-pages','protected-probe-short4','protected-probe-first1-final-budget','protected-probe-first1-live-private']:
 for f in (root/d).glob('*.bin'):
  try:address=int(f.name.split('.')[0],16)
  except ValueError:continue
  data=f.read_bytes()
  if len(data)==4096:pages[address]=data
cases=[]
for pid in [0,1,0x10e1,0x80000000,0xffffffff]:
 cases.append(dict(pid=pid,old=0x08a032e4,frame=STACK+0x80100,teb=0x3ec000,salt=0))
for old in [0,0xffffffff,0x12345678]:cases.append(dict(cases[2],old=old))
for frame in [STACK+0x80200,STACK+0x809d0]:cases.append(dict(cases[2],frame=frame))
for teb in [0x7a0000,0x7a00000000]:cases.append(dict(cases[2],teb=teb))
cases.append(dict(cases[2],salt=0x12340))
rows=[]
for index,c in enumerate(cases):
 u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64);u.mem_map(BASE,(len(b)+4095)&~4095);u.mem_write(BASE,b)
 u.mem_map(STACK,0x100000);u.mem_map(ARG,0x200000)
 for address,data in pages.items():u.mem_map(address,4096);u.mem_write(address,data)
 if c['teb'] not in pages:u.mem_map(c['teb'],4096);u.mem_write(c['teb'],pages[0x3ec000])
 u.mem_write(c['teb']+0x30,struct.pack('<Q',c['teb']))
 u.reg_write(X.UC_X86_REG_GS_BASE,c['teb']);u.mem_write(BASE+0x5eb12c,struct.pack('<I',c['old']))
 for i,n in enumerate(['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']):u.reg_write(getattr(X,'UC_X86_REG_'+n.upper()),ARG+0x1000+i*0x1000+c['salt'])
 for n,v in dict(r14=0,r15=1,rsi=260,rsp=STACK+0x80000,rbp=c['frame'],eflags=0x242).items():u.reg_write(getattr(X,'UC_X86_REG_'+n.upper()),v)
 state={'stop':None,'write':None,'api':[],'fault':None}
 def block(emu,pc,size,_):
  name=names.get(pc)
  if name and name.endswith('!GetCurrentProcessId'):
   sp=emu.reg_read(X.UC_X86_REG_RSP);ret=struct.unpack('<Q',emu.mem_read(sp,8))[0]
   state['api'].append(name);emu.reg_write(X.UC_X86_REG_RAX,c['pid']);emu.reg_write(X.UC_X86_REG_RSP,sp+8);emu.reg_write(X.UC_X86_REG_RIP,ret)
  else:state['stop']='unexpected_boundary';emu.emu_stop()
 def write(emu,access,address,size,value,_):
  state['write']=value&0xffffffff;state['write_size']=size;state['write_rva']=hex(emu.reg_read(X.UC_X86_REG_RIP)-BASE);state['stop']='word_write';emu.emu_stop()
 def fault(emu,access,address,size,value,_):
  if access==U.UC_MEM_FETCH_UNMAPPED and address in names:emu.mem_map(address&~4095,4096);return True
  state['fault']={'address':hex(address),'pc':hex(emu.reg_read(X.UC_X86_REG_RIP))};return False
 u.hook_add(U.UC_HOOK_BLOCK,block,begin=1,end=BASE-1)
 u.hook_add(U.UC_HOOK_BLOCK,block,begin=BASE+len(b),end=0xffffffffffffffff)
 u.hook_add(U.UC_HOOK_MEM_WRITE,write,begin=BASE+0x5eb12c,end=BASE+0x5eb12f)
 u.hook_add(U.UC_HOOK_MEM_INVALID,fault)
 error=None;t=time.monotonic()
 try:u.emu_start(BASE+0x14c14b6,0,timeout=6000000,count=10000000)
 except U.UcError as e:error=str(e)
 got=int(subprocess.check_output([str(probe),hex(BASE+0x5eb12c),hex(c['teb']),hex(c['frame']),str(c['pid'])]))
 row=dict(index=index,inputs=c,original=state,recovered=got,error=error,seconds=time.monotonic()-t)
 row['pass']=state['stop']=='word_write' and state['write_size']==4 and state['write']==got and error is None
 rows.append(row)
 (out/'cases.json').write_text(json.dumps(rows,indent=2),encoding='utf-8')
report={'status':'PASS' if all(x['pass'] for x in rows) else 'FAIL','cases':len(rows),'mismatches':[x for x in rows if not x['pass']],
 'source_sha256':{p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in pathlib.Path(__file__).parent.iterdir() if p.suffix in ['.cpp','.hpp','.py','.txt']},
 'scope':'Protected entry to first process/address-word write, synthetic PID/TEB/frame/old value; no real API or complete startup',
 'unverified':['relocated image execution','full gap1','whole application','meaning of later flags'], 'utc':datetime.datetime.now(datetime.timezone.utc).isoformat()}
(out/'verification.json').write_text(json.dumps(report,indent=2),encoding='utf-8');print(json.dumps(report,indent=2));sys.exit(report['status']!='PASS')
