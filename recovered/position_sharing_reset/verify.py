"""EB2 only: unmodified native 1DDC4 zero-argument/no-active-producer path."""
from pathlib import Path
import argparse,ctypes as C,datetime,hashlib,json,os,random,socket,struct
assert socket.gethostname().upper()=='PC-20260922EB2','Identity-verified EB2 only'
p=argparse.ArgumentParser()
for name in ['source','image','probe','output']:p.add_argument('--'+name,type=Path,required=True)
a=p.parse_args();a.output.mkdir(exist_ok=False)
raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
assert raw[0x1ddc4:0x1e0c8]==(a.source/'original_0001ddc4.bin').read_bytes()
k=C.WinDLL('kernel32',use_last_error=True)
k.VirtualAlloc.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32,C.c_uint32];k.VirtualAlloc.restype=C.c_void_p
k.VirtualFree.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32]
k.FlushInstructionCache.argtypes=[C.c_void_p,C.c_void_p,C.c_size_t]
k.CreateEventW.argtypes=[C.c_void_p,C.c_int,C.c_int,C.c_void_p];k.CreateEventW.restype=C.c_void_p
k.WaitForSingleObject.argtypes=[C.c_void_p,C.c_uint32];k.WaitForSingleObject.restype=C.c_uint32
k.CloseHandle.argtypes=[C.c_void_p]
base=k.VirtualAlloc(0x140000000,len(raw),0x3000,0x40);assert base==0x140000000
C.memmove(base,raw,len(raw));assert k.FlushInstructionCache(C.c_void_p(-1),base,len(raw))
event=k.CreateEventW(None,False,False,None);assert event
current={}
@C.WINFUNCTYPE(C.c_long,C.c_void_p)
def first_exception(pointers):
    record,context=struct.unpack('<QQ',C.string_at(pointers,16))
    code,flags,linked,pc,count=struct.unpack_from('<IIQQI',C.string_at(record,152))
    (a.output/'first-exception.json').write_text(json.dumps({'case':current,'code':hex(code),'pc':hex(pc),'count':count},indent=2))
    os._exit(87)
k.AddVectoredExceptionHandler.argtypes=[C.c_uint32,C.c_void_p];k.AddVectoredExceptionHandler.restype=C.c_void_p
handler=k.AddVectoredExceptionHandler(1,C.cast(first_exception,C.c_void_p));assert handler
native=C.CFUNCTYPE(None,C.c_int32,C.c_uint8,C.c_int32,C.c_uint8,C.c_void_p,C.c_uint8)(base+0x1ddc4)
dll=C.CDLL(str(a.probe));cpp=dll.reset_probe;cpp.argtypes=[C.c_void_p];cpp.restype=C.c_uint32
rng=random.Random(0x202611151ddc4);cases=[]
for i in range(64):cases.append({'id':i,'protocol':0,'active':0,'original_executed':True})
for i in range(32):cases.append({'id':64+i,'protocol':[1,255][i%2],'active':[0,1,-1,2147483647][i%4],'original_executed':True})
for i,value in enumerate([1,-1,2147483647]):cases.append({'id':96+i,'protocol':0,'active':value,'original_executed':False})
(a.output/'cases.json').write_text(json.dumps(cases,indent=2)+'\n')
STATE=0x296840;SIZE=0x9148;GUARD=64;rows=[];mismatches=[]
ns=(a.output/'native-snapshots.bin').open('wb');cs=(a.output/'cpp-snapshots.bin').open('wb')
for current in cases:
    state=bytearray(rng.randbytes(SIZE));state[0x9117]=current['protocol'];struct.pack_into('<i',state,0x68,current['active'])
    struct.pack_into('<Q',state,0x138,event)
    before=bytes(state);connected=rng.randrange(256)
    C.memmove(base+STATE,before,SIZE);C.memset(base+STATE-GUARD,0xa7,GUARD);C.memset(base+STATE+SIZE,0xa7,GUARD)
    C.c_uint8.from_address(base+0x28f153).value=connected
    original_result=None
    if current['original_executed']:
        native(0,0,0,0,None,0)
        original_result=C.string_at(base+STATE,SIZE)
        native_event=k.WaitForSingleObject(event,0)
        ns.write(original_result)
    else:native_event=None
    candidate=C.create_string_buffer(b'\xa7'*GUARD+before+b'\xa7'*GUARD,SIZE+2*GUARD)
    result=cpp(C.addressof(candidate)+GUARD);candidate_event=k.WaitForSingleObject(event,0)
    after=candidate.raw[GUARD:GUARD+SIZE];cs.write(after)
    expected=bytearray(before)
    if current['protocol']:expected_result=1
    elif current['active']:expected_result=2
    else:
        expected_result=0
        for offset,size in [(0x64,4),(0xc8,1),(0xb8,8),(0x9026,1),(0x90d0,4)]:expected[offset:offset+size]=b'\0'*size
    guards=C.string_at(base+STATE-GUARD,GUARD)==b'\xa7'*GUARD and C.string_at(base+STATE+SIZE,GUARD)==b'\xa7'*GUARD and candidate.raw[:GUARD]==b'\xa7'*GUARD and candidate.raw[-GUARD:]==b'\xa7'*GUARD
    connected_unchanged=C.c_uint8.from_address(base+0x28f153).value==connected
    ok=result==expected_result and after==expected and (original_result is None or original_result==after) and guards and connected_unchanged and candidate_event==258 and native_event in [None,258]
    row={**current,'match':ok,'result':result,'native_event':native_event,'candidate_event':candidate_event,'guards':guards,'connected_unchanged':connected_unchanged}
    rows.append(row)
    if not ok:
        row['first_cpp_diff']=next((i for i,(x,y) in enumerate(zip(expected,after)) if x!=y),None)
        row['first_native_diff']=next((i for i,(x,y) in enumerate(zip(expected,original_result or expected)) if x!=y),None)
        mismatches.append(row)
ns.close();cs.close()
assert C.string_at(base+0x1ddc4,0x304)==raw[0x1ddc4:0x1e0c8]
(a.output/'runs.json').write_text(json.dumps(rows,indent=2)+'\n')
(a.output/'mismatches.json').write_text(json.dumps(mismatches,indent=2)+'\n')
report={'status':'PASS' if not mismatches else 'FAIL','execution_vm':socket.gethostname(),'native_cpu':True,
        'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'image_sha256':digest,
        'original_differential_cases':96,'candidate_only_active_rejection_cases':3,'state_bytes_compared_per_case':SIZE,
        'mismatches':len(mismatches),'original_code_patches':0,'actual_event_nonsignal_checks':195,
        'full_1ddc4_recovery':False,'scope':'zero arguments, no active producer; protocol-mismatch early return',
        'protected_1eabc_executed':False,'network_io':False,'whole_application':False}
(a.output/'verification.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report),flush=True)
assert k.CloseHandle(event)
k.RemoveVectoredExceptionHandler.argtypes=[C.c_void_p];k.RemoveVectoredExceptionHandler(handler)
assert k.VirtualFree(base,0,0x8000)
raise SystemExit(bool(mismatches))
