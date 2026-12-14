"""EB2 original 28588 against C++; native format/draw/cache instructions execute.
Embree result and projection services are declared test boundaries; the real
Embree ray core has separate native-CPU evidence. Recovered writes are Win32.
"""
from pathlib import Path
import argparse,ctypes as C,datetime,hashlib,json,random,socket,struct,sys,time
if socket.gethostname().upper()!='PC-20260922EB2':raise SystemExit('Verified EB2 only')
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for name in ['image','probe','output']:p.add_argument('--'+name,type=Path,required=True)
p.add_argument('--count',type=int,default=512)
p.add_argument('--mode',type=int,default=0)
p.add_argument('--local-policy',action='store_true',help='Explicitly omit only original 285C4..285DA server gate in the oracle; do not set a success byte')
a=p.parse_args();a.output.mkdir(exist_ok=False);directory=a.output/'obj';directory.mkdir();raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
assert raw[0x285c4:0x285da].hex()=='8a05b9f0250084c0750c668935ecc32700e9c40b0000'
B,H,P,S,T,D=0x140000000,0x7c000000000,0x7d000000000,0x7e000000000,0x7f000000000,0x7b000000000
lib=C.CDLL(str(a.probe));schema=lib.geometry_publication_schema;probe=lib.geometry_publication_probe
schema.argtypes=[C.c_void_p];schema.restype=C.c_uint32;probe.argtypes=[C.c_void_p,C.c_char_p,C.c_void_p];probe.restype=C.c_uint32
buffer=(C.c_uint64*512)();n=schema(buffer);fields=[tuple(buffer[i*4:i*4+4]) for i in range(n)];packet_size=max(off+size for _,size,off,_ in fields)
def offset(address):
 for start,size,off,_ in fields:
  if start<=address<start+size:return off+address-start
 raise KeyError(hex(address))
def write(packet,address,fmt,*v):struct.pack_into(fmt,packet,offset(address),*v)
def read(packet,address,fmt):return struct.unpack_from(fmt,packet,offset(address))[0]
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
for addr,size in [(B,(len(raw)+4095)&~4095),(H,0x200000),(P,0x10000),(S,0x100000),(T,4096),(D,0x10000)]:u.mem_map(addr,size)
u.mem_write(B,raw)
def reg(name,value=None):
 r=getattr(X,'UC_X86_REG_'+name.upper())
 if value is None:return u.reg_read(r)
 u.reg_write(r,value)
def get(addr,fmt):return struct.unpack(fmt,u.mem_read(addr,struct.calcsize(fmt)))[0]
def put(addr,fmt,*v):u.mem_write(addr,struct.pack(fmt,*v))
def ret(value=0):sp=reg('rsp');reg('rip',get(sp,'<Q'));reg('rsp',sp+8);reg('rax',value)
def string(addr,wide=False):
 step=2 if wide else 1;out=bytearray()
 for i in range(8192):
  v=bytes(u.mem_read(addr+i*step,step));out+=v
  if v==b'\0'*step:return bytes(out)
 raise AssertionError('unterminated string')
def fnv(value,count):
 h=0xcbf29ce484222325
 for x in value.to_bytes(count,'little'):h=((h^x)*0x100000001b3)&0xffffffffffffffff
 return h
def table(addr,head,node,key,kind,present):
 bucket=head+0x20;u.mem_write(bucket,struct.pack('<16Q',*[head]*16));put(addr,'<fIQQQQQQQ',1.,0,head,int(present),bucket,bucket+128,bucket+128,7,8)
 put(head,'<QQ',node if present else head,node if present else head)
 if not present:return
 put(node,'<QQ',head,head)
 if kind==2:h=(fnv(key[1],8)<<16)^fnv(key[0],8)
 else:h=fnv(key,4 if kind==0 else 8)
 put(bucket+(h&7)*16,'<QQ',node,node)
state={};visited=set()
nt=struct.unpack_from('<I',raw,0x3c)[0];pd,sz=struct.unpack_from('<II',raw,nt+24+112+24);ends={b:e for b,e,_ in struct.iter_unpack('<III',raw[pd:pd+sz])}
routines=[0x28588,0x257c4,0x30fdc,0x23570,0x28054,0x28164,0x20d88,0x20db8,0x20fcc,0x213dc,0x1fa04,0x23c8c,0x25918,0x7a568,0x7a800,0x1a3c4,0x1a368,0x1ddc4]
allowed=[(r,ends.get(r,r+0x100)) for r in routines]+[(0xa918c,0xa9254),(0xaa32c,0xaa416),(0xf4f40,0xf4fc0),(0xab798,0xb1510)]
allowed.append((0x56236,0x56396))
def emit(kind,data):state['events']+=struct.pack('<II',kind,len(data))+data
def hook(emu,pc,size,user):
 r=pc-B
 if r==0x285c4 and state.get('skip_server_gate'):
  reg('rip',B+0x285da);return
 if pc==T:state['returned']=True;emu.emu_stop();return
 if a.mode and r in [0x56396,0x6715c]:put(P+0x74,'<I',r);state['returned']=True;emu.emu_stop();return
 if r==0x1ddc4:emit(6,b'')
 if pc in [T+16,T+32,T+48,T+64]:ret();return
 if pc==T+80:
  scene=reg('rcx')-0x1000;ray=reg('rdx');emit(1,struct.pack('<I',scene)+u.mem_read(ray,96));fixture=P+0x1800+scene*0x2000
  u.mem_write(ray+32,bytes(u.mem_read(fixture+32,4)));u.mem_write(ray+48,bytes(u.mem_read(fixture+48,48)));ret();return
 if pc==T+96:emit(2,u.mem_read(reg('rcx'),12));u.mem_write(reg('rdx'),bytes(u.mem_read(reg('rcx'),8)));ret();return
 if r in [0xf514c,0xb46f0]:
  n=reg('rcx');off=(state['heap']+15)&~15;state['heap']=off+n;assert state['heap']<=0x200000;u.mem_write(H+off,b'\xa5'*n);ret(H+off);return
 if r==0xf4f40:ret(reg('rax'));return
 if r in [0xb4dd4,0xf5188]:ret();return
 if r==0x109620:u.mem_write(reg('rcx'),bytes([reg('rdx')&255])*reg('r8'));ret(reg('rcx'));return
 if r in [0x108f80,0x109d30,0x109df0]:u.mem_write(reg('rcx'),bytes(u.mem_read(reg('rdx'),reg('r8'))));ret(reg('rcx'));return
 if r==0xb4d04:
  path=string(reg('rcx'));data=bytes(u.mem_read(reg('rdx'),reg('r8')&0xffffffff));emit(3,path+data);Path(path[:-1].decode()).write_bytes(data);state['files'].append((path[:-1].decode(),data));ret(1);return
 if any(lo<=r<hi for lo,hi in allowed):visited.add(r);return
 state['unknown']=hex(pc);emu.emu_stop()
def fault(emu,access,address,size,value,user):state['fault']={'pc':hex(reg('rip')),'address':hex(address),'size':size,'access':access};return False
u.hook_add(U.UC_HOOK_BLOCK,hook);u.hook_add(U.UC_HOOK_MEM_INVALID,fault)
maps=[[0x2a4b60,0x2a4c20,0x2a4b20,0x2a4aa0],[0x2a4be0,0x2a4ce0,0x2a4ae0,0x2a4ca0]]
def original(packet,local_policy=True):
 state.clear();state.update(heap=0,returned=False,events=bytearray(),files=[],skip_server_gate=local_policy and a.local_policy)
 for address,size,off,_ in fields:u.mem_write(address,bytes(packet[off:off+size]))
 for scene in range(2):
  start=P+0x1000+scene*0x2000;present=get(P+0x44+scene*4,'<I');nodes=[start,start+0x100,start+0x200,start+0x400]
  keys=[get(start+0x10,'<I'),(get(start+0x110,'<Q'),get(start+0x118,'<Q')),get(start+0x210,'<Q'),get(start+0x410,'<Q')]
  for j in range(4):table(B+maps[scene][j],P+0x8000+scene*0x1000+j*0x100,nodes[j],keys[j],[0,2,1,1][j],bool(present&(1<<j)))
  put(start+0x420,'<Q',start+0x600);put(start+0x4a8,'<Q',start+0x700)
 for r,value in [(0x2a4978,0x1000),(0x2a4980,0x1001),(0x2a4988,0),(0x2a4990,0),(0x10b350,T+16),(0x10b348,T+32),(0x10b198,T+48),(0x10b1a0,T+64),(0x287588,T+80),(0x2a4968,T+96),(0x28f010,P+0xa000),(0x2e7ff8,0),(0x2e7f80,D),(0x2e7f88,D+0x10000),(0x2e7f90,B+0x2e7f80)]:put(B+r,'<Q',value)
 put(B+0x2e8200,'<B',0);u.mem_write(P+0xa000,str(directory).encode()+b'\0');u.mem_write(D,b'\xa5'*0x10000)
 for name in ['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:reg(name,0)
 for i in range(16):reg('xmm'+str(i),0)
 reg('rcx',get(P,'<Q'));reg('rdx',get(P+8,'<Q'));reg('r8',P+0x10);reg('r9',P+0x20);reg('rsp',S+0x80008);reg('eflags',0x202);reg('mxcsr',0x1f80)
 put(reg('rsp'),'<Q',T);put(reg('rsp')+0x28,'<QQQ',P+0x30,get(P+0x40,'<B'),get(P+0x41,'<B'))
 if a.mode:reg('rbp',S+0x70000);reg('r12',1)
 u.emu_start(B+(0x56236 if a.mode else 0x28588),0,count=5000000);assert state['returned'],state
 for i in range(2):put(P+0x50+i*16,'<QQ',get(B+maps[i][1]+0x10,'<Q'),get(B+maps[i][2]+0x10,'<Q'))
 emit(4,u.mem_read(D,get(B+0x2e7f80,'<Q')-D));head=get(B+0x2e7ff8,'<Q')
 while head:emit(5,u.mem_read(get(head,'<Q'),get(head+8,'<I')));head=get(head+0x48,'<Q')
 out=bytearray(packet)
 for address,size,off,is_output in fields:
  if is_output:out[off:off+size]=u.mem_read(address,size)
 return out,bytes(state['events'])
def make(index):
 rng=random.Random(0x28588+index);packet=bytearray(rng.randbytes(packet_size))
 def w(r,f,*v):write(packet,B+r,f,*v)
 w(0x2a49c0,'<B',index%32!=0);w(0x2a49c1,'<B',index%32!=1);w(0x287683,'<B',index%32!=2);w(0x28eff1,'<B',index%32!=3);w(0x2a49c4,'<B',index%32!=4);w(0x2a49c3,'<B',index%3!=0)
 w(0x2a4a98,'<f',[1,100,10000,1000000][index%4]);w(0x2e8e70,'<2f',960,540);w(0x2e8e88,'<f',18.)
 write(packet,P+0x70,'<I',a.mode);w(0x2a7570,'<Q',B+0x2a7540);w(0x2968a8,'<I',0);w(0x29f957,'<B',index%5==0)
 w(0x2a61a6,'<h',[-32768,-1,0,1,2,99,1000,32767][index%8]);w(0x20ad40,'<B',index%3==0);w(0x2a754c,'<I',[0,20,1][index%3])
 w(0x2a64b0,'<II',*[rng.choice([0,1,0xffffffff,0x7fffffff,0x80000000,rng.getrandbits(32)]) for _ in range(2)])
 w(0x2876e0,'<3f',*[rng.uniform(-20,20) for _ in range(3)]);w(0x287760,'<3f',*[rng.uniform(-1,1) for _ in range(3)])
 for r in [0x10,0x20,0x30]:write(packet,P+r,'<3f',*[rng.uniform(-20,20) for _ in range(3)])
 if index%32==5:write(packet,P+0x10,'<3f',-1,-1,-0.)
 if index%32==6:write(packet,P+0x30,'<3f',0,0,0)
 for scene in range(2):
  start=P+0x1000+scene*0x2000;body=0x150000+scene*0x100;shape=0x250000+scene*0x100;mesh=0x350000+scene*0x100;key=10+scene
  mask=15
  if index%16 in [7,8,9,10]:mask^=1<<(index%16-7)
  write(packet,P+0x44+scene*4,'<I',mask)
  write(packet,start+0x10,'<I',key);write(packet,start+0x18,'<QQ',body,shape);write(packet,start+0x110,'<QQ',body,shape);write(packet,start+0x210,'<Q',shape);write(packet,start+0x410,'<Q',mesh)
  write(packet,start+0x13c,'<12f',*[rng.uniform(-3,3) for _ in range(12)])
  write(packet,start+0x298,'<i',5 if index%32!=11 else 4);write(packet,start+0x29c,'<3f',*[rng.uniform(-2,2) for _ in range(3)]);write(packet,start+0x2d0,'<Q',mesh)
  count=[0,1,3,4,7,8][index%6];write(packet,start+0x428,'<I',count);write(packet,start+0x4b0,'<I',[0,1,2,3,6,24][index%6])
  write(packet,start+0x600,'<24f',*[rng.uniform(-10000,10000) for _ in range(24)]);write(packet,start+0x700,'<24I',*[rng.randrange(max(count,1)) for _ in range(24)])
  write(packet,start+0x820,'<f',rng.uniform(0,1));write(packet,start+0x83c,'<2f',rng.uniform(0,1),rng.uniform(0,1));write(packet,start+0x844,'<I',rng.randrange(100))
  hit=(index%4==0 or (index%4==1 and scene==0) or (index%4==2 and scene==1))
  write(packet,start+0x848,'<II',100+scene if hit else 0xffffffff,key if index%32!=12 else key+5)
 return packet
start=time.monotonic();rows=[];failures=[];files=0;draws=0;policy_deltas=[];server_byte_preserved=0
for index in range(a.count):
 packet=make(index);error=None
 if a.local_policy:
  # Include all original validity/origin/disabled gates with NO server grant.
  write(packet,B+0x287683,'<B',0)
  baseline,baseline_events=original(packet,False)
 try:expected,expected_events=original(packet)
 except (AssertionError,U.UcError) as exc:error=str(exc);expected=bytearray();expected_events=b''
 actual=C.create_string_buffer(bytes(packet));events=C.create_string_buffer(0x20000);length=probe(actual,str(directory).encode(),events);observed=actual.raw[:packet_size];actual_events=events.raw[:length]
 if a.local_policy:
  assert read(observed,B+0x287683,'<B')==0, 'No fabricated server-response byte'
  server_byte_preserved+=1
  if baseline!=expected or baseline_events!=expected_events:policy_deltas.append(index)
 file_match=all(Path(path).read_bytes()==data for path,data in state.get('files',[]));files+=len(state.get('files',[]));match=not error and expected==observed and expected_events==actual_events and file_match
 rows.append({'id':index,'match':match,'events_bytes':length,'files':len(state.get('files',[]))});draws+=int(length>8)
 if not match:
  differences=[{'offset':hex(i),'original':expected[i:i+16].hex(),'recovered':observed[i:i+16].hex()} for i,(x,y) in enumerate(zip(expected,observed)) if x!=y]
  evdiff=[i for i,(x,y) in enumerate(zip(expected_events,actual_events)) if x!=y]
  failures.append({'id':index,'error':error,'unknown':state.get('unknown'),'fault':state.get('fault'),'fields':differences[:16],'events_first':evdiff[:20],'original_events_length':len(expected_events),'recovered_events_length':len(actual_events),'file_match':file_match})
  for name,data in [('failed-input.bin',packet),('failed-events-original.bin',expected_events),('failed-events-recovered.bin',actual_events)]: (a.output/name).write_bytes(data)
  break
 if (index+1)%128==0:print(json.dumps({'cases':index+1,'mismatches':len(failures),'actual_obj_writes':files}),flush=True)
result={'status':'PASS' if not failures and len(rows)==a.count else 'FAIL','mode':a.mode,'cases':len(rows),'planned':a.count,'mismatches':len(failures),'actual_obj_writes':files,'seconds':time.monotonic()-start,'vm':socket.gethostname(),'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'original_native_cache_format_draw_executed':True,'recovered_real_file_message_draw_consumers':True,'boundaries':['allocator memory and stack-probe primitives','critical/SRW lock imports','rtcIntersect1 recorded-hit fixture','2A4968 projection argument/output fixture','original B4D04 file output'],'whole_application':False,'real_game_or_dma':False,'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'visited':sorted(map(hex,visited))}
result.update(local_policy=a.local_policy,original_server_gate_omitted='285C4..285DA' if a.local_policy else None,
              original_no_grant_policy_differences=len(policy_deltas),server_byte_untouched_cases=server_byte_preserved)
for name,value in [('verification-geometry-publication.json',result),('runs.json',rows),('failures.json',failures),('schema.json',fields),('policy-deltas.json',policy_deltas)]: (a.output/name).write_text(json.dumps(value,indent=2)+'\n',encoding='utf-8')
print(json.dumps({k:v for k,v in result.items() if k!='visited'}),flush=True);raise SystemExit(0 if result['status']=='PASS' else 1)
