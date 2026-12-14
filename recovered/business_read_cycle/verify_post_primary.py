"""EB2-only composed original [59258,59A43), with actual CPU 7DB4."""
from pathlib import Path
import argparse,ctypes as C,hashlib,json,random,socket,struct,sys,time
if socket.gethostname().upper()!='PC-20260922EB2':raise SystemExit('Verified EB2 only')
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for name in ['image','probe','reference','output']:p.add_argument('--'+name,type=Path,required=True)
p.add_argument('--count',type=int,default=512);p.add_argument('--start',type=int,default=0)
a=p.parse_args();a.output.mkdir(exist_ok=False);raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest();assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
B,P,S,T,D=0x140000000,0x7e000000000,0x7f000000000,0x7d000000000,0x7c000000000;M=(1<<64)-1
lib=C.CDLL(str(a.probe));schema=lib.post_primary_schema;schema.argtypes=[C.c_void_p];schema.restype=C.c_uint32
probe=lib.post_primary_probe;probe.argtypes=[C.c_void_p,C.c_void_p];probe.restype=None
ref=C.CDLL(str(a.reference));projection=ref.native_post_primary_reference;projection.argtypes=[C.c_void_p,C.c_void_p,C.c_void_p];projection.restype=C.c_uint32
triples=(C.c_uint64*512)();number=schema(triples);fields=[tuple(triples[i*3:i*3+3]) for i in range(number)];packet_size=max(n+off for _,n,off in fields)
def offset(address):
 for begin,size,off in fields:
  if begin<=address<begin+size:return off+address-begin
 raise KeyError(hex(address))
def write(packet,address,fmt,*values):struct.pack_into(fmt,packet,offset(address),*values)
def fill(packet,address,value):i=offset(address);packet[i:i+len(value)]=value
k=C.WinDLL('kernel32',use_last_error=True);k.VirtualAlloc.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32,C.c_uint32];k.VirtualAlloc.restype=C.c_void_p
k.VirtualProtect.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32,C.POINTER(C.c_uint32)];k.VirtualProtect.restype=C.c_int
k.VirtualFree.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32];k.VirtualFree.restype=C.c_int
image=k.VirtualAlloc(None,len(raw),0x3000,4);assert image;C.memmove(image,raw,len(raw));old=C.c_uint32();assert k.VirtualProtect(image,len(raw),2,C.byref(old))
for begin,length,permission in [(0x2000,0x3000,0x20),(0x7000,0x2000,0x20),(0x287000,0x1000,4),(0x2e8000,0x1000,4)]:assert k.VirtualProtect(image+begin,length,permission,C.byref(old))
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
for address,size in [(B,(len(raw)+4095)&~4095),(P,0x71000),(S,0x100000),(T,4096),(D,0x10000)]:u.mem_map(address,size)
u.mem_write(B,raw)
def reg(name,value=None):
 rid=getattr(X,'UC_X86_REG_'+name.upper())
 if value is None:return u.reg_read(rid)
 u.reg_write(rid,value&((1<<128)-1))
def get(address,fmt):return struct.unpack(fmt,u.mem_read(address,struct.calcsize(fmt)))[0]
def put(address,fmt,*values):u.mem_write(address,struct.pack(fmt,*values))
def ret(value=0):sp=reg('rsp');reg('rip',get(sp,'<Q'));reg('rsp',sp+8);reg('rax',value)
def fb(value):return struct.unpack('<I',struct.pack('<f',value))[0]
state={};visited=set();source=C.create_string_buffer(12);target=C.create_string_buffer(8)
allowed=[(0x59258,0x59a43),(0x34c04,0x34cfd),(0x32e00,0x32e9b),(0x72c84,0x72ce2),(0x53f54,0x53fc0),(0x6a540,0x6a580),(0x6a6a8,0x6a6f6),(0x7a478,0x7a508),(0x7a800,0x7a9a8),(0xa918c,0xa9254),(0xaa32c,0xaa416),(0xab798,0xb1510)]
def hook(emu,pc,size,user):
 r=pc-B
 if r==0x59a43:
  state['route']=r;put(P+0x70000,'<Q',get(reg('rbp')+0x1e8,'<Q'));put(P+0x70008,'<I',get(reg('rbp')+0xe4,'<I'));emu.emu_stop();return
 if r in [0x7db4,0x32e00,0x34c04,0x53f90,0x53f54,0x6a540,0x6a6a8,0x7a478,0x7a800]:state['calls'][hex(r)]=state['calls'].get(hex(r),0)+1
 if r==0x7db4:
  out=reg('rdx');C.memmove(source,bytes(u.mem_read(reg('rcx'),12)),12);C.memmove(target,bytes(u.mem_read(out,8)),8)
  result=projection(image,source,target);u.mem_write(out,target.raw);ret(result);return
 if r==0xfee90:
  address=reg('rcx');count=0
  while get(address+count*2,'<H'):count+=1
  ret(count);return
 if r==0xf4f40:ret(reg('rax'));return
 if r in [0x108f80,0x109d30,0x109df0]:u.mem_write(reg('rcx'),bytes(u.mem_read(reg('rdx'),reg('r8'))));ret(reg('rcx'));return
 if any(lo<=r<hi for lo,hi in allowed):visited.add(r);return
 state['unknown']=hex(pc);emu.emu_stop()
def fault(emu,access,address,size,value,user):state['fault']={'pc':hex(reg('rip')),'address':hex(address),'access':access,'size':size};return False
u.hook_add(U.UC_HOOK_BLOCK,hook);u.hook_add(U.UC_HOOK_MEM_INVALID,fault)
u.hook_add(U.UC_HOOK_CODE,hook,begin=B+0x59a43,end=B+0x59a43)
def bucket(key):return (((((key>>3)*0x397f4a7c15)&M)>>32)&127)
keys=[]
for i in range(144):
 key=0x10000+(0x100000 if i>=128 else 0)
 while bucket(key)!=i%128:key+=8
 keys.append(key)
def make(n):
 rng=random.Random(0x59258000+n);packet=bytearray(rng.randbytes(packet_size))
 def w(r,fmt,*v):write(packet,B+r,fmt,*v)
 def v(address,fmt,*values):write(packet,address,fmt,*values)
 fill(packet,P,bytes(0x70000));w(0x2a64f8,'<B',n%9==0);w(0x2a542d,'<B',n%7!=0);w(0x287687,'<B',n%4==0);w(0x28eff1,'<B',n%5==0);w(0x2a7980,'<I',n%4)
 w(0x2a6e68,'<i',[-1,0,1,8,8,8][n%6]);w(0x2a6e98,'<Q',P+0x51000);w(0x2a64b0,'<ii',1000,2000)
 w(0x2a7aa8,'<3f',0,0,0);w(0x2876e0,'<3f',0,0,0);w(0x2876ec,'<f',800);w(0x2876fc,'<f',600);w(0x287700,'<16f',1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1)
 w(0x2e8e68,'<14f',1600,rng.choice([720,1200,1440,2160,2880]),800,600,1,1,12,16,24,32,13,18,26,36)
 for i in range(4):w(0x2a67a0+i*12,'<3f',rng.choice([0,1000,5000])+rng.uniform(-1000,1000),rng.choice([1000,6000,20000]),rng.choice([1000,50000,100000,-1]))
 if n%5==0:w(0x2a67a0+(n%4)*12,'<3I',0,0,0)
 for i in range(8):
  node=P+0x50000+i*0x160;v(P+0x51000+i*8,'<Q',node);v(node+0x14,'<B',rng.choice([31,32,33,34,35,37]));v(node+0x28,'<3f',1000+rng.uniform(-4000,4000),rng.choice([1000,6000,20000]),rng.choice([1000,50000,100000,-1]))
 generation=[0,1,2,10,0xffffffff][n%5];w(0x2a5d80,'<Q',P);w(0x2a5d78,'<Q',P+0x10000);w(0x2a5d70,'<Q',P+0x12000);w(0x2a5d08,'<I',generation)
 for i in range(144):
  node=P+i*0x1a0;v(node,'<QI',keys[i],(generation-[0,1,2][(n+i)%3])&0xffffffff);v(node+12,'<B',(n+i)%5!=0);v(node+0x21,'<B',(n+i)%4==0)
  v(node+0x44,'<B',4 if (n+i)%3==0 else 0);v(node+0x4c,'<H',(n+i)%2);v(node+0xb4,'<I',7000+i%55);v(node+0x124,'<I',8000+i%55)
  v(node+0x198,'<Q',P+(128+i)*0x1a0 if i<16 else 0)
  small=P+0x10000+i*24;v(small,'<IIQQ',i if i else 128,0x55555555,P+(i%144)*0x1a0 if (n+i)%5 else 0,P+0x10000+(128+i)*24 if i<16 else 0)
 for i in range(110):
  key=7000+i;small=P+0x12000+(key&255)*24;v(small,'<IIQQ',key,0,P+(i%144)*0x1a0,0)
 w(0x2a5f30+12,'<B',0);w(0x2a5f30+0x44,'<B',0);w(0x2a5f30+0x4c,'<H',0);w(0x2a5f30+0xb4,'<I',7000);w(0x2a5f30+0x124,'<I',8000)
 actors=P+0x20000;w(0x2a6fd8,'<Q',actors)
 for i in range(80):
  actor=actors+i*0x8a8;v(actor,'<B',(n+i)%5!=0);v(actor+0x89,'<B',(n+i)%4!=0);v(actor+0x28,'<I',i+1);v(actor+0x40,'<Q',keys[i] if i%3 else 0);v(actor+0x8a0,'<Q',actors+(64+i)*0x8a8 if i<16 else 0)
 fill(packet,B+0x296840,bytes(0x9148));w(0x296840,'<Q',0 if n%3==0 else 1);w(0x296944,'<II',n%2,1234);w(0x29f864,'<BB',n%2,(n//2)%2)
 for bank in range(2):
  count=[-1,0,1,55,110][(n+bank)%5];w(0x29f854+bank*4,'<i',count)
  for i in range(110):
   index=(i*3+n)%110;w(0x29f778+bank*110+i,'<B',index);off=(bank*110+i)*44;w(0x299910+off,'<IBB',7000+i,i%4,(n+i)%16)
 for i in range(110):
  w(0x29bedc+i*16,'<3f',1000+rng.uniform(-4000,4000),rng.choice([1000,6000,20000]),rng.choice([1000,50000,100000,150001,-1]));w(0x29beea+i*16,'<B',(n+i)%4!=0)
  if (n+i)%31==0:w(0x29bedc+i*16,'<I',rng.choice([0x7f800000,0x7fc12345,fb(1e9),fb(-1e9)]))
 epoch=[0,1,0xffffffff,0x7fffffff][n%4];w(0x2c3e00,'<Ii',epoch,1023 if n%3==0 else 77);fill(packet,B+0x2c1e00,bytes(1024*8))
 if n%8==2:
  # Force same-generation nonzero occupied slots; the visitor must probe, not overwrite.
  for i in range(128):w(0x2c1e00+i*8,'<II',0xf0000000+i,(epoch+1)&0xffffffff or 1)
 if n>=512:
  w(0x2876e0,'<3f',rng.uniform(-2000,2000),rng.uniform(-3000,3000),rng.uniform(-10000,10000))
  w(0x2a7aa8,'<3f',rng.uniform(-8000,8000),rng.uniform(-8000,8000),rng.uniform(-10000,10000))
  w(0x2876ec,'<f',rng.choice([320,800,1920]));w(0x2876fc,'<f',rng.choice([240,600,1080]))
  if n%3==0:w(0x287700,'<16f',0,1,0,0,1,0,0,0,0,0,1,0,10,-20,30,1)
 return packet
rows=[];failures=[];totals={};draw_bytes=0;stats={'vehicle':0,'peer':0,'marker':0,'peer_points':0};start=time.monotonic()
for index in range(a.start,a.start+a.count):
 packet=make(index);state.clear();state.update(calls={})
 for address,size,off in fields:u.mem_write(address,bytes(packet[off:off+size]))
 for r,length in [(0x2876e0,0x90),(0x2e8e68,56)]:C.memmove(image+r,bytes(u.mem_read(B+r,length)),length)
 u.mem_write(D,b'\xa5'*0x10000)
 for r,v in [(0x2e7f80,D),(0x2e7f88,D+0x10000),(0x2e7f90,B+0x2e7f80)]:put(B+r,'<Q',v)
 put(B+0x2e8200,'<B',0)
 for name in ['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:reg(name,0)
 for i in range(16):reg('xmm'+str(i),0)
 reg('rsp',S+0x80008);reg('rbp',S+0x60000);reg('eflags',0x202);reg('mxcsr',0x1f80);put(reg('rsp'),'<Q',T)
 for off,value in {-0x80:100,-0x7c:1,-0x58:.5,-0x10:4,0x66a8:12,0xb0:.9,0xa8:0}.items():put(reg('rbp')+off,'<f',value)
 put(reg('rbp')+0x60,'<I',0x7f7fffff);put(reg('rbp')+0x80,'<4I',*[0x7fffffff]*4);put(reg('rbp')+0x160,'<4f',*[1e9]*4)
 error=None
 try:u.emu_start(B+0x59258,T,count=3000000)
 except U.UcError as exc:error=str(exc)
 expected=bytearray(packet)
 for address,size,off in fields:expected[off:off+size]=u.mem_read(address,size)
 used=get(B+0x2e7f80,'<Q')-D;expected_draw=bytes(u.mem_read(D,used));actual=C.create_string_buffer(bytes(packet));output=C.create_string_buffer(0x10004);probe(actual,output);observed=actual.raw[:packet_size]
 length=struct.unpack_from('<I',output.raw)[0];actual_draw=output.raw[4:4+length];match=state.get('route')==0x59a43 and not error and expected==observed and expected_draw==actual_draw
 for key,addr,fmt in [('vehicle',P+0x70000,'<Q'),('peer',B+0x2c3e19,'<B'),('marker',B+0x2c3e30,'<B')]:stats[key]+=bool(get(addr,fmt))
 stats['peer_points']+=get(B+0x2c1df0,'<i');rows.append({'id':index,'match':match,'draw_bytes':length,'calls':dict(state['calls'])});draw_bytes+=length
 for name,count in state['calls'].items():totals[name]=totals.get(name,0)+count
 if not match:
  differences=[]
  for address,size,off in fields:
   left,right=expected[off:off+size],observed[off:off+size]
   if left!=right:
    changed=[i for i in range(0,size,4) if left[i:i+4]!=right[i:i+4]];differences.append({'address':hex(address),'differences':[{'offset':hex(i),'original':left[i:i+16].hex(),'recovered':right[i:i+16].hex()} for i in changed[:16]]})
  first=[i for i,(x,y) in enumerate(zip(expected_draw,actual_draw)) if x!=y]
  failures.append({'id':index,'state':dict(state),'error':error,'fields':differences,'original_draw_length':used,'recovered_draw_length':length,'draw_differences':[{'offset':i,'original':expected_draw[max(0,i-8):i+24].hex(),'recovered':actual_draw[max(0,i-8):i+24].hex()} for i in first[:8]]})
  for name,data in [('failed-input.bin',packet),('failed-owners-original.bin',expected),('failed-owners-recovered.bin',observed),('failed-draw-original.bin',expected_draw),('failed-draw-recovered.bin',actual_draw)]:(a.output/name).write_bytes(data)
  break
 if len(rows)%128==0:print(json.dumps({'cases':len(rows),'draw_bytes':draw_bytes,'candidates':stats}),flush=True)
k.VirtualFree(image,0,0x8000)
result={'status':'PASS' if not failures and len(rows)==a.count else 'FAIL','start':a.start,'cases':len(rows),'planned':a.count,'mismatches':len(failures),'calls':totals,'draw_bytes':draw_bytes,'candidates':stats,'seconds':time.monotonic()-start,'image_sha256':digest,'whole_application':False,'remote_producer_started':False,'source_identity':{name:hashlib.sha256((Path(__file__).parent/name).read_bytes()).hexdigest() for name in ['post_primary.hpp','post_primary.cpp','post_primary_probe.cpp','native_post_primary_reference.cpp','verify_post_primary.py']},'visited_blocks':sorted(map(hex,visited))}
for name,value in [('verification-post-primary.json',result),('rows.json',rows),('failures.json',failures),('schema.json',fields)]:(a.output/name).write_text(json.dumps(value,indent=2)+'\n',encoding='utf-8')
print(json.dumps({k:v for k,v in result.items() if k!='visited_blocks'}),flush=True);raise SystemExit(0 if result['status']=='PASS' else 1)
