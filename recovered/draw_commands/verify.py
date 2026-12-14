"""Only EB2: original draw-command writers and frame ownership against C++."""
import argparse,datetime,hashlib,itertools,json,pathlib,random,socket,struct,subprocess,sys
if socket.gethostname().upper()!='PC-20260922EB2':raise SystemExit('Verified EB2 only')
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for n in ['image','probe','output']:p.add_argument('--'+n,type=pathlib.Path,required=True)
a=p.parse_args();a.output.mkdir(exist_ok=False)
data=a.image.read_bytes();digest=hashlib.sha256(data).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
base,arg,stack,trap=0x140000000,0x7e000000000,0x7f000000000,0x7d000000000
starts=[0x7a3b8,0x7a420,0x7a478,0x7a508,0x7a568,0x7a638,0x7a6ac,0x7a72c,0x7a798,0x7a8b8,0x7a9a8]
rng=random.Random(2026111306);cases=[];rows=[]
for mode in range(11):
 for number in range(36):
  args=[rng.randrange(1<<32) for _ in range(7)]
  if number%4==0:args=[0,0x80000000,0x7fc12345,0xff800000,0xffff,0xffffffff,0][number%7:]+[0]*7;args=args[:7]
  if mode==3:args[0]=[0,1,0xffffffff][number%3]
  if mode==4:
   args[0]=[0,1,3,10,0x20000000,0xffffffff][number%6];args[1]=[0,1,4,5,0x40000000,0xffffffff][number%6]
  required=[28,24,40,28,20+((args[0]*8)&0xffffffff)+((args[1]*4)&0xffffffff),40,32,28,28,288,32][mode]
  cap=[0,min(required-1,400),min(required,400),min(required+1,400),400,100][number%6]
  raw=bytearray(rng.randbytes(1024));length=[0,1,126,127,128,200][number%6]
  units=[rng.randrange(1,65536) for _ in range(length)]+[0]
  raw[512:512+len(units)*2]=struct.pack('<'+'H'*len(units),*units)
  c=dict(id=f'w{mode}_{number:02d}',mode=mode,args=args,cap=cap,separate=number%2,raw=bytes(raw),initial=rng.randbytes(512))
  rows.append(' '.join(map(str,[c['id'],mode,cap,c['separate']]+args))+ ' '+c['raw'].hex()+' '+c['initial'].hex());cases.append(c)
for mode in [11,12]:
 for locks in itertools.product([0,1,2,3],repeat=3):
  n=len(cases);seqs=[[1,2,3],[3,2,1],[7,7,7],[0xffffffffffffffff]*3,[0,0xffffffffffffffff,1]][n%5]
  seq=[0,7,0xffffffffffffffff][n%3];enable=[0,1,255][n%3]
  c=dict(id=f'f{mode}_{n}',mode=mode,locks=locks,seqs=seqs,sequence=seq,enabled=enable)
  row=[c['id'],mode]
  for lock,s in zip(locks,seqs):row.extend([lock,s])
  row.extend([seq,enable]);rows.append(' '.join(map(str,row)));cases.append(c)
(a.output/'cases.txt').write_text('\n'.join(rows)+'\n',encoding='utf-8')
run=subprocess.run([str(a.probe)],input='\n'.join(rows)+'\n',capture_output=True,text=True,encoding='utf-8',check=True,timeout=60)
(a.output/'cpp.jsonl').write_text(run.stdout,encoding='utf-8');cpp={x['id']:x for x in map(json.loads,run.stdout.splitlines())}
runs=[];mismatches=[]
for c in cases:
 u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
 for page in [0x7a000,0x108000,0xfe000,0x20a000,0x2e7000]:u.mem_map(base+page,4096);u.mem_write(base+page,data[page:page+4096])
 u.mem_map(arg,0x10000);u.mem_map(stack,0x100000);u.mem_map(trap,4096);u.mem_write(trap,b'\xcc'*4096)
 returned=[False];unknown=[];error=None
 def reg(n):return u.reg_read(getattr(X,'UC_X86_REG_'+n.upper()))
 def setreg(n,v):u.reg_write(getattr(X,'UC_X86_REG_'+n.upper()),v)
 def ret(v):
  sp=reg('rsp');dest=struct.unpack('<Q',u.mem_read(sp,8))[0];setreg('rax',v);setreg('rsp',sp+8);setreg('rip',dest)
 def code(emu,pc,size,user):
  if pc==trap:returned[0]=True;emu.emu_stop();return
  if pc==base+0x108f80:
   size=reg('r8');assert size<=2048
   if size:emu.mem_write(reg('rcx'),bytes(emu.mem_read(reg('rdx'),size)))
   ret(reg('rcx'));return
  if pc==base+0xfee90:
   ptr=reg('rcx');n=0
   while bytes(emu.mem_read(ptr+n*2,2))!=b'\0\0':n+=1;assert n<256
   ret(n);return
  if not base+0x7a3b8<=pc<base+0x7aadf:unknown.append(hex(pc));emu.emu_stop()
 u.hook_add(U.UC_HOOK_CODE,code)
 def call(rva,args):
  returned[0]=False;sp=stack+0x80008;setreg('rsp',sp);u.mem_write(sp,struct.pack('<Q',trap))
  for n,v in args.items():
   if isinstance(n,int):u.mem_write(sp+n,struct.pack('<Q',v))
   else:setreg(n,v)
  u.emu_start(base+rva,0,timeout=2000000,count=100000)
 if c['mode']<11:
  u.mem_write(arg,c['initial']);u.mem_write(arg+0x1000,c['raw']);u.mem_write(arg+0x3000,struct.pack('<Q',arg+100))
  u.mem_write(base+0x2e7f80,struct.pack('<QQQ',arg+16,arg+16+c['cap'],arg+0x3000 if c['separate'] else base+0x2e7f80))
  v=c['args'];p0=arg+0x1000;p1=p0+8;p2=p0+16;p3=p0+24
  arguments=[{'rcx':p0,'xmm1':v[0],'r8':v[1],'r9':v[2],0x28:v[3]},
    {'rcx':p0,'xmm1':v[0],'r8':v[1],'r9':v[2]},
    {'rcx':v[0],'rdx':p0,'r8':p1,'r9':p2,0x28:v[1],0x30:v[2],0x38:v[3]},
    {'rcx':p0,'rdx':p1,'r8':v[0],'xmm3':v[1]},
    {'rcx':p0,'rdx':p0+256,'r8':v[0],'r9':v[1],0x28:v[2],0x30:v[3]},
    {'rcx':p0,'rdx':p1,'r8':p2,'r9':p3,0x28:v[0]},
    {'rcx':p0,'rdx':p1,'r8':v[0],'xmm3':v[1],0x28:v[2],0x30:v[3]},
    {'rcx':p0,'rdx':p1,'r8':v[0],'xmm3':v[1],0x28:v[2]},
    {'rcx':p0,'xmm1':v[0],'r8':v[1],'r9':v[2],0x28:v[3]},
    {'rcx':p0,'rdx':v[0],'r8':v[1],'r9':v[2],0x28:v[3],0x30:v[4],0x38:p0+512},
    {'rcx':p0,'rdx':p1,'r8':p2,'r9':v[0]}][c['mode']]
  try:call(starts[c['mode']],arguments)
  except Exception as ex:error=repr(ex)
  original={'id':c['id'],'cursor':struct.unpack('<Q',u.mem_read(base+0x2e7f80,8))[0]-arg,'external':struct.unpack('<Q',u.mem_read(arg+0x3000,8))[0]-arg,'bytes':bytes(u.mem_read(arg,512)).hex()}
 else:
  frame0=base+0x2e8eb0;u.mem_map(base+0x2e8000,0x302000)
  for i,(lock,seq) in enumerate(zip(c['locks'],c['seqs'])):
   ptr=frame0+i*0x100010;u.mem_write(ptr,struct.pack('<QQ',lock,seq));u.mem_write(ptr+16,b'\xa5'*64)
  u.mem_write(base+0x2e7f98,struct.pack('<Q',c['sequence']));u.mem_write(base+0x20ae48,b'\xee')
  try:
   call(0x7aa58,{})
   if not returned[0]:raise RuntimeError('acquire did not return')
   if c['mode']==12:
    ptr=struct.unpack('<Q',u.mem_read(base+0x2e7f80,8))[0];u.mem_write(base+0x2e7f80,struct.pack('<Q',ptr+31))
    call(0x7aa08,{'rcx':c['enabled']});call(0x7aa10,{})
  except Exception as ex:error=repr(ex)
  active,cursor,end,advance,seq=struct.unpack('<5Q',u.mem_read(base+0x2e7f78,40));fs=[]
  for i in range(3):
   ptr=frame0+i*0x100010;lock,sequence=struct.unpack('<QQ',u.mem_read(ptr,16));fs.append([lock,sequence,u.mem_read(ptr+16,1)[0],u.mem_read(ptr+47,1)[0]])
  original={'id':c['id'],'active':(active-frame0)//0x100010,'sequence':seq,'enabled':u.mem_read(base+0x20ae48,1)[0],'cursor':cursor-active-16,'capacity':end-active-16,'advance_alias':advance==base+0x2e7f80,'frames':fs}
 ok=error is None and not unknown and returned[0] and original==cpp[c['id']]
 if not ok:mismatches.append({'id':c['id'],'error':error,'unknown':unknown,'original':original,'cpp':cpp[c['id']]})
 runs.append({'id':c['id'],'match':ok})
(a.output/'mismatches.json').write_text(json.dumps(mismatches,indent=2),encoding='utf-8')
(a.output/'runs.json').write_text(json.dumps(runs,indent=2),encoding='utf-8')
src=pathlib.Path(__file__).resolve().parent
report={'cases':len(cases),'mismatches':len(mismatches),'execution_vm':socket.gethostname(),'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),
 'command_cases':396,'frame_cases':128,'scope':'11 complete command writers, acquire/set-enabled/submit; full buffer with untouched bytes, cursor alias modes, capacity boundaries, raw float bits, truncation, wrapped mesh lengths, frame locks/sequences; length/memcpy helper models',
 'source_identity':{f.name:hashlib.sha256(f.read_bytes()).hexdigest() for f in src.iterdir() if f.name in ['draw_commands.cpp','draw_commands.hpp','probe.cpp','verify.py','Build-DrawCommands.ps1','CMakeLists.txt']},
 'image_sha256':digest,'concurrent_scheduling_tested':False,'actual_rendering':False,'whole_program_acceptance':False}
(a.output/'verification.json').write_text(json.dumps(report,indent=2),encoding='utf-8');print(json.dumps(report),flush=True)
if mismatches:raise SystemExit(1)
