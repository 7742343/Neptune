"""EB2-only exact low-lane test against full original SSE2/SSE4.1 sin/cos bodies."""
import argparse,ctypes as C,hashlib,json,pathlib,random,socket,struct,sys
if socket.gethostname().upper()!='PC-20260922EB2':raise SystemExit('Verified EB2 only')
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for n in ['image','probe','output']:p.add_argument('--'+n,type=pathlib.Path,required=True)
p.add_argument('--resume',type=pathlib.Path)
a=p.parse_args();a.output.mkdir(exist_ok=False)
raw=a.image.read_bytes();assert hashlib.sha256(raw).hexdigest()=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
base,stack,trap=0x140000000,0x7f000000000,0x7d000000000
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64);u.mem_map(base,(len(raw)+4095)&~4095);u.mem_write(base,raw);u.mem_map(stack,0x100000);u.mem_map(trap,4096);u.mem_write(trap,b'\xcc'*4096)
lib=C.CDLL(str(a.probe));f=lib.trig_probe;f.restype=C.c_uint32;f.argtypes=[C.c_uint32,C.c_uint32]
nt=struct.unpack_from('<I',raw,0x3c)[0];pd,sz=struct.unpack_from('<II',raw,nt+24+112+24);ranges={x:y for x,y,_ in struct.iter_unpack('<III',raw[pd:pd+sz])}
starts=[0xf68e0,0xf79c0,0xf5f70,0xf7080,0xf9280,0xf92f0];allowed=[(base+x,base+ranges[x]) for x in starts];returned=False;unknown=[]
def code(emu,pc,size,user):
 global returned
 if pc==trap:returned=True;emu.emu_stop();return
 if not any(lo<=pc<hi for lo,hi in allowed):unknown.append(hex(pc));emu.emu_stop()
u.hook_add(U.UC_HOOK_CODE,code)
def reg(name,value):u.reg_write(getattr(X,'UC_X86_REG_'+name.upper()),value)
def fb(x):return struct.unpack('<I',struct.pack('<f',x))[0]
rng=random.Random(2026111320)
inputs=[0,0x80000000,1,0x80000001,0x7fffff,0x800000,0x7f800000,0xff800000,0x7fc00000,0xffc00000,0x7f812345,0xff812345,0x7f7fffff,0xff7fffff]
for x in [1e-7,1e-6,1.0,1.5707963267948966,3.141592653589793,6.283185307179586,10000,10001,1e8,1e16,1e30]:
 for sign in [0,0x80000000]:inputs.extend((fb(x)+delta)^sign for delta in [-2,-1,0,1,2])
inputs += [fb(rng.uniform(-10000,10000)) for _ in range(4096)]+[rng.getrandbits(32) for _ in range(8192)]
runs=[];bad=[];previous={};reused=0
if a.resume:
 previous_report=json.loads((a.resume/'partial_run.json').read_text(encoding='utf-8'))
 assert previous_report['image_sha256']==hashlib.sha256(raw).hexdigest()
 assert previous_report['probe_sha256']==hashlib.sha256(a.probe.read_bytes()).hexdigest()
 for name,sha in previous_report['business_sources'].items():assert hashlib.sha256((pathlib.Path(__file__).resolve().parent/name).read_bytes()).hexdigest()==sha
 for line in (a.resume/'cases.jsonl').read_bytes().splitlines()[:previous_report['complete_rows']]:
  row=json.loads(line);key=(row['mode'],row['rva'],row['input'])
  if key in previous:assert previous[key]==row
  previous[key]=row
log=(a.output/'cases.jsonl').open('w',encoding='utf-8')
for mode in [0,1]:
 for n,bits in enumerate(inputs):
  native=f(mode,bits)
  # All values use the captured SSE4.1 route; selected boundary inputs also
  # exercise the original SSE2 route as a compatibility comparison.
  for target in ([starts[mode],starts[mode+2]] if n<124 else [starts[mode]]):
   key=(mode,hex(target),hex(bits))
   if key in previous:
    row=previous[key];assert native==int(row['cpp'],16)
    runs.append(row);log.write(json.dumps(row)+'\n');reused+=1
    if not row['match']:bad.append(row)
    continue
   returned=False;unknown.clear();sp=stack+0x80008;u.mem_write(sp,struct.pack('<Q',trap)+b'\0'*128)
   for name in ['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:reg(name,0)
   for j in range(16):reg('xmm'+str(j),0)
   reg('rsp',sp);reg('xmm0',bits);reg('mxcsr',0x1f80);reg('eflags',2);error=None
   try:u.emu_start(base+target,0,count=10000)
   except Exception as ex:error=repr(ex)
   original=u.reg_read(X.UC_X86_REG_XMM0)&0xffffffff
   row={'mode':mode,'rva':hex(target),'input':hex(bits),'cpp':hex(native),'original':hex(original),'match':returned and not unknown and not error and native==original}
   runs.append(row);log.write(json.dumps(row)+'\n')
   if not row['match']:bad.append(dict(row,error=error,unknown=list(unknown),returned=returned))
  if n%2048==0:print(json.dumps({'mode':mode,'inputs':n+1,'cases':len(runs),'mismatches':len(bad)}),flush=True)
log.close();src=pathlib.Path(__file__).resolve().parent
result={'cases':len(runs),'inputs_per_function':len(inputs),'mismatches':len(bad),'reused_exact_rows':reused,'executed_rows':len(runs)-reused,'resume_path':str(a.resume) if a.resume else None,'instruction_limit_per_function':10000,'execution_vm':socket.gethostname(),'source_identity':{p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in src.iterdir() if p.is_file()},'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'original_helpers_replaced':False,'isa_bridge':False,'whole_application':False}
for name,obj in [('verification',result),('mismatches',bad)]: (a.output/(name+'.json')).write_text(json.dumps(obj,indent=2),encoding='utf-8',newline='\n')
print(json.dumps(result),flush=True);sys.exit(bool(bad))
