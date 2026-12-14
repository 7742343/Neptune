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
library=C.CDLL(str(a.probe));probe=library.cache_probe;probe.restype=C.c_uint64;probe.argtypes=[C.c_uint]+[C.c_uint64]*5+[C.POINTER(Memory)]
def reg(n):return u.reg_read(getattr(X,'UC_X86_REG_'+n.upper()))
def setreg(n,v):u.reg_write(getattr(X,'UC_X86_REG_'+n.upper()),v)
def ret(value):
 sp=reg('rsp');dest=struct.unpack('<Q',u.mem_read(sp,8))[0];setreg('rax',value);setreg('rsp',sp+8);setreg('rip',dest)
def code(emu,pc,size,user):
 global returned,asserted,last_pc
 last_pc=pc
 if cache_boundary(emu,pc):return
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
 top=start_top;events=[];original=True;u.mem_write(arena,initial);prepare_cache(args[4]);returned=False;asserted=False;unknown.clear();error=None
 sp=stack+0x80008;u.mem_write(sp,struct.pack('<Q',trap)+b'\0'*128);setreg('rsp',sp)
 for n in ['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:setreg(n,0)
 for i in range(16):setreg('xmm'+str(i),0)
 setreg('mxcsr',0x1f80);setreg('eflags',2)
 if mode==0:setreg('xmm0',args[0]);setreg('xmm1',args[1])
 else:
  for n,v in zip(['rcx','rdx','r8','r9'],args):setreg(n,v&0xffffffffffffffff)
  if mode==8:u.mem_write(sp+0x28,struct.pack('<Q',args[4]))
  if mode in [21,25]:setreg('xmm0',args[0]&0xffffffff)
  if mode==25:u.mem_write(sp+0x28,bytes([struct.unpack('<Q',u.mem_read(args[4]+48,8))[0]&255]))
  if mode==26:setreg('xmm1',args[1]&0xffffffff)
 try:u.emu_start(base+targets[mode],0,timeout=3000000,count=2000000)
 except Exception as ex:error=repr(ex)
 finish_cache(args[4])
 original_result=0x8000000000000007 if asserted else (reg('rax')&0xffffffffffffffff if mode in [21,22,26] else reg('xmm0')&0xffffffff if mode==25 else reg('rax')&0xffffffff)
 if mode not in [21,22,26] and native_result!=0x8000000000000007:native_result&=0xffffffff
 original_bytes=bytes(u.mem_read(arena,top));same_memory=native_bytes==original_bytes
 ok=not error and not unknown and returned and native_events==events and same_memory and (mode in void_modes or native_result==original_result)
 row=dict(id=ident,name=name,mode=mode,rva=hex(targets[mode]),match=ok,input_sha256=hashlib.sha256(initial).hexdigest(),compared_bytes=max(top,native_top),allocation_events=len(events),metadata=metadata)
 row['upload_records']=sum(e[0]=='upload' for e in native_events);row['rgba_bytes']=sum(len(e[6])//2 for e in native_events if e[0]=='upload')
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

# Additional original font/cache routines and the real original atlas allocator.
targets.update({21:0xa873c,22:0xa6bc8,23:0xa6cd8,24:0xa6c64,25:0xa2d1c,26:0xa8ff4})
allowed.extend([(base+0xa677c,base+0xab388),(base+0xa2d1c,base+0xa2e31),(base+0x7effc,base+0x7f1a1),(base+0x7f1dc,base+0x7f2b4)])
void_modes.update({23,24})
UPDATE=trap+0x100;COMCTX=trap+0x200;VTABLE=trap+0x400;TEXTURE=trap+0x800
u.mem_write(COMCTX,struct.pack('<Q',VTABLE));u.mem_write(VTABLE+0x180,struct.pack('<Q',UPDATE))
u.mem_write(base+0x2d8cc0,struct.pack('<Q',COMCTX));u.mem_write(base+0x2d8d10,struct.pack('<Q',TEXTURE))
UPLOAD=C.CFUNCTYPE(None,C.c_void_p,C.c_uint,C.c_uint,C.c_uint,C.c_uint,C.c_void_p,C.c_uint)
@UPLOAD
def native_upload(user,x,y,w,h,data,pitch):events.append(['upload',x,y,w,h,pitch,C.string_at(data,h*pitch).hex()])
def prepare_cache(inputs):
 groups,fontctx,staging,words=struct.unpack('<4Q',u.mem_read(inputs,32))
 u.mem_write(base+0x2e7f30,struct.pack('<Q',groups));u.mem_write(base+0x2d8c80,struct.pack('<Q',fontctx))
 u.mem_write(base+0x2e0d70,bytes(u.mem_read(staging,4096)));u.mem_write(base+0x2d8d60,bytes(u.mem_read(words,0x8008)))
def finish_cache(inputs):
 groups,fontctx,staging,words=struct.unpack('<4Q',u.mem_read(inputs,32))
 u.mem_write(staging,bytes(u.mem_read(base+0x2e0d70,4096)));u.mem_write(words,bytes(u.mem_read(base+0x2d8d60,0x8008)))
def cache_boundary(emu,pc):
 if pc==UPDATE:
  assert reg('rcx')==COMCTX and reg('rdx')==TEXTURE and reg('r8')==0
  x,y,z,right,bottom,back=struct.unpack('<6I',emu.mem_read(reg('r9'),24));assert z==0 and back==1
  data=struct.unpack('<Q',emu.mem_read(reg('rsp')+0x28,8))[0];pitch=struct.unpack('<I',emu.mem_read(reg('rsp')+0x30,4))[0];depth=struct.unpack('<I',emu.mem_read(reg('rsp')+0x38,4))[0];assert depth==0
  events.append(['upload',x,y,right-x,bottom-y,pitch,bytes(emu.mem_read(data,(bottom-y)*pitch)).hex()]);ret(0);return True
 if pc==base+0x1099c0:
  n=reg('r8');assert n==2;lhs=bytes(emu.mem_read(reg('rcx'),n));rhs=bytes(emu.mem_read(reg('rdx'),n));ret(((lhs>rhs)-(lhs<rhs))&0xffffffffffffffff);return True
 if pc==base+0xfee90:
  q=reg('rcx');n=0
  while bytes(emu.mem_read(q+n*2,2))!=b'\0\0':n+=1;assert n<1000
  ret(n);return True
 return False
def fb(x):return struct.unpack('<I',struct.pack('<f',x))[0]
def setup(size=16.0,lookup=False):
 reset();c,o,*_=context(header=real_header,pc=1,qc=1,ec=1,cc=1)
 groups=blob(bytes(512*96));staging=alloc(4096);words=blob(bytes(0x8008));inputs=blob(struct.pack('<7Q',groups,c,staging,words,C.cast(native_upload,C.c_void_p).value,0,int(lookup)))
 u=fb(size);g=groups+((u^(u>>16))&511)*96;pack(g,'<f',size)
 return c,groups,g,inputs
def call(name,mode,args,inputs,metadata=None):
 args=list(args)+[0]*(4-len(args))+[inputs]
 return check(name,mode,args,metadata)
for i,size in enumerate([0.0,-0.0,10.0,12.5,16.0,20.0,32.25,48.0]):
 c,groups,g,inputs=setup(size);call('group-initialize',24,[g],inputs,{'size':size})
for size in [0.0,-0.0,12.0,16.0,24.5]:
 c,groups,g,inputs=setup(size);call('group-missing-only',21,[fb(size),1],inputs)
 call('group-create',21,[fb(size),0],inputs);call('group-hit-only',21,[fb(size),1],inputs)
for size in [9.0,16.0,24.5,40.0]:
 for codepoint in [0,0x20,0x41,0x57,0x67,0x3a9,0x4e2d,0x6587,0x9f99,0x1041,0xd800,0xffff]:
  c,groups,g,inputs=setup(size);call('create-glyph-group',21,[fb(size),0],inputs)
  call('glyph-missing-only',22,[g,codepoint,0,1],inputs)
  call('glyph-normal-create',22,[g,codepoint,0,0],inputs,{'size':size,'codepoint':codepoint})
  call('glyph-normal-hit',22,[g,codepoint,0,0],inputs)
  call('glyph-outline-missing-only',22,[g,codepoint,1,1],inputs)
  call('glyph-outline-create',22,[g,codepoint,1,0],inputs)
  call('glyph-outline-hit-only',22,[g,codepoint,1,1],inputs)
for i in range(32):
 size=[12.0,16.0,24.0,32.0][i%4];c,groups,g,inputs=setup(size)
 string=''.join(chr(rng.choice([0x41,0x57,0x20,0x1041,0x4e2d,0x6587,0x9f99])) for _ in range(i%12))
 text=blob(string.encode('utf-16le')+b'\0\0');height=alloc(4)
 call('measure-cold',25,[fb(size),text,0,height],inputs,{'text':string,'size':size})
 call('measure-warm',25,[fb(size),text,len(string),height],inputs)
 pack(inputs+48,'<Q',1);call('measure-warm-lookup',25,[fb(size),text,0,height],inputs)
for count in [0,1,17,1<<31,(1<<63)-1,1<<63,(1<<64)-1]:
 c,groups,g,inputs=setup(16.25,True);text=blob(b'A\0\0\0');height=alloc(4);call('measure-missing-fallback',25,[fb(16.25),text,count,height],inputs,{'count':count})
for string in ['','A','AB\nCD','\nA','A\n','\n','A\n\nB','中文\n龙', 'A\nB\nC']:
 c,groups,g,inputs=setup(18.0);text=blob(string.encode('utf-16le')+b'\0\0');width=alloc(4);call('measure-multiline',26,[text,fb(18.0),width],inputs,{'text':string})
c,groups,g,inputs=setup(16.0)
for i in range(512):pack(groups+i*96,'<fB',99.0,1)
call('group-full-fail-fast',21,[fb(16.0),0],inputs)
c,groups,g,inputs=setup(16.0);call('glyph-full-group',21,[fb(16.0),0],inputs);glyphs=struct.unpack('<Q',C.string_at(g+8,8))[0]
for i in range(4096):pack(glyphs+i*64,'<HB',0,1)
call('glyph-full-fail-fast',22,[g,0xffff,0,0],inputs)
case_log.close();src=pathlib.Path(__file__).resolve().parent
report=dict(cases=len(runs),mismatches=len(failures),compared_arena_bytes=tested_bytes,executed_entry_modes=sorted(set(r['mode'] for r in runs)),upload_records=sum(r['upload_records'] for r in runs),rgba_bytes=sum(r['rgba_bytes'] for r in runs),execution_vm=socket.gethostname(),utc=datetime.datetime.now(datetime.timezone.utc).isoformat(),image_sha256=image_sha,font_sha256=font_sha,source_identity={str(f.relative_to(src.parent)).replace('\\','/'):hashlib.sha256(f.read_bytes()).hexdigest() for folder in [src,src.parent/'font_raster',src.parent/'font_metrics',src.parent/'font_tables',src.parent/'resource_core'] for f in folder.iterdir() if f.is_file() and f.suffix in ['.cpp','.hpp','.py','.ps1','.txt']},probe_sha256=hashlib.sha256(a.probe.read_bytes()).hexdigest(),original_font_helpers_replaced=False,original_atlas_allocator_replaced=False,boundary_models=['allocation/free with exact event and buffer comparison','memcpy/memset/memcmp/wcslen','assertion terminates call','D3D11 UpdateSubresource capture: full box, pitch and RGBA comparison'],actual_d3d_upload=False,whole_program_acceptance=False)
(a.output/'verification.json').write_text(json.dumps(report,indent=2),encoding='utf-8');(a.output/'mismatches.json').write_text(json.dumps(failures,indent=2),encoding='utf-8');(a.output/'runs.json').write_text(json.dumps(runs,indent=2),encoding='utf-8');print(json.dumps(report),flush=True);sys.exit(bool(failures))
