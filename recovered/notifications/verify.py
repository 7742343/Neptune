"""EB2-only queue/lifetime and formatted-command differential checks.
Allocator, Sleep and downstream rasterizer calls are explicit boundary models.
Original formatter and queue/lifetime instructions execute without replacement.
"""
import argparse,datetime,hashlib,json,pathlib,random,socket,struct,subprocess,sys
if socket.gethostname().upper()!='PC-20260922EB2':raise SystemExit('Verified EB2 only')
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for n in ['image','probe','formatted-probe','output']:p.add_argument('--'+n,type=pathlib.Path,required=True)
a=p.parse_args();a.output.mkdir(exist_ok=False)
data=a.image.read_bytes();digest=hashlib.sha256(data).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
base,arg,stack,trap=0x140000000,0x7e000000000,0x7f000000000,0x7d000000000
mask64=(1<<64)-1;rng=random.Random(2026111312)
def f32(v):return struct.unpack('<I',struct.pack('<f',v))[0]
fields=['mode','next','lock','now','pending','mask','pmask','count','row','index','seed','right','font','spacing','fg','bg','width']
cases=[];rows=[]
for mode in range(4):
 for n in range(60):
  c=dict(id=f'q{mode}_{n:03}',mode=mode,next=n%20,lock=[0,1,2,3][n%4],now=[0,10**12,(1<<64)-7][n%3],pending=n%3,
   mask=[0,1,0xfffff,0x55555,0xaaaaa,rng.getrandbits(20)][n%6],pmask=[0,0xfffff,0x55555,rng.getrandbits(20)][n%4],
   count=[0,1,2,19,20,21,47][n%7],row=[0,1,7,0xffffffff,0x55555556][n%5],index=n%20,seed=n%10,
   right=f32([1707,0,1920.25,-50][n%4]),font=f32([12,16.5,0][n%3]),spacing=f32([13,0,-1,16.75][n%4]),
   fg=rng.getrandbits(32),bg=rng.getrandbits(32),width=f32([0,12.5,160,-1][n%4]))
  cases.append(c);rows.append(' '.join(map(str,[c['id']]+[c[f] for f in fields])))
draw=[];drawrows=[]
for n in range(96):
 c=dict(id=f'd{n:03}',cap=[0,287,288,289,1024,2048][n%6],separate=n%2,length=[0,1,12,126,127,128,200,400][n%8],integer=rng.getrandbits(64),bits=[rng.getrandbits(32) for _ in range(7)])
 draw.append(c);drawrows.append(' '.join(map(str,[c['id'],c['cap'],c['separate'],c['length'],c['integer']]+c['bits'])))
cpp={}
for name,exe,inputrows in [('queue',a.probe,rows),('draw',a.formatted_probe,drawrows)]:
 (a.output/(name+'-cases.txt')).write_text('\n'.join(inputrows)+'\n',encoding='utf-8')
 run=subprocess.run([str(exe)],input='\n'.join(inputrows)+'\n',capture_output=True,text=True,encoding='utf-8',check=True,timeout=60)
 (a.output/(name+'-cpp.jsonl')).write_text(run.stdout,encoding='utf-8');cpp.update({x['id']:x for x in map(json.loads,run.stdout.splitlines())})
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
pages=[0x78000,0x7a000,0xa7000,0xa1000,0xa2000,0xb4000,0xab000,0xac000,0xb0000,0xb1000,0x10b000,0x10c000,0x110000,0x16e000,0x177000,0x1e7000,0x1e8000,0x2e0000,0x2e7000,0x2e8000]
for page in pages:u.mem_map(base+page,4096);u.mem_write(base+page,data[page:page+4096])
u.mem_map(arg,0x100000);u.mem_map(stack,0x100000);u.mem_map(trap,4096);u.mem_write(trap,b'\xcc'*4096)
returned=[False];unknown=[];events=[];allocation=[arg+0x40000];sleeps=[0];current=[None]
def reg(n):return u.reg_read(getattr(X,'UC_X86_REG_'+n.upper()))
def setreg(n,v):u.reg_write(getattr(X,'UC_X86_REG_'+n.upper()),v)
def readq(p):return struct.unpack('<Q',u.mem_read(p,8))[0]
def writeq(p,v):u.mem_write(p,struct.pack('<Q',v&mask64))
def slot(ptr):
 for i in range(20):
  if readq(base+0x2e8000+i*24)==ptr:return i
 return 99
def ret(v=0):
 sp=reg('rsp');dest=readq(sp);setreg('rax',v);setreg('rsp',sp+8);setreg('rip',dest)
def code(emu,pc,size,user):
 if pc==trap:returned[0]=True;emu.emu_stop();return
 if pc==base+0xb46f0:
  size=reg('rcx');assert size==2048;events.append('a:'+str(size));ptr=allocation[0];allocation[0]+=0x1000;emu.mem_write(ptr,b'\xa5'*2048);ret(ptr);return
 if pc==base+0xb4dd4:events.append('f:'+str(slot(reg('rcx'))));ret();return
 if pc==trap+0x100:
  events.append('s:'+str(reg('rcx')));sleeps[0]+=1
  if sleeps[0]==2:writeq(base+0x2e7fa8,0)
  ret();return
 if pc==base+0xa2d1c:
  length=reg('r8');length=length-(1<<64) if length>>63 else length
  flag=u.mem_read(reg('rsp')+0x28,1)[0]
  events.append('m:'+','.join(map(str,[reg('xmm0')&0xffffffff,slot(reg('rdx')),length,flag])))
  ret();setreg('xmm0',current[0]['width']);return
 if pc==base+0xa1d20:
  events.append('r:'+','.join([bytes(u.mem_read(reg('rcx'),8)).hex(),bytes(u.mem_read(reg('rdx'),8)).hex(),str(reg('r8')&0xffffffff),str(reg('xmm3')&0xffffffff),str(struct.unpack('<H',u.mem_read(reg('rsp')+0x28,2))[0])]))
  ret();return
 if pc==base+0xa2450:
  sp=reg('rsp');sz=struct.unpack('<I',u.mem_read(sp+0x28,4))[0];ptr=readq(sp+0x30);length=struct.unpack('<I',u.mem_read(sp+0x38,4))[0];fl=struct.unpack('<H',u.mem_read(sp+0x40,2))[0]
  events.append('t:'+','.join([bytes(u.mem_read(reg('rcx'),8)).hex()]+list(map(str,[reg('rdx')&0xffffffff,reg('r8')&0xffffffff,reg('r9')&0xffffffff,sz,slot(ptr),length,fl]))))
  ret();return
 if not (base+0x78008<=pc<base+0x782c0 or base+0xa7718<=pc<base+0xa7889 or base+0x7a800<=pc<base+0x7a8b6 or base+0xaba88<=pc<base+0xabd6a or base+0xabe94<=pc<base+0xabfd8 or base+0xac0b8<=pc<base+0xac1a8 or base+0xac290<=pc<base+0xac380 or base+0xac444<=pc<base+0xac520 or base+0xb0cd8<=pc<base+0xb150d):unknown.append(hex(pc));emu.emu_stop()
u.hook_add(U.UC_HOOK_CODE,code)
def call(rva,registers,stackargs=()):
 returned[0]=False;sp=stack+0x80008;u.mem_write(sp,struct.pack('<Q',trap)+b'\0'*512);setreg('rsp',sp)
 for n in ['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:setreg(n,0)
 for n,v in registers.items():setreg(n,v)
 if stackargs:u.mem_write(sp+0x28,struct.pack('<'+'Q'*len(stackargs),*stackargs))
 setreg('mxcsr',0x1f80);setreg('eflags',2)
 u.emu_start(base+rva,0,timeout=3000000,count=300000)
 if not returned[0]:raise RuntimeError('original did not return')
runs=[];mismatches=[];ages=[-10000,0,9999,10000,50000000,99999999,0x5f6080f,0x5f60810,0x5f60811,100000001]
for c in cases:
 current[0]=c;unknown.clear();events.clear();sleeps[0]=0;allocation[0]=arg+0x40000;error=None
 writeq(base+0x10b1b0,trap+0x100);writeq(base+0x2e7fa8,c['lock']);writeq(base+0x2e7f60,c['now']);u.mem_write(base+0x2e81f0,bytes([c['pending']]))
 u.mem_write(base+0x2e0d68,struct.pack('<II',c['next'],c['mask'].bit_count()))
 for i in range(20):
  ptr=arg+0x10000+i*0x1000 if (c['mask']>>i)&1 else 0;length=8 if ptr else 0x12340000+i
  if ptr:u.mem_write(ptr,b'\xa5'*2048);u.mem_write(ptr,('m%02d\0'%i).encode('utf-16le'))
  u.mem_write(base+0x2e8000+i*24,struct.pack('<QIB3sQ',ptr,length,(c['pmask']>>i)&1,b'\x91\x92\x93',(c['now']-ages[(i+c['seed'])%10])&mask64))
 for r,v in [(0x2e8e68,c['right']),(0x2e8e84,c['font']),(0x2e8e94,c['spacing'])]:u.mem_write(base+r,struct.pack('<I',v))
 writeq(base+0x2e82b8,arg+0x8000);u.mem_write(arg+0x8010,struct.pack('<II',c['bg'],c['fg']))
 u.mem_write(arg+0x3000,struct.pack('<I',c['row']));writeq(arg+0x3010,arg+0x3000)
 try:
  if c['mode'] in [0,3]:
   u.mem_write(arg,u'N:%04u %s %.2f\0'.encode('utf-16le'));u.mem_write(arg+0x2000,u'中A\0'.encode('utf-16le'))
   for j in range(c['count']):
    writeq(base+0x2e7f60,c['now']+j*10000);u.mem_write(base+0x2e81f0,bytes([(c['pending']+j)%3]))
    db=struct.unpack('<Q',struct.pack('<d',j*0.125))[0]
    call(0xa77a0,{'rcx':arg,'rdx':j+c['seed'],'r8':arg+0x2000,'r9':db})
  if c['mode'] in [1,3]:call(0xa7718,{})
  if c['mode']==2:call(0x78008,{'rcx':arg+0x3010,'rdx':c['index']})
 except Exception as ex:error=repr(ex)
 es=[]
 for i in range(20):
  ptr,length,pending,padding,timestamp=struct.unpack('<QIB3sQ',u.mem_read(base+0x2e8000+i*24,24))
  es.append([int(bool(ptr)),length,pending,padding.hex(),timestamp,bytes(u.mem_read(ptr,256)).hex() if ptr else ''])
 nxt,allocated=struct.unpack('<II',u.mem_read(base+0x2e0d68,8))
 original={'id':c['id'],'next':nxt,'allocated':allocated,'lock':readq(base+0x2e7fa8),'row':struct.unpack('<I',u.mem_read(arg+0x3000,4))[0],'entries':es,'events':list(events)}
 ok=not error and not unknown and original==cpp[c['id']]
 if not ok:mismatches.append({'case':c,'error':error,'unknown':list(unknown),'original':original,'cpp':cpp[c['id']]})
 runs.append({'id':c['id'],'match':ok})
for c in draw:
 unknown.clear();error=None;u.mem_write(arg,b'\xa5'*2048);writeq(arg+0x3000,arg+100)
 u.mem_write(base+0x2e7f80,struct.pack('<QQQ',arg+16,arg+16+c['cap'],arg+0x3000 if c['separate'] else base+0x2e7f80))
 x,y,aa,bb,cc,dd,fl=c['bits'];u.mem_write(arg+0x2000,struct.pack('<II',x,y));u.mem_write(arg+0x2100,u'%#llx:%s\0'.encode('utf-16le'));u.mem_write(arg+0x4000,('中'*c['length']+'\0').encode('utf-16le'))
 try:call(0x7a800,{'rcx':arg+0x2000,'rdx':aa,'r8':bb,'r9':cc},[dd,fl,arg+0x2100,c['integer'],arg+0x4000])
 except Exception as ex:error=repr(ex)
 original={'id':c['id'],'cursor':readq(base+0x2e7f80)-arg,'external':readq(arg+0x3000)-arg,'bytes':bytes(u.mem_read(arg,2048)).hex()}
 ok=not error and not unknown and original==cpp[c['id']]
 if not ok:mismatches.append({'case':c,'error':error,'unknown':list(unknown),'original':original,'cpp':cpp[c['id']]})
 runs.append({'id':c['id'],'match':ok})
(a.output/'mismatches.json').write_text(json.dumps(mismatches,indent=2),encoding='utf-8');(a.output/'runs.json').write_text(json.dumps(runs,indent=2),encoding='utf-8')
src=pathlib.Path(__file__).resolve().parent;ident={}
for folder in [src,src.parent/'text_format',src.parent/'draw_commands']:
 for f in folder.iterdir():
  if f.suffix in ['.cpp','.hpp','.py','.ps1','.txt']:ident[str(f.relative_to(src.parent)).replace('\\','/')]=hashlib.sha256(f.read_bytes()).hexdigest()
report={'cases':len(runs),'queue_cases':len(cases),'formatted_command_cases':len(draw),'mismatches':len(mismatches),'execution_vm':socket.gethostname(),'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'source_identity':ident,'image_sha256':digest,
 'boundary_models':['allocator/free','Sleep with lock release after two waits','A2D1C width result','A1D20 rectangle capture','A2450 text capture'],'original_formatter_executed':True,'actual_rasterization':False,'concurrent_scheduling_verified':False,'whole_program_acceptance':False}
(a.output/'verification.json').write_text(json.dumps(report,indent=2),encoding='utf-8');print(json.dumps(report));sys.exit(bool(mismatches))
