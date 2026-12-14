"""EB2 original E319..E466 vs source; supplied registry inputs, no network."""
import argparse, ctypes as C, hashlib, json, pathlib, random, socket, struct, sys
assert socket.gethostname().upper()=='PC-20260922EB2'
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for key in ('image','probe','output'):p.add_argument('--'+key,type=pathlib.Path,required=True)
a=p.parse_args();a.output.mkdir();raw=a.image.read_bytes()
assert hashlib.sha256(raw).hexdigest()=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
base,stack=0x140000000,0x7f000000000
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64);u.mem_map(base,(len(raw)+4095)&~4095);u.mem_write(base,raw)
u.mem_map(stack,0x10000)
lib=C.CDLL(str(a.probe));lib.startup_radar_size.restype=C.c_size_t
lib.startup_radar_offset.argtypes=[C.c_uint];lib.startup_radar_offset.restype=C.c_size_t
lib.startup_radar_construct.argtypes=[C.c_void_p];lib.startup_radar_restore.argtypes=[C.c_void_p,C.c_void_p]
state=C.create_string_buffer(lib.startup_radar_size());address=C.addressof(state)
fields=[(0x2a73d8,8),(0x2a73e0,38),(0x2a7410,62),(0x2a744e,12)]
offsets=[lib.startup_radar_offset(i) for i in range(4)]
def reg(key):return u.reg_read(getattr(X,'UC_X86_REG_'+key.upper()))
def write(pointer,data):
    if native:u.mem_write(pointer,bytes(data))
    else:C.memmove(pointer,bytes(data),len(data))
def read(pointer,size):return bytes(u.mem_read(pointer,size)) if native else C.string_at(pointer,size)
def cstr(pointer):
    out=bytearray()
    for i in range(256):
        b=read(pointer+i,1)
        if b==b'\0':return out.decode('ascii')
        out+=b
    raise AssertionError('unterminated registry key')
def get(_,area,key,output,count):
    assert area==0;key=cstr(key);n=int.from_bytes(read(count,4),'little');data=values.get(key)
    status=2 if data is None else 0
    if data is not None:
        if output and len(data)>n:status=234
        elif output:write(output,data)
        write(count,struct.pack('<I',len(data)))
    events.append(['get',key,bool(output),n,status])
    return status
def put(_,area,key,data,size):
    assert area==0;events.append(['set',cstr(key),read(data,size).hex(),scenario.get('write_error',0)])
    return scenario.get('write_error',0)
def erase(_,area,key):
    assert area==0;events.append(['delete',cstr(key)]);return 5
P=C.c_void_p;D=C.c_uint32;I=C.c_int32
callbacks=[C.CFUNCTYPE(I,P,I,P,P,P)(get),C.CFUNCTYPE(I,P,I,P,P,D)(put),C.CFUNCTYPE(I,P,I,P)(erase)]
api=(P*8)(0,0,*[C.cast(cb,P).value for cb in callbacks],0,0)
def returned(value=0):
    sp=reg('rsp');u.reg_write(X.UC_X86_REG_RAX,value&0xffffffffffffffff)
    u.reg_write(X.UC_X86_REG_RIP,int.from_bytes(u.mem_read(sp,8),'little'));u.reg_write(X.UC_X86_REG_RSP,sp+8)
def code(_,pc,size,data):
    global stopped
    if pc==base+0xe466:stopped=True;u.emu_stop();return
    if pc==base+0xb2580:
        key,out,capacity,exact=reg('rcx'),reg('rdx'),reg('r8')&0xffffffff,reg('r9')&255
        count=stack+0x100;u.mem_write(count,bytes(4));ok=get(0,0,key,0,count)==0
        n=int.from_bytes(u.mem_read(count,4),'little')
        ok=ok and (n==capacity if exact else n<=capacity)
        if ok:
            u.mem_write(count,struct.pack('<I',capacity));ok=get(0,0,key,out,count)==0
            ok=ok and (not exact or int.from_bytes(u.mem_read(count,4),'little')==capacity)
        returned(int(ok));return
    if pc==base+0xb2654:returned(int(put(0,0,reg('rcx'),reg('rdx'),reg('r8')&0xffffffff)==0));return
    if pc==base+0xb2468:returned(erase(0,0,reg('rcx')));return
    if pc==base+0x108f80:write(reg('rcx'),read(reg('rdx'),reg('r8')));returned(reg('rcx'));return
    if pc==base+0x109be0:write(reg('rcx'),cstr(reg('rdx')).encode()+b'\0');returned(reg('rcx'));return
    assert base+0xe319<=pc<base+0xe466,hex(pc)
u.hook_add(U.UC_HOOK_CODE,code)
rng=random.Random(105);cases=[]
def saved(enabled,host,port):return bytes([enabled])+host.ljust(31,b'\0')+port.ljust(6,b'\0')
def old(enabled,host,port):return bytes([enabled])+host.ljust(16,b'\0')+port.ljust(6,b'\0')
scenarios=[{}, {'v2':saved(1,b'127.0.0.1',b'7891')},
    {'v1':old(1,b'192.168.1.2',b'7000')}, {'v1':old(1,b'192.168.1.2',b'7000'),'write_error':5},
    {'v2':b'wrong','v1':old(1,b'host',b'1234')}, {'v2':saved(0,b'https://host',b'443'),'v1':b'invalid'},
    {'v2':saved(2,b'\x81\x40a\x01 b\x7fc',b'9\x011')}, {'v2':bytes([1])+b'A'*31+b'123456'}]
for i in range(80):
    h=bytes(rng.choice(list(range(1,128))) for _ in range(rng.randrange(1,15)))
    port=str(rng.randrange(1,65536)).encode();scenario={'v2':saved(i%2,h,port)} if i%3==0 else {'v1':old(i%2,h,port)}
    if i%7==0:scenario['write_error']=5
    scenarios.append(scenario)
for index,scenario in enumerate(scenarios):
    values={k:scenario[v] for k,v in [('radar_data_v2','v2'),('radar_data','v1')] if v in scenario}
    seed=[rng.randbytes(size) for rva,size in fields]
    outcomes=[]
    for native in (True,False):
        events=[];stopped=False
        if not native:lib.startup_radar_construct(address)
        for (rva,size),offset,block in zip(fields,offsets,seed):write(base+rva if native else address+offset,block)
        if native:
            u.reg_write(X.UC_X86_REG_RSP,stack+0x8000);u.reg_write(X.UC_X86_REG_R13,2)
            u.reg_write(X.UC_X86_REG_R14,0);u.reg_write(X.UC_X86_REG_R15,1)
            u.emu_start(base+0xe319,0,count=20000);assert stopped
        else:lib.startup_radar_restore(address,api)
        outcomes.append({'fields':[read(base+rva if native else address+offset,size).hex() for (rva,size),offset in zip(fields,offsets)],'events':events})
    row={'case':index,'equal':outcomes[0]==outcomes[1],'original':outcomes[0],'source':outcomes[1]};cases.append(row)
    if not row['equal']:
        (a.output/'failure.json').write_text(json.dumps(row,indent=2),encoding='utf-8');raise AssertionError(row)
(a.output/'cases.json').write_text(json.dumps(cases,indent=2),encoding='utf-8')
report={'status':'PASS','cases':len(cases),'mismatches':0,'original_range':'E319..E466',
        'registry_boundary':'existing B2580/B2654/B2468 contract; complete query/write/delete events',
        'network_contacted':False,'whole_application':False}
(a.output/'verification.json').write_text(json.dumps(report,indent=2),encoding='utf-8');print(json.dumps(report))
