"""Original four actor annotations and real formatter/draw instructions in EB2."""
from pathlib import Path
import argparse,ctypes as C,hashlib,json,random,socket,struct,sys,time
if socket.gethostname().upper()!='PC-20260922EB2':raise SystemExit('Verified EB2 only')
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for key in ['image','probe','output']:p.add_argument('--'+key,type=Path,required=True)
p.add_argument('--count',type=int,default=1024)
a=p.parse_args();a.output.mkdir(exist_ok=False);raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
B,P,S,T,D=0x140000000,0x7e000000000,0x7f000000000,0x7d000000000,0x7c000000000
lib=C.CDLL(str(a.probe));schema=lib.actor_annotations_schema;schema.argtypes=[C.c_void_p];schema.restype=C.c_uint32
probe=lib.actor_annotations_probe;probe.argtypes=[C.c_uint32,C.c_void_p,C.c_void_p,C.c_uint32];probe.restype=None
triples=(C.c_uint64*512)();number=schema(triples);fields=[tuple(triples[i*3:i*3+3]) for i in range(number)];packet_size=max(size+off for _,size,off in fields)
def offset(address):
 for begin,size,off in fields:
  if begin<=address<begin+size:return off+address-begin
 raise KeyError(hex(address))
def write(packet,address,fmt,*values):struct.pack_into(fmt,packet,offset(address),*values)
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
for address,size in [(B,(len(raw)+4095)&~4095),(P,0x4000),(S,0x100000),(T,4096),(D,0x4000)]:u.mem_map(address,size)
u.mem_write(B,raw);u.mem_write(T,b'\xc3'*4096)
def reg(name,value=None):
 rid=getattr(X,'UC_X86_REG_'+name.upper())
 if value is None:return u.reg_read(rid)
 u.reg_write(rid,value&((1<<128)-1))
def get(address,fmt):return struct.unpack(fmt,u.mem_read(address,struct.calcsize(fmt)))[0]
def put(address,fmt,*values):u.mem_write(address,struct.pack(fmt,*values))
def ret(value=0):sp=reg('rsp');reg('rip',get(sp,'<Q'));reg('rsp',sp+8);reg('rax',value)
nt=struct.unpack_from('<I',raw,0x3c)[0];pd,sz=struct.unpack_from('<II',raw,nt+24+112+24);ends={b:e for b,e,_ in struct.iter_unpack('<III',raw[pd:pd+sz])}
starts=[0x37884,0x40554,0x3bd74,0x3de50]
allowed=[(r,ends[r]) for r in starts]+[(0xb300c,0xb30e3)]+[(0x7a6ac,0x7a9a8),(0xab798,0xb1510),(0xa918c,0xa9254),(0xaa32c,0xaa416)]
state={};visited=set()
def hook(emu,pc,size,user):
 r=pc-B
 if pc==T:state['returned']=True;emu.emu_stop();return
 if r in starts+[0xb300c,0x7a6ac,0x7a72c,0x7a800,0x7a8b8]:state['calls'][hex(r)]=state['calls'].get(hex(r),0)+1
 if r==0xfee90:
  address=reg('rcx');count=0
  while get(address+count*2,'<H'):count+=1
  ret(count);return
 if r==0xf4f40:ret(reg('rax'));return
 if r==0x109620:u.mem_write(reg('rcx'),bytes([reg('rdx')&255])*reg('r8'));ret(reg('rcx'));return
 if r in [0x108f80,0x109d30,0x109df0]:u.mem_write(reg('rcx'),bytes(u.mem_read(reg('rdx'),reg('r8'))));ret(reg('rcx'));return
 if any(lo<=r<hi for lo,hi in allowed):visited.add(r);return
 state['unknown']=hex(pc);emu.emu_stop()
def fault(emu,access,address,size,value,user):state['fault']={'pc':hex(reg('rip')),'address':hex(address),'access':access};return False
u.hook_add(U.UC_HOOK_BLOCK,hook);u.hook_add(U.UC_HOOK_MEM_INVALID,fault)
def make(mode,n):
 rng=random.Random(0x37884000+mode*100000+n);v=bytearray(rng.randbytes(packet_size))
 def w(r,fmt,*values):write(v,B+r,fmt,*values)
 def q(r,fmt,*values):write(v,P+r,fmt,*values)
 w(0x2c3e54,'<6f',*([rng.choice([0,8.25,12,19.75,36,-1]) for _ in range(6)]))
 w(0x2a7628,'<ff',rng.uniform(-100,1000),rng.uniform(-100,1000));w(0x2a763c,'<i',rng.choice([-1,0,1,99,999,2147483647,-2147483648]));w(0x2876b0,'<q',100000)
 for r in [0x2a6202,0x2a6203,0x2a6205,0x2a6206,0x2a62b8]:w(r,'<B',rng.choice([0,1,255]))
 w(0x2a61fc,'<h',[-32768,-1,0,1,2,3,4,32767][n%8]);w(0x2a6200,'<h',rng.choice([-1,0,25,100,125,200,32767]))
 q(0x1b,'<B',n%3==0);q(0x9c,'<B',n%3==1)
 q(0xc0,'<f',rng.choice([0,1,33,66.66667,100,130,-1]));q(0xd0,'<f',rng.uniform(-1,100))
 if n%5==0:q(0xd0,'<I',0x3f9e0610)
 if n%17==0:q(0xc0,'<I',[0x7fc12345,0x80000000,1,0x7f800000][n//17%4])
 for r in [0x2a62ba,0x2a62bc]:w(r,'<h',rng.choice([-1,0,12,20,40,32767]))
 w(0x2a62c0,'<h',rng.choice([-1,0,100,1000,2000,32767]));w(0x2a62be,'<h',rng.choice([-1,0,1,10,100]));w(0x2a62c2,'<H',rng.randrange(65536))
 q(0x138,'<f',rng.choice([-1,0,.01,.5,1,2,10,100,1000]));q(0x140,'<q',rng.choice([-1,0,98000,99000,99999,100000,100001,101000]))
 if n%19==0:q(0x138,'<I',0x7fc12345)
 if n%47==0:w(0x2876b0,'<q',-9223372036854775808);q(0x140,'<q',9223372036854775807)
 q(0x1029,'<i',rng.choice([-1,0,1,2,100,2147483647]));q(0x102d,'<I',rng.getrandbits(32) if n%5==0 else rng.randrange(10));q(0x1031,'<I',rng.getrandbits(32) if n%5==0 else rng.choice([0,1,499,500,501]));q(0x1035,'<i',[-10,0,1,2,3,4,100,2147483647][n%8])
 q(0x2000,'<ff',rng.uniform(-100,1000),rng.uniform(-100,1000));q(0x2008,'<ff',rng.uniform(-10,500),rng.uniform(-5,40));q(0x2010,'<f',rng.uniform(-10,500));q(0x2014,'<I',n%2);q(0x2018,'<I',rng.getrandbits(32))
 return v
rows=[];failures=[];calls={};draw_bytes=0;started=time.monotonic()
for mode in range(4):
 for n in range(a.count):
  data=make(mode,n);state.clear();state.update(calls={})
  for address,size,off in fields:u.mem_write(address,bytes(data[off:off+size]))
  u.mem_write(D,b'\xa5'*0x4000)
  for r,v in [(0x2e7f80,D),(0x2e7f88,D+0x4000),(0x2e7f90,B+0x2e7f80)]:put(B+r,'<Q',v)
  put(B+0x2e8200,'<B',0)
  for name in ['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:reg(name,0)
  for i in range(16):reg('xmm'+str(i),0)
  csr=[0x1f80,0x3f80,0x5f80,0x7f80,0x9fc0][n%5];reg('mxcsr',csr);reg('rsp',S+0x80008);reg('eflags',0x202);put(reg('rsp'),'<Q',T)
  if mode==0:reg('rcx',P+0x3000);reg('rdx',get(P+0x2000,'<Q'));reg('r8',P);reg('r9',get(P+0x2014,'<I'));put(reg('rsp')+0x28,'<I',get(P+0x2010,'<I'))
  elif mode==1:reg('rcx',get(P+0x2000,'<Q'));reg('xmm1',get(P+0x2008,'<I'));reg('r8',P);reg('xmm3',get(P+0x200c,'<I'))
  elif mode==2:reg('rcx',P+0x3000);reg('rdx',P+0x1000);reg('r8',get(P+0x2018,'<I'));reg('r9',get(P+0x2014,'<I'))
  else:reg('rcx',P+0x3000);reg('rdx',P);reg('r8',P+0x1000);reg('r9',get(P+0x2018,'<I'));put(reg('rsp')+0x28,'<I',get(P+0x2014,'<I'))
  problem=None
  try:u.emu_start(B+starts[mode],T+1,count=500000)
  except U.UcError as exc:problem=str(exc)
  expected=bytearray(data)
  for address,size,off in fields:expected[off:off+size]=u.mem_read(address,size)
  used=get(B+0x2e7f80,'<Q')-D;expected_draw=bytes(u.mem_read(D,used))
  recovered=C.create_string_buffer(bytes(data));output=C.create_string_buffer(0x5000);probe(mode,recovered,output,csr);actual=recovered.raw[:packet_size]
  length=struct.unpack_from('<I',output.raw)[0];actual_draw=output.raw[4:4+length]
  match=expected==actual and not problem and state.get('returned') and expected_draw==actual_draw;draw_bytes+=length
  rows.append({'mode':mode,'id':n,'match':bool(match),'draw_bytes':length,'calls':dict(state['calls'])})
  for key,value in state['calls'].items():calls[key]=calls.get(key,0)+value
  if not match:
   diffs=[]
   for address,size,off in fields:
    left,right=expected[off:off+size],actual[off:off+size]
    if left!=right:diffs.append({'address':hex(address),'offsets':[hex(i) for i in range(size) if left[i]!=right[i]]})
   failures.append({'mode':mode,'id':n,'error':problem,'state':dict(state),'fields':diffs,'original_draw_length':used,'recovered_draw_length':length,'draw_differences':[{'offset':hex(i),'original':expected_draw[i:i+16].hex(),'recovered':actual_draw[i:i+16].hex()} for i in range(0,max(used,length),4) if expected_draw[i:i+4]!=actual_draw[i:i+4]]})
   for name,value in [('input',data),('original',expected),('recovered',actual),('draw-original',expected_draw),('draw-recovered',actual_draw)]:(a.output/('failed-'+name+'.bin')).write_bytes(value)
   break
  if len(rows)%512==0:print(json.dumps({'cases':len(rows),'draw_bytes':draw_bytes}),flush=True)
 if failures:break
result={'status':'PASS' if not failures and len(rows)==a.count*4 and calls.get('0x7a800',0)>0 and calls.get('0x7a6ac',0)>0 else 'FAIL','cases':len(rows),'planned':a.count*4,'mismatches':len(failures),'draw_bytes':draw_bytes,'calls':calls,'seconds':time.monotonic()-started,'image_sha256':digest,'whole_application':False,'source_identity':{name:hashlib.sha256((Path(__file__).parent/name).read_bytes()).hexdigest() for name in ['actor_annotations.hpp','actor_annotations.cpp','actor_annotations_probe.cpp','verify_actor_annotations.py']},'visited_blocks':sorted(map(hex,visited))}
for name,value in [('verification-actor-annotations.json',result),('rows.json',rows),('failures.json',failures),('schema.json',fields)]:(a.output/name).write_text(json.dumps(value,indent=2)+'\n',encoding='utf-8')
print(json.dumps({k:v for k,v in result.items() if k!='visited_blocks'}),flush=True);raise SystemExit(0 if result['status']=='PASS' else 1)
