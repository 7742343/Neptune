"""EB2-only differential test: real C++ rasterizer vs complete original functions.

The test DLL is only a C ABI bridge. Original algorithms are not replaced;
only heap allocation/free, memcpy/memset and nonreturning assertions are modeled.
Both executions use identical pointer values in independent native/emulated arenas.
"""
import argparse,ctypes as C,datetime,hashlib,json,math,pathlib,random,socket,struct,sys
if socket.gethostname().upper()!='PC-20260922EB2':raise SystemExit('Verified EB2 only')
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for n in ['image','probe','font','output']:p.add_argument('--'+n,type=pathlib.Path,required=True)
p.add_argument('--group',choices=['core','outline','bitmap','all'],default='all')
a=p.parse_args();a.output.mkdir(exist_ok=False);(a.output/'failures').mkdir()
raw=a.image.read_bytes();image_sha=hashlib.sha256(raw).hexdigest()
assert image_sha=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
font=a.font.read_bytes();font_sha=hashlib.sha256(font).hexdigest()
assert font_sha=='84b867b8d36c99ce06c423eb50a3f05fd8d519c2e7fbe5fe99c035738f80be57'
base,stack,trap=0x140000000,0x7f000000000,0x7d000000000
capacity=0x800000;arena_storage=C.create_string_buffer(capacity+0x1000);arena=(C.addressof(arena_storage)+0xfff)&~0xfff
font_size=(len(font)+0xfff)&~0xfff;font_storage=C.create_string_buffer(font_size+0x1000);font_address=(C.addressof(font_storage)+0xfff)&~0xfff;C.memmove(font_address,font,len(font))
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64);u.mem_map(base,(len(raw)+0xfff)&~0xfff);u.mem_write(base,raw)
u.mem_map(arena,capacity);u.mem_map(font_address,font_size);u.mem_write(font_address,font)
u.mem_map(stack,0x100000);u.mem_map(trap,4096);u.mem_write(trap,b'\xcc'*4096)
targets={0:0xad4ac,1:0xab334,2:0xa677c,3:0xaa418,4:0xa7c78,5:0xa8f80,6:0xa8f20,7:0xaaa24,8:0xaacdc,9:0xa791c,10:0xaaabc,11:0xa7420,12:0xa7c28,13:0xab09c,14:0xab2c8,15:0xaa488,16:0xaa8d4,17:0xa8018,18:0xa88dc,19:0xa8808,20:0xa8874}
nt=struct.unpack_from('<I',raw,0x3c)[0];pd,sz=struct.unpack_from('<II',raw,nt+24+112+24)
unwind={x:y for x,y,_ in struct.iter_unpack('<III',raw[pd:pd+sz])}
leaf={0xa7c28:0xa7c78,0xa8f80:0xa8ff2,0xaa418:0xaa488,0xab334:0xab388,0xad4ac:0xad58c}
allowed=[(base+x,base+leaf.get(x,unwind.get(x,0))) for x in list(targets.values())+[0xa90a4,0xa8318]]
top=0;events=[];original=False;returned=False;asserted=False;unknown=[];last_pc=0
def reset():
 global top,events,original
 top=0;events=[];original=False
def put(address,data):C.memmove(address,data,len(data))
def pack(address,fmt,*args):put(address,struct.pack(fmt,*args))
def alloc(size,log=False):
 global top
 before=top;offset=(top+15)&~15;top=offset+size+32
 assert top<capacity,(size,top)
 if original:u.mem_write(arena+before,b'\xa5'*(top-before))
 else:C.memset(arena+before,0xa5,top-before)
 if log:events.append(['allocate',size,offset])
 return arena+offset
def blob(data):
 q=alloc(len(data));put(q,data);return q
def bits(x):return struct.unpack('<Q',struct.pack('<d',x))[0]
def db(u):return struct.unpack('<d',struct.pack('<Q',u))[0]
ALLOC=C.CFUNCTYPE(C.c_void_p,C.c_void_p,C.c_size_t);FREE=C.CFUNCTYPE(None,C.c_void_p,C.c_void_p);FAIL=C.CFUNCTYPE(None,C.c_void_p,C.c_char_p)
@ALLOC
def native_alloc(user,size):return alloc(size,True)
@FREE
def native_free(user,address):events.append(['free',(address or 0)-arena if address else None])
@FAIL
def native_fail(user,text):raise AssertionError('Test bridge must intercept fail-fast')
class Memory(C.Structure):_fields_=[('user',C.c_void_p),('allocate',ALLOC),('release',FREE),('fail_fast',FAIL)]
memory=Memory(None,native_alloc,native_free,native_fail)
library=C.CDLL(str(a.probe));probe=library.raster_probe;probe.restype=C.c_uint64;probe.argtypes=[C.c_uint]+[C.c_uint64]*5+[C.POINTER(Memory)]
def reg(n):return u.reg_read(getattr(X,'UC_X86_REG_'+n.upper()))
def setreg(n,v):u.reg_write(getattr(X,'UC_X86_REG_'+n.upper()),v)
def ret(value):
 sp=reg('rsp');dest=struct.unpack('<Q',u.mem_read(sp,8))[0];setreg('rax',value);setreg('rsp',sp+8);setreg('rip',dest)
def code(emu,pc,size,user):
 global returned,asserted,last_pc
 last_pc=pc
 if pc==trap:returned=True;emu.emu_stop();return
 if pc==base+0xb46f0:ret(alloc(reg('rcx'),True));return
 if pc==base+0xb4dd4:events.append(['free',reg('rcx')-arena if reg('rcx') else None]);ret(0);return
 if pc==base+0x108f80:
  n=reg('r8');assert n<capacity;emu.mem_write(reg('rcx'),bytes(emu.mem_read(reg('rdx'),n)));ret(reg('rcx'));return
 if pc==base+0x109620:
  n=reg('r8');assert n<capacity;emu.mem_write(reg('rcx'),bytes([reg('rdx')&255])*n);ret(reg('rcx'));return
 if pc==base+0xb21ec:asserted=True;returned=True;emu.emu_stop();return
 if not any(lo<=pc<hi for lo,hi in allowed):unknown.append(hex(pc));emu.emu_stop()
u.hook_add(U.UC_HOOK_CODE,code)
rng=random.Random(2026111315);runs=[];failures=[];tested_bytes=0;real_glyphs=set();bitmap_count=0;bitmap_bytes=0
void_modes={1,2,3,4,17,18,19,20}
case_log=(a.output/'cases.jsonl').open('w',encoding='utf-8')
def check(name,mode,args,metadata=None,pixel=None):
 global top,events,original,returned,asserted,tested_bytes,bitmap_count,bitmap_bytes
 count=len(runs);ident=f'raster{count:05}';start_top=top;initial=C.string_at(arena,top);events=[]
 native_result=probe(mode,*(list(args)+[0]*(5-len(args))),C.byref(memory));native_top=top;native_bytes=C.string_at(arena,top);native_events=list(events)
 top=start_top;events=[];original=True;u.mem_write(arena,initial);returned=False;asserted=False;unknown.clear();error=None
 sp=stack+0x80008;u.mem_write(sp,struct.pack('<Q',trap)+b'\0'*128);setreg('rsp',sp)
 for n in ['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:setreg(n,0)
 for i in range(16):setreg('xmm'+str(i),0)
 setreg('mxcsr',0x1f80);setreg('eflags',2)
 if mode==0:setreg('xmm0',args[0]);setreg('xmm1',args[1])
 else:
  for n,v in zip(['rcx','rdx','r8','r9'],args):setreg(n,v&0xffffffffffffffff)
  if mode==8:u.mem_write(sp+0x28,struct.pack('<Q',args[4]))
 try:u.emu_start(base+targets[mode],0,timeout=3000000,count=2000000)
 except Exception as ex:error=repr(ex)
 original_result=0x8000000000000007 if asserted else (reg('xmm0')&0xffffffffffffffff if mode==0 else reg('rax')&0xffffffff)
 if mode!=0 and native_result!=0x8000000000000007:native_result&=0xffffffff
 original_bytes=bytes(u.mem_read(arena,top));same_memory=native_bytes==original_bytes
 ok=not error and not unknown and returned and native_events==events and same_memory and (mode in void_modes or native_result==original_result)
 row=dict(id=ident,name=name,mode=mode,rva=hex(targets[mode]),match=ok,input_sha256=hashlib.sha256(initial).hexdigest(),compared_bytes=max(top,native_top),allocation_events=len(events),metadata=metadata)
 tested_bytes+=row['compared_bytes'];runs.append(row)
 case_log.write(json.dumps(row)+'\n');case_log.flush()
 if not ok:
  differences=[i for i,(x,y) in enumerate(zip(native_bytes,original_bytes)) if x!=y][:24]
  bad=dict(row,returned=returned,error=error,unknown=list(unknown),last_pc=hex(last_pc),native_result=hex(native_result),original_result=hex(original_result),native_size=native_top,original_size=top,differences=differences,native_events=native_events,original_events=list(events),args=[hex(x) for x in args],arena=hex(arena))
  failures.append(bad)
  if len(failures)<=20:
   for suffix,content in [('input',initial),('cpp',native_bytes),('original',original_bytes)]:
    (a.output/'failures'/(ident+'-'+suffix+'.bin')).write_bytes(content)
  (a.output/'failures'/(ident+'.json')).write_text(json.dumps(bad,indent=2),encoding='utf-8')
 if pixel:
  address,w,h=pixel;pixels=native_bytes[address-arena:address-arena+w*h];bitmap_count+=1;bitmap_bytes+=w*h
  row['bitmap_sha256']=hashlib.sha256(pixels).hexdigest()
  if ok and bitmap_count<=24:(a.output/(ident+'.pgm')).write_bytes(f'P5\n{w} {h}\n255\n'.encode()+pixels)
 if count%50==0:print(json.dumps({'done':count+1,'mismatches':len(failures),'latest':name}),flush=True)
 original=False
 return ok
def context(fontptr=0,byte_size=4096,pc=0,qc=0,ec=0,cc=0,header=None):
 c=alloc(104);o=alloc(48);points=alloc(pc*16) if pc else 0;curves=alloc(qc*6) if qc else 0;edges=alloc(ec*4) if ec else 0;coverage=alloc(cc*16) if cc else 0;scratch=alloc(0x20000)
 put(c,header if header is not None else struct.pack('<Q8I4H',fontptr,0,byte_size,0,0,0,0,0,0,1000,0,1,0))
 pack(c+48,'<4Q4HIIQ',points,curves,edges,coverage,pc,qc,ec,0,cc,0,scratch)
 pack(o,'<4Q6HI',c,points,curves,edges,0,pc,0,qc,0,ec,0)
 return c,o,points,curves,edges,coverage,scratch
def point_bytes(points):return b''.join(struct.pack('<dd',x,y) for x,y in points)
tables={}
for i in range(struct.unpack_from('>H',font,4)[0]):
 tag,_,off,length=struct.unpack_from('>4sIII',font,12+i*16);tables[tag.decode()]=(off,length)
units=struct.unpack_from('>H',font,tables['head'][0]+18)[0];locformat=struct.unpack_from('>H',font,tables['head'][0]+50)[0];hmetrics=struct.unpack_from('>H',font,tables['hhea'][0]+34)[0];ng=struct.unpack_from('>H',font,tables['maxp'][0]+4)[0]
real_header=struct.pack('<Q8I4H',font_address,0,len(font),*(tables[k][0] for k in ['cmap','head','hhea','hmtx','glyf','loca']),units,locformat,hmetrics,0)
def glyph_location(g):
 fmt,step=('>I',4) if locformat else ('>H',2)
 x=struct.unpack_from(fmt,font,tables['loca'][0]+g*step)[0];y=struct.unpack_from(fmt,font,tables['loca'][0]+(g+1)*step)[0]
 return 0 if x==y else tables['glyf'][0]+x*(1 if locformat else 2)
if a.group in ['core','all']:
 special=[0,0x8000000000000000,1,0x8000000000000001,0x10000000000000,0x8010000000000000,0xfffffffffffff,0x800fffffffffffff,bits(1),bits(-1),bits(96),bits(-96),0x7fefffffffffffff,0xffefffffffffffff,0x7ff0000000000000,0xfff0000000000000,0x7ff8000000001234,0x7ff0000000000001]
 for x in special:
  for y in special:reset();check('adjacent-boundary',0,[x,y])
 for i in range(256):reset();check('adjacent-bits',0,[rng.getrandbits(64),rng.getrandbits(64)])
 for i in range(100):
  reset();n=i%21;points=blob(point_bytes([(rng.uniform(-1e4,1e4),rng.uniform(-1e4,1e4)) for _ in range(n)]));matrix=blob(struct.pack('<6d',*(rng.uniform(-4,4) for _ in range(6))));check('affine',1,[n,points,matrix])
 for i in range(120):
  reset();w,h=[0,1,96,-2][i%4],[0,1,64,-3][i//4%4];vals=[-1.0,-0.0,0.0,1.0,96.0,float('inf'),-float('inf'),db(0x7ff8000000001234)]
  points=blob(point_bytes([(rng.choice(vals),rng.choice(vals)) for _ in range(16)]));check('clamp',2,[16,points,w&0xffffffff,h&0xffffffff])
 for i in range(100):
  reset();w,h=(0,8) if i==0 else (8,7);vals=[0.0,-0.0,1/255,2/255,-0.01,0.1,-0.1,2.0,-2.0,float('nan'),float('inf')]
  coverage=blob(point_bytes([(rng.choice(vals),rng.choice(vals)) if i%4==0 else (rng.uniform(-0.4,0.4),rng.uniform(-0.05,0.05)) for _ in range(w*h)]));surface=blob(struct.pack('<Qii',coverage,w,h));out=alloc(w*h+16);check('alpha',3,[surface,out])
 for i in range(240):
  reset();w,h=24,20;coverage=blob(point_bytes([(rng.uniform(-0.2,0.2),rng.uniform(-0.2,0.2)) for _ in range(w*h)]));surface=blob(struct.pack('<Qii',coverage,w,h))
  p0=(rng.uniform(0,w-1e-6),rng.uniform(0,h-1e-6));p1=(rng.uniform(0,w-1e-6),rng.uniform(0,h-1e-6))
  if i%6==0:p1=(p0[0],p1[1])
  if i%6==1:p1=(p1[0],p0[1])
  if i%6==2:p0=(float(i%12),float(i%10));p1=(float(23-i%12),float(19-i%10))
  if i%6==3:p1=p0
  q=blob(point_bytes([p0,p1]));check('edge',4,[surface,q,q+16])
 for i in range(120):
  reset();c,o,points,*_=context(pc=3);put(points,point_bytes([(rng.uniform(-20,20),rng.uniform(-20,20)) for _ in range(3)]));curve=blob(struct.pack('<3H',0,1,2));check('flatness',5,[o,curve])
 for i in range(12):
  reset();c,o,*_=context(pc=i,qc=2*i,ec=3*i);C.memset(o,0xa5,48);check('outline-view',6,[c,o])
 for i in range(140):
  reset();n=i%64;data=bytes(rng.randrange(256) for _ in range(128));q=blob(data);c=blob(struct.pack('<Q8I4H',q,0,[0,1,4,16,128][i%5],0,0,0,0,0,0,1000,0,1,0));off=blob(struct.pack('<I',i%3));out=alloc(n+8);check('glyph-flags',7,[c,off,n,out])
 for i in range(160):
  reset();n=i%64;data=blob(bytes(rng.randrange(256) for _ in range(512)));flags=blob(bytes(rng.randrange(64) for _ in range(n)));c=blob(struct.pack('<Q8I4H',data,0,[0,1,16,64,512][i%5],0,0,0,0,0,0,1000,0,1,0));out=alloc(n*16+16);check('glyph-coordinates',8,[c,i%3,n,flags,out])
if a.group in ['outline','all']:
 for n in range(2,10):
  for mask in range(min(1<<n,64)):
   reset();c,o,points,*_=context(pc=n,qc=0,ec=0);put(points,point_bytes([(float(i)*1.25,float(i*i)*0.75) for i in range(n)]));pack(o+32,'<H',n);flags=blob(bytes((mask>>i)&1 for i in range(n)));check('contour-topology',9,[flags,0,n,o],{'n':n,'mask':mask})
 for i in range(80):
  reset();c,o,points,*_=context(pc=3);put(points,point_bytes([(rng.uniform(0,48),rng.uniform(0,32)) for _ in range(3)]));pack(o+32,'<H',3);curve=blob(struct.pack('<3H',0,1,2));check('flatten-one',13,[curve,o])
 for mode in [18,19,20]:
  for n in [0,1,7,255,512]:
   reset();c,o,points,curves,edges,*_=context(pc=max(n,1),qc=max(n,1),ec=max(n,1));pack(o+32,'<6H',n,max(n,1),n,max(n,1),n,max(n,1));check('array-growth',mode,[o])
 for glyph in [0,1,2,3,ng-1]+[rng.randrange(ng) for _ in range(187)]:
  reset();c,o,*_=context(header=real_header,pc=1,qc=1,ec=1);off=glyph_location(glyph)
  if not off:continue
  real_glyphs.add(glyph);check('real-glyph-outline',12,[c,off,0,o],{'glyph':glyph,'contours':struct.unpack_from('>h',font,off)[0]})
 # Complete header failures and dispatcher no-contour branch, without reading outside backing memory.
 for byte_size in range(0,30):
  for contours in [0,1,-1]:
   reset();data=blob(struct.pack('>5h',contours,-10,-10,10,10)+bytes(64));c,o,*_=context(data,byte_size);check('outline-short-input',12,[c,0,0,o],{'byte_size':byte_size,'contours':contours})
 reset();c,o,*_=context();check('simple-zero-fail-fast',10,[c,0,0,o])
 reset();c,o,*_=context();flags=blob(b'\1\1');check('contour-index-fail-fast',9,[flags,65535,2,o])
if a.group in ['bitmap','all']:
 glyphs=[0,1,2,3,36,37,38,68,69,70,ng-1]+[rng.randrange(ng) for _ in range(117)]
 for i,glyph in enumerate(glyphs):
  off=glyph_location(glyph)
  if not off:continue
  contours,left,top_y,right,bottom=struct.unpack_from('>5h',font,off)
  if left>=right or top_y>=bottom:continue
  for variant in range(3):
   reset();c,o,*_=context(header=real_header,pc=1,qc=1,ec=1,cc=1)
   size=[12.0,20.5,48.0][variant];sx=size/units;sy=(size+variant*2)/units;tx=[0.0,0.25,-0.125][variant];ty=[0.0,-0.25,0.375][variant]
   w=math.ceil(right*sx+tx)-math.floor(left*sx+tx)+1;h=math.ceil(bottom*sy+ty)-math.floor(top_y*sy+ty)+1
   assert 0<w<=200 and 0<h<=200
   transform=blob(struct.pack('<Q4dII',c,size,size+variant*2,tx,ty,variant%2,0));out=alloc(w*h+32);bitmap=blob(struct.pack('<Qii',out,w,h));real_glyphs.add(glyph)
   check('real-glyph-bitmap',16,[transform,glyph,bitmap,0,c],{'glyph':glyph,'contours':contours,'size':size,'width':w,'height':h,'flags':variant%2},pixel=(out,w,h))
case_log.close()
src=pathlib.Path(__file__).resolve().parent
report=dict(cases=len(runs),mismatches=len(failures),group=a.group,original_functions=list(map(hex,targets.values())),compared_arena_bytes=tested_bytes,real_glyphs=len(real_glyphs),bitmaps=bitmap_count,bitmap_bytes=bitmap_bytes,execution_vm=socket.gethostname(),utc=datetime.datetime.now(datetime.timezone.utc).isoformat(),image_sha256=image_sha,font_sha256=font_sha,source_identity={str(f.relative_to(src.parent)).replace('\\','/'):hashlib.sha256(f.read_bytes()).hexdigest() for folder in [src,src.parent/'font_tables',src.parent/'font_metrics'] for f in folder.iterdir() if f.suffix in ['.cpp','.hpp','.py','.ps1','.txt']},probe_sha256=hashlib.sha256(a.probe.read_bytes()).hexdigest(),boundary_models=['allocation/free with exact event and buffer comparison','memcpy/memset','assertion terminates the call'],original_raster_helpers_replaced=False,actual_d3d_upload=False,whole_program_acceptance=False)
(a.output/'verification.json').write_text(json.dumps(report,indent=2),encoding='utf-8');(a.output/'mismatches.json').write_text(json.dumps(failures,indent=2),encoding='utf-8');(a.output/'runs.json').write_text(json.dumps(runs,indent=2),encoding='utf-8');print(json.dumps(report),flush=True);sys.exit(bool(failures))
