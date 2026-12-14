"""EB2-only complete cmap/metrics/loca function differential tests."""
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
rng=random.Random(2026111313);blobs={};cases=[]
def put16(b,o,v):struct.pack_into('>H',b,o,v&65535)
def put32(b,o,v):struct.pack_into('>I',b,o,v&0xffffffff)
def db(v):return struct.unpack('<Q',struct.pack('<d',v))[0]
def add(name,mode,glyph=0,offset=0,kind=12,**changes):
 c=dict(id=f'font{len(cases):05}',name=name,mode=mode,glyph=glyph,offset=offset,kind=kind,byte_size=len(blobs[name]),cmap=32,hhea=64,hmtx=128,glyf=256,loca=192,units=2048,locformat=0,hmetrics=4,scale=db(16.0));c.update(changes);cases.append(c)
# Real extracted font: table locations are read as fixture inputs, never guessed.
font=a.font.read_bytes();blobs['original.ttf']=font
num=struct.unpack_from('>H',font,4)[0];tables={}
for i in range(num):
 tag,checksum,offset,length=struct.unpack_from('>4sIII',font,12+16*i);tables[tag.decode('ascii')]=(offset,length)
rh={k:tables[k][0] for k in ['cmap','hhea','hmtx','glyf','loca']}
rh.update(units=struct.unpack_from('>H',font,tables['head'][0]+18)[0],locformat=struct.unpack_from('>H',font,tables['head'][0]+50)[0],hmetrics=struct.unpack_from('>H',font,tables['hhea'][0]+34)[0])
points=list(range(0,128))+[0x4e2d,0x56fd,0x6587,0x8bd5,0xd800,0xdfff,0xffff,0xfffe]+[rng.randrange(65536) for _ in range(192)]
for ch in points:add('original.ttf',0,ch,**rh)
glyphcount=struct.unpack_from('>H',font,tables['maxp'][0]+4)[0]
for glyph in [0,1,2,rh['hmetrics']-1,rh['hmetrics'],glyphcount-1,glyphcount,65535]+[rng.randrange(glyphcount) for _ in range(120)]:
 for mode in [4,5]:add('original.ttf',mode,glyph,**rh)
for v in [0,1,12,13,16.5,32,-1,1e9]:add('original.ttf',6,scale=db(v),**rh)
# Full dispatcher: precedence, malformed selected subtables, all status codes.
for n in range(48):
 b=bytearray(rng.randbytes(1024));name=f'dispatch{n}.bin';put16(b,32,0)
 records=[[(0,4,12)],[(3,10,12)],[(0,3,4)],[(3,1,6)],[(0,0,0)],[],[(3,1,4),(3,10,12)],[(3,10,4),(3,1,6)]][n%8]
 put16(b,34,len(records))
 for i,(platform,encoding,kind) in enumerate(records):
  off=96+i*256;put16(b,36+i*8,platform);put16(b,38+i*8,encoding);put32(b,40+i*8,off-32);put16(b,off,kind)
  if kind==12:
   put32(b,off+4,40);put32(b,off+12,2)
   for j,(start,end,value) in enumerate([(30,40,100),(0x4e00,0x4eff,0x10001)]):
    put32(b,off+16+j*12,start);put32(b,off+20+j*12,end);put32(b,off+24+j*12,value)
  elif kind==4:
   put16(b,off+6,4);put16(b,off+14,50);put16(b,off+16,65535);put16(b,off+20,30);put16(b,off+22,65535);put16(b,off+24,100);put16(b,off+26,1);put16(b,off+28,0);put16(b,off+30,0)
  elif kind==6:
   put16(b,off+6,30);put16(b,off+8,5)
   for j in range(5):put16(b,off+10+j*2,200+j)
 blobs[name]=bytes(b)
 for ch in [0,29,30,31,34,40,50,51,0x4e01,65535]:add(name,0,ch,byte_size=[1024,34,36,100,350,1024][n//8])
# Direct format 12 / 13 mapping and length failures.
for n in range(24):
 b=bytearray(256);put32(b,20,52 if n%3 else 15);put32(b,28,3)
 for i,(lo,hi,start) in enumerate([(0,10,5),(0x4e00,0x4eff,0x1234abcd),(65530,65535,0xfffffffe)]):
  put32(b,32+12*i,lo);put32(b,36+12*i,hi);put32(b,40+12*i,start)
 name=f'groups{n}.bin';blobs[name]=bytes(b)
 for ch in [0,10,11,0x4e00,0x4eab,65535]:add(name,1,ch,offset=16,kind=12 if n%2 else 13,byte_size=[256,31,40,68][n//6])
# Format 4 direct helper preserves old output on missing start segment.
for n in range(30):
 b=bytearray(256);off=16;put16(b,off,6 if n%5 else (0 if n%2 else 5))
 for i,x in enumerate([9,20,65535]):put16(b,off+8+2*i,x)
 for i,x in enumerate([5,16,65535]):put16(b,off+16+2*i,x)
 for i,x in enumerate([1,0xfffe,1]):put16(b,off+22+2*i,x)
 for i,x in enumerate([0,4 if n%2 else 0,0]):put16(b,off+28+2*i,x)
 for i,x in enumerate([0,10,11,12,13]):put16(b,off+34+2*i,x)
 name=f'segments{n}.bin';blobs[name]=bytes(b)
 for ch in [0,5,9,10,15,16,17,20,21,65535]:add(name,2,ch,offset=off,byte_size=[256,23,44,48,52,256][n//5])
for n in range(20):
 b=bytearray(128);put16(b,16,50);put16(b,18,8)
 for j in range(8):put16(b,20+j*2,0xfffe+j)
 name=f'trim{n}.bin';blobs[name]=bytes(b)
 for ch in [0,49,50,51,57,58,65535]:add(name,3,ch,offset=16,byte_size=[128,19,20,35,36][n//4])
# Partial metric outputs, zero/equal/reversed loca entries, sign extension.
for n in range(28):
 b=bytearray(rng.randbytes(512));name=f'metrics{n}.bin'
 for i in range(12):put16(b,128+4*i,[0,1,65535,32768][i%4]);put16(b,130+4*i,[0,32767,32768,65535][i%4])
 for i in range(16):put16(b,192+i*2,[0,3,3,65535,1][i%5])
 for j,v in enumerate([0x7fff,0x8000,0xffff]):put16(b,68+j*2,v)
 blobs[name]=bytes(b)
 for glyph in [0,1,3,4,5,8,15,65535]:
  for mode in [4,5]:add(name,mode,glyph,byte_size=[512,128,140,144,148,192,200][n//4],hmetrics=[0,1,4,8][n%4],locformat=n%3)
 for scale in [0,1,12.5,-13.0]:add(name,6,scale=db(scale),units=[1,1000,2048,65535][n%4])
for name,b in blobs.items():(fixtures/name).write_bytes(b)
fields=['mode','glyph','offset','kind','byte_size','cmap','hhea','hmtx','glyf','loca','units','locformat','hmetrics','scale']
rows=[' '.join(map(str,[c['id'],c['name']]+[c[k] for k in fields])) for c in cases]
(a.output/'cases.txt').write_text('\n'.join(rows)+'\n',encoding='utf-8')
run=subprocess.run([str(a.probe),str(fixtures)],input='\n'.join(rows)+'\n',capture_output=True,text=True,encoding='utf-8',check=True,timeout=60)
(a.output/'cpp.txt').write_text(run.stdout,encoding='utf-8');cpp={}
for line in run.stdout.splitlines():
 ident,status,output=line.split();cpp[ident]={'status':int(status),'output':output}
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
for page in [0xa6000,0xa7000,0xa8000,0xa9000,0xaa000,0x109000]:u.mem_map(base+page,4096);u.mem_write(base+page,data[page:page+4096])
u.mem_map(arg,0x10000);u.mem_map(fontbuf,0x1000000);u.mem_map(stack,0x100000);u.mem_map(trap,4096);u.mem_write(trap,b'\xcc'*4096)
returned=[False];unknown=[]
def reg(n):return u.reg_read(getattr(X,'UC_X86_REG_'+n.upper()))
def setreg(n,v):u.reg_write(getattr(X,'UC_X86_REG_'+n.upper()),v)
def ret(v=0):
 sp=reg('rsp');dest=struct.unpack('<Q',u.mem_read(sp,8))[0];setreg('rax',v&0xffffffffffffffff);setreg('rsp',sp+8);setreg('rip',dest)
def code(emu,pc,size,user):
 if pc==trap:returned[0]=True;emu.emu_stop();return
 if pc==base+0x1099c0:
  n=reg('r8');assert n==2;lhs=bytes(emu.mem_read(reg('rcx'),2));rhs=bytes(emu.mem_read(reg('rdx'),2));ret((lhs>rhs)-(lhs<rhs));return
 if pc==base+0x109620:
  n=reg('r8');assert n==12;emu.mem_write(reg('rcx'),bytes([reg('rdx')&255])*n);ret(reg('rcx'));return
 if not (base+0xa683c<=pc<base+0xa6bc8 or base+0xa788c<=pc<base+0xa7919 or base+0xa8484<=pc<base+0xa86a9 or base+0xa8944<=pc<base+0xa8a02 or base+0xa90a4<=pc<base+0xa918b or base+0xaa7fc<=pc<base+0xaa8d4):unknown.append(hex(pc));emu.emu_stop()
u.hook_add(U.UC_HOOK_CODE,code);previous=None;runs=[];mismatches=[]
for c in cases:
 returned[0]=False;unknown.clear();error=None
 if c['name']!=previous:u.mem_write(fontbuf,blobs[c['name']]);previous=c['name']
 header=struct.pack('<Q8I4H',fontbuf,0,c['byte_size'],c['cmap'],0,c['hhea'],c['hmtx'],c['glyf'],c['loca'],c['units'],c['locformat'],c['hmetrics'],0)
 u.mem_write(arg,header);u.mem_write(arg+0x1000,b'\xa5'*16);u.mem_write(arg+0x2000,struct.pack('<6Q',arg,0,c['scale'],0,0,0))
 sp=stack+0x80008;u.mem_write(sp,struct.pack('<Q',trap)+b'\0'*128);setreg('rsp',sp)
 for n in ['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:setreg(n,0)
 setreg('mxcsr',0x1f80);setreg('eflags',2);setreg('rcx',arg);setreg('rdx',c['glyph']);setreg('r8',arg+0x1000)
 start=[0xa8484,0xa683c,0xa69a8,0xa6b14,0xa8944,0xa90a4,0xaa7fc][c['mode']]
 if c['mode'] in [1,2,3]:setreg('rdx',c['offset']);setreg('r8',c['glyph']);setreg('r9',arg+0x1000);u.mem_write(sp+0x28,struct.pack('<Q',c['kind']))
 elif c['mode']==4:setreg('r9',arg+0x1004)
 elif c['mode']==6:setreg('rcx',arg+0x2000);setreg('rdx',arg+0x1000)
 try:u.emu_start(base+start,0,timeout=3000000,count=500000)
 except Exception as ex:error=repr(ex)
 status=reg('rax')&0xffffffff
 if status&0x80000000:status-=1<<32
 original={'status':status,'output':bytes(u.mem_read(arg+0x1000,16)).hex()}
 ok=not error and not unknown and returned[0] and original==cpp[c['id']]
 if not ok:mismatches.append({'case':c,'error':error,'unknown':list(unknown),'returned':returned[0],'original':original,'cpp':cpp[c['id']]})
 runs.append({'id':c['id'],'match':ok})
(a.output/'mismatches.json').write_text(json.dumps(mismatches,indent=2),encoding='utf-8');(a.output/'runs.json').write_text(json.dumps(runs,indent=2),encoding='utf-8')
src=pathlib.Path(__file__).resolve().parent
report={'cases':len(cases),'mismatches':len(mismatches),'real_font_cases':sum(c['name']=='original.ttf' for c in cases),'execution_vm':socket.gethostname(),'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'image_sha256':digest,'font_sha256':hashlib.sha256(font).hexdigest(),'source_identity':{f.name:hashlib.sha256(f.read_bytes()).hexdigest() for f in src.iterdir() if f.suffix in ['.cpp','.hpp','.py','.ps1','.txt']},'boundary_models':['two-byte big-endian comparator via memcmp','12-byte memset'],'actual_rasterization':False,'whole_program_acceptance':False}
(a.output/'verification.json').write_text(json.dumps(report,indent=2),encoding='utf-8');print(json.dumps(report));sys.exit(bool(mismatches))
