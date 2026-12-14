"""Verified EB2 only: complete original B045C and native numeric helpers.

The only mapped-image patch redirects the CRT memset boundary to real ntdll.
No original formatter/helper body is replaced; no networking or application
producer is executed. No host execution fallback.
"""
from pathlib import Path
from collections import Counter
import argparse,ctypes as C,datetime,hashlib,json,os,random,socket,struct

assert socket.gethostname().upper()=='PC-20260922EB2','Identity-verified EB2 only'
p=argparse.ArgumentParser()
for name in ['source','image','probe','output']:p.add_argument('--'+name,type=Path,required=True)
a=p.parse_args();a.output.mkdir(exist_ok=False)
image=a.image.read_bytes();digest=hashlib.sha256(image).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
ranges={0xab798:0xab7bf,0xab7c0:0xaba88,0xabd6c:0xabe93,0xabfd8:0xac0b8,
        0xac1a8:0xac28e,0xac380:0xac441,0xad944:0xad965,0xb045c:0xb0cd8}
for lo,hi in ranges.items():assert image[lo:hi]==(a.source/f'original_{lo:08x}.bin').read_bytes()
rng=random.Random(20261115045);cases=[]
def number(value):return 'n:'+format(value&0xffffffffffffffff,'x')
def double(value):return struct.unpack('<Q',struct.pack('<d',value))[0]
def blob(value):return 'b:'+value.hex()
def fmt(value,args):
    if isinstance(value,str):value=value.encode('utf-8')
    cases.append({'id':f'f{len(cases):05}','mode':'format','fmt':value.hex(),'args':args})
values=[0,1,2,7,8,9,15,16,127,128,255,256,32767,32768,65535,65536,0x7fffffff,
        0x80000000,0xffffffff,0x100000000,0x7fffffffffffffff,0x8000000000000000,0xffffffffffffffff]
for typ in ['d','i','u','x','X','o','b']:
    for size in ['','hh','h','l','ll','z']:
        for n in range(40):
            flag=['','0','-','+',' ','#','0#','-+','0 +#','+-0 #'][n%10]
            width=['','1','8','16','31','32','33','64'][n%8]
            precision=['','.0','.1','.2','.8','.32','.33'][n%7]
            raw=values[n] if n<len(values) else rng.getrandbits(64)
            fmt('head|%'+flag+width+precision+size+typ+'|%u|tail',[number(raw),number(47)])
for n in range(140):
    fmt('%'+['','-','+','#','0','0#'][n%6]+['','2','.0','.16','.32','*.*'][n%6]+'p',
        ([number(-18),number(4)] if n%6==5 else [])+[number(values[n%len(values)])])
strings={'s':blob(b'A\x7f\x80\xffBxyz\0'),
         'S':blob('A\u4e2d\u0100\ud834Bxyz\0'.encode('utf-16le','surrogatepass')),
         'e':blob(bytes(x^255 for x in b'A\x7f\x80\xffBxyz\0'))}
for n in range(180):
    typ=['d','llx','s','S','e'][n%5]
    fmt('[%*.*'+typ+']|%u',[number([-25,-1,0,1,4,30][n%6]),number([-3,0,1,5,32][n%5]),
        number(rng.getrandbits(64)) if n%5<2 else strings[typ],number(83)])
for typ,token in list(strings.items())+[('c',number(0xff))]:
    for n in range(96):
        fmt('|%'+['','-','0','+-0#'][n%4]+['','1','5','12'][n//4%4]+['','.0','.1','.3','.8','.32'][n//16]+typ+'|%d',[token,number(-9)])
for typ,token in [('s',blob(b'\0')),('S',blob(b'\0\0')),('e',blob(b'\xff'))]:
    for n in range(12):fmt('[%'+['','-','0'][n%3]+['','.0','.1','10.2'][n//3]+typ+']',[token])
floats=[0.0,-0.0,0.125,0.5,1.5,2.5,3.5,0.0005,1.9995,9.9999995,99.9999995,
        1e9,1e9+1,-1e9-1,float('inf'),float('-inf'),float('nan'),-0.125,0.0000005,0.0000015]
for n in range(900):
    value=floats[n%len(floats)] if n<500 else rng.uniform(-100000,100000)
    fmt('|%'+['','-','+',' ','0','0+','-0'][n%7]+['','2','8','16','40'][n%5]+
        ['','.0','.1','.2','.6','.9','.10','.31','.32','.41'][n%10]+['f','F'][n%2]+'|',[number(double(value))])
for count in [2,3,4]:
    for n in range(120):
        vals=[rng.uniform(-100,100) for _ in range(count)]
        if n<20:vals=[floats[n]]*count
        packed=struct.pack('<'+'f'*count,*vals)
        token=number(struct.unpack('<Q',packed)[0]) if count==2 else blob(packed)
        fmt('|%'+['','-20','+.0','.2','.9'][n%5]+'v'+('' if count==3 and n%2 else str(count))+'|%u',[token,number(71)])
for value,args in [('literal \u4e2d\u6587 %%',[]),('%q/%n/%g/%U/%C',[number(91)]),
                   ('%4294967296d',[number(3)]),('%4294967297u',[number(4)]),
                   ('%0-#+ 08.4d',[number(-128)]),('',[]),('%v5',[blob(struct.pack('<3f',1,2,3))])]:fmt(value,args)
# Mainline JSON emitter's original literal, not a similar invented dialect.
needle=b'["%s","%s",%0.2f,%0.2f,%0.2f,%0.2f,255,'
json_rva=image.find(needle);assert json_rva!=-1
json_format=image[json_rva:image.index(0,json_rva)]
for n in range(40):
    fmt(json_format,[blob(b'actor\0'),blob('name\u4e2d'.encode()+b'\0')]+[number(double(rng.uniform(-100,100))) for _ in range(4)]+
        [number(rng.randint(-10,255)) for _ in range(6)]+[number(double(-0.0)),number(double(1.9995)),blob(b'true\0')]+[number(n+i) for i in range(5)])
for n in range(40):
    fmt('{"name":"%.*s","team":%d,"x":%0.2f,"y":%0.2f}',
        [number(n%8),blob(b'abcdefghijk\0'),number(n-20),number(double(n*0.125)),number(double(-n*0.125))])
for mode in ['u32','u64']:
    for n in range(320):
        cases.append({'id':f'{mode}_{n}','mode':mode,'raw':values[n%len(values)] if n<100 else rng.getrandbits(64),
            'negative':n%3==1,'base':[2,8,10,16][n%4],'precision':[0,1,5,31,32,33,64][n%7],
            'width':[0,1,2,16,31,32,33,64][n%8],'flags':[0,1,2,4,8,16,32,0x400,0x413,0x435,0x12,0x11][n%12],'offset':n%5})
for n in range(480):
    cases.append({'id':f'float_{n}','mode':'float','raw':double(floats[n%len(floats)] if n<300 else rng.uniform(-100,100)),
        'precision':[0,1,2,3,6,9,10,31,32,41][n%10],'width':[0,1,8,20,40,80][n%6],
        'flags':[0,1,2,4,8,0x400,0x401,0x402,0x404,0x40d][n%10],'offset':n%5})
for n in range(80):
    cases.append({'id':f'reverse_{n}','mode':'reverse','bytes':rng.randbytes(n%33).hex(),
                  'width':[0,1,16,31,32,33,64][n%7],'flags':[0,1,2,3,4,0x400][n%6],'offset':n%5})
for value in [b'0',b'123',b'4294967295',b'4294967296',b'18446744073709551616',b'999999999999999999999',b'0123x',b'x123',b'',b'\x80']:
    cases.append({'id':f'parse_{len(cases)}','mode':'decimal','bytes':value.hex()})
(a.output/'cases.json').write_text(json.dumps(cases,indent=2)+'\n')

k=C.WinDLL('kernel32',use_last_error=True)
k.VirtualAlloc.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32,C.c_uint32];k.VirtualAlloc.restype=C.c_void_p
k.VirtualFree.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32]
k.FlushInstructionCache.argtypes=[C.c_void_p,C.c_void_p,C.c_size_t]
base=k.VirtualAlloc(0x140000000,len(image),0x3000,0x40);assert base==0x140000000
C.memmove(base,image,len(image))
memset=C.cast(C.CDLL('ntdll').memset,C.c_void_p).value
patch=b'\x48\xb8'+struct.pack('<Q',memset)+b'\xff\xe0'
C.memmove(base+0x109620,patch,len(patch));assert k.FlushInstructionCache(C.c_void_p(-1),base,len(image))
current={}
@C.WINFUNCTYPE(C.c_long,C.c_void_p)
def first_exception(pointers):
    record,context=struct.unpack('<QQ',C.string_at(pointers,16))
    code,flags,linked,pc,count=struct.unpack_from('<IIQQI',C.string_at(record,152))
    (a.output/'first-exception.json').write_text(json.dumps({'case':current,'code':hex(code),'pc':hex(pc),'count':count},indent=2))
    os._exit(87)
k.AddVectoredExceptionHandler.argtypes=[C.c_uint32,C.c_void_p];k.AddVectoredExceptionHandler.restype=C.c_void_p
handler=k.AddVectoredExceptionHandler(1,C.cast(first_exception,C.c_void_p));assert handler
P=C.c_void_p;Q=C.c_uint64;I=C.c_uint32;Z=C.c_size_t
signatures={
    'format':(0xb045c,I,[P,P,P],'ansi_format'),
    'decimal':(0xab798,I,[P],'ansi_decimal'),
    'reverse':(0xac380,Z,[P,Z,P,Z,I,I],'ansi_reverse'),
    'u32':(0xabfd8,Z,[P,Z,I,C.c_bool,I,I,I,I],'ansi_u32'),
    'u64':(0xac1a8,Z,[P,Z,Q,C.c_bool,I,I,I,I],'ansi_u64'),
    'float':(0xab7c0,Z,[P,Z,C.c_double,I,I,I],'ansi_float')}
dll=C.CDLL(str(a.probe));native={};cpp={}
for name,(rva,result,params,symbol) in signatures.items():
    native[name]=C.CFUNCTYPE(result,*params)(base+rva)
    cpp[name]=getattr(dll,symbol);cpp[name].restype=result;cpp[name].argtypes=params
rows=[];mismatches=[];GUARD=64;SIZE=4096
ns=(a.output/'native-snapshots.bin').open('wb');cs=(a.output/'cpp-snapshots.bin').open('wb')
for current in cases:
    mode=current['mode'];ob=C.create_string_buffer(b'\xa7'*SIZE,SIZE);cb=C.create_string_buffer(b'\xa7'*SIZE,SIZE)
    op=C.addressof(ob)+GUARD;cp=C.addressof(cb)+GUARD;inputs=[]
    if mode=='format':
        fb=C.create_string_buffer(bytes.fromhex(current['fmt'])+b'\0'*8);inputs.append(fb);slots=[]
        for token in current['args']:
            if token.startswith('n:'):slots.append(int(token[2:],16))
            else:
                block=C.create_string_buffer(bytes.fromhex(token[2:])+b'\0'*8);inputs.append(block);slots.append(C.addressof(block))
        arguments=(Q*max(1,len(slots)))(*slots);inputs.append(arguments)
        args=[C.addressof(fb),C.addressof(arguments)]
    elif mode in ['u32','u64']:
        args=[current['offset'],current['raw'],current['negative'],current['base'],current['precision'],current['width'],current['flags']]
    elif mode=='float':
        args=[current['offset'],struct.unpack('<d',struct.pack('<Q',current['raw']))[0],current['precision'],current['width'],current['flags']]
    elif mode=='reverse':
        block=C.create_string_buffer(bytes.fromhex(current['bytes'])+b'\0');inputs.append(block)
        args=[current['offset'],C.addressof(block),len(bytes.fromhex(current['bytes'])),current['width'],current['flags']]
    else:
        block=C.create_string_buffer(bytes.fromhex(current['bytes'])+b'\0');inputs.append(block)
        np=P(C.addressof(block));pp=P(C.addressof(block))
    before=[C.string_at(C.addressof(v),C.sizeof(v)) for v in inputs]
    if mode=='decimal':
        nr=native[mode](C.byref(np));cr=cpp[mode](C.byref(pp));consumed=(np.value-C.addressof(block),pp.value-C.addressof(block))
    else:
        nr=native[mode](op,*args);cr=cpp[mode](cp,*args);consumed=(0,0)
    unchanged=all(C.string_at(C.addressof(v),C.sizeof(v))==old for v,old in zip(inputs,before))
    snapshots=(struct.pack('<QQ',nr,consumed[0])+ob.raw,struct.pack('<QQ',cr,consumed[1])+cb.raw)
    ns.write(snapshots[0]);cs.write(snapshots[1])
    guard_ok=ob.raw[:GUARD]==b'\xa7'*GUARD and cb.raw[:GUARD]==b'\xa7'*GUARD and ob.raw[-GUARD:]==b'\xa7'*GUARD and cb.raw[-GUARD:]==b'\xa7'*GUARD
    ok=snapshots[0]==snapshots[1] and unchanged and guard_ok
    rows.append({'id':current['id'],'mode':mode,'match':ok,'returned':nr,'consumed':consumed[0],'input_unchanged':unchanged,'guards':guard_ok})
    if not ok:
        mismatch={'case':current,'native_return':nr,'cpp_return':cr,'consumed':consumed,'inputs_unchanged':unchanged,'guards':guard_ok,
                  'native_hex':ob.raw.hex(),'cpp_hex':cb.raw.hex()}
        mismatches.append(mismatch)
ns.close();cs.close()
for lo,hi in ranges.items():assert C.string_at(base+lo,hi-lo)==image[lo:hi]
(a.output/'runs.json').write_text(json.dumps(rows,indent=2)+'\n')
(a.output/'mismatches.json').write_text(json.dumps(mismatches,indent=2)+'\n')
report={'status':'PASS' if not mismatches else 'FAIL','execution_vm':socket.gethostname(),'native_cpu':True,
        'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'image_sha256':digest,
        'cases':len(cases),'by_mode':dict(Counter(c['mode'] for c in cases)),'mismatches':len(mismatches),
        'snapshot_bytes_per_case':SIZE+16,'original_ranges_unchanged':{hex(lo):hex(hi) for lo,hi in ranges.items()},
        'actual_json_format_rva':hex(json_rva),'actual_json_format':json_format.decode('ascii'),
        'only_patch':{'rva':'109620','before':image[0x109620:0x109620+len(patch)].hex(),'after':patch.hex(),'target':'actual ntdll!memset'},
        'network_io':False,'producer_executed':False,'whole_application':False}
(a.output/'verification.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report),flush=True)
k.RemoveVectoredExceptionHandler.argtypes=[P];k.RemoveVectoredExceptionHandler(handler)
assert k.VirtualFree(base,0,0x8000)
raise SystemExit(bool(mismatches))
