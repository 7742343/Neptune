"""EB2-only differential test: complete original UTF-16 formatter and helpers."""
import argparse,datetime,hashlib,json,pathlib,random,socket,struct,subprocess,sys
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
rng=random.Random(2026111311);cases=[]
def number(v):return 'n:'+format(v&0xffffffffffffffff,'x')
def double(v):return struct.unpack('<Q',struct.pack('<d',v))[0]
def fmt(s,args):
 cases.append(dict(id=f'f{len(cases):05}',mode='format',fmt=s.encode('utf-16le').hex(),args=args))
values=[0,1,2,7,8,9,15,16,127,128,255,256,32767,32768,65535,65536,0x7fffffff,0x80000000,0xffffffff,0x100000000,0x7fffffffffffffff,0x8000000000000000,0xffffffffffffffff]
for typ in ['d','i','u','x','X','o','b']:
 for size in ['','hh','h','l','ll','z']:
  for n in range(20):
   flag=['','0','-','+',' ','#','0#','-+','0 +#','+-0 #'][n%10]
   width=['','1','8','16','31','32','33','64'][n%8]
   prec=['','.0','.1','.2','.8','.32','.33'][n%7]
   value=values[n] if n<10 else rng.getrandbits(64)
   fmt('head|%'+flag+width+prec+size+typ+'|%u|tail',[number(value),number(47)])
for n in range(140):
 fmt('%'+['','-','+','#','0','0#'][n%6]+['','2','.0','.16','.32','*.*'][n%6]+'p',
     ([number(-18),number(4)] if n%6==5 else [])+[number(values[n%len(values)])])
for n in range(80):
 fmt('[%*.*'+['d','llx','s','S'][n%4]+']',
     [number([-25,-1,0,1,4,30][n%6]),number([-3,0,1,5,32][n%5])]+
     ([number(rng.getrandbits(64))] if n%4<2 else ['w:'+('A中Bxyz\0'.encode('utf-16le').hex())] if n%4==2 else ['b:417f80ff4278797a00']))
for typ,token in [('s','w:'+('A中Bxyz\0'.encode('utf-16le').hex())),('S','b:417f80ff4278797a00'),('c',number(0xd834))]:
 for n in range(64):fmt('|%'+['','-','0','+-0#'][n%4]+['','1','5','12'][n//4%4]+['','.0','.1','.3'][n//16]+typ+'|',[token])
floats=[0.0,-0.0,0.125,0.5,1.5,2.5,3.5,0.0005,1.9995,9.9999995,99.9999995,1e9,1e9+1,-1e9-1,float('inf'),float('-inf'),float('nan'),-0.125,0.0000005,0.0000015]
for n in range(640):
 value=floats[n%len(floats)] if n<400 else rng.uniform(-100000,100000)
 fmt('|%'+['','-','+',' ','0','0+','-0'][n%7]+['','2','8','16','40'][n%5]+['','.0','.1','.2','.6','.9','.10','.31','.32','.41'][n%10]+['f','F'][n%2]+'|',[number(double(value))])
for count in [2,3,4]:
 for n in range(80):
  vals=[rng.uniform(-100,100) for _ in range(count)]
  if n<10:vals=[floats[n]]*count
  block=struct.pack('<'+'f'*count,*vals)
  token=number(struct.unpack('<Q',block)[0]) if count==2 else 'v:'+block.hex()
  fmt('|%'+['','-20','+.0','.2','.9'][n%5]+'v'+('' if count==3 and n%2 else str(count))+'|%u',[token,number(71)])
for text,args in [('literal 中 文 %%',[]),('%q/%n/%e/%g/%U/%C',[number(91)]),('%4294967296d',[number(3)]),('%4294967297u',[number(4)]),('%0-#+ 08.4d',[number(-128)]),('',[])]:fmt(text,args)
for mode in ['u32','u64']:
 for n in range(320):
  cases.append(dict(id=f'{mode}_{n}',mode=mode,raw=values[n%len(values)] if n<100 else rng.getrandbits(64),negative=n%3==1,base=[2,8,10,16][n%4],precision=[0,1,5,31,32,33,64][n%7],width=[0,1,2,16,31,32,33,64][n%8],flags=[0,1,2,4,8,16,32,0x400,0x413,0x435,0x12,0x11][n%12],offset=n%5))
for n in range(480):
 cases.append(dict(id=f'dbl_{n}',mode='float',raw=double(floats[n%len(floats)] if n<300 else rng.uniform(-100,100)),negative=0,base=10,precision=[0,1,2,3,6,9,10,31,32,41][n%10],width=[0,1,8,20,40,80][n%6],flags=[0,1,2,4,8,0x400,0x401,0x402,0x404,0x40d][n%10],offset=n%5))
for text in ['0','123','4294967295','4294967296','18446744073709551616','999999999999999999999','0123x','x123','']:
 cases.append(dict(id=f'parse_{len(cases)}',mode='decimal',fmt=text.encode('utf-16le').hex() or '0000'))
rows=[]
for c in cases:
 if c['mode']=='format':row=[c['id'],c['mode'],c['fmt'] or '0000',*c['args']]
 elif c['mode']=='decimal':row=[c['id'],c['mode'],c['fmt']]
 else:row=[c['id'],c['mode'],c['raw'],int(c['negative']),c['base'],c['precision'],c['width'],c['flags'],c['offset']]
 rows.append(' '.join(map(str,row)))
(a.output/'cases.txt').write_text('\n'.join(rows)+'\n',encoding='utf-8')
run=subprocess.run([str(a.probe)],input='\n'.join(rows)+'\n',capture_output=True,text=True,encoding='utf-8',check=True,timeout=60)
(a.output/'cpp.txt').write_text(run.stdout,encoding='utf-8');cpp={}
for line in run.stdout.splitlines():
 ident,length,consumed,raw=line.split();cpp[ident]={'length':int(length),'consumed':int(consumed),'buffer':raw}
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
for page in [0xab000,0xac000,0xb0000,0xb1000,0x1e7000,0x1e8000]:u.mem_map(base+page,4096);u.mem_write(base+page,data[page:page+4096])
u.mem_map(arg,0x10000);u.mem_map(stack,0x100000);u.mem_map(trap,4096);u.mem_write(trap,b'\xcc'*4096)
returned=[False];unknown=[]
def reg(n):return u.reg_read(getattr(X,'UC_X86_REG_'+n.upper()))
def setreg(n,v):u.reg_write(getattr(X,'UC_X86_REG_'+n.upper()),v)
def code(emu,pc,size,user):
 if pc==trap:returned[0]=True;emu.emu_stop();return
 if not (base+0xaba88<=pc<base+0xabd6a or base+0xabe94<=pc<base+0xabfd8 or base+0xac0b8<=pc<base+0xac1a8 or base+0xac290<=pc<base+0xac380 or base+0xac444<=pc<base+0xac524 or base+0xb0cd8<=pc<base+0xb1510):unknown.append(hex(pc));emu.emu_stop()
u.hook_add(U.UC_HOOK_CODE,code)
runs=[];mismatches=[]
for c in cases:
 returned[0]=False;unknown.clear();error=None
 u.mem_write(arg,b'\x5a'*2048);u.mem_write(arg+0x2000,b'\0'*0xc000);sp=stack+0x80008
 setreg('rsp',sp);u.mem_write(sp,struct.pack('<Q',trap)+b'\0'*512)
 for r in ['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:setreg(r,0)
 setreg('mxcsr',0x1f80);setreg('eflags',2);setreg('rcx',arg)
 if c['mode'] in ['format','decimal']:
  fmtbytes=bytes.fromhex(c['fmt']);u.mem_write(arg+0x2000,fmtbytes+b'\0'*8)
  if c['mode']=='decimal':u.mem_write(arg+0x4000,struct.pack('<Q',arg+0x2000));setreg('rcx',arg+0x4000);start=0xac4f4
  else:
   slots=[];ptr=arg+0x6000
   for token in c['args']:
    if token[0]=='n':slots.append(int(token[2:],16))
    else:
     raw=bytes.fromhex(token[2:]);u.mem_write(ptr,raw);slots.append(ptr);ptr+=max(256,len(raw)+16)
   if slots:u.mem_write(arg+0x4000,struct.pack('<'+'Q'*len(slots),*slots))
   setreg('rdx',arg+0x2000);setreg('r8',arg+0x4000);start=0xb0cd8
 else:
  setreg('rdx',c['offset'])
  if c['mode']=='float':
   setreg('xmm2',c['raw']);setreg('r9',c['precision']);u.mem_write(sp+0x28,struct.pack('<QQ',c['width'],c['flags']));start=0xaba88
  else:
   setreg('r8',c['raw']);setreg('r9',int(c['negative']));u.mem_write(sp+0x28,struct.pack('<4Q',c['base'],c['precision'],c['width'],c['flags']));start=0xac0b8 if c['mode']=='u32' else 0xac290
 try:u.emu_start(base+start,0,timeout=2000000,count=200000)
 except Exception as ex:error=repr(ex)
 original={'length':reg('rax')&0xffffffff if c['mode'] in ['format','decimal'] else reg('rax'),'consumed':(struct.unpack('<Q',u.mem_read(arg+0x4000,8))[0]-arg-0x2000)//2 if c['mode']=='decimal' else 0,'buffer':bytes(u.mem_read(arg,2048)).hex()}
 ok=not error and not unknown and returned[0] and original==cpp[c['id']]
 if not ok:mismatches.append({'case':c,'error':error,'unknown':list(unknown),'returned':returned[0],'original':original,'cpp':cpp[c['id']]})
 runs.append({'id':c['id'],'match':ok})
(a.output/'mismatches.json').write_text(json.dumps(mismatches,indent=2),encoding='utf-8')
(a.output/'runs.json').write_text(json.dumps(runs,indent=2),encoding='utf-8')
src=pathlib.Path(__file__).resolve().parent
report={'cases':len(cases),'mismatches':len(mismatches),'execution_vm':socket.gethostname(),'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),
 'modes':{mode:sum(c['mode']==mode for c in cases) for mode in ['format','u32','u64','float','decimal']},'full_original_functions':True,'helper_models':False,'output_bytes_compared_per_case':2048,
 'source_identity':{f.name:hashlib.sha256(f.read_bytes()).hexdigest() for f in src.iterdir() if f.suffix in ['.hpp','.cpp','.py','.ps1','.txt']},'image_sha256':digest,'whole_program_acceptance':False}
(a.output/'verification.json').write_text(json.dumps(report,indent=2),encoding='utf-8');print(json.dumps(report));sys.exit(bool(mismatches))
