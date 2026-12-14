"""EB2-only original-instruction differential device movement/reconnect tests.

Hardware callbacks, Win32 APIs, thread scheduling and notification enqueue are
explicit input boundaries. This neither simulates a connected device nor tests
physical hardware. Original trig/formatter/status/reset/retry bodies execute.
"""
import argparse,collections,ctypes as C,datetime,hashlib,json,pathlib,random,socket,struct,sys
assert socket.gethostname().upper()=='PC-20260922EB2'
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for name in ['image','probe','output']:p.add_argument('--'+name,type=pathlib.Path,required=True)
p.add_argument('--suite',choices=['status','runtime'],required=True)
a=p.parse_args();a.output.mkdir(exist_ok=False);raw=a.image.read_bytes()
digest=hashlib.sha256(raw).hexdigest();assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
base,stack,trap=0x140000000,0x7f000000000,0x7d000000000
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
for address,size in [(base,(len(raw)+4095)&~4095),(stack,0x100000),(trap,4096)]:u.mem_map(address,size)
u.mem_write(base,raw);u.mem_write(trap,b'\xcc'*4096)
nt=struct.unpack_from('<I',raw,0x3c)[0];pd,sz=struct.unpack_from('<II',raw,nt+24+112+24)
ranges={s:e for s,e,_ in struct.iter_unpack('<III',raw[pd:pd+sz])}
starts=[0x892c,0xb5a8,0xb69c,0xb57c,0xb718,0xb748,0xb778,0xb7a8,0xb7e8,0xb81c,0xb8ec,0xac04,0x9534,0xad968,0xf68e0,0xf79c0,0xf5f70,0xf7080,0xf9280,0xf92f0]
allowed=[(s,ranges[s]) for s in starts]+[(0xb1d8,0xb23b),(0xb370,0xb376),(0xc3c4,0xc3c7),(0xf4fc0,0xf4fd2),(0xf4fe0,0xf4ff2),(0xaba88,0xabd6a),(0xabe94,0xabfd8),(0xac0b8,0xac1a8),(0xac290,0xac380),(0xac444,0xac524),(0xb0cd8,0xb1510)]
events=[];unknown=[];returned=False;case={};counts={};path='';path_count=0
entry_counts=collections.Counter();entry_starts={lo for lo,hi in allowed}
def reg(name):return u.reg_read(getattr(X,'UC_X86_REG_'+name.upper()))
def setreg(name,value):u.reg_write(getattr(X,'UC_X86_REG_'+name.upper()),value)
def pack(rva,fmt,*values):u.mem_write(base+rva,struct.pack(fmt,*values))
def read(rva,fmt):return struct.unpack(fmt,u.mem_read(base+rva,struct.calcsize(fmt)))[0]
def signed(v):return C.c_int32(v).value
def ret(value=0):
 sp=reg('rsp');dest=struct.unpack('<Q',u.mem_read(sp,8))[0];setreg('rax',value&((1<<64)-1));setreg('rsp',sp+8);setreg('rip',dest)
def wide(pointer):
 data=bytearray()
 for i in range(2048):
  q=bytes(u.mem_read(pointer+i*2,2))
  if q==b'\0\0':return data.hex()
  data+=q
 raise AssertionError(hex(pointer))
def dispatch_reset():return list(struct.unpack('<7Q',u.mem_read(base+0x28dcb8,56)))==[base+0xb370]+[base+0xc3c4]*6
def snapshot():return ':'.join(map(str,[read(0x28dc94,'H'),read(0x28e200,'Q'),read(0x28dcf0,'Q'),read(0x28dc93,'B'),read(0x28dc92,'B'),int(dispatch_reset())]))
tables=[(0x11eb70,0),(0x112b70,0),(0x113080,0),(0x110fb0,0),(0x1118b0,2),(0x111de0,1),(0x1121d0,1),(0x1125a0,0)]
toast_args={pointer:count for rva,count in tables for pointer in struct.unpack_from('<13Q',raw,rva)}
def next_value(kind):
 n=counts[kind];counts[kind]+=1
 if kind=='check':return case['check_failure'] if n==case['check_fail_at'] else case['check_default']
 if kind=='move':return case['move_failure'] if n==case['move_fail_at'] else case['move_default']
 return case[kind+'_values'][n]
def code(uc,pc,size,_):
 global returned,path,path_count
 rva=pc-base
 if rva in entry_starts:entry_counts[hex(rva)]+=1
 if pc==trap:returned=True;uc.emu_stop();return
 if case['mode']==1 and rva==0x8b1d:
  path_count=reg('rdi');path=bytes(uc.mem_read(reg('rsp')+0x30,path_count*2)).hex();returned=True;uc.emu_stop();return
 if pc==trap+0x10:
  result=next_value('check');events.append(f"check:{reg('rcx')&255}:{result}");ret(result);return
 if pc in [trap+0x20,trap+0x30,trap+0x40,trap+0x50]:
  x,y=reg('rcx')&65535,reg('rdx')&65535
  if pc!=trap+0x20:
   name={trap+0x30:'c8',trap+0x40:'d0',trap+0x50:'e0'}[pc];x&=65535 if name=='e0' else 255;y=0;events.append(f'{name}:{x}')
  result=next_value('move');events.append(f'move:{x}:{y}:{result}');ret(result);return
 if pc==trap+0x60:
  result=next_value('reconnect');events.append(f'reconnect:{result}')
  if result>=0 and case['replacement']:pack(0x28dcc0,'Q',trap+0x70)
  ret(result);return
 if pc==trap+0x70:events.append(f"replacement:{reg('rcx')&65535}:{reg('rdx')&65535}");ret(7);return
 if pc==trap+0x80:
  value=next_value('counter');uc.mem_write(reg('rcx'),struct.pack('<Q',value));events.append(f'counter:{value}');ret(1);return
 if pc==trap+0x90:events.append(f"sleep:{reg('rcx')&0xffffffff}:"+snapshot());ret();return
 if pc==trap+0xa0:events.append(f"close:{reg('rcx')}:{read(0x28dc87,'B')}:"+snapshot());ret(0);return
 if pc==trap+0xb0:events.append(f"socket:{reg('rcx')}:"+snapshot());ret(-1);return
 if pc==trap+0xc0:
  assert reg('rdx')==base+0x28e1e0;events.append(f"cancel:{reg('rcx')}:{read(0x28dc87,'B')}");ret(0);return
 if pc==trap+0xd0:
  assert reg('rdx')==base+0x28e1e0;value=struct.unpack('<I',uc.mem_read(reg('r8'),4))[0];events.append(f"overlapped:{reg('rcx')}:{value}:{reg('r9')&0xffffffff}");uc.mem_write(reg('r8'),struct.pack('<I',123));ret(0);return
 if rva==0xb2308:
  entry,parameter=reg('r8'),reg('r9');assert reg('rcx')==reg('rdx')==0
  # _beginthreadex initflag is a DWORD, followed by an eight-byte pointer.
  assert struct.unpack('<I',uc.mem_read(reg('rsp')+0x28,4))[0]==0
  assert struct.unpack('<Q',uc.mem_read(reg('rsp')+0x30,8))[0]==0
  if entry==base+0x8428:assert parameter==0;kind='movement'
  else:assert entry==base+0xb8ec and parameter==trap+0x60;kind='reconnect'
  events.append('launch:'+kind+':'+snapshot());ret(case['thread_handle']);return
 if rva==0xa77a0:
  pointer=reg('rcx');count=toast_args[pointer];args=[reg('rdx')&0xffffffff,reg('r8')&0xffffffff][:count]
  events.append('toast:'+wide(pointer)+''.join(':'+str(arg) for arg in args))
  if pointer==struct.unpack_from('<Q',raw,0x112b70+case['language']*8)[0]:pack(0x28dcf0,'Q',read(0x28dcf0,'Q')|case['race_bits'])
  ret();return
 if not any(lo<=rva<hi for lo,hi in allowed):unknown.append(hex(rva));uc.emu_stop()
u.hook_add(U.UC_HOOK_CODE,code)
def invoke(rva,args=()):
 global returned,unknown
 returned=False;unknown=[];sp=stack+0x80008
 for name in ['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:setreg(name,0)
 for n in range(16):setreg('xmm'+str(n),0)
 for name,v in zip(['rcx','rdx','r8','r9'],args):setreg(name,v&((1<<64)-1))
 setreg('rsp',sp);setreg('eflags',0x202);setreg('mxcsr',0x1f80);u.mem_write(sp,struct.pack('<Q',trap)+b'\0'*128)
 u.emu_start(base+rva,0,count=2000000)
 assert returned and not unknown,(case['id'],unknown,hex(reg('rip')))
 return reg('rax')
def original(c):
 global events,case,counts,path,path_count
 case=c;events=[];counts={key:0 for key in ['check','move','reconnect','counter']};path='';path_count=0
 pack(0x28dc92,'BBH',c['connected'],c['testing'],c['value']);pack(0x28e2d8,'I',c['buffer_index'])
 pack(0x28e200,'Q',c['testing_lock']);pack(0x28dcf0,'Q',c['reconnecting']);pack(0x28eff4,'I',c['language']);pack(0x28f020,'q',c['ticks_per_ms'])
 pack(0x209108,'Q',c['socket']);pack(0x209450,'Q',c['serial']);pack(0x28e1e0,'4Q',0,0,0,c['event']);pack(0x28dc87,'B',c['pending'])
 u.mem_write(base+0x28e2e0,b'\xa5'*(13*256));pack(0x28e270,'13Q',*(base+0x28e2e0+i*256+c['buffer_index']*128 for i in range(13)))
 pack(0x28dcb8,'7Q',*(trap+n for n in [0x10,0x20,0x30,0x40,0x60,0x50,0x60]))
 if c['reset']:pack(0x28dcb8,'7Q',base+0xb370,*([base+0xc3c4]*6))
 for rva,off in [(0x10b220,0x80),(0x10b1b0,0x90),(0x10b1f0,0xa0),(0x10b7b0,0xb0),(0x10b230,0xc0),(0x10b228,0xd0)]:pack(rva,'Q',trap+off)
 previous=-1;result=0;mode=c['mode']
 if mode==0:
  for value,rate in c['publishes']:previous=invoke(0xb5a8,[value,rate])-base-0x28e2e0
 elif mode==1:invoke(0x892c);result=path_count
 else:
  target={2:0xb69c,3:0x892c,4:0xb7a8,5:0xb81c,6:0xb8ec,7:0xb57c,8:0xb718,9:0xb748,10:0xb778,11:0xb7e8}[mode]
  answer=invoke(target,[trap+0x60] if mode==6 else [c['x'],c['y']])
  if mode not in [2,7]:result=signed(answer)
 return {'result':result,'value':read(0x28dc94,'H'),'connected':read(0x28dc92,'B'),'testing':read(0x28dc93,'B'),'buffer_index':read(0x28e2d8,'I'),'testing_lock':read(0x28e200,'Q'),'reconnecting':read(0x28dcf0,'Q'),'socket':read(0x209108,'Q'),'serial':read(0x209450,'Q'),'event':read(0x28e1f8,'Q'),'pending':read(0x28dc87,'B'),'dispatch_reset':int(dispatch_reset()),'previous':previous,'path':path,'buffers':bytes(u.mem_read(base+0x28e2e0,13*256)).hex(),'displayed':[p-base-0x28e2e0 for p in struct.unpack('<13Q',u.mem_read(base+0x28e270,104))],'events':events.copy()}
lib=C.CDLL(str(a.probe));probe=lib.device_probe;probe.argtypes=[C.c_void_p,C.c_size_t,C.c_void_p,C.c_size_t];probe.restype=C.c_int;output=C.create_string_buffer(2*1024*1024)
mask=(1<<64)-1;rng=random.Random(0x4e504456);cases=[]
def add(mode,**changes):
 c=dict(mode=mode,value=0x10f,connected=1,testing=1,buffer_index=0,testing_lock=1,reconnecting=0,language=0,ticks_per_ms=10000,socket=123,serial=456,event=789,pending=1,check_default=1,check_fail_at=-1,check_failure=0,move_default=0,move_fail_at=-1,move_failure=-5,x=65535,y=2,reset=0,race_bits=0,replacement=0,thread_handle=0x1234,reconnect_values=[0],counter_values=[0,30000000],publishes=[])
 c.update(changes);c['id']=f'{mode}-{len(cases):05}';cases.append(c)
if a.suite=='status':
 for typ in range(27):
  for status in range(8):
   for index in [0,1]:
    publishes=[(typ|(status<<8),rng.choice([-2147483648,-1,0,1,7777,2147483647]))]
    if typ%4==0:publishes.extend([(typ|0x200,-1234),(typ|0x600,0)])
    add(0,buffer_index=index,publishes=publishes)
 for connected in [0,1,2]:
  for lock in [0,1,2,3,1<<63,mask]:
   for handle in [0,0x1234]:add(2,connected=connected,testing_lock=lock,thread_handle=handle)
 for sock in [mask,0,123]:
  for serial in [mask,0,456]:
   for event in [0,789]:
    for pending in [0,1,2]:add(7,socket=sock,serial=serial,event=event,pending=pending)
else:
 add(1)
 for language in range(13):
  for check_value in [-1,0,1,2]:add(3,language=language,value=([14,15,16,17][check_value+1])|0x100,check_default=check_value)
  for at in [1,17,501,502]:add(3,language=language,check_fail_at=at,value=0x110,check_failure=-7)
  for initial,end in [(0,30000000),(0,30009999),(mask-3000000,26999999),(1<<63,(1<<63)+30000000)]:add(3,language=language,counter_values=[initial,end],value=0x10f)
  add(3,language=language,counter_values=[0,29999999,30000000],value=0x101)
  add(3,language=language,move_fail_at=3,reconnect_values=[-9])
  add(3,language=language,move_fail_at=7,reconnect_values=[0],replacement=1)
  for mode in [4,8,9,10,11]:
   for value in [-7,0,3]:
    add(mode,language=language,x=rng.choice([0,1,255,256,32768,65535]),y=rng.randrange(65536),check_default=value,move_default=value,reconnect_values=[-11 if value<0 else 0])
   add(mode,language=language,x=0,check_default=-3,move_fail_at=0,reconnect_values=[0],replacement=1)
   add(mode,language=language,x=255,check_default=-3,move_default=-4,reconnecting=2)
  for initial in [0,1,2,mask]:
   for value in [-9,0,11]:add(5,language=language,reconnecting=initial,reconnect_values=[value])
  for race in [1,2,3]:add(5,language=language,reconnect_values=[-17],race_bits=race)
  for seq in [[0],[-1,0],[-1,-2,9],[-1,-2,-3]]:add(6,language=language,reconnecting=mask,reconnect_values=seq)
  add(4,language=language,reset=1);add(8,language=language,reset=1);add(3,language=language,reset=1)
def binary(c):
 b=struct.pack('<IIHBBIQQIqQQQB',0x44504e54,c['mode'],c['value'],c['connected'],c['testing'],c['buffer_index'],c['testing_lock'],c['reconnecting'],c['language'],c['ticks_per_ms'],c['socket'],c['serial'],c['event'],c['pending'])
 b+=struct.pack('<6iHHBQBQ',*(c[k] for k in ['check_default','check_fail_at','check_failure','move_default','move_fail_at','move_failure','x','y','reset','race_bits','replacement','thread_handle']))
 for kind,fmt in [('reconnect','i'),('counter','Q')]:b+=struct.pack('<I',len(c[kind+'_values']))+struct.pack('<'+fmt*len(c[kind+'_values']),*c[kind+'_values'])
 if c['mode']==0:b+=struct.pack('<I',len(c['publishes']))+b''.join(struct.pack('<Hi',v,r) for v,r in c['publishes'])
 return b
rows=[];failures=[];compared=0;events_total=0;path_data=None
log=(a.output/'runs.jsonl').open('w',encoding='utf-8')
for c in cases:
 data=binary(c);inp=C.create_string_buffer(data);rc=probe(inp,len(data),output,len(output));assert rc==0,(c,rc,output.value[:1000])
 actual=json.loads(output.value);expected=original(c);ok=actual==expected;compared+=13*256;events_total+=len(expected['events'])
 row={'id':c['id'],'match':ok,'events':len(expected['events'])};rows.append(row);log.write(json.dumps(row)+'\n')
 if c['mode']==1:path_data={'count':expected['result'],'bytes':expected['path']}
 if not ok:
  failures.append({'case':c,'different_keys':[k for k in actual if actual[k]!=expected[k]],'expected':expected,'actual':actual});(a.output/(c['id']+'.bin')).write_bytes(data)
 if len(rows)%50==0 or not ok:print('suite',a.suite,'cases',len(rows),'failures',len(failures),flush=True)
 if len(failures)>=3:break
log.close();root=pathlib.Path(__file__).parents[1]
files=[p for folder in ['device_movement','graphics_math','text_format'] for p in (root/folder).iterdir() if p.is_file()]
report={'status':'FAIL' if failures else 'PASS','suite':a.suite,'cases':len(rows),'planned_cases':len(cases),'mismatches':len(failures),'modes':{str(mode):sum(row['id'].startswith(str(mode)+'-') for row in rows) for mode in sorted(set(c['mode'] for c in cases))},'events':events_total,'buffer_bytes_compared':compared,'trajectory':path_data,'execution_vm':socket.gethostname(),'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'source_identity':{p.relative_to(root).as_posix():hashlib.sha256(p.read_bytes()).hexdigest() for p in files},'original_function_entries':dict(entry_counts),'boundaries':['device callbacks','QueryPerformanceCounter','Sleep','CloseHandle','closesocket','CancelIoEx','GetOverlappedResult','thread launch scheduling','notification enqueue arguments'],'whole_application':False,'physical_device':False}
for name,value in [('failures.json',failures),('verification-'+a.suite+'.json',report)]:
 (a.output/name).write_text(json.dumps(value,indent=2)+'\n',encoding='utf-8',newline='\n')
print(json.dumps({k:v for k,v in report.items() if k not in ['source_identity','trajectory']}),flush=True)
if failures:raise SystemExit(1)
