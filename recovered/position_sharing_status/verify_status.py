"""EB2-only native CPU differential of 1EC14, 10278 and the original formatter.

Only the CRT memset boundary is redirected to the actual system memset.
No protocol, socket, licensing, device, producer-thread or fixture is invoked.
"""
from pathlib import Path
import argparse,ctypes as C,datetime,hashlib,json,os,random,re,socket,struct,subprocess
assert socket.gethostname().upper()=='PC-20260922EB2','Identity-verified EB2 only'
p=argparse.ArgumentParser()
for n in ['source','image','probe','output','objdump']:p.add_argument('--'+n,type=Path,required=True)
a=p.parse_args();a.output.mkdir(exist_ok=False)
raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
assert raw[0x1ec14:0x1ef88]==(a.source/'original_0001ec14.bin').read_bytes()
BASE=0x140000000;SOURCE=0x29f910;PUBLICATION=0x29f990;PUBLICATION_SIZE=0x4f58
k=C.WinDLL('kernel32',use_last_error=True)
k.VirtualAlloc.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32,C.c_uint32];k.VirtualAlloc.restype=C.c_void_p
k.VirtualFree.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32]
k.FlushInstructionCache.argtypes=[C.c_void_p,C.c_void_p,C.c_size_t]
base=k.VirtualAlloc(BASE,len(raw),0x3000,0x40);assert base==BASE,(base,C.get_last_error())
C.memmove(base,raw,len(raw))
crt=C.CDLL('ntdll');memset=C.cast(crt.memset,C.c_void_p).value
stub=b'\x48\xb8'+struct.pack('<Q',memset)+b'\xff\xe0'
C.memmove(base+0x109620,stub,len(stub));assert k.FlushInstructionCache(C.c_void_p(-1),base,len(raw))
@C.WINFUNCTYPE(C.c_long,C.c_void_p)
def first_exception(pointers):
    record,context=struct.unpack('<QQ',C.string_at(pointers,16))
    code,flags,linked,pc,count=struct.unpack_from('<IIQQI',C.string_at(record,152))
    (a.output/'first-exception.json').write_text(json.dumps({'code':hex(code),'pc':hex(pc),'flags':flags,'count':count},indent=2))
    os._exit(87)
k.AddVectoredExceptionHandler.argtypes=[C.c_uint32,C.c_void_p];k.AddVectoredExceptionHandler.restype=C.c_void_p
handler=k.AddVectoredExceptionHandler(1,C.cast(first_exception,C.c_void_p));assert handler
native=C.CFUNCTYPE(C.c_uint64)(base+0x1ec14)
native_rate=C.CFUNCTYPE(None,C.c_void_p,C.c_void_p,C.c_uint64)(base+0x10278)
dll=C.CDLL(str(a.probe));cpp=dll.position_sharing_status_probe
cpp.argtypes=[C.c_void_p,C.c_void_p,C.POINTER(C.c_uint8),C.POINTER(C.c_uint64)];cpp.restype=C.c_int
cpp_rate=dll.position_sharing_rate_probe;cpp_rate.argtypes=[C.c_void_p,C.c_int32];cpp_rate.restype=None
rng=random.Random(20261115112);cases=[]
boundaries=[-2147483648,-1,0,1,1023,1024,10239,10240,102399,102400,2147483647]
for phase in [-2147483648,-1,0,1,2,3,4,2147483647]:
    for protocol in [0,1,255]:
        for description in [0,1,255]:
            for index in [0,1]:
                cases.append({'phase':phase,'protocol':protocol,'description':description,'index':index,
                              'connected':rng.choice([0,1,128,255]),'values':rng.choices(boundaries,k=5),
                              'peer':['','node','\u4f4d\u7f6e\u5171\u4eab \u03b1','x'*32][len(cases)%4]})
for n in range(40):
    cases.append({'phase':3,'protocol':0,'description':n%2,'index':n%2,'connected':0,
                  'values':[rng.randint(-2147483648,2147483647) for _ in range(5)],'peer':'peer-'+str(n)})
# Consecutive original publications retain inactive buffers, flip the selector,
# and return pointers produced by the previous call, not only sentinel values.
for n,phase in enumerate([0,1,3,3,2,3,0,3]):
    cases.append({'phase':phase,'protocol':1 if n in [3,4] else 0,'description':1,'index':None,
                  'connected':None,'values':[30,n*7,n*11,1024+n,102400+n],'peer':'chain'})
(a.output/'cases.json').write_text(json.dumps(cases,indent=2)+'\n')
rows=[];mismatches=[];previous_pub=None;previous_connected=0
native_snapshots=(a.output/'native-snapshots.bin').open('wb');cpp_snapshots=(a.output/'cpp-snapshots.bin').open('wb')
for number,case in enumerate(cases):
    source=bytearray(rng.randbytes(0x78));struct.pack_into('<i',source,0,case['phase'])
    description=case['peer'].encode('utf-16le')+b'\0\0';source[4:4+len(description)]=description
    source[0x46]=case['description'];source[0x47]=case['protocol'];struct.pack_into('<5i',source,0x48,*case['values'])
    if case['index'] is None:
        publication=bytearray(previous_pub);connected=previous_connected
    else:
        publication=bytearray(rng.randbytes(PUBLICATION_SIZE));connected=case['connected']
        for table in [0,0x70,0xe0]:
            for language in range(13):struct.pack_into('<Q',publication,table+language*8,0x7d000000000+table+language*8)
        struct.pack_into('<I',publication,0x4f50,case['index'])
    before=bytes(publication);source_before=bytes(source)
    C.memmove(base+SOURCE,source_before,len(source));C.memmove(base+PUBLICATION,bytes(publication),len(publication))
    C.c_uint8.from_address(base+0x28f153).value=connected
    # Nonoverlapping guards. The gap before publication includes 29F988, which
    # is the independent WSA-started flag and is not owned by this publisher.
    C.memset(base+PUBLICATION-8,0xa7,8);C.memset(base+PUBLICATION+PUBLICATION_SIZE,0xa7,64)
    native_previous=native();native_source=C.string_at(base+SOURCE,len(source));native_pub=C.string_at(base+PUBLICATION,len(publication))
    native_connected=C.c_uint8.from_address(base+0x28f153).value
    guards_ok=C.string_at(base+PUBLICATION-8,8)==b'\xa7'*8 and C.string_at(base+PUBLICATION+PUBLICATION_SIZE,64)==b'\xa7'*64
    source_buffer=C.create_string_buffer(source_before,len(source));publication_buffer=C.create_string_buffer(bytes(publication),len(publication))
    cpp_connected=C.c_uint8(connected);cpp_previous=C.c_uint64()
    result=cpp(source_buffer,publication_buffer,C.byref(cpp_connected),C.byref(cpp_previous))
    native_bytes=native_source+native_pub+bytes([native_connected])+struct.pack('<Q',native_previous)
    cpp_bytes=source_buffer.raw+publication_buffer.raw+bytes([cpp_connected.value])+struct.pack('<Q',cpp_previous.value)
    native_snapshots.write(native_bytes);cpp_snapshots.write(cpp_bytes)
    ok=result==0 and guards_ok and native_source==source_before and native_bytes==cpp_bytes
    if not ok:
        offset=next((i for i,(x,y) in enumerate(zip(native_bytes,cpp_bytes)) if x!=y),None)
        mismatches.append({'case':number,'input':case,'probe_result':result,'guards':guards_ok,'first_diff':offset,
                           'native_previous':hex(native_previous),'cpp_previous':hex(cpp_previous.value)})
    next_index=struct.unpack_from('<I',native_pub,0x4f50)[0]
    expected_index=struct.unpack_from('<I',before,0x4f50)[0]^1
    inactive_ok=all(native_pub[start+lang*512+(next_index^1)*256:start+lang*512+(next_index^1)*256+256]==
                    before[start+lang*512+(next_index^1)*256:start+lang*512+(next_index^1)*256+256]
                    for start in [0x150,0x1b50,0x3550] for lang in range(13))
    assert next_index==expected_index and inactive_ok
    rows.append({'case':number,'match':ok,'phase':case['phase'],'protocol':case['protocol'],
                 'connected_before':connected,'connected_after':native_connected,'buffer_index':next_index,
                 'inactive_buffers_unchanged':inactive_ok,'whole_bytes_compared':len(native_bytes)})
    previous_pub=native_pub;previous_connected=native_connected
native_snapshots.close();cpp_snapshots.close()
rate_values=boundaries+[1022,1025,10238,10241,102398,102401]+[rng.randint(-2147483648,2147483647) for _ in range(100)]
rate_rows=[]
for value in rate_values:
    original_buffer=C.create_string_buffer(b'\xa7'*320,320);candidate_buffer=C.create_string_buffer(b'\xa7'*320,320)
    native_rate(None,C.addressof(original_buffer)+64,value&0xffffffff)
    cpp_rate(C.addressof(candidate_buffer)+64,value)
    ok=original_buffer.raw==candidate_buffer.raw and original_buffer.raw[:64]==b'\xa7'*64 and original_buffer.raw[192:]==b'\xa7'*128
    if not ok:mismatches.append({'rate':value,'native':original_buffer.raw.hex(),'cpp':candidate_buffer.raw.hex()})
    rate_rows.append({'value':value,'match':ok,'native_hex':original_buffer.raw[64:192].hex()})
assembly=subprocess.run([str(a.objdump),'-d','-C',str(a.probe)],capture_output=True,text=True,check=True,timeout=30).stdout
match=re.search(r'(?m)^[0-9a-f]+ <neptune::position_sharing::publish_status\([^\n]+>:\n',assembly);assert match
following=assembly[match.end():];end=re.search(r'(?m)^[0-9a-f]+ <[^\n]+>:\n',following)
body=assembly[match.start():match.end()]+following[:end.start() if end else len(following)]
(a.output/'compiled-publish.asm').write_text(body)
cmpxchg=[line for line in body.splitlines() if 'lock cmpxchg' in line]
xchg=[line for line in body.splitlines() if re.search(r'\bxchg\b',line) and '(' in line]
assert len(cmpxchg)==6,(len(cmpxchg),cmpxchg)
assert len(xchg)==3,(len(xchg),xchg)
assert C.string_at(base+0x1ec14,0x374)==raw[0x1ec14:0x1ef88]
assert C.string_at(base+0x10278,0xbb)==raw[0x10278:0x10333]
(a.output/'mismatches.json').write_text(json.dumps(mismatches,indent=2)+'\n')
(a.output/'runs.json').write_text(json.dumps(rows,indent=2)+'\n')
(a.output/'rate-runs.json').write_text(json.dumps(rate_rows,indent=2)+'\n')
report={'status':'PASS' if not mismatches else 'FAIL','execution_vm':socket.gethostname(),
        'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'native_cpu':True,
        'image_sha256':digest,'publisher_cases':len(cases),'rate_cases':len(rate_rows),'languages_per_case':13,
        'consecutive_publications':8,'mismatches':len(mismatches),'state_bytes_compared_per_case':len(native_bytes),
        'compiled_atomic_reads':len(cmpxchg),'compiled_pointer_exchanges':len(xchg),
        'original_functions_unchanged':['1EC14..1EF88','10278..10333','AD968/B0CD8 and formatting helpers'],
        'only_patch':{'rva':'109620','before':raw[0x109620:0x109620+len(stub)].hex(),'after':stub.hex(),'target':'actual ntdll!memset'},
        'network_io':False,'producer_thread_executed':False,'whole_application':False}
(a.output/'verification.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report),flush=True)
k.RemoveVectoredExceptionHandler.argtypes=[C.c_void_p];k.RemoveVectoredExceptionHandler(handler)
assert k.VirtualFree(base,0,0x8000)
raise SystemExit(bool(mismatches))
