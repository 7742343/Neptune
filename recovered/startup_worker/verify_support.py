"""Compare native worker support instructions to new C++; EB3 execution only."""
import argparse,datetime,hashlib,json,pathlib,socket,struct,subprocess,sys
if socket.gethostname().upper()!='PC-20260922EB3':raise SystemExit('Execute only in verified EB3')
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser();p.add_argument('--mapped-image',type=pathlib.Path,required=True);p.add_argument('--probe',type=pathlib.Path,required=True);p.add_argument('--output',type=pathlib.Path,required=True);a=p.parse_args()
a.output.mkdir(exist_ok=False,parents=True)
b=a.mapped_image.read_bytes();image_hash=hashlib.sha256(b).hexdigest()
assert image_hash=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
base=0x140000000;stack=0x7f000000000;arg=0x7e000000000;trap=0x7d000000000
result=subprocess.run([str(a.probe)],capture_output=True,text=True,check=True)
(a.output/'cpp.jsonl').write_text(result.stdout,encoding='utf-8');cpp={x['id']:x for x in map(json.loads,result.stdout.splitlines())}
flags=[0,1,2,3,0xfffffffffffffffe,0xffffffffffffffff]
cases=[dict(id=f'failure_{route}_{lang}',entry=[0xc9c8,0xc9f4,0xca20,0xca4c][route],kind='failure',lang=lang) for route in range(4) for lang in range(3)]
cases +=[dict(id=f'shutdown_{i}_{success}_{devices}',entry=0xcaa4,kind='shutdown',flags=f,thread=0x123456 if success else 0,devices=devices) for i,f in enumerate(flags) for success in range(2) for devices in range(2)]
cases +=[dict(id=f'delayed_{i}',entry=0xcb08,kind='delayed',process=0xffffffffffffffff if i else 0x234567) for i in range(2)]
rows=[];errors=[]
for case in cases:
 u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64);u.mem_map(base,(len(b)+4095)&~4095);u.mem_write(base,b)
 u.mem_map(stack,0x10000);u.mem_map(arg,0x10000);u.mem_map(trap,0x1000);u.mem_write(trap,b"\xcc"*0x1000)
 sp=stack+0x8008;u.reg_write(X.UC_X86_REG_RSP,sp);u.mem_write(sp,struct.pack('<Q',trap+0xf00))
 u.mem_write(base+0x291b90,b'\xa5');u.mem_write(base+0x28eff4,struct.pack('<i',case.get('lang',0)))
 u.mem_write(base+0x291b38,struct.pack('<Q',arg))
 for i in range(3):u.mem_write(arg+i*8,struct.pack('<Q',arg+0x100+i*0x20));u.mem_write(arg+0x100+i*0x20,f'\u6d4b\u8bd5{i}\0'.encode('utf-16le'))
 u.mem_write(base+0x28f080,struct.pack('<Q',case.get('flags',0)))
 u.mem_write(base+0x5eb278,struct.pack('<Q',trap+0x500 if case.get('devices',0) else 0))
 for slot,off in [(0x10b1b8,0x100),(0x10b1f0,0x200),(0x10b2b8,0x300),(0x10b1b0,0x600),(0x10b2a8,0x700),(0x10b2c0,0x800)]:u.mem_write(base+slot,struct.pack('<Q',trap+off))
 calls=[];end=[]
 def ret(value):
  s=u.reg_read(X.UC_X86_REG_RSP);dest=struct.unpack('<Q',u.mem_read(s,8))[0]
  u.reg_write(X.UC_X86_REG_RAX,value);u.reg_write(X.UC_X86_REG_RSP,s+8);u.reg_write(X.UC_X86_REG_RIP,dest)
 def block(emu,address,size,user):
  rcx=emu.reg_read(X.UC_X86_REG_RCX);rdx=emu.reg_read(X.UC_X86_REG_RDX)
  if address==base+0xa918c:
   text=bytes(emu.mem_read(rdx,8));assert text[-2:]==b'\0\0';calls.append(f'message:{rcx&255}:utf16le:{text.hex()}');ret(0)
  elif address==trap+0x100:calls.append(f'exit_thread:{rcx&0xffffffff}');end.append('terminal');emu.emu_stop()
  elif address==base+0xb2308:
   assert rcx==0 and rdx==0 and emu.reg_read(X.UC_X86_REG_R8)==base+0xcb08 and emu.reg_read(X.UC_X86_REG_R9)==0
   s=emu.reg_read(X.UC_X86_REG_RSP);assert bytes(emu.mem_read(s+0x28,16))==bytes(16)
   calls.append('create_delayed_thread');ret(case['thread'])
  elif address==trap+0x200:calls.append(f'close_handle:{rcx}');ret(1)
  elif address==trap+0x300:calls.append(f'shutdown_boundary:{rcx&0xffffffff}');end.append('terminal');emu.emu_stop()
  elif address==trap+0x500:calls.append('close_devices');ret(0)
  elif address==trap+0x600:calls.append(f'sleep:{rcx&0xffffffff}');ret(0)
  elif address==trap+0x700:calls.append('current_process');ret(case['process'])
  elif address==trap+0x800:calls.append(f'terminate:{rcx}:{rdx&0xffffffff}');ret(0)
  elif address==trap+0xf00:end.append('returned');emu.emu_stop()
 u.hook_add(U.UC_HOOK_BLOCK,block)
 u.emu_start(base+case['entry'],0,count=30000,timeout=2000000)
 if not end:raise AssertionError(('No endpoint',case['id'],hex(u.reg_read(X.UC_X86_REG_RIP))))
 state=(u.mem_read(base+0x291b90,1)[0] if case['kind']=='failure' else struct.unpack('<Q',u.mem_read(base+0x28f080,8))[0] if case['kind']=='shutdown' else 0)
 value=u.reg_read(X.UC_X86_REG_RAX)&0xffffffff if case['kind']=='delayed' else 0
 row=dict(id=case['id'],state=state,value=value,calls=calls);rows.append(row)
 if row!=cpp.get(case['id']):errors.append(dict(case=case['id'],original=row,recovered=cpp.get(case['id'])))
(a.output/'original.json').write_text(json.dumps(rows,indent=2),encoding='utf-8')
sources={p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in pathlib.Path(__file__).parent.iterdir() if p.suffix in ['.cpp','.hpp','.py','.txt','.ps1']}
report=dict(status='PASS' if not errors else 'FAIL',cases=len(cases),checks=len(cases)*3,mismatches=errors,source_sha256=sources,image_sha256=image_hash,scope='Native error/cleanup helpers only; explicit API boundary models and sequential states; protected worker body NOT recovered',unverified=['C8D0 protected body','final wrapper 10B2B8','live threads/concurrency','actual shutdown or network'],guest=socket.gethostname(),utc=datetime.datetime.now(datetime.timezone.utc).isoformat())
(a.output/'verification.json').write_text(json.dumps(report,indent=2),encoding='utf-8');print(json.dumps(report,indent=2));sys.exit(bool(errors))
