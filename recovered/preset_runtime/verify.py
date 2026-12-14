"""EB2 differential execution of original A5BBA..A5E99, key helpers and apply.

The segment is an inline portion of A461C, not the entire rendering thread.
Only GetAsyncKeyState, registry writes and notification enqueue are boundaries.
"""
import argparse,ctypes as C,datetime,hashlib,json,pathlib,random,socket,struct,sys
assert socket.gethostname().upper()=='PC-20260922EB2'
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for name in ['image','probe','output']:p.add_argument('--'+name,type=pathlib.Path,required=True)
a=p.parse_args();a.output.mkdir(exist_ok=False)
raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
base,arena,stack,trap=0x140000000,0x7e000000000,0x7f000000000,0x7d000000000
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
for address,size in [(base,(len(raw)+4095)&~4095),(arena,0x10000),(stack,0x100000),(trap,4096)]:u.mem_map(address,size)
u.mem_write(base,raw);u.mem_write(trap,b'\xc3'*4096)
nt=struct.unpack_from('<I',raw,0x3c)[0];pd,sz=struct.unpack_from('<II',raw,nt+24+112+24)
ranges={s:e for s,e,_ in struct.iter_unpack('<III',raw[pd:pd+sz])}
allowed=[(0xa5bba,0xa5e99),(0xe9e80,0xe9f0c),(0xeb098,ranges[0xeb098]),(0xa66b4,0xa66f4)]
key_map=[(0x5eafd0,0),(0x5eb010,64),(0x5eb050,128),(0x5eb0d0,192)]
table_globals=[0x2a63c0,0x2a63c8,0x2a63d0,0x2a6438,0x2a6440,0x2a6448,0x2a6450]
events=[];returned=False;unknown=[];async_values=[0]*256
def reg(name):return u.reg_read(getattr(X,'UC_X86_REG_'+name.upper()))
def setreg(name,value):u.reg_write(getattr(X,'UC_X86_REG_'+name.upper()),value)
def pack(rva,fmt,*values):u.mem_write(base+rva,struct.pack(fmt,*values))
def ret(value=0):
 sp=reg('rsp');dest=struct.unpack('<Q',u.mem_read(sp,8))[0];setreg('rax',value);setreg('rsp',sp+8);setreg('rip',dest)
def wide(address):
 result=bytearray()
 for i in range(4096):
  v=bytes(u.mem_read(address+i*2,2))
  if v==b'\0\0':return result.hex()
  result+=v
 raise AssertionError('Unterminated string')
def code(uc,pc,size,_):
 global returned
 rva=pc-base
 if rva==0xa5e99:returned=True;uc.emu_stop();return
 if pc==trap+16:
  k=C.c_int32(reg('rcx')).value;v=async_values[k];events.append(f'key:{k}:{v}');ret(v);return
 if rva==0xb2654:
  name=bytes(uc.mem_read(reg('rcx'),80)).split(b'\0')[0].decode('ascii');value=bytes(uc.mem_read(reg('rdx'),reg('r8'))).hex()
  events.append('registry:'+name+':'+value);ret(1);return
 if rva==0xa77a0:events.append('notice:'+wide(reg('rcx'))+':'+wide(reg('rdx')));ret();return
 if not any(lo<=rva<hi for lo,hi in allowed):unknown.append(hex(rva));uc.emu_stop()
u.hook_add(U.UC_HOOK_CODE,code)
lib=C.CDLL(str(a.probe));probe=lib.preset_probe;probe.argtypes=[C.c_void_p,C.c_size_t,C.c_void_p,C.c_size_t];probe.restype=C.c_int
output=C.create_string_buffer(32768);rng=random.Random(0x4e505253);rows=[];failures=[]
def words(values):return struct.pack('<'+'H'*len(values),*[v&65535 for v in values])
def original(case):
 global events,returned,unknown,async_values
 u.mem_write(base+0x2a60e0,case['values'])
 for rva,which in [(0x2a63d8,'ar'),(0x2a6458,'items')]:u.mem_write(base+rva,words(case[which]))
 for rva,which in [(0x2a63e2,'ar_keys'),(0x2a6462,'item_keys')]:u.mem_write(base+rva,words(case[which]))
 pack(0x2a63ee,'H',case['ar_count']);pack(0x2a6472,'H',case['item_count'])
 l=case['latches'];u.mem_write(base+0x5ea9b8,l[:1]);u.mem_write(base+0x5ea9bc,l[1:])
 pack(0x2e8dfa,'H',case['local']);pack(0x2e8df8,'H',case['remote'])
 for rva,off in key_map:u.mem_write(base+rva,case['keys'][off:off+64])
 pack(0x10b620,'Q',trap+16);pack(0x28eff4,'I',case['language'])
 for dest,source,count in [(0x2a6390,0x178fc0,3),(0x2a63f8,0x179640,4)]:u.mem_write(base+dest,raw[source+case['language']*count*8:source+(case['language']+1)*count*8])
 for i,(meta,bindings) in enumerate(case['tables']):
  address=arena+i*0x2000;u.mem_write(address,meta);u.mem_write(address+0x800,struct.pack('<256Q',*[base+0x2a60e0+v for v in bindings]));pack(table_globals[i],'Q',address)
 async_values=case['async'];events=[];returned=False;unknown=[]
 for r in ['rax','rbx','rcx','rdx','rsi','rdi','r8','r9','r10','r11','r14','r15','rbp']:setreg(r,0)
 setreg('r12',1);setreg('r13',0);setreg('rsp',stack+0x90000-8)
 u.mem_write(stack+0x90000-8,struct.pack('<Q',trap));setreg('eflags',0x202)
 u.emu_start(base+0xa5bba,0,count=200000)
 assert returned and not unknown,(returned,unknown,hex(reg('rip')))
 return {'values':bytes(u.mem_read(base+0x2a60e0,0x2a1)).hex(),'ar':bytes(u.mem_read(base+0x2a63d8,10)).hex(),'items':bytes(u.mem_read(base+0x2a6458,10)).hex(),'latches':(bytes(u.mem_read(base+0x5ea9b8,1))+bytes(u.mem_read(base+0x5ea9bc,8))).hex(),'keys':b''.join(bytes(u.mem_read(base+rva,64)) for rva,_ in key_map).hex(),'events':events.copy()}
for language in range(13):
 for number in range(40):
  ac=number%3+1;ic=number%4+1
  candidates=[0,1,0x21,0x22,0x41,0x42,254,255,65535,32768]
  ak=[rng.choice(candidates) for _ in range(3)];ik=[rng.choice(candidates) for _ in range(4)]
  c={'language':language,'values':rng.randbytes(0x2a1),'ar':[3,rng.randrange(ac),rng.randrange(ac),rng.choice(candidates),123],
     'items':[4,rng.randrange(ic),rng.randrange(ic),rng.choice(candidates),456],
     'ar_keys':ak,'item_keys':ik,'ar_count':ac,'item_count':ic,'latches':bytes(rng.randrange(3) for _ in range(9)),
     'local':rng.choice(candidates),'remote':rng.choice(candidates),'tables':[]}
  for table in range(7):
   meta=bytearray(rng.randbytes(2048));bindings=[rng.randrange(0x29f) for _ in range(256)]
   for j in range(256):meta[j*8+4]=0
   for j in rng.sample(range(256),number%23):meta[j*8+4]=1;meta[j*8+5]=rng.choice([1,2,3])
   c['tables'].append((bytes(meta),bindings))
  stable=rng.randbytes(64)
  for step in range(4):
   samples=[bytearray(64) for _ in range(3)]
   c['async']=[0]*256
   for k in set(ak+ik+[c['ar'][3],c['items'][3]]):
    if not 0<=k<256:continue
    on=step in [1,2]
    if number%3!=1:c['async'][k]=0x8000 if on else 0
    if number%3!=0:
     for s in samples:
      if on:s[k>>2]|=1<<((k&3)*2)
   if number%5==0:samples[1][rng.randrange(64)]^=0x55
   c['keys']=b''.join(samples)+stable
   binary=struct.pack('<II',0x52504e54,language)+c['values']+words(c['ar']+ak+[ac])+words(c['items']+ik+[ic])+c['latches']+words([c['local'],c['remote']])+c['keys']+words(c['async'])
   for meta,bindings in c['tables']:binary+=meta+words(bindings)
   inp=C.create_string_buffer(binary);result=probe(inp,len(binary),output,len(output));assert result==0,result
   actual=json.loads(output.value);expected=original(c);ok=actual==expected
   case_id=f'{language}-{number}-{step}';rows.append({'id':case_id,'match':ok,'events':len(expected['events'])})
   if not ok:
    failures.append({'id':case_id,'fields':[k for k in expected if expected[k]!=actual.get(k)],'expected':expected,'actual':actual});(a.output/(case_id+'.bin')).write_bytes(binary)
   c['values']=bytes.fromhex(expected['values']);c['ar']=list(struct.unpack('<5H',bytes.fromhex(expected['ar'])));c['items']=list(struct.unpack('<5H',bytes.fromhex(expected['items'])));c['latches']=bytes.fromhex(expected['latches']);stable=bytes.fromhex(expected['keys'])[192:]
 print('language',language,'cases',len(rows),'mismatches',len(failures),flush=True)
(a.output/'runs.json').write_text(json.dumps(rows,indent=2),encoding='utf-8');(a.output/'failures.json').write_text(json.dumps(failures,indent=2),encoding='utf-8')
report={'status':'FAIL' if failures else 'PASS','cases':len(rows),'mismatches':len(failures),'events':sum(r['events'] for r in rows),'languages':13,'steps_per_sequence':4,'execution_vm':socket.gethostname(),'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'source_identity':{p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in pathlib.Path(__file__).parent.iterdir() if p.is_file()},'original_inline_region':['A5BBA','A5E99'],'original_key_helpers_and_apply_executed':True,'boundaries':['GetAsyncKeyState','registry write','notification enqueue arguments'],'whole_application':False}
(a.output/'verification-presets.json').write_text(json.dumps(report,indent=2),encoding='utf-8');print(json.dumps(report),flush=True)
if failures:raise SystemExit(1)
