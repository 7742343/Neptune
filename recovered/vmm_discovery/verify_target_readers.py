"""EB2: original E71AC/E7524 code versus compiled source, exact read ABI.
Reuses retained original pages and the established process-layout oracle route.
No real device, original process launch, or remote server is involved.
"""
import argparse,ctypes as C,hashlib,json,pathlib,random,socket,struct,sys
assert socket.gethostname().upper()=='PC-20260922EB2'
p=argparse.ArgumentParser()
for key in ('case','probe','output'):p.add_argument('--'+key,type=pathlib.Path,required=True)
a=p.parse_args();assert not a.output.exists()
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
P,I,Q=C.c_void_p,C.c_uint32,C.c_uint64
Read=C.CFUNCTYPE(C.c_int32,Q,I,Q,P,I,C.POINTER(I),Q)
class Memory(C.Structure):_fields_=[('handle',Q),('pid',I),('read',Read)]
class Encoded(C.Structure):_fields_=[(n,I) for n in ('vm','working_set_page','section_base','create_time')]
lib=C.CDLL(str(a.probe));lib.layout_read_probe.argtypes=[I,Q,C.POINTER(Encoded),I,C.POINTER(Memory)];lib.layout_read_probe.restype=Q
raw=(a.case/'capture-01/mapped_image.bin').read_bytes()
assert hashlib.sha256(raw).hexdigest()=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
B,S,H,T=0x140000000,0x7f000000000,0x7e000000000,0x7d000000000
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
for addr,size in [(B,(len(raw)+4095)&~4095),(S,0x100000),(H,0x800000),(T,4096)]:u.mem_map(addr,size)
pages={}
for directory in ['external-module-pages','protected-probe-short4','protected-probe-first1-final-budget','protected-probe-first1-live-private','startup-gap5-file-pages']:
    for f in (a.case/directory).glob('*.bin'):
        try:addr=int(f.name.split('.')[0],16)
        except ValueError:continue
        data=f.read_bytes()
        if len(data)==4096:pages[addr]=data
for addr,data in pages.items():u.mem_map(addr,4096);u.mem_write(addr,data)
exports={int(e['va'],16):e['names'] for m in json.loads((a.case/'module-exports-01.json').read_text()) for e in m['exports'] if e['names']}
api=next(addr for addr,names in exports.items() if 'VMMDLL_MemReadEx' in names)
if not any(lo<=api<=hi for lo,hi,_ in u.mem_regions()):u.mem_map(api&~4095,4096)
u.mem_write(api,b'\xc3');events=[];source_events=[];scenario={};rows=[]
def reg(n):return u.reg_read(getattr(X,'UC_X86_REG_'+n.upper()))
def setreg(n,v):u.reg_write(getattr(X,'UC_X86_REG_'+n.upper()),v)
def original(uc,pc,size,_):
    if pc==T:uc.emu_stop();return
    if pc!=api:raise RuntimeError(('unexpected external',hex(pc),exports.get(pc)))
    n=int.from_bytes(u.mem_read(reg('rsp')+0x28,4),'little');count,flags=struct.unpack('<QQ',u.mem_read(reg('rsp')+0x30,16))
    events.append([reg('rcx'),reg('rdx')&0xffffffff,reg('r8'),n,bool(count),flags])
    if scenario['ok']:u.mem_write(reg('r9'),struct.pack('<Q',scenario['value']))
    if count:u.mem_write(count,struct.pack('<I',8))
    sp=reg('rsp');dest=int.from_bytes(u.mem_read(sp,8),'little');setreg('rax',scenario['ok']&0xffffffff);setreg('rsp',sp+8);setreg('rip',dest)
u.hook_add(U.UC_HOOK_BLOCK,original,begin=1,end=B-1)
u.hook_add(U.UC_HOOK_BLOCK,original,begin=B+len(raw),end=0xffffffffffffffff)
@Read
def source(handle,pid,address,dest,n,count,flags):
    source_events.append([handle,pid,address,n,bool(count),flags])
    if scenario['ok']:C.memmove(dest,struct.pack('<Q',scenario['value']),8)
    return scenario['ok']
rng=random.Random(0xe71ac)
for kind,rva in [(2,0xe71ac),(3,0xe7524)]:
    for index in range(64):
        u.mem_write(B,raw)
        for addr,data in pages.items():u.mem_write(addr,data)
        u.mem_write(S,b'\xa5'*0x100000)
        for n in ['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:setreg(n,H+0x4000)
        setreg('rsp',S+0x80000);setreg('rbp',S+0x80100);setreg('eflags',0x246);u.reg_write(X.UC_X86_REG_GS_BASE,0x3ec000)
        u.mem_write(S+0x80000,struct.pack('<Q',T))
        process=rng.getrandbits(64);mix=rng.getrandbits(32);fields=[rng.getrandbits(32) for _ in range(4)]
        scenario={'ok':[0,1,-1,2][index%4],'value':rng.getrandbits(64)}
        setreg('rcx',process);u.mem_write(B+0x28f038,struct.pack('<Q',17));u.mem_write(B+0x5eb124,struct.pack('<I',0x80001090))
        u.mem_write(B+0x5eb12c,struct.pack('<I',mix));u.mem_write(B+0x5eb134,struct.pack('<4I',*fields));events.clear();source_events.clear()
        u.emu_start(B+rva,0,timeout=1000000,count=500000)
        assert reg('rip')==T,(kind,index,hex(reg('rip')))
        out=lib.layout_read_probe(kind,process,C.byref(Encoded(*fields)),mix,C.byref(Memory(17,0x80001090,source)))
        assert out==reg('rax') and events==source_events,(kind,index,out,reg('rax'),events,source_events)
        rows.append({'kind':kind,'index':index,'events':events,'return':out})
result={'status':'PASS','cases':len(rows),'mismatches':0,'functions':['E71AC','E7524'],'observations':rows,'whole_application':False,'real_dma':False}
a.output.write_text(json.dumps(result,indent=2),encoding='utf-8');print(json.dumps({k:v for k,v in result.items() if k!='observations'}))
