"""EB2-only native original ADDSS / compiler / Unicorn NaN propagation audit."""
from pathlib import Path
import argparse,ctypes as C,datetime,hashlib,json,socket,sys
if socket.gethostname().upper()!='PC-20260922EB2':raise SystemExit('Verified EB2 only')
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for k in ['image','probe','output']:p.add_argument('--'+k,type=Path,required=True)
a=p.parse_args();a.output.mkdir(exist_ok=False)
raw=a.image.read_bytes();code=raw[0xf5928:0xf592f]
assert code.hex()=='0f28fbf30f58fc',code.hex()
lib=C.CDLL(str(a.probe));fn=lib.native_nan_probe
fn.argtypes=[C.POINTER(C.c_uint32),C.POINTER(C.c_uint32),C.c_uint32];fn.restype=None
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64);B=0x1400f5000;u.mem_map(B,4096);u.mem_write(B+0x928,code)
values=[0,0x80000000,0x3f800000,0x7f800000,0xff800000,0x7fc00000,0xffc00000,0x7fc12345,0xffc54321,0x7f812345,0xff812345]
rows=[];emulator_disagreements=[];compiler_disagreements=[];atan2_disagreements=[]
for csr in [0x1f80,0x3f80,0x5f80,0x7f80,0x9fc0]:
    for y in values:
        for x in values:
            if max(y&0x7fffffff,x&0x7fffffff)<=0x7f800000:continue
            inp=(C.c_uint32*2)(y,x);out=(C.c_uint32*6)();fn(inp,out,csr)
            u.reg_write(X.UC_X86_REG_XMM3,y);u.reg_write(X.UC_X86_REG_XMM4,x)
            u.reg_write(X.UC_X86_REG_MXCSR,csr);u.emu_start(B+0x928,B+0x92f,count=2)
            expected=u.reg_read(X.UC_X86_REG_XMM7)&0xffffffff
            slow=(y&0x7fffffff)>0x7f7fffff or (x&0x7fffffff)<=0x00800000
            row={'y':hex(y),'x':hex(x),'mxcsr':hex(csr),'original_native_addss':hex(out[0]),'compiler_intrinsic_addss':hex(out[1]),'recovered_atan2':hex(out[2]),'unicorn_original_addss':hex(expected),'atan2_uses_slow_nan_path':slow,'native_mxcsr':list(map(hex,out[3:]))}
            rows.append(row)
            if out[0]!=expected:emulator_disagreements.append(row)
            if out[0]!=out[1]:compiler_disagreements.append(row)
            if slow and out[0]!=out[2]:atan2_disagreements.append(row)
result={'status':'PASS' if not compiler_disagreements and not atan2_disagreements else 'FAIL','cases':len(rows),'native_vs_unicorn_differences':len(emulator_disagreements),'native_vs_intrinsic_differences':len(compiler_disagreements),'native_vs_atan2_slow_nan_differences':len(atan2_disagreements),'execution_vm':socket.gethostname(),'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'original_opcodes':code.hex(),'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'source_identity':{n:hashlib.sha256((Path(__file__).parent/n).read_bytes()).hexdigest() for n in ['native_nan_probe.cpp','rotation_math.cpp','verify_native_nan.py']},'scope':'original ADDSS NaN payload provenance only; not whole math or application acceptance'}
for name,data in [('verification-native-nan.json',result),('cases.json',rows),('native-unicorn-differences.json',emulator_disagreements),('native-intrinsic-differences.json',compiler_disagreements),('native-atan2-differences.json',atan2_disagreements)]:
    (a.output/name).write_text(json.dumps(data,indent=2)+'\n',encoding='utf-8')
print(json.dumps(result),flush=True);raise SystemExit(0 if result['status']=='PASS' else 1)
