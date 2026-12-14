"""EB2 only: original CB8B..CCE7 path producer, not a substitute implementation."""
import argparse,ctypes as C,hashlib,json,random,socket,struct,sys
from pathlib import Path
assert socket.gethostname().upper()=='PC-20260922EB2'
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for name in ('image','probe','output'):p.add_argument('--'+name,type=Path,required=True)
a=p.parse_args();raw=a.image.read_bytes()
assert hashlib.sha256(raw).hexdigest()=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
lib=C.CDLL(str(a.probe));fn=lib.startup_paths_probe
fn.argtypes=[C.c_char_p,C.c_char_p,C.c_char_p,C.c_uint,C.c_void_p,C.POINTER(C.c_uint),C.POINTER(C.c_uint)]
fn.restype=C.c_uint
B,S,H,T=0x140000000,0x7f000000000,0x7e000000000,0x7d000000000
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
for at,size in ((B,(len(raw)+4095)&~4095),(S,0x100000),(H,0x10000),(T,4096)):u.mem_map(at,size)
u.mem_write(B,raw)
slots={0x10b2a8:0x100,0x10b2f0:0x200,0x10b278:0x300,0x10b2d8:0x400,0x10b1d0:0x500,0x10b2f8:0x600}
for slot,offset in slots.items():u.mem_write(B+slot,struct.pack('<Q',T+offset))
def reg(name):return u.reg_read(getattr(X,'UC_X86_REG_'+name.upper()))
def sr(name,value):u.reg_write(getattr(X,'UC_X86_REG_'+name.upper()),value&((1<<64)-1))
def ret(value=0):
 sp=reg('rsp');dest=struct.unpack('<Q',u.mem_read(sp,8))[0];sr('rax',value);sr('rsp',sp+8);sr('rip',dest)
def text(at):
 b=bytearray()
 while True:
  c=bytes(u.mem_read(at,1));at+=1
  if c==b'\0':return bytes(b)
  b+=c
  assert len(b)<1024
case=None;events=[];calls=[];next_alloc=H;stopped=False
def hook(uc,pc,size,_):
 global next_alloc,stopped
 r=pc-B;image,expanded,windows,flags=case
 if r==0xcce7:stopped=True;uc.emu_stop();return
 if r==0xb46f0:
  n=reg('rcx');at=next_alloc;next_alloc=(at+n+15)&~15;assert next_alloc<H+0x10000
  u.mem_write(at,b'\xcc'*n);ret(at);return
 if r==0xb4dd4:ret();return
 if r==0x109d30:ret(len(text(reg('rcx'))));return
 if r==0x108f80:u.mem_write(reg('rcx'),bytes(u.mem_read(reg('rdx'),reg('r8'))));ret(reg('rcx'));return
 if r==0xf9a20:
  at=reg('rcx');index=text(at).rfind(bytes([reg('rdx')&255]));ret(at+index if index>=0 else 0);return
 if r==0x109be0:u.mem_write(reg('rcx'),text(reg('rdx'))+b'\0');ret(reg('rcx'));return
 if r==0xb21ac:events.append(4);calls.append(('exists',text(reg('rcx')).decode('latin1')));ret(flags&1);return
 if pc==T+0x100:ret(0xffffffffffffffff);return
 if pc==T+0x200:
  assert reg('rcx')==0xffffffffffffffff and reg('rdx')==0
  assert struct.unpack('<I',u.mem_read(reg('r9'),4))[0]==260
  events.append(1);u.mem_write(reg('r8'),image+b'\0');u.mem_write(reg('r9'),struct.pack('<I',len(image)));ret(1);return
 if pc==T+0x300:
  assert text(reg('rcx'))==image and reg('r8')==260
  events.append(2);u.mem_write(reg('rdx'),expanded+b'\0');ret(len(expanded));return
 if pc==T+0x400:
  assert reg('rdx')==260
  events.append(3);u.mem_write(reg('rcx'),windows+b'\0');ret(len(windows));return
 if pc==T+0x500:
  assert reg('rdx')==0
  events.append(5);calls.append(('create',text(reg('rcx')).decode('latin1')));ret(not flags&16);return
 if pc==T+0x600:
  events.append(6);calls.append(('dll',text(reg('rcx')).decode('latin1')));ret(not flags&32);return
 if not 0xcb8b<=r<0xcce7:raise AssertionError(('unexpected original instruction',hex(pc)))
u.hook_add(U.UC_HOOK_CODE,hook)
def original(value):
 global case,next_alloc,stopped
 case=value;events.clear();calls.clear();next_alloc=H;stopped=False
 for n in ('rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15'):sr(n,0)
 sr('rsp',S+0x80000);sr('rbp',S+0x80400);sr('eflags',2)
 u.emu_start(B+0xcb8b,B+0xcce7,count=10000)
 assert stopped or reg('rip')==B+0xcce7
 values=[]
 for slot in (0x28f008,0x28f000,0x28eff8,0x28f010):values.append(text(struct.unpack('<Q',u.mem_read(B+slot,8))[0]))
 assert all(path==values[3].decode('latin1') for _,path in calls)
 return values,list(events)
def recovered(value):
 out=C.create_string_buffer(1040);event=(C.c_uint*16)();count=C.c_uint()
 result=fn(*value,out,event,C.byref(count))
 values=[out.raw[i:i+260].split(b'\0')[0] for i in range(0,1040,260)]
 return result,values,list(event)[:count.value]
rng=random.Random(95);rows=[];bad=[]
examples=[(b'D:\\NEPTUN~1\\NEPTUN~1.EXE',b'D:\\User Software\\Neptune1111D.exe',b'C:\\Windows'),
 (b'D:\\Neptune1111D.exe',b'D:\\Neptune1111D.exe',b'Z:\\WINNT'),
 (b'\\\\server\\share\\test.exe',b'\\\\server\\share\\Neptune1111D.exe',b'C:\\Nested\\Windows')]
for i in range(64):
 image,expanded,windows=examples[i%len(examples)]
 if i>=3:
  leaf=('Neptune'+str(i)+'.exe').encode();expanded=bytes([65+rng.randrange(26)])+b':\\'+b'a'*rng.randrange(0,175)+b'\\'+leaf;image=expanded
 flags=(i&1)|((i&2)<<3)|((i&4)<<3)
 expected,expected_events=original((image,expanded,windows,flags));status,actual,actual_events=recovered((image,expanded,windows,flags))
 ok=status==0 and actual==expected and actual_events==expected_events
 row={'case':i,'pass':ok,'events':actual_events};rows.append(row)
 if not ok:bad.append(dict(row,expected=[x.decode('latin1') for x in expected],actual=[x.decode('latin1') for x in actual],status=status,expected_events=expected_events))
negative=[];old=[b'old\\old.exe',b'old',b'old.exe',b'old-data']
for flags,status,trace in [(2,1,[1]),(4,2,[1,2]),(8,3,[1,2,3]),(64,1,[1]),(128,2,[1,2]),(256,3,[1,2,3])]:
 got,values,event=recovered((*examples[0],flags));ok=got==status and values==old and event==trace
 negative.append({'flags':flags,'pass':ok,'status':got});
 if not ok:bad.append({'negative':flags,'status':got,'events':event})
result={'status':'FAIL' if bad else 'PASS','original_cases':len(rows),'original_mismatches':sum(not x['pass'] for x in rows),'failed_api_source_checks':len(negative),'scope':'original CB8B..CCE7 with explicit OS path responses; no protected startup or whole application','whole_application':False,'rows':rows,'negative':negative,'failures':bad}
a.output.parent.mkdir(parents=True,exist_ok=True);a.output.write_text(json.dumps(result,indent=2),encoding='utf-8')
print(json.dumps({k:v for k,v in result.items() if k not in ('rows','negative','failures')}));print('failures',len(bad));sys.exit(bool(bad))
