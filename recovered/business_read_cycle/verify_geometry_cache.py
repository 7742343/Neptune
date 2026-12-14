"""EB2-only differential: native cache find/insert/rehash/node initialization."""
from pathlib import Path
import argparse,ctypes as C,datetime,hashlib,json,math,random,socket,struct,sys,time
if socket.gethostname().upper()!='PC-20260922EB2':raise SystemExit('Verified EB2 only')
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for key in ['image','probe','output']:p.add_argument('--'+key,type=Path,required=True)
a=p.parse_args();a.output.mkdir(exist_ok=False);raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
B,H,P,S,T=0x140000000,0x7c000000000,0x7d000000000,0x7e000000000,0x7f000000000
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
for address,size in [(B,(len(raw)+4095)&~4095),(H,0x200000),(P,0x10000),(S,0x100000),(T,4096)]:u.mem_map(address,size)
u.mem_write(B,raw)
lib=C.CDLL(str(a.probe));probe=lib.geometry_cache_probe;probe.argtypes=[C.c_uint32,C.c_void_p,C.c_uint32,C.c_float,C.c_void_p];probe.restype=C.c_uint32
def reg(n,v=None):
 r=getattr(X,'UC_X86_REG_'+n.upper())
 if v is None:return u.reg_read(r)
 u.reg_write(r,v)
def get(p,f):return struct.unpack(f,u.mem_read(p,struct.calcsize(f)))[0]
def put(p,f,*v):u.mem_write(p,struct.pack(f,*v))
def ret(v=0):s=reg('rsp');reg('rip',get(s,'<Q'));reg('rsp',s+8);reg('rax',v)
state={};visited=set()
nt=struct.unpack_from('<I',raw,0x3c)[0];pd,sz=struct.unpack_from('<II',raw,nt+24+112+24)
ends={b:e for b,e,_ in struct.iter_unpack('<III',raw[pd:pd+sz])}
routines=[0x21604,0x1fa84,0x20fcc,0x213dc,0x1fa04,0x23c8c,0x25918,0x25d20,0x25f2c,0x260d4,0x20290,0x20d88,0x20db8,0x22e74]
ranges=[(B+r,B+ends.get(r,r+0x100)) for r in routines]
def alloc(n):
 off=(state['used']+15)&~15;state['used']=off+n
 assert state['used']<=0x200000
 return H+off
def hook(emu,pc,size,user):
 if pc==T:state['returned']=True;emu.emu_stop();return
 r=pc-B
 if r==0xf514c:ret(alloc(reg('rcx')));return
 if r==0x109620:u.mem_write(reg('rcx'),bytes([reg('rdx')&255])*reg('r8'));ret(reg('rcx'));return
 if r in [0x1027d0,0xf4f40,0xf5188]:ret();return
 if r==0xff7d0:
  f=struct.unpack('<f',struct.pack('<I',reg('xmm0')&0xffffffff))[0];reg('xmm0',struct.unpack('<I',struct.pack('<f',math.ceil(f)))[0]);ret();return
 if any(lo<=pc<hi for lo,hi in ranges):visited.add(r);return
 state['unknown']=hex(pc);emu.emu_stop()
def fault(emu,access,address,size,value,user):state['fault']={'pc':hex(reg('rip')),'address':hex(address),'access':access};return False
u.hook_add(U.UC_HOOK_BLOCK,hook);u.hook_add(U.UC_HOOK_MEM_INVALID,fault)
def call(r,args):
 state['returned']=False
 for name in ['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:reg(name,0)
 for name,value in zip(['rcx','rdx','r8','r9'],args):reg(name,value)
 reg('rsp',S+0x80008);reg('eflags',0x202);reg('mxcsr',0x1f80);put(reg('rsp'),'<Q',T)
 u.emu_start(B+r,0,count=1000000)
 assert state['returned'],state
def original(kind,keys,load):
 state.clear();state.update(used=0);u.mem_write(H,b'\xa5'*0x200000);u.mem_write(P,b'\xa5'*0x10000)
 head=alloc(0x138 if kind==2 else 0x1e0 if kind else 0x90);put(head,'<QQ',head,head);buckets=alloc(128)
 u.mem_write(buckets,struct.pack('<16Q',*[head]*16));put(P,'<fIQQQQQQQ',load,0xa5a5a5a5,head,0,buckets,buckets+128,buckets+128,7,8)
 out=bytearray()
 for first,second in keys:
  put(P+0x100,'<QQ',first,second);u.mem_write(P+0x200,b'\xa5'*16)
  call(0x21604 if kind==2 else 0x213dc if kind else 0x20fcc,[P,P+0x200,P+0x100])
  out+=struct.pack('<QQ',get(P+0x200,'<Q')-H,get(P+0x208,'<B'))
 out+=u.mem_read(P,64)+u.mem_read(H,state['used'])
 return out
start=time.monotonic();rows=[];failures=[];operations=0
for kind in range(3):
 for index in range(48):
  rng=random.Random(0x20fcc+kind*100000+index);count=[1,7,8,9,64,65,128,513][index%8];load=[0.5,1.,1.5,2.][index%4]
  keys=[(rng.getrandbits(48),rng.getrandbits(48)) for _ in range(count)]
  if index%3==0:
   for j in range(3,count,4):keys[j]=keys[rng.randrange(j)]
  elif index%3==1:keys=[(j*256,index if kind else j*512) for j in range(count)]
  error=None
  try:expected=original(kind,keys,load)
  except (AssertionError,U.UcError) as exc:error=str(exc);expected=bytearray()
  key_buffer=(C.c_uint64*(count*2))(*[x for pair in keys for x in pair]);output=C.create_string_buffer(0x240000)
  length=probe(kind,key_buffer,count,load,output);observed=output.raw[:length]
  match=not error and expected==observed;rows.append({'kind':kind,'id':index,'count':count,'load':load,'match':match});operations+=count
  if not match:
   differences=[{'offset':hex(i),'original':expected[i:i+16].hex(),'recovered':observed[i:i+16].hex()} for i,(x,y) in enumerate(zip(expected,observed)) if x!=y]
   failures.append({'kind':kind,'id':index,'error':error,'state':state,'original_size':len(expected),'recovered_size':len(observed),'differences':differences[:32]})
   (a.output/'failed-original.bin').write_bytes(expected);(a.output/'failed-recovered.bin').write_bytes(observed);break
  if len(rows)%16==0:print(json.dumps({'sequences':len(rows),'operations':operations,'mismatches':len(failures)}),flush=True)
 if failures:break
result={'status':'PASS' if not failures and len(rows)==144 else 'FAIL','sequences':len(rows),'operations':operations,'mismatches':len(failures),'seconds':time.monotonic()-start,'vm':socket.gethostname(),'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'full_heap_bytes_and_bucket_order_compared':True,'boundary':['allocator and release','memset','ceilf'],'whole_application':False,'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'visited':sorted(map(hex,visited))}
for name,value in [('verification-geometry-cache.json',result),('runs.json',rows),('failures.json',failures)]: (a.output/name).write_text(json.dumps(value,indent=2)+'\n',encoding='utf-8')
print(json.dumps(result),flush=True);raise SystemExit(0 if result['status']=='PASS' else 1)
