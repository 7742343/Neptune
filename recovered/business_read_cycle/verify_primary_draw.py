"""Composed primary/trajectory original-code differential. EB2 only."""
from pathlib import Path
import argparse,ctypes as C,datetime,hashlib,json,random,socket,struct,sys,time
if socket.gethostname().upper()!='PC-20260922EB2':raise SystemExit('Verified EB2 only')
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for name in ['image','probe','reference','embree','output']:p.add_argument('--'+name,type=Path,required=True)
p.add_argument('--count',type=int,default=256);p.add_argument('--start',type=int,default=0)
a=p.parse_args();a.output.mkdir(exist_ok=False);raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest();assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
B,P,S,T,D=0x140000000,0x7e000000000,0x7f000000000,0x7d000000000,0x7c000000000
lib=C.CDLL(str(a.probe));schema=lib.primary_draw_schema;schema.argtypes=[C.c_void_p];schema.restype=C.c_uint32
probe=lib.primary_draw_probe;probe.argtypes=[C.c_void_p]*6;probe.restype=None
ref=C.CDLL(str(a.reference));projection=ref.native_primary_projection;projection.argtypes=[C.c_void_p,C.c_uint32,C.c_void_p,C.c_void_p,C.c_void_p,C.c_void_p,C.c_float];projection.restype=C.c_uint32
trig=ref.native_primary_trig;trig.argtypes=[C.c_void_p,C.c_uint32,C.c_float];trig.restype=C.c_float
hit=ref.native_primary_hit;hit.argtypes=[C.c_void_p]*6;hit.restype=C.c_uint32
basis=ref.native_primary_basis;basis.argtypes=[C.c_void_p]*4;basis.restype=None
triples=(C.c_uint64*512)();number=schema(triples);fields=[tuple(triples[i*4:i*4+4]) for i in range(number)];packet_size=max(n+off for _,n,off,_ in fields)
def offset(address):
 for begin,size,off,_ in fields:
  if begin<=address<begin+size:return off+address-begin
 raise KeyError(hex(address))
def write(packet,address,fmt,*values):struct.pack_into(fmt,packet,offset(address),*values)
def fill(packet,address,value):i=offset(address);packet[i:i+len(value)]=value
k=C.WinDLL('kernel32',use_last_error=True);nt=C.WinDLL('ntdll')
k.VirtualAlloc.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32,C.c_uint32];k.VirtualAlloc.restype=C.c_void_p
k.VirtualProtect.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32,C.POINTER(C.c_uint32)];k.VirtualProtect.restype=C.c_int
k.VirtualFree.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32];k.VirtualFree.restype=C.c_int
image=k.VirtualAlloc(None,len(raw),0x3000,4);assert image;C.memmove(image,raw,len(raw));old=C.c_uint32();assert k.VirtualProtect(image,len(raw),2,C.byref(old))
for begin,length,permission in [(0x2000,0x3000,0x20),(0x7000,0x2000,0x20),(0x29000,0x1000,0x20),(0x75000,0x1000,0x20),(0xf4000,0x6000,0x20),(0x10b000,0x1000,4),(0x287000,0x1000,4),(0x2a4000,0x1000,4),(0x2e8000,0x1000,4)]:assert k.VirtualProtect(image+begin,length,permission,C.byref(old))
def ptr(v):return C.cast(v,C.c_void_p).value
def setptr(r,v):C.memmove(image+r,struct.pack('<Q',v),8)
setptr(0x10b350,ptr(nt.RtlAcquireSRWLockShared));setptr(0x10b348,ptr(nt.RtlReleaseSRWLockShared));setptr(0x2a4988,0);setptr(0x2a4990,0)
assert hashlib.sha256(a.embree.read_bytes()).hexdigest()=='8cdeabd3b0f954f527f692a15bfc73ddb473883df790781a2306f8f1df8980a3'
e=C.CDLL(str(a.embree))
def api(name,args,result):
 f=getattr(e,name);f.argtypes=args;f.restype=result;return f
new_device=api('rtcNewDevice',[C.c_char_p],C.c_void_p);release_device=api('rtcReleaseDevice',[C.c_void_p],None)
new_scene=api('rtcNewScene',[C.c_void_p],C.c_void_p);commit_scene=api('rtcCommitScene',[C.c_void_p],None);release_scene=api('rtcReleaseScene',[C.c_void_p],None)
new_geometry=api('rtcNewGeometry',[C.c_void_p,C.c_uint32],C.c_void_p);buffer=api('rtcSetNewGeometryBuffer',[C.c_void_p,C.c_uint32,C.c_uint32,C.c_uint32,C.c_size_t,C.c_size_t],C.c_void_p)
commit_geometry=api('rtcCommitGeometry',[C.c_void_p],None);attach=api('rtcAttachGeometryByID',[C.c_void_p,C.c_void_p,C.c_uint32],None);release_geometry=api('rtcReleaseGeometry',[C.c_void_p],None)
error=api('rtcGetDeviceError',[C.c_void_p],C.c_uint32);intersect=api('rtcIntersect1',[C.c_void_p,C.c_void_p,C.c_void_p],None)
set_scene=api('rtcSetGeometryInstancedScene',[C.c_void_p,C.c_void_p],None);set_transform=api('rtcSetGeometryTransform',[C.c_void_p,C.c_uint32,C.c_uint32,C.c_void_p],None)
transform=api('rtcGetGeometryTransformFromScene',[C.c_void_p,C.c_uint32,C.c_float,C.c_uint32,C.c_void_p],None)
device=new_device(b'threads=1');assert device;scenes=[];children=[]
for i in range(2):
 child=new_scene(device);tri=new_geometry(device,0);vertices=buffer(tri,1,0,0x9003,12,3);indices=buffer(tri,0,0,0x5003,12,1)
 C.memmove(vertices,struct.pack('<9f',-200000,-200000,0,200000,-200000,0,0,200000,0),36);C.memmove(indices,struct.pack('<3I',0,1,2),12)
 commit_geometry(tri);attach(child,tri,7);release_geometry(tri);commit_scene(child)
 scene=new_scene(device);inst=new_geometry(device,121);set_scene(inst,child);matrix=(C.c_float*12)(1,0,0,0,1,0,0,0,1,0,0,1000-i*1000)
 set_transform(inst,0,0x9234,matrix);commit_geometry(inst);attach(scene,inst,13+2*i);release_geometry(inst);commit_scene(scene);assert error(device)==0;scenes.append(scene);children.append(child)
setptr(0x2a4978,scenes[0]);setptr(0x2a4980,scenes[1]);setptr(0x287588,ptr(intersect));setptr(0x287520,ptr(transform))
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
for address,size in [(B,(len(raw)+4095)&~4095),(P,0x30000),(S,0x100000),(T,4096),(D,0x40000)]:u.mem_map(address,size)
u.mem_write(B,raw)
def reg(name,value=None):
 rid=getattr(X,'UC_X86_REG_'+name.upper())
 if value is None:return u.reg_read(rid)
 u.reg_write(rid,value&((1<<128)-1))
def get(address,fmt):return struct.unpack(fmt,u.mem_read(address,struct.calcsize(fmt)))[0]
def put(address,fmt,*values):u.mem_write(address,struct.pack(fmt,*values))
def ret(value=0):sp=reg('rsp');reg('rip',get(sp,'<Q'));reg('rsp',sp+8);reg('rax',value)
def fb(value):return struct.unpack('<I',struct.pack('<f',value))[0]
def ff(value):return struct.unpack('<f',struct.pack('<I',value&0xffffffff))[0]
state={};visited=set();vectors=[C.create_string_buffer(16) for _ in range(5)]
ntoff=struct.unpack_from('<I',raw,0x3c)[0];pd,sz=struct.unpack_from('<II',raw,ntoff+24+112+24);ends={b:e for b,e,_ in struct.iter_unpack('<III',raw[pd:pd+sz])}
allowed=[(0x578f8,0x59258),(0x741b4,0x741f6),(0x72a78,ends[0x72a78]),(0x7a508,0x7a568),(0x7a72c,0x7a798),(0x7a800,0x7a9a8),(0xa918c,0xa9254),(0xaa32c,0xaa416),(0xab798,0xb1510)]
def hook(emu,pc,size,user):
 r=pc-B
 if r in [0x59258,0x5925a]:state['route']=r;emu.emu_stop();return
 if r in [0x741b4,0x72a78,0x7e84,0x8084,0x42b8,0x294bc,0x75168,0xf4fc0,0xf4fe0,0x7a508,0x7a72c,0x7a800]:state['calls'][hex(r)]=state['calls'].get(hex(r),0)+1
 if r in [0x7e84,0x8084,0x42b8]:
  first,second,out_first,out_second=reg('rcx'),reg('rdx'),reg('r8'),reg('r9');C.memmove(vectors[0],bytes(u.mem_read(first,12)),12)
  if r==0x8084:
   C.memmove(vectors[1],bytes(u.mem_read(second,12)),12);C.memmove(vectors[2],bytes(u.mem_read(out_first,8)),8);C.memmove(vectors[3],bytes(u.mem_read(out_second,8)),8)
   result=projection(image,1,*vectors[:4],0);u.mem_write(out_first,vectors[2].raw[:8]);u.mem_write(out_second,vectors[3].raw[:8]);ret(result)
  elif r==0x7e84:
   C.memmove(vectors[2],bytes(u.mem_read(second,8)),8);result=projection(image,0,*vectors[:4],0);u.mem_write(second,vectors[2].raw[:8]);ret(result)
  else:
   result=projection(image,2,*vectors[:4],ff(reg('xmm1')));reg('xmm0',result);ret()
  return
 if r in [0xf4fc0,0xf4fe0]:reg('xmm0',fb(trig(image,r==0xf4fe0,ff(reg('xmm0')))));ret();return
 if r==0x75168:
  addresses=[reg(x) for x in ['rcx','rdx','r8']]
  for i,address in enumerate(addresses):C.memmove(vectors[i],bytes(u.mem_read(address,12)),12)
  basis(image,*vectors[:3]);u.mem_write(addresses[1],vectors[1].raw[:12]);u.mem_write(addresses[2],vectors[2].raw[:12]);ret();return
 if r==0x294bc:
  addresses=[reg(x) for x in ['rcx','rdx','r8','r9']]+[get(reg('rsp')+40,'<Q')]
  for i,address in enumerate(addresses):C.memmove(vectors[i],bytes(u.mem_read(address,4 if i==4 else 12)),4 if i==4 else 12)
  result=hit(image,*vectors);state['hits']+=result
  for i in range(2,5):u.mem_write(addresses[i],vectors[i].raw[:4 if i==4 else 12])
  ret(result);return
 if r==0xfee90:
  address=reg('rcx');count=0
  while get(address+count*2,'<H'):count+=1
  ret(count);return
 if r==0xf4f40:ret(reg('rax'));return
 if r==0x109620:u.mem_write(reg('rcx'),bytes([reg('rdx')&255])*reg('r8'));ret(reg('rcx'));return
 if r in [0x108f80,0x109d30,0x109df0]:u.mem_write(reg('rcx'),bytes(u.mem_read(reg('rdx'),reg('r8'))));ret(reg('rcx'));return
 if any(lo<=r<hi for lo,hi in allowed):visited.add(r);return
 state['unknown']=hex(pc);emu.emu_stop()
def fault(emu,access,address,size,value,user):state['fault']={'pc':hex(reg('rip')),'address':hex(address),'access':access,'size':size};return False
u.hook_add(U.UC_HOOK_BLOCK,hook);u.hook_add(U.UC_HOOK_MEM_INVALID,fault)
def make(n):
 rng=random.Random(0x578f8000+n);packet=bytearray(rng.randbytes(packet_size))
 def w(r,fmt,*v):write(packet,B+r,fmt,*v)
 for address,size,_,_ in fields:
  if address>=P:fill(packet,address,bytes(size))
 fill(packet,B+0x2a60e0,b'\1'*0x2a1)
 for r in [0x2a61b9,0x2a61ba,0x2a6264,0x2a6265]:w(r,'<B',rng.choice([0,1,2]))
 for r in [0x2a61c2,0x2a61c4,0x2a6262]:w(r,'<h',rng.choice([-1,0,10,100,1000,32767]))
 w(0x2a622c,'<h',rng.choice([9,12,16,20,0,-1]));w(0x2a6e70,'<Q',P);w(0x2a6e98,'<Q',P+0x7000);w(0x2a7538,'<Q',P+0x10000)
 w(0x2a6e68,'<i',[-1,0,1,8,8,8,8,8][n%8]);w(0x28eff4,'<i',0);w(0x2876c0,'<Q',500);w(0x2876c8,'<I',5);w(0x28774c,'<f',10.)
 w(0x2a64b0,'<II',1000,2000);w(0x2876e0,'<3f',0,0,0);w(0x2876ec,'<f',800);w(0x2876fc,'<f',600);w(0x287700,'<16f',1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1)
 w(0x2e8e68,'<14f',1600,1200,800,600,rng.choice([.5,1,2]),rng.choice([.75,1,1.5]),12,16,24,32,13,18,26,36)
 w(0x2a7aa8,'<3f',0,0,0);w(0x2a7b58,'<9I',*[rng.getrandbits(32) for _ in range(9)])
 w(0x2a75a4,'<B',n%7==0);w(0x2a64f8,'<B',n%11==0);w(0x20ad59,'<B',n%13!=0)
 w(0x2a49c0,'<B',n%5!=0);w(0x2a49c1,'<B',n%17!=0);w(0x2a49c2,'<B',n%19!=0);w(0x2a49e0,'<3f',0,0,0)
 w(0x2c1700,'<I',5 if n%4 else 4);w(0x2c1704,'<I',[0,1,0x7ffffffe,0x7fffffff,0xfffffffe,0xffffffff][n%6] if n>=256 else n%6);fill(packet,B+0x2a7b80,bytes(0x19b8*16))
 used=set();overflow=64;nodes=[]
 for i in range(8):
  address=0x100000+i*16;idx=(((address>>3)*0xfffffff97f4a7c15)&((1<<64)-1))>>32&63
  if idx in used:
   tail=idx
   while struct.unpack_from('<Q',packet,offset(P+tail*0x160+0x158))[0]:tail=(struct.unpack_from('<Q',packet,offset(P+tail*0x160+0x158))[0]-P)//0x160
   write(packet,P+tail*0x160+0x158,'<Q',P+overflow*0x160);idx=overflow;overflow+=1
  used.add(idx);node=P+idx*0x160;nodes.append(node);write(packet,P+0x7000+i*8,'<Q',node)
  kind=37 if n%3 else [30,31,32,33,34,35,36,37][i]
  key=i+1;write(packet,node,'<QI',address,key);write(packet,node+0x14,'<BB',kind,(n+i)%5!=0)
  active=(n+i)%3!=0;write(packet,node+0x19,'<BB',active,1);write(packet,node+0x1d,'<B',(n+i)%7==0);write(packet,node+0x20,'<f',rng.choice([0,.01,.05,.2,1.8,4,8]))
  write(packet,node+0x28,'<3f',1000+rng.uniform(-400,400),2000+rng.uniform(-400,400),rng.choice([100,1000,2000,-1]));write(packet,node+0x40,'<Q',500 if (n+i)%5 else 499)
  cat=P+0x10000+key*48;name=P+0x20000+i*64;write(packet,cat,'<IBBHIII',key,1,kind,[(2),(4),(6),(0)][(n+i)%4],0 if (n+i)%3 else 0xff123456,rng.choice([0,100,1000]),rng.choice([0,3,8,20]));fill(packet,name,('Entry'+str(i)+'\0').encode('utf-16le'));write(packet,cat+24,'<QQQ',name,B+0x2a626c,0)
  cache=B+0x2a7b80+i*0x19b8;write(packet,cache,'<Q',address if (n+i)%8 else 0x900000+i);write(packet,cache+0x1f0,'<i',i-4)
  if kind!=37:continue
  scenario=(n//8+i)%11
  rotation=(n+i)%30 if n>=256 else 0
  count=30 if scenario>=2 else 1;write(packet,cache+0x1e8,'<iii',count,rotation if count==30 else 1,i-4)
  ox,oy,oz=1000+100*i,2000+50*i,30000. if scenario==10 else 3000.;spacing=1 if scenario==2 else 100
  quad=.0002 if scenario==4 else -.0002
  for j in range(30):
   x=j*spacing;y=j*spacing*.3;z=oz+.1*x+quad*x*x
   if scenario==3:x=y=0;z=oz+j*100
   if scenario==5:z+=(-1 if j%2 else 1)*1000
   slot=(j+rotation)%30 if count==30 else j
   write(packet,cache+8+slot*12,'<3f',ox+x,oy+y,z);write(packet,cache+0x170+slot*4,'<f',9.4+j*.02)
  if scenario==1:write(packet,cache+0x170,'<f',8.)
  if scenario>=2:
   current=struct.unpack_from('<3f',packet,offset(cache+8+((29+rotation)%30)*12));write(packet,node+0x28,'<3f',*current)
   write(packet,node+0x19,'<BB',1,1);write(packet,node+0x1d,'<B',0);write(packet,cat+6,'<H',6);write(packet,cat+12,'<I',50 if scenario==10 else 1000)
  if 6<=scenario<=8:
   write(packet,cache+0x1f4,'<3f',ox,oy,oz);write(packet,cache+0x200,'<4f',1,0,.1,-.0002);write(packet,cache+0x210,'<B',1)
   write(packet,cache+0x21c,'<f',5000 if scenario!=8 else 0);write(packet,cache+0x220,'<3f',ox+5000,oy,1000);write(packet,cache+0x22c,'<3f',0,0,1)
   for j in range(6):write(packet,cache+0x238+j*12,'<3f',ox+3000+j*200,oy,1500-j*100)
   write(packet,cache+0x19a8,'<iff',6,3000,200)
 if n>=256:
  for i in range(8):write(packet,B+0x2a7b80+i*0x19b8+0x214,'<i',[0,28,29,0x7fffffff][(n+i)%4])
  if n%4==1:
   for i in range(8,16):
    write(packet,B+0x2a7b80+i*0x19b8,'<Q',0x700000+i*16)
    write(packet,B+0x2a7b80+i*0x19b8+0x1f0,'<i',-100+i)
 return packet
start=time.monotonic();rows=[];failures=[];totals={};draw_bytes=0;total_hits=0;fit_outcomes={}
for index in range(a.start,a.start+a.count):
 packet=make(index);state.clear();state.update(calls={},hits=0)
 for address,size,off,_ in fields:u.mem_write(address,bytes(packet[off:off+size]))
 for r,length in [(0x2876e0,0x90),(0x2e8e68,56),(0x2a49c0,0x30)]:C.memmove(image+r,bytes(u.mem_read(B+r,length)),length)
 u.mem_write(D,b'\xa5'*0x40000)
 for r,v in [(0x2e7f80,D),(0x2e7f88,D+0x40000),(0x2e7f90,B+0x2e7f80)]:put(B+r,'<Q',v)
 put(B+0x2e8200,'<B',0)
 for name in ['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:reg(name,0)
 for i in range(16):reg('xmm'+str(i),0)
 reg('rsp',S+0x80008);reg('rbp',S+0x60000);reg('r12',1);reg('eflags',0x202);reg('mxcsr',0x1f80);reg('xmm10',0);reg('xmm14',fb(1));put(reg('rsp'),'<Q',T)
 constants={-0x80:100,-0x7c:1,-0x78:3,-0x60:1.2,-0x5c:1000,-0x58:.5,-0x10:4,0x30:.7,0x68:20,0x70:100000,0x90:.016,0x98:5,0x9c:6,0xa0:6.2831855,0xa4:2.2,0xb4:.05,0x118:.35,0x148:200,0x1a8:.0001,0x1ac:150,0x22c:300,0x66a8:12}
 for off,value in constants.items():put(reg('rbp')+off,'<f',value)
 put(reg('rbp')-0x70,'<4I',*[0x80000000]*4)
 error_text=None
 try:u.emu_start(B+0x578f8,T,count=12000000)
 except U.UcError as exc:error_text=str(exc)
 expected=bytearray(packet)
 for address,size,off,out in fields:
  if out:expected[off:off+size]=u.mem_read(address,size)
 used=get(B+0x2e7f80,'<Q')-D;expected_draw=bytes(u.mem_read(D,used))
 for i in range(16):
  q=B+0x2a7b80+i*0x19b8
  if get(q+0x214,'<i')>struct.unpack_from('<i',packet,offset(q+0x214))[0]:
   outcome='valid_hit' if get(q+0x210,'<B') and get(q+0x21c,'<f')>0 else 'valid_nohit' if get(q+0x210,'<B') else 'reason_'+str(get(q+0x218,'<i'))
   fit_outcomes[outcome]=fit_outcomes.get(outcome,0)+1
 actual=C.create_string_buffer(bytes(packet));output=C.create_string_buffer(0x40004);probe(actual,output,*scenes,ptr(intersect),ptr(transform));observed=actual.raw[:packet_size];length=struct.unpack_from('<I',output.raw)[0];actual_draw=output.raw[4:4+length]
 match=state.get('route') in [0x59258,0x5925a] and not error_text and expected==observed and expected_draw==actual_draw
 rows.append({'id':index,'match':bool(match),'draw_bytes':length,'calls':dict(state['calls']),'hits':state['hits']})
 for name,count in state['calls'].items():totals[name]=totals.get(name,0)+count
 draw_bytes+=length;total_hits+=state['hits']
 if not match:
  differences=[]
  for address,size,off,out in fields:
   left,right=expected[off:off+size],observed[off:off+size]
   if left!=right:
    changed=[i for i in range(0,size,4) if left[i:i+4]!=right[i:i+4]]
    differences.append({'address':hex(address),'differences':[{'offset':hex(i),'original':left[i:i+16].hex(),'recovered':right[i:i+16].hex()} for i in changed[:20]]})
  first=[i for i,(x,y) in enumerate(zip(expected_draw,actual_draw)) if x!=y]
  failures.append({'id':index,'state':dict(state),'error':error_text,'fields':differences,'original_draw_length':len(expected_draw),'recovered_draw_length':length,'first_draw_differences':[{'offset':i,'original':expected_draw[max(0,i-8):i+24].hex(),'recovered':actual_draw[max(0,i-8):i+24].hex()} for i in first[:10]]})
  for name,data in [('failed-input.bin',packet),('failed-owners-original.bin',expected),('failed-owners-recovered.bin',observed),('failed-draw-original.bin',expected_draw),('failed-draw-recovered.bin',actual_draw)]:(a.output/name).write_bytes(data)
  break
 if len(rows)%32==0:print(json.dumps({'cases':len(rows),'mismatches':len(failures),'draw_bytes':draw_bytes,'actual_hits':total_hits}),flush=True)
device_error=error(device)
for scene in scenes+children:release_scene(scene)
release_device(device);k.VirtualFree(image,0,0x8000)
result={'status':'PASS' if not failures and len(rows)==a.count and device_error==0 else 'FAIL','start':a.start,'cases':len(rows),'planned':a.count,'mismatches':len(failures),'calls':totals,'draw_bytes':draw_bytes,'actual_hits':total_hits,'fit_outcomes':fit_outcomes,'embree_device_error':device_error,'seconds':time.monotonic()-start,'image_sha256':digest,'oracle':'original 578F8..59258 and original cached catalog/primary/formatter/draw under Unicorn, real original CPU math/projection/Embree instance hit','whole_application':False,'real_game_or_dma':False,'source_identity':{name:hashlib.sha256((Path(__file__).parent/name).read_bytes()).hexdigest() for name in ['primary_draw.hpp','primary_draw.cpp','projectile_geometry.hpp','projectile_geometry.cpp','primary_draw_probe.cpp','native_primary_reference.cpp','verify_primary_draw.py']},'visited_blocks':sorted(map(hex,visited))}
for name,value in [('verification-primary-draw.json',result),('runs.json',rows),('failures.json',failures),('schema.json',fields)]:
 (a.output/name).write_text(json.dumps(value,indent=2)+'\n',encoding='utf-8')
print(json.dumps({k:v for k,v in result.items() if k!='visited_blocks'}),flush=True);raise SystemExit(0 if result['status']=='PASS' else 1)
