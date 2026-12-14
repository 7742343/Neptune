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
p.add_argument('--group',choices=['colors','geometry','text','shapes','circles','badges','floor','reader','all'],default='all')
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
library=C.CDLL(str(a.probe));probe=library.reader_probe;probe.restype=C.c_uint64;probe.argtypes=[C.c_uint]+[C.c_uint64]*5+[C.POINTER(Memory)]
def reg(n):return u.reg_read(getattr(X,'UC_X86_REG_'+n.upper()))
def setreg(n,v):u.reg_write(getattr(X,'UC_X86_REG_'+n.upper()),v)
def ret(value):
 sp=reg('rsp');dest=struct.unpack('<Q',u.mem_read(sp,8))[0];setreg('rax',value);setreg('rsp',sp+8);setreg('rip',dest)
def code(emu,pc,size,user):
 global returned,asserted,last_pc
 last_pc=pc
 if geometry_boundary(emu,pc):return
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
active_mode=0
def check(name,mode,args,metadata=None,pixel=None):
 global active_mode
 active_mode=mode
 global top,events,original,returned,asserted,tested_bytes,bitmap_count,bitmap_bytes
 count=len(runs);ident=f'shape{count:05}';start_top=top;initial=C.string_at(arena,top);events=[]
 native_result=probe(mode,*(list(args)+[0]*(5-len(args))),C.byref(memory));native_top=top;native_bytes=C.string_at(arena,top);native_events=list(events)
 top=start_top;events=[];original=True;u.mem_write(arena,initial);prepare_cache(args[4]);prepare_geometry(args[4]);returned=False;asserted=False;unknown.clear();error=None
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
 set_geometry_args(mode,args,sp)
 try:u.emu_start(base+targets[mode],0,count=5000000)
 except Exception as ex:error=repr(ex)
 finish_cache(args[4]);finish_geometry(args[4])
 original_result=0x8000000000000007 if asserted else (reg('rax')&0xffffffffffffffff if mode in [21,22,26] else reg('xmm0')&0xffffffff if mode in [25,40,60] else reg('rax')&0xffffffff)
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
allowed.extend([(base+0xa677c,base+0xab388)]+[(base+x,base+unwind[x]) for x in [0xa2d1c,0x7effc,0x7f1dc]])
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

# The retained calibration proves Unicorn returns a different RSQRTSS estimate
# from this EB2 CPU. Execute only that exact instruction on the guest CPU;
# no algorithm/helper function is replaced, and no tolerance is introduced.
kernel=C.WinDLL('kernel32',use_last_error=True)
kernel.VirtualAlloc.argtypes=[C.c_void_p,C.c_size_t,C.c_uint,C.c_uint];kernel.VirtualAlloc.restype=C.c_void_p
kernel.VirtualFree.argtypes=[C.c_void_p,C.c_size_t,C.c_uint]
assert raw[0xa0aae:0xa0ab2]==bytes.fromhex('f30f52c3')
isa_code=bytes.fromhex('660f6ed9 f30f52c3 660f7ec0 c3')
isa_page=kernel.VirtualAlloc(None,4096,0x3000,0x40);assert isa_page
C.memmove(isa_page,isa_code,len(isa_code));cpu_rsqrt=C.CFUNCTYPE(C.c_uint32,C.c_uint32)(isa_page)
isa_rsqrt_calls=0
def geometry_boundary(emu,pc):
 global isa_rsqrt_calls
 if pc==base+0xa0aae:
  value=cpu_rsqrt(reg('xmm3')&0xffffffff);setreg('xmm0',(reg('xmm0')&~0xffffffff)|value);setreg('rip',pc+4);isa_rsqrt_calls+=1;return True
 return False
targets.update({27:0xa3954,28:0xa37d8,29:0xa3698,30:0xa0954,31:0xa32e0,32:0xa2e8c,33:0xa2e34,34:0xa330c,35:0xa32b8,36:0xa1d20,37:0xb2eb4,38:0xb300c,39:0xa2450,40:0xf9010})
for x in list(targets.values())[27:]:allowed.append((base+x,base+unwind.get(x,{0xa32e0:0xa330c,0xb300c:0xb30e3}.get(x,0))))
# Original CRT acosf implementation: not substituted with recovered geometry.
allowed.extend([(base+0xf5400,base+0xf5405),(base+0xf9010,base+0xf91a4)])
void_modes.update(set(range(27,37))|{39})
fields=[(0,0x2d8d38,8),(8,0x2e1d70,8),(16,0x2e1d80,8),(24,0x2d8d40,8),(32,0x2e1d78,8),(40,0x2e1d88,8),(48,0x2e1d90,8),(56,0x2e1d98,8),(64,0x2d8d58,4),(68,0x2d8cb4,4)]
scratch_fields=[(0,0x2e7f40,8),(8,0x2d8d5c,4),(16,0x2e7f60,8),(24,0x28f020,8)]
def prepare_geometry(inputs):
 b,s=struct.unpack('<2Q',u.mem_read(inputs+56,16))
 for off,rva,n in fields:u.mem_write(base+rva,bytes(u.mem_read(b+off,n)))
 for off,rva,n in scratch_fields:u.mem_write(base+rva,bytes(u.mem_read(s+off,n)))
 path=struct.unpack('<Q',u.mem_read(b+72,8))[0];u.mem_write(base+0x2e5230,bytes(u.mem_read(path,1440*8)))
def finish_geometry(inputs):
 b,s=struct.unpack('<2Q',u.mem_read(inputs+56,16))
 for off,rva,n in fields:u.mem_write(b+off,bytes(u.mem_read(base+rva,n)))
 for off,rva,n in scratch_fields:u.mem_write(s+off,bytes(u.mem_read(base+rva,n)))
 path=struct.unpack('<Q',u.mem_read(b+72,8))[0];u.mem_write(path,bytes(u.mem_read(base+0x2e5230,1440*8)))
def set_geometry_args(mode,args,sp):
 if mode<27:return
 a0,b,c,d,inputs=args
 if mode==28:u.mem_write(sp+0x28, b''.join(struct.pack('<Q',x) for x in struct.unpack('<4I',u.mem_read(inputs+72,16))))
 if mode in [32,33]:setreg('xmm1',b&0xffffffff)
 if mode==32:u.mem_write(sp+0x28,bytes(u.mem_read(inputs+72,4)))
 if mode==34:setreg('xmm2',c&0xffffffff)
 if mode==36:setreg('xmm3',d&0xffffffff);u.mem_write(sp+0x28,bytes(u.mem_read(inputs+92,2)))
 if mode==37:
  for n,v in enumerate([a0,b,c]):setreg('xmm'+str(n),v&0xffffffff)
 if mode==38:setreg('xmm2',c&0xffffffff)
 if mode==40:setreg('xmm0',a0&0xffffffff)
 if mode==39:
  colors=struct.unpack('<3I',u.mem_read(inputs+72,12))
  for n,v in zip(['rdx','r8','r9'],colors):setreg(n,v)
  flags=struct.unpack('<H',u.mem_read(inputs+92,2))[0]
  u.mem_write(sp+0x28,struct.pack('<4Q',d,b,c&0xffffffffffffffff,flags))
def setup_geo(size=16.0,vertices=0,indices=0,used=0,normal_cap=0,path_count=0):
 c,groups,g,old=setup(size)
 vb=alloc(vertices*20) if vertices else 0;ib=alloc(indices*4) if indices else 0
 normals=alloc(normal_cap*8) if normal_cap else 0;path=alloc(1440*8)
 bufs=blob(struct.pack('<6Q2fQiIQ',vb,vb+used*20,vb+vertices*20,ib,ib+(used//4)*6*4,ib+indices*4,0.000244140625,0.000732421875,normals,normal_cap,path_count,path))
 scratch=blob(struct.pack('<QiIqq',0,0,0,12345678,10000))
 inputs=blob(C.string_at(old,56)+struct.pack('<2Q4IfHH',bufs,scratch,0xff123456,0xee234567,0x88345678,0xdd456789,0.0,0,0))
 return c,groups,g,inputs,bufs,scratch
def point(x,y):return blob(struct.pack('<2f',x,y))
def params(inputs,colors=None,flags=None):
 if colors is not None:pack(inputs+72,'<4I',*colors)
 if flags is not None:pack(inputs+92,'<H',flags)

# Shape-specific state and exact original ISA instructions. No original shape
# algorithm is replaced. Inputs for existing text tests remain unchanged.
targets.update({41:0xa3564,42:0xa4454,43:0xa0c60,44:0xa1c5c,45:0xa2c40,46:0xa0e18,47:0xa11c4,48:0xa3530,49:0xa0d88,50:0xa1c04,51:0xa2bf0,52:0xa1cac,53:0x7eda8})
for x in [targets[k] for k in range(41,54)]:allowed.append((base+x,base+unwind[x]))
void_modes.update(range(41,54))
base_geometry_boundary=geometry_boundary
for off,opcode in [(0xa0fc0,'f30f52c2'),(0xa13dc,'f30f52c3')]:assert raw[off:off+4]==bytes.fromhex(opcode)
def geometry_boundary(emu,pc):
 global isa_rsqrt_calls
 if pc in [base+0xa0fc0,base+0xa13dc]:
  value=cpu_rsqrt(reg('xmm2' if pc==base+0xa0fc0 else 'xmm3')&0xffffffff)
  setreg('xmm0',(reg('xmm0')&~0xffffffff)|value);setreg('rip',pc+4);isa_rsqrt_calls+=1;return True
 return base_geometry_boundary(emu,pc)
base_prepare_geometry=prepare_geometry;base_finish_geometry=finish_geometry;base_set_geometry_args=set_geometry_args
def prepare_geometry(inputs):
 base_prepare_geometry(inputs)
 if active_mode>=41:
  ptr=struct.unpack('<Q',u.mem_read(inputs+96,8))[0];u.mem_write(base+0x2e5040,bytes(u.mem_read(ptr,496)))
def finish_geometry(inputs):
 base_finish_geometry(inputs)
 if active_mode>=41:
  ptr=struct.unpack('<Q',u.mem_read(inputs+96,8))[0];u.mem_write(ptr,bytes(u.mem_read(base+0x2e5040,496)))
def set_geometry_args(mode,args,sp):
 base_set_geometry_args(mode,args,sp)
 if mode<41:return
 x,y,z,w,inputs=args
 color=struct.unpack('<I',u.mem_read(inputs+72,4))[0];thickness=struct.unpack('<I',u.mem_read(inputs+88,4))[0];flags=struct.unpack('<H',u.mem_read(inputs+92,2))[0]
 def regs(values):
  for name,value in zip(['rcx','rdx','r8','r9'],values):setreg(name,value&0xffffffffffffffff)
 def stack_args(values):u.mem_write(sp+0x28,b''.join(struct.pack('<Q',v&0xffffffffffffffff) for v in values))
 if mode==41:regs([x,x+8,x+16,x+24]);stack_args([y,y+8,y+16,y+24,z])
 if mode==42:stack_args([w+8,int(bool(color))])
 if mode==43:stack_args([color,thickness,flags])
 if mode==44:regs([x,x+8,x+16,x+24]);stack_args([y])
 if mode==45:regs([x,x+8,x+16,y])
 if mode in [46,47]:stack_args([thickness])
 if mode==48:setreg('xmm2',z&0xffffffff)
 if mode==49:setreg('xmm3',w&0xffffffff)
 if mode==50:regs([x,x+8,x+16,x+24]);stack_args([y,z])
 if mode==51:regs([x,x+8,x+16,y]);stack_args([z])
 if mode==52:setreg('xmm3',w&0xffffffff);stack_args([flags,thickness])
def setup_shape(**kw):
 c,groups,g,old,b,s=setup_geo(**kw)
 tex=blob(b''.join(struct.pack('<4f',.1+n/128,.2+n/256,.15+n/128,.2+n/256) for n in range(31)))
 inputs=blob(C.string_at(old,96)+struct.pack('<Q',tex))
 return inputs,b,s,tex
def points_blob(points):return blob(b''.join(struct.pack('<2f',*v) for v in points))
def shape_options(inputs,thickness=1.0,flags=0,color=0x804080c0):
 pack(inputs+72,'<I',color);pack(inputs+88,'<fHH',thickness,flags,0)

targets.update({54:0xa316c,55:0xa0804,56:0xa08b0,57:0xa1118,58:0xa1178})
for x in [targets[k] for k in range(54,59)]+[0xf68e0,0xf79c0,0xf5f70,0xf7080,0xf9280,0xf92f0]:allowed.append((base+x,base+unwind[x]))
allowed.extend([(base+0xf4fc0,base+0xf4fd2),(base+0xf4fe0,base+0xf4ff2)])
void_modes.update(range(54,59))
shape_set_args=set_geometry_args
def set_geometry_args(mode,args,sp):
 shape_set_args(mode,args,sp)
 if mode<54:return
 aa,bb,cc,dd,inputs=args
 setreg('xmm1',bb&0xffffffff)
 if mode==54:
  setreg('xmm2',cc&0xffffffff);setreg('xmm3',dd&0xffffffff);u.mem_write(sp+0x28,bytes(u.mem_read(inputs+72,4)))
 if mode in [55,57]:u.mem_write(sp+0x28,bytes(u.mem_read(inputs+88,4)))

targets.update({59:0xa1d78,60:0xffbf0});void_modes.add(59)
for x in [0xa1d78,0xa8a2c,0xad944,0xb045c,0xabfd8,0xabd6c,0xac380]:allowed.append((base+x,base+unwind[x]))
allowed.extend([(base+0xffbf0,base+0xffc80),(base+0x102460,base+0x102477)])
DRAWERROR=C.CFUNCTYPE(None,C.c_void_p,C.c_uint,C.c_uint)
@DRAWERROR
def native_draw_error(user,kind,value):events.append(['draw-error',kind,value])
badge_boundary=geometry_boundary
def geometry_boundary(emu,pc):
 global returned,asserted
 if pc==base+0x109d30:
  at=reg('rcx');n=0
  while bytes(emu.mem_read(at+n,1))!=b'\0':n+=1;assert n<1024
  ret(n);return True
 if pc==base+0xb2278:
  message=reg('rcx');assert message in [base+0x178520,base+0x178558]
  events.append(['draw-error',1 if message==base+0x178520 else 2,reg('rdx')&0xffffffff])
  returned=True;asserted=True;emu.emu_stop();return True
 return badge_boundary(emu,pc)
badge_prepare=prepare_geometry
def prepare_geometry(inputs):
 badge_prepare(inputs)
 if active_mode>=59:
  u.mem_write(base+0x2e7f38,bytes(u.mem_read(inputs+104,8)));u.mem_write(base+0x2e8e7c,bytes(u.mem_read(inputs+112,4)))
badge_set_args=set_geometry_args
def set_geometry_args(mode,args,sp):
 badge_set_args(mode,args,sp)
 if mode==59:
  setreg('xmm1',args[1]&0xffffffff);u.mem_write(sp+0x28,bytes(u.mem_read(args[4]+88,4)))
 if mode==60:setreg('xmm0',args[0]&0xffffffff)
asset_records=[['tb_c10.png', 21, 21], ['tb_c10_2x.png', 21, 21], ['tb_c11.png', 23, 23], ['tb_c12.png', 25, 25], ['tb_c12_2x.png', 25, 25], ['tb_c13.png', 27, 27], ['tb_c14.png', 29, 29], ['tb_c14_2x.png', 29, 29], ['tb_c15.png', 31, 31], ['tb_c16.png', 33, 33], ['tb_c16_2x.png', 33, 33], ['tb_c17.png', 35, 35], ['tb_c18.png', 37, 37], ['tb_c18_2x.png', 37, 37], ['tb_c19.png', 39, 39], ['tb_c20.png', 41, 41], ['tb_c20_2x.png', 41, 41], ['tb_c21.png', 43, 43], ['tb_c22.png', 45, 45], ['tb_c22_2x.png', 45, 45], ['tb_c23.png', 47, 47], ['tb_c24.png', 49, 49], ['tb_c24_2x.png', 49, 49], ['tb_c25.png', 51, 51], ['tb_c26_2x.png', 53, 53], ['tb_c28_2x.png', 57, 57], ['tb_c30_2x.png', 61, 61], ['tb_c32_2x.png', 65, 65], ['tb_c34_2x.png', 69, 69], ['tb_c36_2x.png', 73, 73], ['tb_c38_2x.png', 77, 77], ['tb_c4.png', 9, 9], ['tb_c40_2x.png', 81, 81], ['tb_c42_2x.png', 85, 85], ['tb_c44_2x.png', 89, 89], ['tb_c46_2x.png', 93, 93], ['tb_c48_2x.png', 97, 97], ['tb_c5.png', 11, 11], ['tb_c50_2x.png', 101, 101], ['tb_c6.png', 13, 13], ['tb_c7.png', 15, 15], ['tb_c8.png', 17, 17], ['tb_c8_2x.png', 17, 17], ['tb_c9.png', 19, 19], ['tb_d10.png', 103, 18], ['tb_d10_2x.png', 103, 18], ['tb_d11.png', 112, 19], ['tb_d12.png', 117, 20], ['tb_d12_2x.png', 117, 20], ['tb_d13.png', 131, 21], ['tb_d14.png', 134, 22], ['tb_d14_2x.png', 134, 22], ['tb_d15.png', 144, 23], ['tb_d16.png', 153, 24], ['tb_d16_2x.png', 153, 24], ['tb_d17.png', 161, 25], ['tb_d18.png', 170, 26], ['tb_d18_2x.png', 170, 26], ['tb_d19.png', 181, 27], ['tb_d20.png', 187, 28], ['tb_d20_2x.png', 187, 28], ['tb_d21.png', 198, 29], ['tb_d22.png', 205, 30], ['tb_d22_2x.png', 205, 30], ['tb_d23.png', 210, 31], ['tb_d24.png', 225, 32], ['tb_d24_2x.png', 225, 32], ['tb_d25.png', 229, 33], ['tb_d26_2x.png', 237, 34], ['tb_d28_2x.png', 256, 36], ['tb_d30_2x.png', 274, 38], ['tb_d32_2x.png', 292, 40], ['tb_d34_2x.png', 307, 42], ['tb_d36_2x.png', 325, 44], ['tb_d38_2x.png', 344, 46], ['tb_d4.png', 65, 12], ['tb_d40_2x.png', 357, 48], ['tb_d42_2x.png', 376, 50], ['tb_d44_2x.png', 394, 52], ['tb_d46_2x.png', 411, 54], ['tb_d48_2x.png', 426, 56], ['tb_d5.png', 69, 13], ['tb_d50_2x.png', 445, 58], ['tb_d6.png', 76, 14], ['tb_d7.png', 84, 15], ['tb_d8.png', 90, 16], ['tb_d8_2x.png', 90, 16], ['tb_d9.png', 98, 17]]
def name_hash(name):
 h=0
 for ch in name.encode():h=(h*131+(ch if ch<128 else ch-256))&0xffffffff
 return h
def setup_badge(scale=1.0,missing=None,**kw):
 inputs,b,s,tex=setup_shape(**kw)
 table=bytearray(0x7000)
 for n,entry in enumerate(asset_records):
  name,w,h=entry
  if missing and name.startswith(missing):continue
  hash=name_hash(name);slot=hash&1023
  while table[slot*28+4]:slot=(slot+1)&1023
  x=(n*17)%1700;y=(n*31)%1700
  struct.pack_into('<IBBHHH4f',table,slot*28,hash,1,0,w,h,0,x/2048,y/2048,(x+w)/2048,(y+h)/2048)
 tableptr=blob(bytes(table))
 inputs=blob(C.string_at(inputs,104)+struct.pack('<QfIQQ',tableptr,scale,0,C.cast(native_draw_error,C.c_void_p).value,0))
 return inputs,b,s,tex

targets[61]=0xa3b08;allowed.append((base+0xa3b08,base+unwind[0xa3b08]));void_modes.add(61)
reader_prepare=prepare_geometry;reader_finish=finish_geometry
def prepare_geometry(inputs):
 reader_prepare(inputs)
 if active_mode==61:
  frames=struct.unpack('<Q',u.mem_read(inputs+136,8))[0]
  u.mem_write(base+0x2e8eb0,bytes(u.mem_read(frames,3*0x100010)))
def finish_geometry(inputs):
 reader_finish(inputs)
 if active_mode==61:
  frames=struct.unpack('<Q',u.mem_read(inputs+136,8))[0]
  u.mem_write(frames,bytes(u.mem_read(base+0x2e8eb0,3*0x100010)))
def setup_reader(commands,locks=(0,0,0),sequences=(1,2,3),scale=1.0,missing=None,**kw):
 inputs,*_=setup_badge(scale,missing,**kw)
 frames=blob(bytes(3*0x100010))
 for n in range(3):
  at=frames+n*0x100010;pack(at,'<QQ',locks[n],sequences[n]);put(at+16,commands[n]+b'\0')
 inputs=blob(C.string_at(inputs,136)+struct.pack('<Q',frames));return inputs,frames
def command(op,n=0,missing=False):
 def data(size):
  b=bytearray(size);b[0]=op;return b
 def points(b,count,offset=4):
  ps=[(-20.25,10.5),(100.25,5.25),(80.5,70.5),(-15.5,80.25)]
  for k in range(count):struct.pack_into('<2f',b,offset+k*8,*ps[k])
 color=[0,0x804080c0,0xffc08040,0xffffffff][n%4]
 width=[.5,1.0,1.5,2.0,5.5,29.0,30.0,31.25][n%8]
 radius=[0,.49,.5,4,12,32][n%6]
 flags=[0,0x10,0x40,0xf0,0x100,0x50,0xa0,0x20][n%8]
 h=name_hash(asset_records[n%len(asset_records)][0]) if not missing else 0xbadc0ffe
 if op==0:return b''
 if op==1:
  text=['Neptune','中文 龙','A Ω W','x'][n%4].encode('utf-16le')+b'\0\0'
  b=data(32+len(text));struct.pack_into('<H',b,2,[0,0x1200,0x6f0,0x2ef0][n%4]);points(b,1)
  struct.pack_into('<IIIfI',b,12,color,0xee123456,0x80345678,[12,18,32][n%3],len(text));b[32:]=text
 elif op==2:
  b=data(28);points(b,2);struct.pack_into('<If',b,20,color,width)
 elif op in [3,4]:
  b=data(36 if op==3 else 32);points(b,3);struct.pack_into('<I',b,28,color)
  if op==3:struct.pack_into('<f',b,32,width)
 elif op in [5,6]:
  b=data(44 if op==5 else 40);points(b,4);struct.pack_into('<I',b,36,color)
  if op==5:struct.pack_into('<f',b,40,width)
 elif op in [7,8]:
  b=data(32 if op==7 else 28);points(b,2);struct.pack_into('<H',b,2,flags);struct.pack_into('<If',b,20,color,radius)
  if op==7:struct.pack_into('<f',b,28,width)
 elif op in [9,10,11,12]:
  b=data(28 if op in [9,11] else 24);points(b,1);struct.pack_into('<fIi',b,12,[.25,.5,8,24][n%4],color,[0,3,7,19][n%4])
  if op in [9,11]:struct.pack_into('<f',b,24,width)
 elif op==13:
  b=data(44);points(b,2);struct.pack_into('<4fII',b,20,1.5,-2.25,30.75,18.5,color,h)
 elif op==14:
  b=data(40);b[1]=n%2
  rotations=[0.0,-0.0,.25,-.7,3.14,100000.0,1e30,-1e35]
  limits=[(0,0,1000,1000),(48,16,64,64),(0,20,3,10),(0,0,0,0),(-5,-7,100,200),(3,64,99,99),(12,9,10,8),(0,0,100,12)]
  struct.pack_into('<7fII',b,4,rotations[n%8],20.5,-30.25,*limits[n%8],color,h)
 elif op==15:
  b=data(20);struct.pack_into('<II2f',b,4,h,color,20.5,-30.25)
 elif op==16:
  b=data(76);points(b,4);struct.pack_into('<8fII',b,36,1.25,2.5,35.5,1,30.25,31.5,0,32.5,color,h)
 elif op==17:
  b=data(48);struct.pack_into('<HI',b,2,flags,h);points(b,2,8);struct.pack_into('<4fIf',b,24,1.5,2.25,18.75,20.5,color,radius)
 elif op==18:
  ps=[(-10.0,1.25),(30.25,-10.5),(30,30),(-2.5,50.25)];ix=[0,1,2,0,2,3] if n%3 else []
  b=data(20+len(ps)*8+len(ix)*4);struct.pack_into('<IIIf',b,4,len(ps),len(ix),color,width)
  for k,pnt in enumerate(ps):struct.pack_into('<2f',b,20+k*8,*pnt)
  for k,v in enumerate(ix):struct.pack_into('<I',b,20+len(ps)*8+k*4,v)
 elif op==19:
  b=data(28);struct.pack_into('<4fII',b,4,24.5,30.25,14,12,color,[9,12,123,9999][n%4])
 else:b=data(4)
 return bytes(b)
if a.group in ['reader','all']:
 # Strict sequence comparison, lock low-bit semantics, ties, zero-sequence
 # and original no-candidate slot-zero fallback are all retained.
 for n in range(128):
  locks=tuple((n>>k)&1 for k in range(3)) if n<64 else tuple((n>>(k*2))&3 for k in range(3))
  sequences=[(0,0,0),(1,2,3),(3,2,1),(4,4,4),(0,9,9),(2**64-1,3,2),(0,0,1),(9,8,10)][n%8]
  inputs,frames=setup_reader([command(2,k+1) for k in range(3)],locks,sequences)
  call('reader-frame-selection',61,[frames],inputs,{'locks':locks,'sequences':sequences})
 for op in range(1,20):
  for n in range(8):
   cmd=command(op,n);inputs,frames=setup_reader([b'',cmd,b''],sequences=(1,3,2),scale=1 if n%2==0 else 2)
   call('reader-single-opcode',61,[frames],inputs,{'opcode':op,'variant':n})
 for n in range(24):
  ops=list(range(1,20));rng.shuffle(ops)
  cmd=b''.join(command(op,n+op) for op in ops)
  inputs,frames=setup_reader([cmd,cmd,cmd],sequences=(4,2,3),scale=[1,2][n%2])
  call('reader-mixed-stream',61,[frames],inputs,{'opcodes':ops,'variant':n})
 for op in [13,14,15,16,17]:
  inputs,frames=setup_reader([b'',b'',command(op,1,True)])
  call('reader-missing-texture',61,[frames],inputs,{'opcode':op})
 for op in [20,127,255]:
  inputs,frames=setup_reader([b'',b'',command(op)])
  call('reader-unknown-opcode',61,[frames],inputs,{'opcode':op})

if a.group in ['floor','all']:
 values=[0,0x80000000,1,0x80000001,0x3f000000,0xbf000000,0x3f800000,0xbf800000,0x3fffffff,0xbfffffff,0x4affffff,0x4b000000,0xcb000000,0x7f800000,0xff800000,0x7fc00000,0xffc12345,0x7f800001,0xff800001]+[rng.getrandbits(32) for _ in range(1200)]
 for bits_in in values:
  inputs,*_=setup_badge();call('pixel-floor',60,[bits_in],inputs,{'input_bits':hex(bits_in)})
if a.group in ['badges','all']:
 for scale in [.75,1,1.000000119,2]:
  for size in [-1,4,5.5,10,10.001,25,50,100]:
   for value in [0,9,10,99,100,999,1000,2147483647,0xffffffff,0xfffffff7,0x80000000]:
    inputs,*_=setup_badge(scale);shape_options(inputs,thickness=size)
    call('badge-sizes-digits',59,[point(120.25,-40.75),fb(size),0xb02080c0,value],inputs,{'scale':scale,'size':size,'value':value})
 for n in range(160):
  inputs,*_=setup_badge([1,2][n%2],vertices=64 if n%3 else 0,indices=96 if n%3 else 0)
  size=rng.uniform(3,60);circle=rng.uniform(3,60);shape_options(inputs,thickness=size)
  call('badge-independent-sizes',59,[point(rng.uniform(-1000,1000),rng.uniform(-1000,1000)),fb(circle),rng.getrandbits(32),rng.randrange(0,100000)],inputs,{'digit_size':size,'circle_size':circle})
 for missing in ['tb_c','tb_d']:
  for scale in [1,2]:
   inputs,*_=setup_badge(scale,missing);shape_options(inputs,thickness=12)
   call('badge-missing-image',59,[point(50,60),fb(14),0xff987654,123],inputs,{'missing':missing,'scale':scale})

if a.group in ['circles','all']:
 for count in [-1,0,1,2,3,7,1439,1440]:
  for radius in [-1,0,.25,1,32]:
   inputs,b,s,tex=setup_shape();shape_options(inputs,color=count&0xffffffff)
   call('arc-angle-path',54,[point(15.5,-18.75),fb(radius),fb(-.7),fb(6.8)],inputs,{'segments':count,'radius':radius})
 for n in range(100):
  segments=rng.choice([1,2,3,7,16,64]);radius=rng.uniform(.1,1000)
  inputs,b,s,tex=setup_shape(path_count=rng.choice([0,1400,1440]));shape_options(inputs,color=segments)
  call('arc-angle-path-range',54,[point(-8.5,200.25),fb(radius),fb(rng.uniform(-20000,20000)),fb(rng.uniform(-20000,20000))],inputs,{'segments':segments})
 for radius in [-1,0,.25,.5,1,8,45,1440,32768,32769]:
  for count in [-1,0,1,2,3,8,513,1440,1441]:
   for mode in [55,56,57,58]:
    inputs,b,s,tex=setup_shape();shape_options(inputs,thickness=2.5 if count%2 else 2.0)
    call('circle-polygon-consumer',mode,[point(12.25,36.5),fb(radius),0xb04080c0,count],inputs,{'radius':radius,'segments':count})

if a.group in ['shapes','all']:
 inputs,b,s,tex=setup_shape()
 for n in range(40):call('line-texture-init',53,[],inputs,{'iteration':n})
 for n in range(48):
  inputs,b,s,tex=setup_shape(vertices=16 if n%2 else 0,indices=24 if n%2 else 0,used=4 if n%2 else 0)
  pts=points_blob([(rng.uniform(-100,100),rng.uniform(-100,100)) for _ in range(4)])
  uv=points_blob([(rng.uniform(-1,2),rng.uniform(-1,2)) for _ in range(4)])
  call('arbitrary-quad',41,[pts,uv,rng.getrandbits(32)],inputs)
 for n in range(160):
  inputs,b,s,tex=setup_shape(vertices=16,indices=24,used=8)
  vb=struct.unpack('<Q',C.string_at(b,8))[0]
  for k in range(8):pack(vb+k*20,'<4fI',rng.uniform(-100,100),rng.uniform(-100,100),.33,.44,rng.getrandbits(32))
  lo=point(-20,10);hi=point([-20,80,-90][n%3],[10,90,-80][(n//3)%3])
  uv=points_blob([(0 if n%7 else -0.0,.75),(1.0,-.25)])
  shape_options(inputs,color=n%2)
  call('map-uv',42,[[0,1,3,8][n%4],lo,hi,uv],inputs,{'clamp':bool(n%2)})
 for mask in [0,0x100]+list(range(0x10,0x100,0x10)):
  for radius in [0.0,.49,.5,3.75,24.0]:
   inputs,b,s,tex=setup_shape();shape_options(inputs,radius,mask)
   call('rounded-image',43,[point(12.5,-20.25),point(112.5,30.25),point(.1,.7),point(.8,.2)],inputs,{'radius':radius,'mask':mask})
 special=[[],[(0,0)],[(0,0),(1,1)],[(0,0),(0,0),(0,0)],[(0,0),(1e-9,0),(2e-9,0)],[(1,1),(2.5,1),(1,2.5)],[(2,2),(20,5),(12,20),(0,8)],[(1,1),(2,1),(1,1)],[(0,-0.0),(-0.0,1),(2,2)]]
 for n in [3,7,16,119,120,121,199,200,201,600,601]:special.append([(math.cos(i*2*math.pi/n)*30,math.sin(i*2*math.pi/n)*20) for i in range(n)])
 widths=[-1.0,0.0,.5,1.0,1.000001,1.00002,1.5,2.0,3.5,29.0,29.99999,30.0,31.0]
 for n,pts in enumerate(special):
  for flags in [0,1]:
   for width in widths:
    inputs,b,s,tex=setup_shape(normal_cap=4000 if n%2 else 0)
    shape_options(inputs,width);pp=points_blob(pts)
    call('polyline',47,[pp,len(pts),0x804080c0,flags],inputs,{'points':len(pts),'width':width,'flags':flags})
 for n in range(64):
  inputs,b,s,tex=setup_shape();shape_options(inputs,[.5,1,1.5,4][n%4]);count=[0,3,6,9][n%4]
  pts=[(rng.uniform(-100,100),rng.uniform(-100,100)) for _ in range(8)]
  if n%3==0:pts[:4]=[(0,0),(0,0),(1,1),(1.5,1)]
  pp=points_blob(pts);ix=blob(b''.join(struct.pack('<I',rng.randrange(8)) for _ in range(count)))
  call('triangle-edges',46,[pp,ix,count,0x9f204080],inputs,{'indices':count})
 for n in range(36):
  pts=[(-25.5,10.5),(90.25,5.125),(80.5,65.75),(-10.25,80.5)]
  width=widths[n%len(widths)];radius=[0,.49,.5,4,30][n%5]
  for mode in [44,45,48,49,50,51,52]:
   inputs,b,s,tex=setup_shape();pp=points_blob(pts);shape_options(inputs,width,(n%16)*16)
   if mode in [44,45]:args=[pp,0x804080c0]
   elif mode==48:
    path=struct.unpack('<Q',C.string_at(b+72,8))[0];put(path,C.string_at(pp,32));pack(b+68,'<I',n%5);args=[0x804080c0,n%2,fb(width)]
   elif mode==49:args=[pp,pp+8,0x804080c0,fb(width)]
   elif mode in [50,51]:args=[pp,0x804080c0,fb(width)]
   else:args=[pp,pp+16,0x804080c0,fb(radius)]
   call('shape-wrapper',mode,args,inputs,{'width':width,'radius':radius})

if a.group in ['colors','all']:
 for bits in [0,0x80000000,0x3f000000,0xbf000000,0x3f000001,0xbf000001,0x3f7fffff,0xbf7fffff,0x3f800000,0xbf800000,0x40000000,0xc0000000,0x7f800000,0xff800000,0x7fc00000,0xffc00000,1,0x80000001]+[fb(rng.uniform(-1,1)) for _ in range(512)]:
  *_,inputs,bufs,scratch=setup_geo();call('original-arc-acos',40,[bits],inputs,{'input_bits':hex(bits)})
 for hue in [-1080,-720.25,-360,-0.0001,-0.0,0,59.999996,60,120,180,240,300,360,720.125,100000]:
  for sat,value in [(1,1),(0,1),(-1,.5),(1.5,1.5),(.25,.75)]:
   *_,inputs,bufs,scratch=setup_geo();call('hsv',37,[fb(hue),fb(sat),fb(value),rng.randrange(256)],inputs,{'hue':hue,'s':sat,'v':value})
 for n in range(200):
  *_,inputs,bufs,scratch=setup_geo();amount=rng.choice([-1.0,0.0,-0.0,.5,1.0,2.0,rng.random()]);call('color-lerp',38,[rng.getrandbits(32),rng.getrandbits(32),fb(amount)],inputs)
if a.group in ['geometry','all']:
 for verts,idx,used in [(0,0,0),(8,12,0),(8,12,4),(8,12,8),(40000,100000,39996)]:
  for nv,ni in [(0,0),(1,1),(4,6),(40000,100000)]:
   *_,inputs,b,s=setup_geo(vertices=verts,indices=idx,used=used);outv=blob(struct.pack('<Q',0x1111222233334444));outi=blob(struct.pack('<Q',0x5555666677778888));call('buffer-reserve',27,[ni,nv,outv,outi],inputs)
 for n in range(48):
  *_,inputs,b,s=setup_geo(vertices=16 if n%2 else 0,indices=24 if n%2 else 0,used=4 if n%2 else 0)
  lo=point(rng.uniform(-100,100),rng.uniform(-100,100));hi=point(rng.uniform(-100,100),rng.uniform(-100,100));u0=point(rng.random(),rng.random());u1=point(rng.random(),rng.random())
  params(inputs,[rng.getrandbits(32) for _ in range(4)]);call('textured-quad',28,[lo,hi,u0,u1],inputs);call('solid-quad',29,[lo,hi,rng.getrandbits(32)],inputs)
 for points in [[],[(0,0)],[(0,0),(1,1)],[(0,0),(10,0),(10,10),(0,10)],[(0,0),(0,0),(0,0)],[(0,0),(1e-9,0),(2e-9,0)],[(0,0),(80,0),(30,70)]]+[[(math.cos(i*2*math.pi/n)*30,math.sin(i*2*math.pi/n)*20) for i in range(n)] for n in [3,7,16,32,599,600,601]]:
  for normal_cap in [0,650]:
   *_,inputs,b,s=setup_geo(normal_cap=normal_cap);pp=blob(b''.join(struct.pack('<2f',x,y) for x,y in points));call('convex-fill',30,[pp,len(points),0x804080c0],inputs,{'points':len(points)})
 for count in [0,1439,1440]:
  *_,inputs,b,s=setup_geo(path_count=count);call('path-capacity',31,[point(-.5,100.5)],inputs,{'initial':count})
 for radius in [0.0,0.25,0.5,1.0,8.0,24.0,100.0,1439.0,1440.0,100000.0]:
  for start,end,step in [(0,360,0),(0,360,7),(1080,720,13),(-360,181,10),(1439,1800,1),(0,0,360)]:
   *_,inputs,b,s=setup_geo();params(inputs,[step,0,0,0]);call('path-arc',32,[point(100,-50),fb(radius),start,end],inputs,{'radius':radius,'start':start,'end':end,'step':step})
 for mask in [0,0x100]+list(range(0x10,0x100,0x10)):
  for radius in [0.0,0.49,0.5,3.75,24.0]:
   *_,inputs,b,s=setup_geo();lo=point(12.5,-20.25);hi=point(112.5,30.25)
   call('rectangle-path',34,[lo,hi,fb(radius),mask],inputs);call('fill-path',35,[0xff6080a0],inputs)
   params(inputs,flags=mask);call('rectangle-consumer',36,[lo,hi,0xc04080ff,fb(radius)],inputs)
if a.group in ['text','all']:
 flags_list=[0,0x200,0x1000,0x1200,0x400,0x4f0,0x6f0,0x16f0,0x800,0x2800,0x2000,0x2ef0]
 for n,flags in enumerate(flags_list*3):
  size=[12.0,18.0,32.0][n//len(flags_list)];c,groups,g,inputs,b,s=setup_geo(size)
  string=['Neptune','中文 龙','A Ω W'][n%3];pos=point(20.5,-7.5);t=blob(string.encode('utf-16le')+b'\0\0')
  params(inputs,[0 if n%5==0 else 0xffeeddcc,0xc0112233,0x80335577,0],flags)
  # Include nondivisible and negative clock values; original uses signed integer division.
  pack(s+16,'<qq',[-1234567,0,1234567][n%3],10000)
  call('text-cold',39,[pos,t,0,fb(size)],inputs,{'text':string,'flags':flags,'size':size})
  call('text-warm-bytes',39,[pos,t,(len(string)+1)*2,fb(size)],inputs)
  # The original reads the retained first scratch slot even for empty text.
  empty=blob(b'\0\0');call('text-empty-with-retained-scratch',39,[pos,empty,0,fb(size)],inputs)
case_log.close();src=pathlib.Path(__file__).resolve().parent
report=dict(group=a.group,cases=len(runs),mismatches=len(failures),compared_arena_bytes=tested_bytes,executed_entry_modes=sorted(set(r['mode'] for r in runs)),upload_records=sum(r['upload_records'] for r in runs),rgba_bytes=sum(r['rgba_bytes'] for r in runs),execution_vm=socket.gethostname(),image_sha256=image_sha,font_sha256=font_sha,source_identity={str(f.relative_to(src.parent)).replace('\\','/'):hashlib.sha256(f.read_bytes()).hexdigest() for folder in [src,src.parent/'badges',src.parent/'draw_commands',src.parent/'native_primitives',src.parent/'circles',src.parent/'graphics_math',src.parent/'shapes',src.parent/'text_geometry',src.parent/'font_cache',src.parent/'font_raster',src.parent/'font_metrics',src.parent/'font_tables',src.parent/'resource_core'] for f in folder.iterdir() if f.is_file() and f.suffix in ['.cpp','.hpp','.py','.ps1','.txt']},probe_sha256=hashlib.sha256(a.probe.read_bytes()).hexdigest(),original_algorithms_not_replaced=True,isa_bridge={'RSQRTSS':isa_rsqrt_calls,'exact_original_opcode_on_guest_cpu':True},boundary_models=['heap allocation/free','memcpy/memset/memcmp/wcslen','nonreturning assertions','COM UpdateSubresource full payload observation'],whole_program_acceptance=False)
kernel.VirtualFree(isa_page,0,0x8000)
(a.output/'verification.json').write_text(json.dumps(report,indent=2),encoding='utf-8');(a.output/'mismatches.json').write_text(json.dumps(failures,indent=2),encoding='utf-8');(a.output/'runs.json').write_text(json.dumps(runs,indent=2),encoding='utf-8');print(json.dumps(report),flush=True);sys.exit(bool(failures))
