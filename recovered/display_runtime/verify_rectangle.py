"""EB2-only differential replay of E9F0C and 79444 read-call contracts.

This replays explicit success/failure/partial-output records at MemReadEx.
It does not install a VMM replacement, simulate a running game, or claim
physical DMA acceptance. The actual 0x101 flags are compared, never removed.
"""
import argparse,ctypes as C,datetime,hashlib,json,pathlib,random,socket,struct,sys
assert socket.gethostname().upper()=='PC-20260922EB2'
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for n in ['image','probe','output']:p.add_argument('--'+n,type=pathlib.Path,required=True)
a=p.parse_args();a.output.mkdir(exist_ok=False);(a.output/'failures').mkdir()
raw=a.image.read_bytes();sha=hashlib.sha256(raw).hexdigest();assert sha=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
base,stack,trap=0x140000000,0x7f000000000,0x7d000000000
storage=C.create_string_buffer(8192);arena=(C.addressof(storage)+4095)&~4095
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
for address,size in [(base,(len(raw)+4095)&~4095),(stack,0x10000),(trap,4096),(arena,4096)]:u.mem_map(address,size)
u.mem_write(base,raw);u.mem_write(trap,b'\xc3'*4096);u.mem_write(base+0x5eac98,struct.pack('<Q',trap+16))
class Source(C.Structure):_fields_=[('handle',C.c_void_p),('pid',C.c_uint32),('reserved',C.c_uint32),('root',C.c_uint64),('first',C.c_int32),('optional',C.c_int32),('last',C.c_int32)]
assert C.sizeof(Source)==40
mask=(1<<64)-1;rng=random.Random(0x4e455052);events=[];records=[];cursor=0;errors=[];original=False;returned=False;failed=0;unknown=[];last_pc=0
READ=C.CFUNCTYPE(C.c_int,C.c_void_p,C.c_uint32,C.c_uint64,C.c_void_p,C.c_uint32,C.c_void_p,C.c_uint64)
def consume(handle,pid,address,out,size,count,flags):
    global cursor
    assert cursor<len(records),('Unexpected read',cursor)
    record=records[cursor];cursor+=1
    assert (handle,pid,address,size,count,flags)==(source.handle,source.pid,record['address'],record['size'],0,0x101),(handle,pid,address,size,count,flags,record)
    data=bytes.fromhex(record['write'])
    if data:
        if original:u.mem_write(out,data)
        else:C.memmove(out,data,len(data))
    events.append([handle,pid,address,size,count,flags,record['write'],record['result']]);return record['result']
@READ
def native_read(handle,pid,address,out,size,count,flags):
    try:return consume(handle or 0,pid,address,out,size,count or 0,flags)
    except Exception as ex:errors.append(repr(ex));return 0
lib=C.CDLL(str(a.probe));probe=lib.rectangle_probe;probe.restype=C.c_uint64;probe.argtypes=[C.c_uint,C.c_void_p,C.POINTER(Source),READ]
def reg(name):return u.reg_read(getattr(X,'UC_X86_REG_'+name.upper()))
def setreg(name,v):u.reg_write(getattr(X,'UC_X86_REG_'+name.upper()),v)
def ret(v):sp=reg('rsp');dest=struct.unpack('<Q',u.mem_read(sp,8))[0];setreg('rax',v&mask);setreg('rsp',sp+8);setreg('rip',dest)
def code(emu,pc,size,_):
    global returned,failed,last_pc
    last_pc=pc
    if pc==trap:returned=True;emu.emu_stop();return
    if pc==trap+16:
        sp=reg('rsp');n=struct.unpack('<I',emu.mem_read(sp+0x28,4))[0];count,flags=struct.unpack('<QQ',emu.mem_read(sp+0x30,16));ret(consume(reg('rcx'),reg('rdx')&0xffffffff,reg('r8'),reg('r9'),n,count,flags));return
    if pc==base+0xa45bc:
        assert reg('rcx')&255==6 and reg('rdx')&0xffffffff==0
        returned=True;failed=6;emu.emu_stop();return
    if not (base+0xe9f0c<=pc<base+0xea061 or base+0x79444<=pc<base+0x794ca):unknown.append(hex(pc));emu.emu_stop()
u.hook_add(U.UC_HOOK_CODE,code)
rows=[];log=(a.output/'cases.jsonl').open('w',encoding='utf-8')
def check(mode,state,metadata):
    global cursor,events,errors,original,returned,failed
    ident=f'rectangle{len(rows):04}';state=bytes(state);C.memmove(arena,state,len(state));cursor=0;events=[];errors=[];original=False
    native=probe(mode,arena,C.byref(source),native_read);cpp=C.string_at(arena,len(state));cpp_events=list(events);assert not errors,errors
    original=True;cursor=0;events=[];returned=False;failed=0;unknown.clear();u.mem_write(arena,state)
    for rva,data in [(0x28f038,struct.pack('<Q',source.handle)),(0x5eb124,struct.pack('<I',source.pid)),(0x5eafa0,struct.pack('<Qiii',source.root,source.first,source.optional,source.last))]:u.mem_write(base+rva,data)
    if mode==1:u.mem_write(base+0x2e8794,state[:16]);u.mem_write(base+0x2e87a8,state[16:32]);u.mem_write(base+0x2e87b8,state[32:40])
    sp=stack+0x8008;u.mem_write(sp,struct.pack('<Q',trap)+bytes(128))
    for r in ['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:setreg(r,0)
    for n in range(16):setreg('xmm'+str(n),0)
    setreg('rsp',sp);setreg('rcx',arena);setreg('mxcsr',0x1f80);setreg('eflags',2);error=None
    try:u.emu_start(base+(0xe9f0c if mode==0 else 0x79444),0,count=20000)
    except Exception as ex:error=repr(ex)
    if mode==1:
        u.mem_write(arena+16,bytes(u.mem_read(base+0x2e87a8,16)));u.mem_write(arena+32,bytes(u.mem_read(base+0x2e87b8,8)))
    actual=bytes(u.mem_read(arena,len(state)));result=(0x8000000000000000|failed) if failed else (reg('rax')&255 if mode==0 else 0)
    ok=not error and not unknown and returned and cpp==actual and cpp_events==events and native==result
    row=dict(id=ident,mode=mode,match=ok,read_events=len(events),metadata=metadata);rows.append(row);log.write(json.dumps(row)+'\n');log.flush()
    if not ok:
        bad=dict(row,error=error,unknown=list(unknown),last_pc=hex(last_pc),returned=returned,native=native,original=result,native_events=cpp_events,original_events=list(events),differences=[i for i,(x,y) in enumerate(zip(cpp,actual)) if x!=y])
        (a.output/'failures'/(ident+'.json')).write_text(json.dumps(bad,indent=2),encoding='utf-8')
        for suffix,data in [('input',state),('cpp',cpp),('original',actual)]: (a.output/'failures'/(ident+'-'+suffix+'.bin')).write_bytes(data)
        raise AssertionError(bad)
    if len(rows)%60==0:print(json.dumps(dict(done=len(rows),mismatches=0)),flush=True)
for n in range(108):
    optional=[0,8,-16,0x7fffffff,-2**31,0][n%6];source=Source(0x1122334455667788,0x99aabbcc,0,rng.getrandbits(64),[0,16,-24,-2**31,2**31-1][n%5],optional,[0,16,-24,-2**31,2**31-1][n//5%5])
    first,second,third=[rng.getrandbits(64) for _ in range(3)]
    rectangle=[-1920,-200,0,880] if n<18 else [rng.randrange(-2**31,2**31) for _ in range(4)]
    if n%9==0:rectangle[2:]=rectangle[:2]
    records=[dict(address=source.root,size=8,write=struct.pack('<Q',first).hex(),result=1),dict(address=(first+source.first)&mask,size=8,write=struct.pack('<Q',second).hex(),result=1)]
    if optional:records.append(dict(address=(second+optional)&mask,size=8,write=struct.pack('<Q',third).hex(),result=1))
    records.append(dict(address=((third if optional else second)+source.last)&mask,size=16,write=struct.pack('<4i',*rectangle).hex(),result=1))
    stop=n%(len(records)+1)
    if stop<len(records):records[stop]['result']=0;records[stop]['write']=records[stop]['write'][:(n%4)*2];records=records[:stop+1]
    elif n%3==0:
        for record in records:record['result']=-1
    for mode in [0,1]:
        state=bytearray(rng.randbytes(128))
        if mode==1:struct.pack_into('<4i',state,0,*([0,0,1920,1080] if n<18 else [rng.randrange(-2**31,2**31) for _ in range(4)]))
        check(mode,state,dict(optional_offset=optional,read_count=len(records),failure=stop if stop<len(records) else None))
log.close();src=pathlib.Path(__file__).resolve().parent
report=dict(status='PASS',cases=len(rows),mismatches=0,modes={str(m):sum(r['mode']==m for r in rows) for m in [0,1]},read_events=sum(r['read_events'] for r in rows),compared_output_bytes=len(rows)*128,execution_vm=socket.gethostname(),utc=datetime.datetime.now(datetime.timezone.utc).isoformat(),image_sha256=sha,probe_sha256=hashlib.sha256(a.probe.read_bytes()).hexdigest(),source_identity={n:hashlib.sha256((src/n).read_bytes()).hexdigest() for n in ['remote_rectangle.hpp','remote_rectangle.cpp','rectangle_probe.cpp','verify_rectangle.py']},flags_preserved='0x101',original_pointer_chains_replaced=False,boundary_models=['VMMDLL_MemReadEx explicit read-call record replay','nonreturning render error 6'],game_fixture_started=False,physical_dma=False,whole_application=False)
(a.output/'verification-rectangle.json').write_text(json.dumps(report,indent=2),encoding='utf-8');print(json.dumps(report),flush=True)
