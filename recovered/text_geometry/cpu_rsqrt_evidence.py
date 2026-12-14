"""EB2-only ISA calibration: execute the exact original RSQRTSS opcode on CPU."""
import ctypes as C,json,pathlib,socket,struct,sys
assert socket.gethostname().upper()=='PC-20260922EB2'
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
k=C.WinDLL('kernel32',use_last_error=True)
k.VirtualAlloc.argtypes=[C.c_void_p,C.c_size_t,C.c_uint,C.c_uint];k.VirtualAlloc.restype=C.c_void_p
k.VirtualFree.argtypes=[C.c_void_p,C.c_size_t,C.c_uint]
# movd xmm3,ecx / rsqrtss xmm0,xmm3 / movd eax,xmm0 / ret
code=bytes.fromhex('660f6ed9 f30f52c3 660f7ec0 c3')
p=k.VirtualAlloc(None,4096,0x3000,0x40);assert p
C.memmove(p,code,len(code));native=C.CFUNCTYPE(C.c_uint32,C.c_uint32)(p)
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64);u.mem_map(0x10000,4096);u.mem_write(0x10000,code)
rows=[]
for v in [1.,2.,4.,100.,10000.,1e-18,0.5,123.456]:
    bits=struct.unpack('<I',struct.pack('<f',v))[0]
    u.reg_write(X.UC_X86_REG_RCX,bits);u.reg_write(X.UC_X86_REG_MXCSR,0x1f80);u.emu_start(0x10000,0x10000+len(code)-1)
    a=native(bits);b=u.reg_read(X.UC_X86_REG_RAX)&0xffffffff
    rows.append({'input':v,'cpu_bits':hex(a),'unicorn_bits':hex(b),'same':a==b})
k.VirtualFree(p,0,0x8000)
root=pathlib.Path(__file__).resolve().parents[2];f=root/'text-geometry-geometry-01/failures/geometry00122'
n=(f.with_name(f.name+'-cpp.bin')).read_bytes();o=(f.with_name(f.name+'-original.bin')).read_bytes()
report={'vm':socket.gethostname(),'instruction_bytes':code.hex(),'rows':rows,'first_rectangle_vertex':{'cpu_cpp':struct.unpack_from('<2f',n,229664),'unicorn_original':struct.unpack_from('<2f',o,229664)},'first_rectangle_normals':{'cpu_cpp':struct.unpack_from('<8f',n,1429728),'unicorn_original':struct.unpack_from('<8f',o,1429728)}}
(root/'text-geometry-rsqrt-calibration-01.json').write_text(json.dumps(report,indent=2),encoding='utf-8');print(json.dumps(report))
