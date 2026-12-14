"""EB2 only: retained protected gate traces and original native cadence branches."""
import argparse,ctypes as C,json,pathlib,socket,sys,hashlib,struct
assert socket.gethostname().upper()=='PC-20260922EB2'
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for n in ['case','probe','output']:p.add_argument('--'+n,type=pathlib.Path,required=True)
a=p.parse_args();a.output.mkdir(exist_ok=False)
fn=C.CDLL(str(a.probe)).geometry_worker_gate_probe;fn.argtypes=[C.POINTER(C.c_uint64),C.POINTER(C.c_uint32)];fn.restype=None
def candidate(v):
 out=(C.c_uint32*2)();fn((C.c_uint64*12)(*v),out);return list(out)
rows=[]
for row in json.loads((a.case/'geometry-worker-gates-32/matrix.json').read_text()):
 i=row['input'];dynamic=row['mode']=='dynamic';stop=row['stop_input']
 expected=0 if stop else (2 if row['rip'] in ['0x140029f1f','0x14002da2f'] else 1)
 got=candidate([dynamic,stop,0,0,*[i[hex(r)] for r in [0x2a49c0,0x2a49c1,0x2a49c2,0x2a49c5,0x2a49c6]],0,0,0])[0]
 assert expected==got,(row['case'],expected,got);rows.append({'kind':'protected_gate','mode':row['mode'],'case':row['case'],'match':True})
for row in json.loads((a.case/'geometry-worker-gates-32b/matrix.json').read_text()):
 values={0x2a49c0:1,0x2a49c1:1,0x2a49c2:1,0x2a49c5:1,0x2a49c6:1};name=row['case'];stop=0;world=0
 if name.startswith('nonboolean-'):
  _,r,n=name.split('-');values[int(r,16)]=int(n)
 elif name=='stop':stop=1
 elif name=='disabled':values[0x2a49c0]=0
 elif name=='world-change':world=0x1234567800
 expected=0 if row['stop']=='returned' else (1 if row['rip']=='0x14063dbc1' else 2)
 got=candidate([row['mode']=='dynamic',stop,0,world,*values.values(),0,0,0])[0]
 assert expected==got,(name,expected,got);rows.append({'kind':'protected_gate_continuation','mode':row['mode'],'case':name,'match':True})
raw=(a.case/'capture-01/mapped_image.bin').read_bytes();assert hashlib.sha256(raw).hexdigest()=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
B=0x140000000;u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64);u.mem_map(B,(len(raw)+4095)&~4095);u.mem_write(B,raw)
end={'value':None}
def hook(uc,pc,size,user):
 if pc in [B+0x29d42,B+0x29f54,B+0x2d849,B+0x2da64]:end['value']=int(pc in [B+0x29f54,B+0x2da64]);uc.emu_stop()
u.hook_add(U.UC_HOOK_CODE,hook)
for dynamic in [False,True]:
 for last in [0,1,0xffffffff,0xfffffffffffffff0,0x8000000000000000]:
  for delta in [0,1,199,200,201,2999,3000,3001,0xffffffffffffffff]:
   for render in [0,1,2,255]:
    now=(last+delta)&((1<<64)-1);u.reg_write(X.UC_X86_REG_RAX,now);u.reg_write(X.UC_X86_REG_RBX,last);u.reg_write(X.UC_X86_REG_R15,0);u.mem_write(B+0x2a49c4,bytes([render]));end['value']=None
    u.emu_start(B+(0x29f38 if dynamic else 0x2da48),0,count=32);assert end['value'] is not None
    got=candidate([dynamic,0,0,0,1,1,1,1,1,now,last,render])[1];assert got==end['value'],(dynamic,last,delta,render)
    rows.append({'kind':'original_native_cadence','dynamic':dynamic,'last':last,'delta':delta,'render':render,'match':True})
result={'status':'PASS','cases':len(rows),'protected_gate_cases':52,'native_cadence_cases':360,'mismatches':0,'scope':'Unmodified original protected gate traces plus native cadence branches; not complete application'}
(a.output/'rows.json').write_text(json.dumps(rows,indent=2));(a.output/'result.json').write_text(json.dumps(result,indent=2));print(json.dumps(result))
