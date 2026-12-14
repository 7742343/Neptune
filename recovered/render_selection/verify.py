"""EB2: exact original selection regions; critical-section calls are observed."""
import argparse,ctypes as C,datetime,hashlib,json,pathlib,random,socket,struct,sys
assert socket.gethostname().upper()=='PC-20260922EB2'
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for name in ['image','probe','output']:p.add_argument('--'+name,type=pathlib.Path,required=True)
a=p.parse_args();a.output.mkdir(exist_ok=False);raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
class Choice(C.Structure):_fields_=[('count',C.c_int16),('current',C.c_uint16),('requested',C.c_uint16)]
class Key(C.Structure):_fields_=[('current',C.c_uint16),('requested',C.c_uint16)]
class Settings(C.Structure):_fields_=[('language',Choice),('style',Choice),('menu_key',Key),('exit_key',Key),('flags',C.c_uint8*5),('language_id',C.c_uint32),('language_map',C.c_int32*13),('supported',C.c_uint8*13)]
class Reset(C.Structure):_fields_=[('value0',C.c_uint16),('preserved',C.c_uint8*6),('value1',C.c_uint64),('value2',C.c_uint64)]
class State(C.Structure):_fields_=[('reset',Reset),('revision',C.c_uint32),('active',C.c_uint64),('names',C.c_uint64*20),('monitors',C.c_uint64*4),('interval',C.c_float)]
class Rect(C.Structure):_fields_=[('left',C.c_int32),('top',C.c_int32),('right',C.c_int32),('bottom',C.c_int32)]
class Monitor(C.Structure):_fields_=[('name',C.c_uint64),('rect',Rect),('frequency',C.c_uint32),('reserved',C.c_uint32)]
class Displays(C.Structure):_fields_=[('monitors',Monitor*4),('count',C.c_int16),('reserved',C.c_uint16),('maximum',C.c_uint32)]
class Scale(C.Structure):_fields_=[('display',Rect),('target',Rect),('x',C.c_float),('y',C.c_float)]
class Options(C.Structure):_fields_=[('custom',C.c_uint8),('edit_custom',C.c_uint8),('resolution',C.c_uint16*11),('edit_resolution',C.c_uint16*11),('width',C.c_uint16),('height',C.c_uint16),('aspect',C.c_float),('topmost',C.c_uint8),('edit_topmost',C.c_uint8),('transparent',C.c_uint8),('edit_transparent',C.c_uint8),('monitor',C.c_uint16),('edit_monitor',C.c_uint16),('fps',C.c_uint8),('edit_fps',C.c_uint8),('limit',C.c_int16),('edit_limit',C.c_int16),('maximum',C.c_uint32),('multi',C.c_uint8),('edit_multi',C.c_uint8),('optimization',C.c_uint32),('edit_optimization',C.c_uint8)]
assert C.sizeof(Monitor)==32 and C.sizeof(Displays)==136 and C.sizeof(Scale)==40
base,stack,trap=0x140000000,0x7f000000000,0x7d000000000
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
for address,size in [(base,(len(raw)+4095)&~4095),(stack,0x100000),(trap,4096)]:u.mem_map(address,size)
u.mem_write(base,raw);u.mem_write(trap,b'\xc3'*4096)
allowed=[(0xa471c,0xa4845),(0xa49ad,0xa49ed),(0xa4ada,0xa4b51),(0x7789c,0x778b0)]
events=[];unknown=[];done=False;stop=0
def reg(n):return u.reg_read(getattr(X,'UC_X86_REG_'+n.upper()))
def setreg(n,v):u.reg_write(getattr(X,'UC_X86_REG_'+n.upper()),v)
def put(rva,fmt,*v):u.mem_write(base+rva,struct.pack('<'+fmt,*v))
def get(rva,fmt):return struct.unpack('<'+fmt,u.mem_read(base+rva,struct.calcsize('<'+fmt)))[0]
def hook(uc,pc,size,_):
 global done
 if pc==base+stop:done=True;uc.emu_stop();return
 if pc in [trap+16,trap+32]:
  assert reg('rcx')==base+0x2e8e08
  events.append(('enter' if pc==trap+16 else 'leave')+f":{get(0x28f018,'I')}:{get(0x28eff4,'I')};")
  sp=reg('rsp');setreg('rip',struct.unpack('<Q',u.mem_read(sp,8))[0]);setreg('rsp',sp+8);return
 if not any(base+lo<=pc<base+hi for lo,hi in allowed):unknown.append(hex(pc-base));uc.emu_stop()
u.hook_add(U.UC_HOOK_CODE,hook)
def reset():
 global events,unknown
 events=[];unknown=[]
 for n in ['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:setreg(n,0)
 for i in range(16):setreg('xmm'+str(i),0)
 setreg('r12',1);setreg('r14',8);setreg('rdi',base);setreg('rsp',stack+0x80000);setreg('eflags',0x202);setreg('mxcsr',0x9fc0)
def run(start,end):
 global done,stop
 stop=end;done=False;u.emu_start(base+start,0,count=10000);assert done and not unknown,(hex(reg('rip')),unknown)
def random_object(kind):return kind.from_buffer_copy(rng.randbytes(C.sizeof(kind)))
lib=C.CDLL(str(a.probe));visual=lib.selection_visual_probe;visual.argtypes=[C.c_void_p]*4+[C.c_size_t];visual.restype=C.c_int
monitor=lib.selection_monitor_probe;monitor.argtypes=[C.c_void_p]*4
table=C.create_string_buffer(raw[0x2e8360:0x2e8360+800]);output=C.create_string_buffer(256)
rows=[];failures=[];compared=0;rng=random.Random(0xa471ca4a)
def finish():
 report={'status':'FAIL' if failures else 'PASS','cases':len(rows),'visual_cases':sum(r['mode']=='visual' for r in rows),'monitor_cases':sum(r['mode']=='monitor' for r in rows),'events':sum(r['events'] for r in rows),'mismatches':len(failures),'compared_state_bytes':compared,'literal_theme_records':20,'literal_language_records':13,'execution_vm':socket.gethostname(),'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'source_identity':{p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in pathlib.Path(__file__).parent.iterdir() if p.is_file()},'original_inline_regions':['A471C..A4845','A49AD..A49ED','A4ADA..A4B51'],'original_clamp_executed':True,'boundaries':['RtlEnterCriticalSection/RtlLeaveCriticalSection event observation'],'rectangle_target_read':'Separate verified 79444/E9F0C consumer, not bypassed in production','whole_application':False}
 for name,value in [('runs.json',rows),('failures.json',failures),('verification-render-selection.json',report)]:
  (a.output/name).write_text(json.dumps(value,indent=2)+'\n',encoding='utf-8',newline='\n')
 print(json.dumps(report),flush=True)
def compare(label,mode,expected,actual,expected_events='',actual_events=''):
 global compared
 ok=expected==actual and expected_events==actual_events;compared+=len(expected)
 rows.append({'id':label,'mode':mode,'match':ok,'events':expected_events.count(';')})
 if not ok:
  failures.append({'id':label,'expected':expected.hex(),'actual':actual.hex(),'expected_events':expected_events,'actual_events':actual_events})
  if len(failures)>=4:finish();raise SystemExit(1)
indices=[0,1,12,19,20,21,32767,32768,65535]
for i in range(1040):
 settings=random_object(Settings);state=random_object(State);settings.language.count=1+i%13;settings.language.current=indices[i%len(indices)] if i%3 else rng.randrange(65536);settings.style.count=1+i%20;settings.style.current=indices[(i//3)%len(indices)]
 language_map=list(range(13));rng.shuffle(language_map);settings.language_map[:]=language_map;state.revision=[0,1,0xfffffffe,0xffffffff][i%4]
 expected_settings=Settings.from_buffer_copy(settings);expected_state=State.from_buffer_copy(state)
 reset();u.mem_write(base+0x2e87d0,bytes(state.reset));put(0x28f018,'I',state.revision);put(0x28eff4,'I',settings.language_id);put(0x2e82a4,'hHH',settings.language.count,settings.language.current,settings.language.requested);put(0x2e8680,'hHH',settings.style.count,settings.style.current,settings.style.requested)
 put(0x2e82aa,'4H',settings.menu_key.current,settings.menu_key.requested,settings.exit_key.current,settings.exit_key.requested);u.mem_write(base+0x2e8270,bytes(settings.language_map));u.mem_write(base+0x2e82c0,bytes(state.names));put(0x10b198,'Q',trap+16);put(0x10b1a0,'Q',trap+32)
 run(0xa471c,0xa4845)
 expected_settings.language.current=get(0x2e82a6,'H');expected_settings.language.requested=get(0x2e82a8,'H');expected_settings.style.current=get(0x2e8682,'H');expected_settings.style.requested=get(0x2e8684,'H');expected_settings.menu_key.requested=get(0x2e82ac,'H');expected_settings.exit_key.requested=get(0x2e82b0,'H');expected_settings.language_id=get(0x28eff4,'I')
 expected_state.reset=Reset.from_buffer_copy(u.mem_read(base+0x2e87d0,24));expected_state.revision=get(0x28f018,'I');expected_state.active=get(0x2e82b8,'Q');expected_state.names[:]=struct.unpack('<20Q',u.mem_read(base+0x2e82c0,160))
 assert visual(C.byref(settings),C.byref(state),table,output,len(output))==0
 state.active=state.active-C.addressof(table)+base+0x2e8360
 compare(str(i),'visual',bytes(expected_settings)+bytes(expected_state),bytes(settings)+bytes(state),''.join(events),output.value.decode())
for i in range(640):
 state=random_object(State);options=random_object(Options);displays=random_object(Displays);scale=random_object(Scale)
 displays.count=1+i%4;options.monitor=indices[i%len(indices)];displays.monitors[i%displays.count].frequency=[0,1,60,144,145,240,1000,0x7fffffff,0x80000000,0xffffffff][i%10]
 expected_state=State.from_buffer_copy(state);expected_options=Options.from_buffer_copy(options);expected_scale=Scale.from_buffer_copy(scale)
 reset();u.mem_write(base+0x2e86e8,bytes(displays.monitors));put(0x2e8788,'h',displays.count);u.mem_write(base+0x2e8768,bytes(state.monitors));put(0x2e8790,'HH',options.monitor,options.edit_monitor);u.mem_write(base+0x2e8794,bytes(scale.display))
 run(0xa49ad,0xa49ed);run(0xa4ada,0xa4b51)
 expected_state.monitors[:]=struct.unpack('<4Q',u.mem_read(base+0x2e8768,32));C.memmove(C.addressof(expected_state)+State.interval.offset,bytes(u.mem_read(base+0x2e878c,4)),4);expected_scale.display=Rect.from_buffer_copy(u.mem_read(base+0x2e8794,16));expected_options.monitor=get(0x2e8790,'H');expected_options.edit_monitor=get(0x2e8792,'H')
 monitor(C.byref(state),C.byref(options),C.byref(displays),C.byref(scale))
 compare(str(i),'monitor',bytes(expected_state)+bytes(expected_options)+bytes(expected_scale),bytes(state)+bytes(options)+bytes(scale))
def original_string(ptr):
 data=bytearray();offset=ptr-base
 while raw[offset:offset+2]!=b'\0\0':data+=raw[offset:offset+2];offset+=2
 return data.decode('utf-16-le')
themes=lib.selection_themes_probe;themes.restype=C.c_void_p;address=themes()
for i in range(20):
 original=struct.unpack_from('<QQ6I',raw,0x2e8360+i*40);actual=struct.unpack('<QQ6I',C.string_at(address+i*40,40))
 assert actual[2:]==original[2:] and all(C.wstring_at(actual[k])==original_string(original[k]) for k in range(2))
languages=lib.selection_languages_probe;languages.restype=C.c_void_p
for i,ptr in enumerate(struct.unpack('<13Q',C.string_at(languages(),104))):assert C.wstring_at(ptr)==original_string(struct.unpack_from('<Q',raw,0x2e8208+i*8)[0])
finish()
if failures:raise SystemExit(1)
