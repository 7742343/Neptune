"""EB2 differential of B4BD0/B4D04 with explicit Win32 fault/short-I/O models."""
import argparse,datetime,hashlib,json,pathlib,socket,struct,subprocess,sys
if socket.gethostname().upper()!='PC-20260922EB2':raise SystemExit('Verified EB2 only')
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for n in ['image','probe','output']:p.add_argument('--'+n,type=pathlib.Path,required=True)
a=p.parse_args();a.output.mkdir(exist_ok=False)
data=a.image.read_bytes();digest=hashlib.sha256(data).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
cases=[]
for mode in [0,1]:
 for wide in ([0,1] if mode==0 else [0]):
  for size in [0,1,17,128,1024]:
   for chunk,fail,zero,open_ok,size_ok in [(4096,0,0,1,1),(7,0,0,1,1),(1,0,0,1,1),(7,1,0,1,1),(7,2,0,1,1),(7,0,1,1,1),(7,0,2,1,1),(7,0,0,0,1),(7,0,0,1,0)]:
    cases.append(dict(id=f'c{len(cases):03d}',mode=mode,wide=wide,size=size,open=open_ok,size_ok=size_ok,chunk=chunk,fail=fail,zero=zero))
for wide in [0,1]:
 for size in [0x100000000,0x100000001,0xffffffffffffffff]:cases.append(dict(id=f'c{len(cases):03d}',mode=0,wide=wide,size=size,open=1,size_ok=1,chunk=7,fail=0,zero=0))
rows=[' '.join(str(c[k]) for k in ['id','mode','wide','size','open','size_ok','chunk','fail','zero']) for c in cases]
(a.output/'cases.txt').write_text('\n'.join(rows)+'\n',encoding='utf-8')
run=subprocess.run([str(a.probe)],input='\n'.join(rows)+'\n',capture_output=True,text=True,encoding='utf-8',check=True,timeout=30)
(a.output/'cpp.jsonl').write_text(run.stdout,encoding='utf-8');cpp={x['id']:x for x in map(json.loads,run.stdout.splitlines())}
base,arg,stack,trap=0x140000000,0x7e000000000,0x7f000000000,0x7d000000000
slots={0x10b1d8:'openA',0x10b390:'openW',0x10b3b8:'size',0x10b1e8:'read',0x10b218:'write',0x10b1f0:'close',0x10b1e0:'remove',0x10b3f8:'release'}
runs=[];mismatches=[]
for c in cases:
 u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
 for page in [0xb4000,0x10b000,0x5ea000]:u.mem_map(base+page,4096);u.mem_write(base+page,data[page:page+4096])
 u.mem_map(arg,0x100000);u.mem_map(stack,0x100000);u.mem_map(trap,4096);u.mem_write(trap,b'\xcc'*4096)
 addresses={}
 for i,(slot,name) in enumerate(slots.items()):
  address=trap+0x100+i*16;addresses[address]=name;u.mem_write(base+slot,struct.pack('<Q',address))
 u.mem_write(base+0x5ea9e8,struct.pack('<Q',0x7777))
 u.mem_write(arg,b'test.bin\0');u.mem_write(arg+0x100,'test.bin\0'.encode('utf-16-le'))
 u.mem_write(arg+0x1000,struct.pack('<Q',0x12345678));u.mem_write(arg+0x2000,struct.pack('<I',0x11223344))
 if c['mode']:u.mem_write(arg+0x4000,bytes((i*29+7)&255 for i in range(c['size'])))
 events=[];written=bytearray();removed=[False];calls=[0];position=[0];returned=[False];unknown=[];error=None;allocated=[False];freed=[False]
 def reg(n):return u.reg_read(getattr(X,'UC_X86_REG_'+n.upper()))
 def ret(v):
  sp=reg('rsp');dest=struct.unpack('<Q',u.mem_read(sp,8))[0];u.reg_write(X.UC_X86_REG_RAX,v&0xffffffffffffffff);u.reg_write(X.UC_X86_REG_RSP,sp+8);u.reg_write(X.UC_X86_REG_RIP,dest)
 def code(emu,pc,size,user):
  if pc==trap:returned[0]=True;emu.emu_stop();return
  if pc==base+0xb46f0:
   n=reg('rcx');assert n<=1024;allocated[0]=True;events.append('allocate:'+str(n));emu.mem_write(arg+0x10000,b'\xa5'*max(n,1));ret(arg+0x10000);return
  if pc in addresses:
   name=addresses[pc]
   if name.startswith('open'):
    assert reg('rdx')==(0x40000000 if c['mode'] else 0x80000000) and reg('r8')==7 and reg('r9')==0
    sp=reg('rsp');assert struct.unpack('<Q',u.mem_read(sp+0x28,8))[0]==(2 if c['mode'] else 3)
    assert struct.unpack('<Q',u.mem_read(sp+0x30,8))[0]==0x80 and struct.unpack('<Q',u.mem_read(sp+0x38,8))[0]==0
    assert reg('rcx')==arg+(0x100 if c['wide'] else 0)
    events.append('open:'+name[-1]+(':'+('write' if c['mode'] else 'read')));ret(42 if c['open'] else -1);return
   if name=='size':events.append('size');emu.mem_write(reg('rdx'),struct.pack('<Q',c['size']));ret(c['size_ok']);return
   if name in ['read','write']:
    assert reg('rcx')==42 and struct.unpack('<Q',u.mem_read(reg('rsp')+0x28,8))[0]==0
    assert struct.unpack('<I',u.mem_read(reg('r9'),4))[0]==0
    calls[0]+=1;n=reg('r8')&0xffffffff;ok=calls[0]!=c['fail'];got=0 if not ok or calls[0]==c['zero'] else min(n,c['chunk'])
    events.append(name+':'+str(position[0])+':'+str(n)+':'+str(got)+':'+str(int(ok)))
    assert reg('rdx')==arg+(0x4000 if name=='write' else 0x10000)+position[0]
    if name=='read' and got:emu.mem_write(reg('rdx'),bytes(((position[0]+i)*29+7)&255 for i in range(got)))
    if name=='write':written.extend(u.mem_read(reg('rdx'),got))
    position[0]+=got;emu.mem_write(reg('r9'),struct.pack('<I',got));ret(int(ok));return
   if name=='close':assert reg('rcx')==42;events.append('close');ret(1);return
   if name=='remove':assert reg('rcx')==arg;events.append('remove');removed[0]=True;ret(1);return
   if name=='release':
    assert allocated[0] and not freed[0] and reg('rcx')==0x7777 and reg('rdx')==0 and reg('r8')==arg+0x10000
    freed[0]=True;events.append('release');ret(1);return
  if not base+0xb4bd0<=pc<base+0xb4dd1:unknown.append(hex(pc));emu.emu_stop()
 u.hook_add(U.UC_HOOK_CODE,code)
 sp=stack+0x80008;u.reg_write(X.UC_X86_REG_RSP,sp);u.mem_write(sp,struct.pack('<Q',trap))
 u.reg_write(X.UC_X86_REG_RCX,arg+(0x100 if c['wide'] else 0))
 u.reg_write(X.UC_X86_REG_RDX,arg+(0x4000 if c['mode'] else 0x1000));u.reg_write(X.UC_X86_REG_R8,c['size'] if c['mode'] else arg+0x2000);u.reg_write(X.UC_X86_REG_R9,c['wide'])
 try:u.emu_start(base+(0xb4d04 if c['mode'] else 0xb4bd0),0,timeout=3000000,count=200000)
 except Exception as ex:error=repr(ex)
 ok=bool(reg('rax')&255);length=struct.unpack('<I',u.mem_read(arg+0x2000,4))[0];ptr=struct.unpack('<Q',u.mem_read(arg+0x1000,8))[0]
 original={'id':c['id'],'ok':ok,'size':length,'output_changed':ptr!=0x12345678,'bytes':bytes(u.mem_read(ptr,length)).hex() if not c['mode'] and ok else written.hex(),'removed':removed[0],'events':events}
 equal=error is None and not unknown and returned[0] and original==cpp[c['id']]
 if not equal:mismatches.append({'id':c['id'],'error':error,'unknown':unknown,'original':original,'cpp':cpp[c['id']]})
 runs.append({'id':c['id'],'match':equal})
(a.output/'mismatches.json').write_text(json.dumps(mismatches,indent=2),encoding='utf-8')
(a.output/'runs.json').write_text(json.dumps(runs,indent=2),encoding='utf-8')
src=pathlib.Path(__file__).resolve().parent
report={'cases':len(cases),'mismatches':len(mismatches),'execution_vm':socket.gethostname(),'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),
 'scope':'Full B4BD0/B4D04 native bodies versus C++; CreateFile parameters, A/W paths, high-size rejection, partial I/O, zero progress, errors, close/release/delete order, output preservation',
 'source_identity':{f.name:hashlib.sha256(f.read_bytes()).hexdigest() for f in src.iterdir() if f.name in ['config_storage.cpp','config_storage.hpp','storage_probe.cpp','verify_storage.py']},
 'image_sha256':digest,'real_win32_api':False,'whole_program_acceptance':False}
(a.output/'verification.json').write_text(json.dumps(report,indent=2),encoding='utf-8');print(json.dumps(report),flush=True)
if mismatches:raise SystemExit(1)
