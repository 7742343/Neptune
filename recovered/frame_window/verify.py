"""EB2-only exact original frame/window/state differential test.
Only QPC, PostQuitMessage, SetCursor and DefWindowProc system boundaries are modeled.
Palette PRNG/interpolation, cursor state reset and all message decisions execute original code.
"""
import argparse,ctypes as C,hashlib,json,pathlib,random,socket,struct,sys
assert socket.gethostname().upper()=='PC-20260922EB2'
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for key in ['image','probe','output']:p.add_argument('--'+key,type=pathlib.Path,required=True)
a=p.parse_args();a.output.mkdir(exist_ok=False);(a.output/'failures').mkdir()
raw=a.image.read_bytes();sha=hashlib.sha256(raw).hexdigest();assert sha=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
base,stack,trap=0x140000000,0x7f000000000,0x7d000000000
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64);u.mem_map(base,(len(raw)+4095)&~4095);u.mem_write(base,raw);u.mem_map(stack,0x10000);u.mem_map(trap,0x1000)
storage=C.create_string_buffer(8192);arena=(C.addressof(storage)+4095)&~4095;u.mem_map(arena,4096)
lib=C.CDLL(str(a.probe));probe=lib.frame_probe;probe.restype=C.c_uint64;probe.argtypes=[C.c_uint]+[C.c_uint64]*6
mask=(1<<64)-1;rng=random.Random(2026111317);events=[];counter_value=0;default_result=0;returned=False;unknown=[];last_pc=0
QUERY=C.CFUNCTYPE(C.c_int64,C.c_void_p);QUIT=C.CFUNCTYPE(None,C.c_void_p,C.c_int32);CURSOR=C.CFUNCTYPE(None,C.c_void_p,C.c_uint64);DEFAULT=C.CFUNCTYPE(C.c_int64,C.c_void_p,C.c_uint64,C.c_uint32,C.c_uint64,C.c_int64)
@QUERY
def query(_):events.append(['qpc',counter_value]);return counter_value
@QUIT
def quit(_,code):events.append(['quit',code])
@CURSOR
def cursor(_,value):events.append(['cursor',value])
@DEFAULT
def default(_,hwnd,msg,wp,lp):events.append(['default',hwnd,msg,wp,lp&mask]);return default_result
counter_api=(C.c_uint64*2)(0,C.cast(query,C.c_void_p).value)
window_api=(C.c_uint64*4)(0,C.cast(quit,C.c_void_p).value,C.cast(cursor,C.c_void_p).value,C.cast(default,C.c_void_p).value)
targets={0:0xb270c,1:0xb4074,2:0xa2c84,3:0xa6650,4:0xa66f4,5:0xa809c}
targets.update({6:0xa8c0c,7:0xa2ccc})
allowed=[(0xb270c,0xb2732),(0xb4074,0xb41c8),(0xa2c84,0xa2ccc),(0xa6650,0xa66b3),(0xa66f4,0xa6702),(0xa809c,0xa80aa),(0xb300c,0xb30e3)]
allowed.extend([(0xa8c0c,0xa8c1b),(0xa2ccc,0xa2d19)])
QPC,QUIT_ADDR,CURSOR_ADDR,DEFAULT_ADDR=trap+16,trap+32,trap+48,trap+64
for off,value in [(0x10b220,QPC),(0x10b6c8,QUIT_ADDR),(0x10b658,CURSOR_ADDR),(0x10b6c0,DEFAULT_ADDR)]:u.mem_write(base+off,struct.pack('<Q',value))
def reg(name):return u.reg_read(getattr(X,'UC_X86_REG_'+name.upper()))
def setreg(name,value):u.reg_write(getattr(X,'UC_X86_REG_'+name.upper()),value)
def ret(value):
 sp=reg('rsp');dest=struct.unpack('<Q',u.mem_read(sp,8))[0];setreg('rax',value&mask);setreg('rsp',sp+8);setreg('rip',dest)
def code(emu,pc,size,user):
 global returned,last_pc
 last_pc=pc
 if pc==trap:returned=True;emu.emu_stop();return
 if pc==QPC:events.append(['qpc',counter_value]);emu.mem_write(reg('rcx'),struct.pack('<q',counter_value));ret(1);return
 if pc==QUIT_ADDR:events.append(['quit',reg('rcx')&0xffffffff]);ret(0);return
 if pc==CURSOR_ADDR:events.append(['cursor',reg('rcx')]);ret(0x0123456789abcdef);return
 if pc==DEFAULT_ADDR:events.append(['default',reg('rcx'),reg('rdx')&0xffffffff,reg('r8'),reg('r9')]);ret(default_result);return
 if not any(base+lo<=pc<base+hi for lo,hi in allowed):unknown.append(hex(pc));emu.emu_stop()
u.hook_add(U.UC_HOOK_CODE,code)
def signed(n):return C.c_int64(n).value
def set_palette(state,at):
 u.mem_write(base+0x5eabb8,state[at:at+8]);u.mem_write(base+0x5eabc0,state[at+8:at+40]);u.mem_write(base+0x5ea9e0,state[at+40:at+44])
def get_palette(at):
 u.mem_write(arena+at,bytes(u.mem_read(base+0x5eabb8,8)));u.mem_write(arena+at+8,bytes(u.mem_read(base+0x5eabc0,32)));u.mem_write(arena+at+40,bytes(u.mem_read(base+0x5ea9e0,4)))
rows=[];failures=[];log=(a.output/'cases.jsonl').open('w',encoding='utf-8')
def check(name,mode,args,state,meta=None):
 global events,returned,default_result,counter_value
 state=bytes(state)
 C.memmove(arena,bytes(state),512);events=[]
 native=probe(mode,*([x&mask for x in args]+[0]*(6-len(args))));cpp=C.string_at(arena,512);cpp_events=list(events)
 events=[];returned=False;unknown.clear();u.mem_write(arena,bytes(state));error=None
 sp=stack+0x8008;u.mem_write(sp,struct.pack('<Q',trap)+bytes(64));setreg('rsp',sp)
 for n in ['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:setreg(n,0)
 for n in range(16):setreg('xmm'+str(n),0)
 setreg('eflags',2);setreg('mxcsr',0x1f80)
 if mode==0:
  u.mem_write(base+0x28f020,struct.pack('<q',args[1]));counter_value=signed(args[0]);cpp_events=[['qpc',counter_value]]
 elif mode==1:set_palette(state,0);setreg('rcx',args[1]&mask);setreg('rdx',arena+288)
 elif mode==2:
  set_palette(state,80);u.mem_write(base+0x28f020,state[72:80]);u.mem_write(base+0x2e7f60,state[64:72]);u.mem_write(base+0x2e8ea0,state[128:144])
  for off,rva in [(160,0x2d8d38),(168,0x2e1d70),(184,0x2d8d40),(192,0x2e1d78)]:u.mem_write(base+rva,state[off:off+8])
 elif mode==3:
  u.mem_write(base+0x2e8206,state[256:258])
  for register_name,value in zip(['rcx','rdx','r8','r9'],args[2:]):setreg(register_name,value&mask)
 elif mode==6:setreg('rcx',arena)
 elif mode==7:
  u.mem_write(base+0x28f020,struct.pack('<q',args[1]));u.mem_write(base+0x2e7f48,state[:4]);u.mem_write(base+0x2e7f50,state[8:16]);u.mem_write(base+0x2e7f68,state[16:24]);u.mem_write(base+0x2e7f70,state[24:28])
 else:setreg('xmm0',args[0]&0xffffffff)
 try:u.emu_start(base+targets[mode],0,count=50000)
 except Exception as ex:error=repr(ex)
 if mode==1:get_palette(0)
 elif mode==2:
  get_palette(80);u.mem_write(arena+64,bytes(u.mem_read(base+0x2e7f60,8)));u.mem_write(arena+128,bytes(u.mem_read(base+0x2e8ea0,16)))
  for off,rva in [(168,0x2e1d70),(192,0x2e1d78)]:u.mem_write(arena+off,bytes(u.mem_read(base+rva,8)))
 elif mode==3:u.mem_write(arena+256,bytes(u.mem_read(base+0x2e8206,2)))
 elif mode==7:
  for offset,rva,size in [(0,0x2e7f48,4),(8,0x2e7f50,8),(16,0x2e7f68,8),(24,0x2e7f70,4)]:u.mem_write(arena+offset,bytes(u.mem_read(base+rva,size)))
 original=bytes(u.mem_read(arena,512));result=reg('xmm0')&0xffffffff if mode in [4,5] else reg('rax')&mask
 ok=not error and not unknown and returned and cpp==original and cpp_events==events and (mode in [1,2,6,7] or native==result)
 row={'id':len(rows),'name':name,'mode':mode,'rva':hex(targets[mode]),'match':ok,'metadata':meta};rows.append(row);log.write(json.dumps(row)+'\n');log.flush()
 if not ok:
  bad=dict(row,error=error,unknown=list(unknown),last_pc=hex(last_pc),returned=returned,native=hex(native),original=hex(result),native_events=cpp_events,original_events=list(events),differences=[k for k,(x,y) in enumerate(zip(cpp,original)) if x!=y][:20]);failures.append(bad)
  if len(failures)<=16:
   for suffix,content in [('input',bytes(state)),('cpp',cpp),('original',original)]: (a.output/'failures'/f'{len(rows)-1:04}-{suffix}.bin').write_bytes(content)
  (a.output/'failures'/f'{len(rows)-1:04}.json').write_text(json.dumps(bad,indent=2),encoding='utf-8')
 if len(rows)%200==0:print(json.dumps({'done':len(rows),'mismatches':len(failures),'latest':name}),flush=True)
 return original
def fresh():return bytearray(b'\xa5'*512)
def palette(state,at,changed,empty=False):struct.pack_into('<q8I',state,at,changed,*([0]*8 if empty else [rng.getrandbits(32) for _ in range(8)]));struct.pack_into('<I',state,at+40,rng.getrandbits(32))
for n in range(400):
 state=fresh();counter_value=signed(rng.getrandbits(64)) if n>15 else [-1,0,1,10,1000,10000000,2**63-1,-2**63][n%8];divisor=[1,3,1000,10000,10000000,-1000][n%6]
 check('scaled-counter',0,[counter_value,divisor],state,{'counter':counter_value,'divisor':divisor})
for n in range(300):
 state=fresh();changed=rng.randrange(-10000000,10000000);delta=[-10000,-1,0,1,400,799,800,801,1600,2**62][n%10];palette(state,0,changed,n%3==0)
 check('animated-palette',1,[arena,signed(changed+delta),arena+288],state,{'delta':delta})
state=fresh();palette(state,0,0,True)
for time in [0,400,800,801,1200,1601,1602,2000,2403,5000,4999,5100]:state=bytearray(check('palette-sequence',1,[arena,time,arena+288],state,{'time':time}))
for n in range(180):
 state=fresh();divisor=[1,1000,10000,10000000][n%4];counter_value=rng.randrange(0,10**14);struct.pack_into('<qq',state,64,123,divisor);palette(state,80,rng.randrange(0,10000),n%3==0)
 struct.pack_into('<6Q2fQiIQ',state,160,0x1234567000,0x1234567014,0x1234597000,0x9876543000,0x9876543004,0x9876573000,.25,.75,0x66770000,77,333,0x66880000)
 check('frame-begin',2,[arena+160,arena+64,C.addressof(counter_api)],state,{'counter':counter_value,'divisor':divisor})
for n in range(350):
 state=fresh();state[256:258]=bytes([n%3,(n//3)%3]);default_result=signed(rng.getrandbits(64))
 msg=[2,0x10,0x20,0x7e,0,0x81,0x83,0x100,0x112,0xffffffff][n%10];lp=[0,1,0x2000001,0x10000,0xffff0001,0xffffffffffff0001,0xffffffffffffffff][n%7]
 check('window-message',3,[arena+256,C.addressof(window_api),rng.getrandbits(64),msg,rng.getrandbits(64),lp],state,{'message':msg,'lparam':lp})
for value in [0,0x80000000,1,0x80000001,0x3f000000,0xbf000000,0x3fc00000,0xbfc00000,0x4b000000,0xcb000000,0x7f800000,0xff800000,0x7fc12345,0xff800001]+[rng.getrandbits(32) for _ in range(300)]:
 for mode in [4,5]:check('scalar-round',mode,[value],fresh(),{'input_bits':hex(value)})
for n in range(32):
 state=bytearray(rng.randbytes(512));check('initialize-fps-preserves-neighbors',6,[arena],state)
for n in range(200):
 state=fresh();counter_value=signed(rng.getrandbits(64));divisor=[1,1000,10000,10000000,-1000][n%5]
 scaled=signed(counter_value*10000);completed=abs(scaled)//abs(divisor)*(1 if (scaled>=0)==(divisor>=0) else -1)
 delta=[-10000001,-1,0,1,9999999,10000000,10000001,10000002,2**63-1,-2**63][n%10]
 struct.pack_into('<IIqqII',state,0,[0,1,59,0xffffffff][n%4],0x11223344,signed(completed-delta),1234567,37,0x55667788)
 check('frame-end-strict-threshold-wraparound',7,[arena,divisor,C.addressof(counter_api)],state,{'delta':delta,'counter':counter_value,'divisor':divisor})
state=fresh();struct.pack_into('<IIqqII',state,0,0,0x11223344,0,0,0,0x55667788)
for counter_value in [0,1,10000000,10000001,10000002,19999999,20000001,20000002,-1,0,30000002]:
 state=bytearray(check('frame-end-sequence',7,[arena,10000,C.addressof(counter_api)],state,{'counter':counter_value}))
log.close();src=pathlib.Path(__file__).resolve().parent
report={'cases':len(rows),'mismatches':len(failures),'image_sha256':sha,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'source_identity':{p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in src.iterdir() if p.is_file()},'execution_vm':socket.gethostname(),'modes':{str(k):sum(x['mode']==k for x in rows) for k in targets},'original_algorithms_replaced':False,'boundary_models':['QueryPerformanceCounter','PostQuitMessage','SetCursor','DefWindowProcA'],'whole_application':False}
(a.output/'verification.json').write_text(json.dumps(report,indent=2),encoding='utf-8');(a.output/'mismatches.json').write_text(json.dumps(failures,indent=2),encoding='utf-8');print(json.dumps(report),flush=True);sys.exit(bool(failures))
