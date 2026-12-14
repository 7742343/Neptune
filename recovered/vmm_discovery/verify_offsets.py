"""EB2 original C9588 table versus compiled source, including signed edges."""
import argparse,ctypes as C,datetime,hashlib,json,pathlib,random,socket,struct,sys
assert socket.gethostname().upper()=='PC-20260922EB2'
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for key in ('image','probe','output'):p.add_argument('--'+key,type=pathlib.Path,required=True)
a=p.parse_args();assert not a.output.exists();a.output.parent.mkdir(exist_ok=True,parents=True)
raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest();assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
B,S,T=0x140000000,0x7f000000000,0x7d000000000
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64);u.mem_map(B,(len(raw)+4095)&~4095);u.mem_write(B,raw);u.mem_map(S,4096);u.mem_map(T,4096)
class Offsets(C.Structure):_fields_=[('fields',C.c_uint32*10),('extra',C.c_uint32)]
lib=C.CDLL(str(a.probe));lib.kernel_offsets_probe.argtypes=[C.POINTER(Offsets),C.c_int32];lib.kernel_offsets_probe.restype=C.c_int32
thresholds=[0x2800,0x295a,0x3839,0x3ad7,0x3fab,0x42ee,0x4563,0x47bb,0x4a65,0x5867,0x6658,0x6d60]
values=[-2147483648,-1,0,1,2147483647]+[x+d for x in thresholds for d in [-1,0,1]]
rng=random.Random(9588);writes=[]
def write(uc,access,address,n,value,_):writes.append([address-B,n,value&0xffffffff])
u.hook_add(U.UC_HOOK_MEM_WRITE,write,begin=B+0x5eb140,end=B+0x5eb380)
for build in values:
 original=struct.pack('<11I',*(rng.getrandbits(32) for _ in range(11)));o=Offsets.from_buffer_copy(original)
 u.mem_write(B+0x5eb128,struct.pack('<i',build));u.mem_write(B+0x5eb358,original[:40]);u.mem_write(B+0x5eb144,original[40:])
 u.reg_write(X.UC_X86_REG_RSP,S+0x800);u.mem_write(S+0x800,struct.pack('<Q',T));u.reg_write(X.UC_X86_REG_RAX,0x123456789abcdef0);writes.clear()
 u.emu_start(B+0xc9588,T,count=1000)
 expected=bytes(u.mem_read(B+0x5eb358,40))+bytes(u.mem_read(B+0x5eb144,4));ret=u.reg_read(X.UC_X86_REG_RAX)&255
 actual=lib.kernel_offsets_probe(C.byref(o),build);assert actual==ret and bytes(o)==expected,(build,actual,ret,bytes(o).hex(),expected.hex())
 if not ret:assert not writes
 else:assert len(writes)==11
report={'status':'PASS','cases':len(values),'mismatches':0,'original_range':'C9588..C9ADF','signed_comparisons':True,'unsupported_preserves_all_fields':True,'vm':socket.gethostname(),'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'whole_application':False,'utc':datetime.datetime.now(datetime.timezone.utc).isoformat()}
a.output.write_text(json.dumps(report,indent=2));print(json.dumps(report))
