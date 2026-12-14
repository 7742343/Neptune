"""EB2-only original glyph bounds/scaled metrics, including real font inputs."""
import argparse,datetime,hashlib,json,pathlib,random,socket,struct,subprocess,sys
if socket.gethostname().upper()!='PC-20260922EB2':raise SystemExit('Verified EB2 only')
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for n in ['image','probe','font','output']:p.add_argument('--'+n,type=pathlib.Path,required=True)
a=p.parse_args();a.output.mkdir(exist_ok=False);fixtures=a.output/'fixtures';fixtures.mkdir()
data=a.image.read_bytes();digest=hashlib.sha256(data).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
base,arg,fontbuf,stack,trap=0x140000000,0x7e000000000,0x7e001000000,0x7f000000000,0x7d000000000
rng=random.Random(2026111314);font=a.font.read_bytes();blobs={'original.ttf':font};cases=[]
def db(v):return struct.unpack('<Q',struct.pack('<d',v))[0]
def put16(b,o,v):struct.pack_into('>H',b,o,v&65535)
def add(name,mode,glyph=0,offset=0,**changes):
 c=dict(id=f'metric{len(cases):05}',name=name,mode=mode,glyph=glyph,offset=offset,byte_size=len(blobs[name]),hmtx=128,glyf=300,loca=192,units=1000,locformat=0,hmetrics=16,width=db(16),height=db(16),tx=db(0),ty=db(0),flags=1);c.update(changes);cases.append(c)
num=struct.unpack_from('>H',font,4)[0];tables={}
for i in range(num):
 tag,_,off,length=struct.unpack_from('>4sIII',font,12+i*16);tables[tag.decode('ascii')]=(off,length)
rh={k:tables[k][0] for k in ['hmtx','glyf','loca']};rh.update(units=struct.unpack_from('>H',font,tables['head'][0]+18)[0],locformat=struct.unpack_from('>H',font,tables['head'][0]+50)[0],hmetrics=struct.unpack_from('>H',font,tables['hhea'][0]+34)[0])
ng=struct.unpack_from('>H',font,tables['maxp'][0]+4)[0]
for i,glyph in enumerate([0,1,2,3,rh['hmetrics']-1,ng-1]+[rng.randrange(ng) for _ in range(186)]):
 off=struct.unpack_from('>I',font,rh['loca']+glyph*4)[0] if rh['locformat'] else struct.unpack_from('>H',font,rh['loca']+glyph*2)[0]*2
 for mode in [0,1]:add('original.ttf',mode,glyph,offset=rh['glyf']+off,width=db([0,12,16.5,-10][i%4]),height=db([0,18.1,-12,10][i%4]),tx=db([0,0.5,-0.1][i%3]),ty=db([0,-0.5,1.25][i%3]),flags=i%4,**rh)
for n in range(40):
 b=bytearray(1024)
 for i in range(16):
  put16(b,128+i*4,400+i*17);put16(b,130+i*4,-123+i*13);put16(b,192+i*2,i*6)
  coords=[(-100,-200,300,400),(0,0,0,10),(100,200,-100,-200),(-32768,-32768,32767,32767),(0,0,1,1)][i%5]
  put16(b,300+i*12,1)
  for j,value in enumerate(coords):put16(b,302+i*12+j*2,value)
 name=f'synthetic{n}.bin';blobs[name]=bytes(b)
 for i in range(16):
  glyph=i;changes=dict(units=[0,1,1000,2048,65535][n%5],width=db([0,1,12.5,-13,1e20,float('inf'),float('nan'),1e-9][n%8]),height=db([0,-10,17.125,1e20][n%4]),tx=db([0,0.5,-1.125,1e20][n%4]),ty=db([-0.5,0,1e10][n%3]),flags=n%4,byte_size=[1024,309,310,128,140][n//8])
  for mode in [0,1]:add(name,mode,glyph,offset=300+i*12,**changes)
for name,b in blobs.items():(fixtures/name).write_bytes(b)
fields=['mode','glyph','offset','byte_size','hmtx','glyf','loca','units','locformat','hmetrics','width','height','tx','ty','flags']
rows=[' '.join(map(str,[c['id'],c['name']]+[c[k] for k in fields])) for c in cases]
(a.output/'cases.txt').write_text('\n'.join(rows)+'\n',encoding='utf-8')
run=subprocess.run([str(a.probe),str(fixtures)],input='\n'.join(rows)+'\n',capture_output=True,text=True,encoding='utf-8',check=True,timeout=60)
(a.output/'cpp.txt').write_text(run.stdout,encoding='utf-8');cpp={}
for line in run.stdout.splitlines():
 ident,status,output=line.split();cpp[ident]={'status':int(status),'output':output}
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
for page in [0xa8000,0xa9000,0xaa000,0x109000]:u.mem_map(base+page,4096);u.mem_write(base+page,data[page:page+4096])
u.mem_map(arg,0x10000);u.mem_map(fontbuf,0x1000000);u.mem_map(stack,0x100000);u.mem_map(trap,4096);u.mem_write(trap,b'\xcc'*4096)
returned=[False];unknown=[]
def reg(n):return u.reg_read(getattr(X,'UC_X86_REG_'+n.upper()))
def setreg(n,v):u.reg_write(getattr(X,'UC_X86_REG_'+n.upper()),v)
def code(emu,pc,size,user):
 if pc==trap:returned[0]=True;emu.emu_stop();return
 if pc==base+0x109620:
  assert reg('r8')==20;emu.mem_write(reg('rcx'),b'\0'*20);sp=reg('rsp');dest=struct.unpack('<Q',emu.mem_read(sp,8))[0];setreg('rax',reg('rcx'));setreg('rsp',sp+8);setreg('rip',dest);return
 if not (base+0xa8318<=pc<base+0xa8484 or base+0xa8944<=pc<base+0xa8a02 or base+0xa90a4<=pc<base+0xa918b or base+0xaa60c<=pc<base+0xaa718):unknown.append(hex(pc));emu.emu_stop()
u.hook_add(U.UC_HOOK_CODE,code);previous=None;runs=[];mismatches=[]
for c in cases:
 returned[0]=False;unknown.clear();error=None
 if c['name']!=previous:u.mem_write(fontbuf,blobs[c['name']]);previous=c['name']
 u.mem_write(arg,struct.pack('<Q8I4H',fontbuf,0,c['byte_size'],0,0,0,c['hmtx'],c['glyf'],c['loca'],c['units'],c['locformat'],c['hmetrics'],0))
 u.mem_write(arg+0x1000,b'\xa5'*24);u.mem_write(arg+0x2000,struct.pack('<6Q',arg,c['width'],c['height'],c['tx'],c['ty'],c['flags']))
 sp=stack+0x80008;u.mem_write(sp,struct.pack('<Q',trap)+b'\0'*128);setreg('rsp',sp)
 for n in ['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:setreg(n,0)
 setreg('mxcsr',0x1f80);setreg('eflags',2);setreg('rcx',arg+0x2000);setreg('rdx',c['offset'] if c['mode']==0 else c['glyph']);setreg('r8',arg+0x1000)
 try:u.emu_start(base+(0xa8318 if c['mode']==0 else 0xaa60c),0,timeout=1000000,count=30000)
 except Exception as ex:error=repr(ex)
 status=reg('rax')&0xffffffff
 if status>>31:status-=1<<32
 original={'status':status,'output':bytes(u.mem_read(arg+0x1000,24)).hex()}
 ok=not error and not unknown and returned[0] and original==cpp[c['id']]
 if not ok:mismatches.append({'case':c,'error':error,'unknown':list(unknown),'returned':returned[0],'original':original,'cpp':cpp[c['id']]})
 runs.append({'id':c['id'],'match':ok})
(a.output/'mismatches.json').write_text(json.dumps(mismatches,indent=2),encoding='utf-8');(a.output/'runs.json').write_text(json.dumps(runs,indent=2),encoding='utf-8')
src=pathlib.Path(__file__).resolve().parent
report={'cases':len(cases),'mismatches':len(mismatches),'real_font_cases':sum(c['name']=='original.ttf' for c in cases),'execution_vm':socket.gethostname(),'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'image_sha256':digest,'font_sha256':hashlib.sha256(font).hexdigest(),'source_identity':{str(f.relative_to(src.parent)).replace('\\','/'):hashlib.sha256(f.read_bytes()).hexdigest() for folder in [src,src.parent/'font_tables'] for f in folder.iterdir() if f.suffix in ['.cpp','.hpp','.py','.ps1','.txt']},'boundary_models':['20-byte memset'],'actual_rasterization':False,'whole_program_acceptance':False}
(a.output/'verification.json').write_text(json.dumps(report,indent=2),encoding='utf-8');print(json.dumps(report));sys.exit(bool(mismatches))
