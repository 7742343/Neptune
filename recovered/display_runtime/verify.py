"""EB2-only monitor naming/order and producer-stop original-code comparison.

Win32 calls and allocator/CRT memory primitives are explicit boundaries. The
original control flow, UTF-16 formatter and wide string comparison execute.
This is not a running original Neptune menu or a DMA/hardware test.
"""
import argparse, ctypes as C, datetime, hashlib, json, pathlib, random, socket, struct, sys
assert socket.gethostname().upper() == 'PC-20260922EB2'
sys.path.insert(0, r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for key in ['image','probe','output']:p.add_argument('--'+key,type=pathlib.Path,required=True)
a=p.parse_args();a.output.mkdir(exist_ok=False);(a.output/'failures').mkdir()
raw=a.image.read_bytes();sha=hashlib.sha256(raw).hexdigest()
assert sha=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
base,stack,trap=0x140000000,0x7f000000000,0x7d000000000
capacity=0x20000;storage=C.create_string_buffer(capacity+4096);arena=(C.addressof(storage)+4095)&~4095
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
for address,size in [(base,(len(raw)+4095)&~4095),(stack,0x100000),(trap,4096),(arena,capacity)]:u.mem_map(address,size)
u.mem_write(base,raw);u.mem_write(trap,b'\xc3'*4096)
targets={0:0x78740,1:0x775ec,2:0x77fc4}
allowed=[(0x78740,0x78c58),(0x775ec,0x77611),(0x77fc4,0x78008),(0x775bc,0x775dd),(0xff2b0,0xff2e6),(0xad968,0xad98f),(0xaba88,0xabd6a),(0xabe94,0xabfd8),(0xac0b8,0xac1a8),(0xac290,0xac380),(0xac444,0xac524),(0xb0cd8,0xb1510)]
slots=[0x10b668,0x10b610,0x10b680,0x10b678,0x10b670,0x10b618,0,0x10b298,0x10b1f0]
for index,slot in enumerate(slots):
    if slot:u.mem_write(base+slot,struct.pack('<Q',trap+0x20+index*16))
top,original,returned,last_pc,active_state=0,False,False,0,0
events,unknown,rows,failures,errors=[],[],[],[],[]
scenario={};rng=random.Random(0x4e45504d);compared_bytes=0;api_events=0

def get(address,size):return bytes(u.mem_read(address,size)) if original else C.string_at(address,size)
def put(address,data):
    if original:u.mem_write(address,bytes(data))
    else:C.memmove(address,bytes(data),len(data))
def pack(address,fmt,*v):put(address,struct.pack(fmt,*v))
def allocate(size,log=False):
    global top
    before=top;offset=(top+15)&~15;top=offset+size+32;assert top<capacity
    put(arena+before,b'\xa5'*(top-before))
    if log:events.append(['allocate',size,offset])
    return arena+offset
def blob(data):address=allocate(len(data));put(address,data);return address
def wide(address):
    words=[]
    for n in range(512):
        word=get(address+2*n,2)
        if word==b'\0\0':return b''.join(words).decode('utf-16le',errors='surrogatepass')
        words.append(word)
    raise AssertionError('Unterminated API input')
def text(value,n):
    value=value.encode('utf-16le')+b'\0\0';assert len(value)<=n;return value+bytes(n-len(value))
def reset():
    global top,original,events,errors
    top,original,events,errors=0,False,[],[]
def call_api(index,args):
    sc=scenario
    if index==0:
        handle,out=args;cb=struct.unpack('<I',get(out,4))[0];assert cb==104
        events.append(['GetMonitorInfoW',handle,cb])
        if not sc.get('monitor_ok',True):return 0
        rect=sc.get('info_rect',[-1920,-200,0,880]);put(out,struct.pack('<I8iI',104,*(rect+rect),1)+text(sc.get('gdi','\\\\.\\DISPLAY1'),64));return 1
    if index==1:
        name,which,out=args;before=get(out,220);expect=bytearray(220);struct.pack_into('<H',expect,68,220);assert before==expect
        events.append(['EnumDisplaySettingsW',wide(name),which&0xffffffff,before.hex()]);pack(out+184,'<I',sc.get('frequency',144));return int(sc.get('settings_ok',True))
    if index==2:
        flags,pc,mc=args;assert flags==2;events.append(['GetDisplayConfigBufferSizes',flags])
        pack(pc,'<I',len(sc.get('paths',[])));pack(mc,'<I',sc.get('mode_count',2));return sc.get('sizes_status',0)
    if index==3:
        flags,pc,paths,mc,modes,topology=args;counts=(struct.unpack('<I',get(pc,4))[0],struct.unpack('<I',get(mc,4))[0]);assert flags==2 and topology==0
        events.append(['QueryDisplayConfig',flags,*counts,paths-arena,modes-arena,topology])
        for n,path in enumerate(sc.get('paths',[])):
            data=bytearray(72);struct.pack_into('<QI',data,0,0x112200000000+n,100+n);struct.pack_into('<QI',data,20,0x334400000000+n,200+n);put(paths+n*72,data)
        put(modes,bytes([0x5a])*counts[1]*64)
        if 'returned_paths' in sc:pack(pc,'<I',sc['returned_paths'])
        return sc.get('query_status',0)
    if index==4:
        out=args[0];kind,size,adapter,ident=struct.unpack('<IIQI',get(out,20));assert (kind,size) in [(1,84),(2,420)]
        before=get(out,size);assert before[20:]==bytes(size-20)
        events.append(['DisplayConfigGetDeviceInfo',kind,size,adapter,ident,before.hex()]);n=ident-(100 if kind==1 else 200);path=sc['paths'][n]
        status=path.get('source_status' if kind==1 else 'target_status',0)
        if not status:put(out+(20 if kind==1 else 36),text(path.get('source',sc.get('gdi','\\\\.\\DISPLAY1')) if kind==1 else path.get('friendly','Monitor'),64 if kind==1 else 128))
        return status
    if index==5:
        name,num,out,flags=args;before=get(out,840);assert before==struct.pack('<I',840)+bytes(836) and num==0 and flags==1
        events.append(['EnumDisplayDevicesW',wide(name),num,flags,before.hex()]);put(out+328,text(sc.get('device_id','MONITOR#ABC123#7'),256));return int(sc.get('devices_ok',True))
    if index==7:
        handle,timeout=args;enabled=struct.unpack('<I',u.mem_read(base+0x2e86cc,4) if original else C.string_at(active_state,4))[0]
        events.append(['WaitForSingleObject',handle,timeout&0xffffffff,enabled]);return sc.get('wait_result',0)
    if index==8:
        events.append(['CloseHandle',args[0]]);return int(sc.get('close_result',True))
    raise AssertionError(index)

ALLOC=C.CFUNCTYPE(C.c_void_p,C.c_void_p,C.c_size_t);FREE=C.CFUNCTYPE(None,C.c_void_p,C.c_void_p);FAIL=C.CFUNCTYPE(None,C.c_void_p,C.c_char_p)
@ALLOC
def native_allocate(_,size):return allocate(size,True)
@FREE
def native_free(_,address):events.append(['free',address-arena if address else None])
@FAIL
def native_fail(_,reason):errors.append(str(reason))
class Memory(C.Structure):_fields_=[('user',C.c_void_p),('allocate',ALLOC),('release',FREE),('fail',FAIL)]
memory=Memory(None,native_allocate,native_free,native_fail)
arg_types=[[C.c_uint64,C.c_void_p],[C.c_void_p,C.c_uint,C.c_void_p],[C.c_uint,C.c_void_p,C.c_void_p],[C.c_uint,C.c_void_p,C.c_void_p,C.c_void_p,C.c_void_p,C.c_void_p],[C.c_void_p],[C.c_void_p,C.c_uint,C.c_void_p,C.c_uint],[],[C.c_uint64,C.c_uint],[C.c_uint64]]
callbacks=[]
def make_callback(index):
    def callback(*args):
        try:return call_api(index,[v or 0 for v in args])
        except Exception as ex:errors.append(repr(ex));return 0
    return C.CFUNCTYPE(C.c_int,*arg_types[index])(callback)
for index in range(9):callbacks.append(make_callback(index))
system=(C.c_uint64*7)(*[C.cast(c,C.c_void_p).value for c in callbacks[:7]])
threads=(C.c_uint64*2)(*[C.cast(c,C.c_void_p).value for c in callbacks[7:]])
lib=C.CDLL(str(a.probe));probe=lib.display_probe;probe.argtypes=[C.c_uint]+[C.c_uint64]*5;probe.restype=C.c_uint64
def reg(name):return u.reg_read(getattr(X,'UC_X86_REG_'+name.upper()))
def setreg(name,v):u.reg_write(getattr(X,'UC_X86_REG_'+name.upper()),v)
def ret(v):sp=reg('rsp');dest=struct.unpack('<Q',u.mem_read(sp,8))[0];setreg('rax',v&0xffffffffffffffff);setreg('rsp',sp+8);setreg('rip',dest)
def code(emu,pc,size,_):
    global returned,last_pc
    last_pc=pc
    if pc==trap:returned=True;emu.emu_stop();return
    if trap+0x20<=pc<trap+0xb0 and (pc-trap-0x20)%16==0:
        index=(pc-trap-0x20)//16;args=[reg(r) for r in ['rcx','rdx','r8','r9']][:len(arg_types[index])]
        for n in range(4,len(arg_types[index])):args.append(struct.unpack('<Q',u.mem_read(reg('rsp')+0x28+(n-4)*8,8))[0])
        ret(call_api(index,args));return
    if pc==base+0xb46f0:ret(allocate(reg('rcx'),True));return
    if pc==base+0xb4dd4:events.append(['free',reg('rcx')-arena if reg('rcx') else None]);ret(0);return
    if pc==base+0x109620:put(reg('rcx'),bytes([reg('rdx')&255])*reg('r8'));ret(reg('rcx'));return
    if pc==base+0x108f80:put(reg('rcx'),get(reg('rdx'),reg('r8')));ret(reg('rcx'));return
    if pc==base+0xfee90:ret(len(wide(reg('rcx'))));return
    if pc==base+0xfaeec:
        value=wide(reg('rcx'));n=value.find(chr(reg('rdx')&65535));ret(reg('rcx')+n*2 if n>=0 else 0);return
    if not any(base+lo<=pc<base+hi for lo,hi in allowed):unknown.append(hex(pc));emu.emu_stop()
u.hook_add(U.UC_HOOK_CODE,code)
log=(a.output/'cases.jsonl').open('w',encoding='utf-8')
def check(name,mode,args):
    global top,original,events,returned,active_state,compared_bytes,api_events
    ident=f'display{len(rows):04}';args=list(args)+[0]*(5-len(args));active_state=args[0]
    before=C.string_at(arena,top);start_top=top;events=[];native=probe(mode,*args)&0xffffffff;native_top=top;cpp=C.string_at(arena,top);cpp_events=list(events)
    assert not errors,errors
    top,original,events,returned=start_top,True,[],False;unknown.clear();u.mem_write(arena,before)
    if mode==0:
        offset=args[0]-arena;u.mem_write(base+0x2e86e8,before[offset:offset+128]);u.mem_write(base+0x2e8788,before[offset+128:offset+130]);u.mem_write(base+0x2e87a4,before[offset+132:offset+136])
    elif mode==2:
        offset=args[0]-arena
        for at,rva,size in [(0,0x2e86cc,4),(8,0x2e86d0,8),(16,0x2e86d8,1),(24,0x2e86e0,8)]:u.mem_write(base+rva,before[offset+at:offset+at+size])
    sp=stack+0x80008;u.mem_write(sp,struct.pack('<Q',trap)+bytes(128))
    for r in ['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:setreg(r,0)
    setreg('rsp',sp);setreg('mxcsr',0x1f80);setreg('eflags',2)
    if mode==0:setreg('rdx',args[1]);setreg('r9',args[2])
    elif mode==1:setreg('rcx',args[0]);setreg('rdx',args[1])
    error=None
    try:u.emu_start(base+targets[mode],0,count=300000,timeout=3000000)
    except Exception as ex:error=repr(ex)
    if mode==0:
        for at,rva,size in [(0,0x2e86e8,128),(128,0x2e8788,2),(132,0x2e87a4,4)]:u.mem_write(args[0]+at,bytes(u.mem_read(base+rva,size)))
    elif mode==2:u.mem_write(args[0],bytes(u.mem_read(base+0x2e86cc,4)))
    actual=bytes(u.mem_read(arena,top));result=reg('rax')&0xffffffff
    ok=returned and not error and not unknown and cpp==actual and cpp_events==events and (mode==2 or native==result)
    row=dict(id=ident,name=name,mode=mode,match=ok,compared_bytes=max(top,native_top),events=len(events));rows.append(row);log.write(json.dumps(row)+'\n');log.flush();compared_bytes+=row['compared_bytes'];api_events+=len(events)
    if not ok:
        bad=dict(row,scenario=scenario,error=error,unknown=list(unknown),last_pc=hex(last_pc),returned=returned,native=native,original=result,native_events=cpp_events,original_events=list(events),native_top=native_top,original_top=top,differences=[i for i,(x,y) in enumerate(zip(cpp,actual)) if x!=y][:40]);failures.append(bad)
        (a.output/'failures'/(ident+'.json')).write_text(json.dumps(bad,indent=2),encoding='utf-8')
        for suffix,data in [('input',before),('cpp',cpp),('original',actual)]: (a.output/'failures'/(ident+'-'+suffix+'.bin')).write_bytes(data)
        raise AssertionError(bad)
    top,original,events=native_top,False,[]
    if len(rows)%40==0:print(json.dumps(dict(done=len(rows),mismatches=0,latest=name)),flush=True)

scenarios=[{'monitor_ok':False},{'settings_ok':False},{'sizes_status':5},{'query_status':122,'paths':[{}]}, {'paths':[]}, {'paths':[{}]}]
for name in ['A','Abc123','12345678','ABCDEFGH trailing space','ABC DEF','ABC-123','中ABC','','1234567中']:
    scenarios.append({'paths':[{'friendly':name}]})
for path in [{'source_status':5},{'source':'\\\\.\\DISPLAY2'},{'target_status':5},{'friendly':''}]:scenarios.append({'paths':[path,{'friendly':'Second99'}]})
for dev_id in ['MONITOR#ZXCV123456#tail','MONITOR##tail','ONE#missing','nohash','MONITOR#中- A#suffix']:
    scenarios.append({'sizes_status':5,'device_id':dev_id})
for gdi in ['\\\\.\\DISPLAY8','----a-B c9','中文设备1','----','', '123456789abcdefgh']:
    scenarios.append({'sizes_status':5,'devices_ok':False,'gdi':gdi})
scenarios += [{'frequency':f,'paths':[{}]} for f in [0,1,59,60,144,240,0xffffffff]]
for n in range(36):
    paths=[{'source_status':5} for _ in range(n%5)]+[{'friendly':rng.choice(['Good1234','Invalid name','No-Name',''])}]
    scenarios.append({'paths':paths,'frequency':rng.choice([0,59,60,120,144,165,240]),'query_status':5 if n%7==0 else 0,'mode_count':n%4,'settings_ok':n%6!=0})
for n,scenario in enumerate(scenarios):
    reset();state=blob(bytes(136));count=n%4;pack(state+128,'<hHI',count,0x1234,[0,60,240][n%3])
    if n&1:pack(state+count*32,'<Q',allocate(64))
    rectangle=blob(struct.pack('<4i',-1920,-200,0,880));check('append-monitor-fallbacks',0,[state,0x12340000+n,rectangle,C.addressof(system),C.addressof(memory)])
reset();scenario={'paths':[{}]};state=blob(bytes(136));rectangle=blob(struct.pack('<4i',0,0,1920,1080))
for n in range(6):check('append-up-to-four',0,[state,0x9000+n,rectangle,C.addressof(system),C.addressof(memory)])
for n in range(128):
    reset();scenario={};aa=blob(bytes(32));bb=blob(bytes(32));x,y=rng.choice([-2**31,-1920,-1,0,1,1920,2**31-1]),rng.randrange(-4096,4096)
    pack(aa+8,'<4i',x,y,0,0);pack(bb+8,'<4i',x if n%3 else rng.randrange(-2**31,2**31),y if n%5==0 else rng.randrange(-4096,4096),0,0)
    check('monitor-position-order',1,[aa,bb])
for n in range(48):
    reset();scenario={'wait_result':[0,258,0xffffffff][n%3],'close_result':n%2==0};state=blob(b'\xa5'*32);pack(state,'<I',[0,1,2,0xffffffff][n%4]);pack(state+8,'<Q',0x12340000+n);pack(state+16,'<B',[0,1,2,255][n%4]);pack(state+24,'<Q',0x55660000+n)
    check('stop-producer-order-and-optional-handle',2,[state,C.addressof(threads)])
log.close();src=pathlib.Path(__file__).resolve().parent
report=dict(status='PASS',cases=len(rows),mismatches=len(failures),modes={str(m):sum(r['mode']==m for r in rows) for m in targets},compared_arena_bytes=compared_bytes,api_and_heap_events=api_events,image_sha256=sha,probe_sha256=hashlib.sha256(a.probe.read_bytes()).hexdigest(),execution_vm=socket.gethostname(),utc=datetime.datetime.now(datetime.timezone.utc).isoformat(),source_identity={f.name:hashlib.sha256(f.read_bytes()).hexdigest() for f in src.iterdir() if f.is_file()},original_formatter_replaced=False,original_wide_compare_replaced=False,boundary_models=['Win32 display API input/output contracts','WaitForSingleObject/CloseHandle','allocation/free','CRT memcpy/memset/wcslen/wcschr'],whole_application=False)
(a.output/'verification.json').write_text(json.dumps(report,indent=2),encoding='utf-8');print(json.dumps(report),flush=True)
