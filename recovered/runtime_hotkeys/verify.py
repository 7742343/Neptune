"""Differential A461C hotkey lifecycle. Runs only inside verified EB2."""
import argparse,ctypes as C,datetime,hashlib,json,pathlib,random,socket,struct,sys
assert socket.gethostname().upper()=='PC-20260922EB2'
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for name in ['image','probe','output']:p.add_argument('--'+name,type=pathlib.Path,required=True)
a=p.parse_args();a.output.mkdir(exist_ok=False);raw=a.image.read_bytes()
digest=hashlib.sha256(raw).hexdigest();assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
base,stack,trap=0x140000000,0x7f000000000,0x7d000000000
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
for address,size in [(base,(len(raw)+4095)&~4095),(stack,0x100000),(trap,4096)]:u.mem_map(address,size)
u.mem_write(base,raw);u.mem_write(trap,b'\xc3'*4096)
nt=struct.unpack_from('<I',raw,0x3c)[0];pd,sz=struct.unpack_from('<II',raw,nt+24+112+24)
ranges={s:e for s,e,_ in struct.iter_unpack('<III',raw[pd:pd+sz])};allowed=[(0xa5396,0xa5525),(0xeafec,ranges[0xeafec])]
events=[];returned=False;unknown=[];async_values=[];tick=0
def reg(name):return u.reg_read(getattr(X,'UC_X86_REG_'+name.upper()))
def setreg(name,value):u.reg_write(getattr(X,'UC_X86_REG_'+name.upper()),value)
def pack(rva,fmt,*values):u.mem_write(base+rva,struct.pack(fmt,*values))
def ret(value=0):
 sp=reg('rsp');dest=struct.unpack('<Q',u.mem_read(sp,8))[0];setreg('rax',value);setreg('rsp',sp+8);setreg('rip',dest)
def code(uc,pc,size,_):
 global returned
 rva=pc-base
 if rva==0xa5525:returned=True;uc.emu_stop();return
 if pc==trap+16:
  k=C.c_int32(reg('rcx')).value;value=async_values[k];events.append(f'key:{k}:{value}');ret(value);return
 if pc==trap+32:events.append('tick:'+str(tick));ret(tick);return
 if not any(lo<=rva<hi for lo,hi in allowed):unknown.append(hex(rva));uc.emu_stop()
u.hook_add(U.UC_HOOK_CODE,code)
key_map=[0x5eafd0,0x5eb010,0x5eb050,0x5eb0d0]
def original(c):
 global events,returned,unknown,async_values,tick
 flags=c['state'];choices=c['choices'];timers=c['timers'];frame=stack+0x80000
 pack(0x2e81f0,'B',c['alternate']);pack(0x2e82aa,'4H',*choices);pack(0x2e8204,'B',flags[3]);pack(0x2e8206,'B',flags[4]);pack(0x5ea969,'B',flags[5]);pack(0x2e7f60,'Q',c['now'])
 for rva,value in zip([0x5ea998,0x5ea9a0,0x5ea9a8],timers[1:]):pack(rva,'Q',value)
 u.mem_write(frame+0x178,bytes([flags[0]]));u.mem_write(frame+0x170,bytes([flags[1]]))
 for i,rva in enumerate(key_map):u.mem_write(base+rva,c['keys'][i*64:i*64+64])
 pack(0x10b620,'Q',trap+16);pack(0x10b210,'Q',trap+32)
 events=[];returned=False;unknown=[];async_values=c['async'];tick=c['tick']
 for r in ['rax','rbx','rcx','rdx','rdi','rsi','r8','r9','r10','r11']:setreg(r,0)
 setreg('rbp',frame);setreg('rsp',stack+0x70000-8);setreg('r12',1);setreg('r13',0);setreg('r14',flags[2]);setreg('r15',timers[0]);setreg('eflags',0x202)
 u.emu_start(base+0xa5396,0,count=10000);assert returned and not unknown,(unknown,hex(reg('rip')))
 state=bytes(u.mem_read(frame+0x178,1))+bytes(u.mem_read(frame+0x170,1))+bytes([reg('r14')&255])+bytes(u.mem_read(base+0x2e8204,1))+bytes(u.mem_read(base+0x2e8206,1))+bytes(u.mem_read(base+0x5ea969,1))
 timers=struct.pack('<Q',reg('r15'))+bytes(u.mem_read(base+0x5ea998,24))
 return {'state':state.hex(),'choices':bytes(u.mem_read(base+0x2e82aa,8)).hex(),'timers':timers.hex(),'keys':b''.join(bytes(u.mem_read(base+rva,64)) for rva in key_map).hex(),'events':events.copy()}
lib=C.CDLL(str(a.probe));probe=lib.hotkeys_probe;probe.argtypes=[C.c_void_p,C.c_size_t,C.c_void_p,C.c_size_t];probe.restype=C.c_int;output=C.create_string_buffer(8192)
rng=random.Random(0x4e50484b);rows=[];failures=[];mask=(1<<64)-1
key_choices=[0,1,0x1b,0x23,0x2d,0x75,0x76,254,255,256,0x7fff,0x8000,0xffff]
for alternate in [0,1,2]:
 for number in range(160):
  choices=[rng.choice(key_choices),rng.randrange(65536),rng.choice(key_choices),rng.randrange(65536)]
  c={'alternate':alternate,'choices':choices,'state':[rng.randrange(3) for _ in range(6)],'timers':[rng.choice([0,1,2000,2001,2999999,3000000,mask,1<<63]) for _ in range(4)]}
  stable=rng.randbytes(64);start=rng.choice([0,1,mask-6000000,(1<<63)-2])
  for step,delta in enumerate([0,1,2000,2001,3000000,3000001,6000000,6000001]):
   c['now']=(start+delta)&mask;c['tick']=(start+delta)&mask;c['async']=[0]*256;samples=[bytearray(64) for _ in range(3)]
   for k in set([choices[0],choices[2],0x1b]):
    if not 1<=k<255:continue
    down=step in [1,2,3,5,6,7]
    if number%3!=0:c['async'][k]=0x8000 if down else 0
    if number%3!=1:
     for sample in samples:
      if down:sample[k>>2]|=1<<((k&3)*2)
   if number%7==0:samples[1][rng.randrange(64)]^=0x55
   c['keys']=b''.join(samples)+stable
   binary=struct.pack('<I7B4H6Q',0x48504e54,*c['state'],c['alternate'],*c['choices'],c['now'],c['tick'],*c['timers'])+c['keys']+struct.pack('<256H',*c['async'])
   inp=C.create_string_buffer(binary);status=probe(inp,len(binary),output,len(output));assert status==0,status
   actual=json.loads(output.value);expected=original(c);ok=actual==expected;case_id=f'{alternate}-{number}-{step}'
   rows.append({'id':case_id,'match':ok,'events':len(expected['events'])})
   if not ok:
    failures.append({'id':case_id,'expected':expected,'actual':actual});(a.output/(case_id+'.bin')).write_bytes(binary)
    if len(failures)>10:raise AssertionError(failures[-1])
   c['state']=list(bytes.fromhex(expected['state']));c['choices']=list(struct.unpack('<4H',bytes.fromhex(expected['choices'])));c['timers']=list(struct.unpack('<4Q',bytes.fromhex(expected['timers'])));stable=bytes.fromhex(expected['keys'])[192:]
 print('alternate',alternate,'cases',len(rows),'mismatches',len(failures),flush=True)
root=pathlib.Path(__file__).parents[1];files=[p for p in pathlib.Path(__file__).parent.iterdir() if p.is_file()]+[root/'ui_interaction/keys.cpp',root/'ui_interaction/ui_interaction.hpp',root/'menu_settings/menu_settings.hpp']
report={'status':'FAIL' if failures else 'PASS','cases':len(rows),'mismatches':len(failures),'steps_per_sequence':8,'events':sum(r['events'] for r in rows),'execution_vm':socket.gethostname(),'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'source_identity':{p.relative_to(root).as_posix():hashlib.sha256(p.read_bytes()).hexdigest() for p in files},'original_inline_region':['A5396','A5525'],'original_combined_key_executed':True,'boundaries':['GetAsyncKeyState','GetTickCount64'],'whole_application':False}
for name,data in [('runs.json',rows),('failures.json',failures),('verification-hotkeys.json',report)]:
 (a.output/name).write_text(json.dumps(data,indent=2)+'\n',encoding='utf-8',newline='\n')
print(json.dumps(report),flush=True)
if failures:raise SystemExit(1)
