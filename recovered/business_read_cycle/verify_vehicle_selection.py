"""Composed original [59C76,5A59B), actual CPU projection/rotation/atan2."""
from pathlib import Path
import argparse,ctypes as C,hashlib,json,math,random,socket,struct,sys,time
if socket.gethostname().upper()!='PC-20260922EB2':raise SystemExit('Verified EB2 only')
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for name in ['image','probe','reference','output']:p.add_argument('--'+name,type=Path,required=True)
p.add_argument('--count',type=int,default=2048)
a=p.parse_args();a.output.mkdir(exist_ok=False);raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest();assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
B,P,S,T,D=0x140000000,0x7e000000000,0x7f000000000,0x7d000000000,0x7c000000000
lib=C.CDLL(str(a.probe));schema=lib.vehicle_selection_schema;schema.argtypes=[C.c_void_p];schema.restype=C.c_uint32
probe=lib.vehicle_selection_probe;probe.argtypes=[C.c_void_p]*2;probe.restype=None
ref=C.CDLL(str(a.reference));projection=ref.native_vehicle_selection_projection;projection.argtypes=[C.c_void_p,C.c_uint32,C.c_void_p,C.c_void_p];projection.restype=C.c_uint32
native_math=ref.native_vehicle_selection_math;native_math.argtypes=[C.c_void_p,C.c_uint32,C.c_void_p,C.c_void_p,C.c_void_p];native_math.restype=None
atan=ref.native_vehicle_selection_atan;atan.argtypes=[C.c_void_p,C.c_float,C.c_float];atan.restype=C.c_float
triples=(C.c_uint64*512)();number=schema(triples);fields=[tuple(triples[i*3:i*3+3]) for i in range(number)];packet_size=max(size+off for _,size,off in fields)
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
for begin,length,permission in [(0x2000,0x3000,0x20),(0x7000,0x2000,0x20),(0xf4000,0x6000,0x20),(0x287000,0x1000,4),(0x2e8000,0x1000,4)]:assert k.VirtualProtect(image+begin,length,permission,C.byref(old))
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
def fb(v):return struct.unpack('<I',struct.pack('<f',v))[0]
def ff(v):return struct.unpack('<f',struct.pack('<I',v&0xffffffff))[0]
state={};visited=set();vectors=[C.create_string_buffer(16) for _ in range(3)]
def hook(emu,pc,size,user):
 r=pc-B
 if r==0x5a59b:
  state['route']=r;put(P+0x3000,'<Q',reg('rbx'));put(P+0x3008,'<Q',get(reg('rbp')+0xd8,'<Q'))
  for src,dst in [(0xac,0x3010),(0x120,0x3014),(0x66a0,0x3018),(0xe0,0x301c)]:put(P+dst,'<I',get(reg('rbp')+src,'<I'))
  emu.emu_stop();return
 if pc==T+16:
  key=C.c_int32(reg('rcx')).value;state['keys'].append(key);ret(get(P+0x3100+key*2,'<H'));return
 if r==0x59ff5:state['pair']=str((get(reg('rbp')+0x66a0,'<i'),get(reg('rbp')+0x66a4,'<i')))
 if r in [0x7db4,0x7e84,0x42b8,0x3694,0x2a48,0xf4fa0,0xeafec,0x7a508]:state['calls'][hex(r)]=state['calls'].get(hex(r),0)+1
 if r in [0x7db4,0x7e84,0x42b8]:
  C.memmove(vectors[0],bytes(u.mem_read(reg('rcx'),12)),12)
  if r!=0x42b8:
   out=reg('rdx');C.memmove(vectors[1],bytes(u.mem_read(out,8)),8);value=projection(image,int(r==0x7e84),vectors[0],vectors[1]);u.mem_write(out,vectors[1].raw[:8]);ret(value)
  else:reg('xmm0',projection(image,2,vectors[0],vectors[1]));ret()
  return
 if r==0x3694:
  out=reg('rdx');C.memmove(vectors[0],bytes(u.mem_read(reg('rcx'),16)),16);native_math(image,0,vectors[2],vectors[0],vectors[1]);u.mem_write(out,vectors[2].raw[:12]);ret();return
 if r==0x2a48:
  out=reg('rcx');C.memmove(vectors[0],bytes(u.mem_read(reg('rdx'),16)),16);C.memmove(vectors[1],bytes(u.mem_read(reg('r8'),12)),12);native_math(image,1,vectors[2],vectors[0],vectors[1]);u.mem_write(out,vectors[2].raw[:12]);ret(out);return
 if r==0xf4fa0:reg('xmm0',fb(atan(image,ff(reg('xmm0')),ff(reg('xmm1')))));ret();return
 if any(lo<=r<hi for lo,hi in [(0x59c76,0x5a59b),(0xeafec,0xeb098),(0x7a508,0x7a568)]):visited.add(r);return
 state['unknown']=hex(pc);emu.emu_stop()
def fault(emu,access,address,size,value,user):state['fault']={'pc':hex(reg('rip')),'address':hex(address),'access':access};return False
u.hook_add(U.UC_HOOK_BLOCK,hook);u.hook_add(U.UC_HOOK_MEM_INVALID,fault);u.hook_add(U.UC_HOOK_CODE,hook,begin=B+0x5a59b,end=B+0x5a59b);u.hook_add(U.UC_HOOK_CODE,hook,begin=B+0x59ff5,end=B+0x59ff5)
def make(n):
 rng=random.Random(0x59c76000+n);v=bytearray(rng.randbytes(packet_size))
 def w(r,fmt,*values):write(v,B+r,fmt,*values)
 def q(r,fmt,*values):write(v,P+r,fmt,*values)
 w(0x2a64f8,'<B',n%19==0);w(0x2a66c0,'<B',n%23!=0);w(0x2a6559,'<B',n%29!=0)
 w(0x2a6e68,'<i',16 if n%13 else [-1,0,1][n//13%3]);w(0x2a6e98,'<Q',P+0x2000);w(0x2a6ea8,'<Q',P if n%7 else 0)
 ix,iy=rng.choice([0,1000,-100000]),rng.choice([0,2000,-100000]);w(0x2a64b0,'<ii',ix,iy);w(0x2a6768,'<h',rng.choice([50,100,500]) if n%17 else -1)
 w(0x2876e0,'<3f',0,0,0);w(0x2876ec,'<f',800);w(0x2876fc,'<f',600);w(0x287700,'<16f',1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1)
 w(0x2e8e68,'<14f',1600,1200,800,600,1,1,12,16,24,32,13,18,26,36);w(0x2876a0,'<ff',800,600)
 w(0x2a7aa8,'<3f',0,0,0);w(0x2a7b50,'<f',rng.choice([20,100,500,1000]));key=[0,1,0x41,0xa5,254,255,256,0xffff][n//5%8] if n%5==0 else 0x41;w(0x2a60f6,'<H',key)
 samples=[bytearray(64) for _ in range(3)];stable=bytearray(rng.randbytes(64));values=[0]*256
 if 0<key<255:
  if n%3==0:values[key]=0x8000
  elif n%3==1:
   for s in samples:s[key>>2]|=1<<((key&3)*2)
  elif n%2==0:samples[1][key>>2]|=1<<((key&3)*2)
 fill(v,B+0x5eafd0,b''.join(samples));fill(v,B+0x5eb0d0,stable);q(0x3100,'<256H',*values)
 for i in range(16):
  q(0x2000+i*8,'<Q',P+i*0x160);q(i*0x160+0x14,'<B',33 if not i or n%5==0 else 37);q(i*0x160+0x98,'<B',n%11!=0)
  x,y,z=(100,10,2000) if not i else (rng.uniform(-1500,1500),rng.uniform(-1500,1500),rng.choice([500,2000,5000,-1]))
  q(i*0x160+0x28,'<3f',ix+x,iy+y,z);angle=[0,math.pi/2,math.pi,-math.pi/2][(n+i)%4]
  if n>1024:angle=rng.uniform(-math.pi,math.pi)
  q(i*0x160+0x48,'<4f',0,0,math.sin(angle/2),math.cos(angle/2))
  for j in range(4):
   q(i*0x160+0xe8+j*8,'<Q',0x12340000+i*0x100+j*8);q(i*0x160+0x108+j*12,'<3f',x+(-80 if j%2 else 80),y+(-40 if j<2 else 40),z)
   q(i*0x160+0x138+j*4,'<f',rng.choice([20,40,100]));q(i*0x160+0x148+j*4,'<f',rng.choice([0,.1,1,2,3,-1]) if n%3==0 else 1)
   if (n+j)%31==0:q(i*0x160+0x148+j*4,'<I',0x7fc12345)
 if n>=1024:
  w(0x2876e0,'<3f',rng.uniform(-100,100),rng.uniform(-100,100),rng.uniform(-500,500));w(0x2876a0,'<ff',rng.uniform(700,900),rng.uniform(500,700));w(0x2a7aa8,'<3f',rng.uniform(-50,50),rng.uniform(-50,50),0)
  if n%3==0:w(0x287700,'<16f',0,1,0,0,1,0,0,0,0,0,1,0,10,-20,30,1)
 return v
rows=[];failures=[];calls={};selected=0;parts=0;draw_bytes=0;pairs={};started=time.monotonic()
for n in range(a.count):
 data=make(n);state.clear();state.update(calls={},keys=[])
 for address,size,off in fields:
  u.mem_write(address,bytes(data[off:off+size]))
  if address-B in [0x2876e0,0x2876ec,0x2876fc,0x287700,0x2e8e68]:C.memmove(image+address-B,bytes(data[off:off+size]),size)
 u.mem_write(D,b'\xa5'*0x4000)
 for r,v in [(0x2e7f80,D),(0x2e7f88,D+0x4000),(0x2e7f90,B+0x2e7f80),(0x10b620,T+16)]:put(B+r,'<Q',v)
 put(B+0x2e8200,'<B',0)
 for name in ['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:reg(name,0)
 for i in range(16):reg('xmm'+str(i),0)
 reg('rsp',S+0x80008);reg('rbp',S+0x60000);reg('r12',1);reg('xmm13',0x7f7fffff);reg('xmm11',fb(1));reg('eflags',0x202);reg('mxcsr',0x1f80);put(reg('rsp'),'<Q',T)
 for off,value in {-0x80:100,-0x7c:1,-0x74:2,-0x58:.5,-0x20:8,0x30:.7,0xe8:.1,0x1b8:1.8,0xa8:0,0x66a8:12}.items():put(reg('rbp')+off,'<f',value)
 for off,bits in [(-0x48,0x3c8efa35),(0xa0,0x40c90fdb)]:put(reg('rbp')+off,'<I',bits)
 put(reg('rbp')+0x80,'<4I',*[0x7fffffff]*4);put(reg('rbp')-0x70,'<4I',*[0x80000000]*4)
 problem=None
 try:u.emu_start(B+0x59c76,T,count=500000)
 except U.UcError as exc:problem=str(exc)
 expected=bytearray(data)
 for address,size,off in fields:expected[off:off+size]=u.mem_read(address,size)
 used=get(B+0x2e7f80,'<Q')-D;expected_draw=bytes(u.mem_read(D,used))
 recovered=C.create_string_buffer(bytes(data));output=C.create_string_buffer(0x5000);probe(recovered,output);actual=recovered.raw[:packet_size]
 length,event_count=struct.unpack_from('<II',output.raw);actual_draw=output.raw[8:8+length];events=list(struct.unpack_from('<'+str(event_count)+'i',output.raw,8+length))
 match=expected==actual and not problem and state.get('route')==0x5a59b and expected_draw==actual_draw and state['keys']==events
 chosen=get(P+0x3000,'<Q');part=get(P+0x3008,'<Q');selected+=bool(chosen);parts+=bool(part);draw_bytes+=length
 pair=state.get('pair');pairs[pair]=pairs.get(pair,0)+1
 rows.append({'id':n,'match':match,'vehicle':hex(chosen),'part':hex(part),'draw_bytes':length,'pair':pair,'calls':dict(state['calls'])})
 for key,value in state['calls'].items():calls[key]=calls.get(key,0)+value
 if not match:
  diffs=[]
  for address,size,off in fields:
   left,right=expected[off:off+size],actual[off:off+size]
   if left!=right:
    changed=[i for i in range(0,size,4) if left[i:i+4]!=right[i:i+4]];diffs.append({'address':hex(address),'differences':[{'offset':hex(i),'original':left[i:i+16].hex(),'recovered':right[i:i+16].hex()} for i in changed[:12]]})
  failures.append({'id':n,'state':dict(state),'error':problem,'fields':diffs,'original_draw_length':used,'recovered_draw_length':length,'recovered_keys':events})
  for name,value in [('input',data),('original',expected),('recovered',actual),('draw-original',expected_draw),('draw-recovered',actual_draw)]:(a.output/('failed-'+name+'.bin')).write_bytes(value)
  break
 if len(rows)%256==0:print(json.dumps({'cases':len(rows),'vehicles':selected,'parts':parts,'draw_bytes':draw_bytes}),flush=True)
k.VirtualFree(image,0,0x8000)
result={'status':'PASS' if not failures and len(rows)==a.count and parts and draw_bytes and len(pairs)==5 else 'FAIL','cases':len(rows),'planned':a.count,'mismatches':len(failures),'calls':calls,'vehicles':selected,'parts':parts,'draw_bytes':draw_bytes,'index_pairs':pairs,'seconds':time.monotonic()-started,'image_sha256':digest,'whole_application':False,'source_identity':{name:hashlib.sha256((Path(__file__).parent/name).read_bytes()).hexdigest() for name in ['vehicle_selection.hpp','vehicle_selection.cpp','vehicle_selection_probe.cpp','native_vehicle_selection_reference.cpp','verify_vehicle_selection.py']},'visited_blocks':sorted(map(hex,visited))}
for name,value in [('verification-vehicle-selection.json',result),('rows.json',rows),('failures.json',failures),('schema.json',fields)]:(a.output/name).write_text(json.dumps(value,indent=2)+'\n',encoding='utf-8')
print(json.dumps({k:v for k,v in result.items() if k!='visited_blocks'}),flush=True);raise SystemExit(0 if result['status']=='PASS' else 1)
