"""EB2-only test oracle, never a recovered-source application.

Execute a private reference image on the guest CPU. External calls and CRT
boundaries are explicit test inputs; unexpected imported calls terminate the
owned probe. No original business code is shipped by the recovered library.
"""
import ctypes as C
import datetime
import hashlib
import json
import os
from pathlib import Path
import socket
import struct
import sys
import time

assert socket.gethostname().upper() == 'PC-20260922EB2'
root = Path(sys.argv[1])
out = root / sys.argv[2]
out.mkdir(exist_ok=False)
enumeration = sys.argv[3] if len(sys.argv) > 3 else 'empty'
initial = int(sys.argv[4]) if len(sys.argv) > 4 else 0
assert enumeration in ['empty', 'one', 'mixed'] and initial in [0, 1]
profiles = [] if enumeration == 'empty' else [('USB', 'USB Serial Device (COM7)')]
if enumeration == 'mixed':
    profiles = [('PCI', 'PCI Serial Device (COM1)'), ('USB', 'Unrelated USB device'),
                ('USB', 'USB Serial Device (COM21)'), ('USB', 'USB Serial Device (COM4)'),
                ('USB', 'USB Serial Device (COM12)'), ('USB', 'USB Serial Device (COM2)'),
                ('USB', 'USB Serial Device (com9)'), ('USB', 'USB Serial Device (COM9999)')]
options = json.loads((root/sys.argv[5]).read_text(encoding='utf8')) if len(sys.argv)>5 else {}
profiles = options.get('profiles', profiles)
serial_open = options.get('serial_open', 'fail')
serial_reply = options.get('serial_reply', 'empty')
assert serial_open in ['fail', 'success']

raw = (root / 'capture-01/mapped_image.bin').read_bytes()
digest = hashlib.sha256(raw).hexdigest()
assert digest == '0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
base = 0x140000000
kernel = C.WinDLL('kernel32', use_last_error=True)
system_crt = C.CDLL('ntdll')
system_crt.atoi.argtypes = [C.c_void_p]
system_crt.atoi.restype = C.c_int
system_crt.qsort.argtypes = [C.c_void_p,C.c_size_t,C.c_size_t,C.c_void_p]
system_crt.qsort.restype = None
kernel.VirtualAlloc.argtypes = [C.c_void_p, C.c_size_t, C.c_uint32, C.c_uint32]
kernel.VirtualAlloc.restype = C.c_void_p
kernel.FlushInstructionCache.argtypes = [C.c_void_p, C.c_void_p, C.c_size_t]
kernel.FlushInstructionCache.restype = C.c_int
kernel.GetCurrentProcess.restype = C.c_void_p
address = kernel.VirtualAlloc(base, len(raw), 0x3000, 0x40)
assert address == base, (address, C.get_last_error())
C.memmove(base, raw, len(raw))
# The VM wrappers inspect bytes of two historical API pages. They are evidence
# inputs, not live system libraries. Map as read-only/NX, never execute them.
manifest = json.loads((root/'migration-manifest.json').read_text(encoding='utf8'))
pages = {int(p.stem, 16): p.read_bytes() for p in (root/'external-module-pages').glob('*.bin')}
kernel.VirtualProtect.argtypes = [C.c_void_p, C.c_size_t, C.c_uint32, C.POINTER(C.c_uint32)]
kernel.VirtualProtect.restype = C.c_int
for region in sorted({address & ~65535 for address in pages}):
    mapped = kernel.VirtualAlloc(region, 65536, 0x3000, 4)
    assert mapped == region, ('historical-page address conflict', hex(region), mapped, C.get_last_error())
    for address, data in pages.items():
        if address & ~65535 == region:
            assert len(data) == 4096 and hashlib.sha256(data).hexdigest() == manifest['page_origins'][hex(address)]['sha256']
            C.memmove(address, data, len(data))
    old = C.c_uint32()
    assert kernel.VirtualProtect(region, 65536, 2, C.byref(old))
events = []
callbacks = []
patches = []
heap = []
state = {'index': 0, 'sleeps': 0}
registry=dict(options.get('history',{}))
log = (out / 'events.jsonl').open('w', encoding='utf8', newline='\n')

def emit(name, **kw):
    event = {'name': name, **kw}
    events.append(event)
    log.write(json.dumps(event, ensure_ascii=False) + '\n')
    log.flush()

def fail(name, detail):
    emit('UNEXPECTED_BOUNDARY', boundary=name, detail=detail)
    print(json.dumps({'error': name, 'detail': detail}), flush=True)
    os._exit(86)

def callback(name, count, fn=None):
    def invoke(*args):
        if fn is None:
            fail(name, [hex(x) for x in args])
        try:
            return fn(*args)
        except BaseException as exc:
            fail(name, {'error':type(exc).__name__ + ': ' + str(exc), 'arguments':[hex(x) for x in args]})
    f = C.CFUNCTYPE(C.c_uint64, *([C.c_uint64] * count))(invoke)
    callbacks.append(f)
    return C.cast(f, C.c_void_p).value

def write(address, data):
    C.memmove(address, data, len(data))

def patch_jump(rva, address, name):
    replacement = b'\xff\x25\0\0\0\0' + struct.pack('<Q', address)
    patches.append({'rva': hex(rva), 'name': name, 'before': C.string_at(base+rva, 14).hex(), 'after': replacement.hex()})
    write(base+rva, replacement)

def observe_original(rva, count, prefix_length, expected_prefix, before, after=None):
    prefix = raw[rva:rva+prefix_length]
    assert prefix.hex() == expected_prefix
    # These explicitly checked prefixes contain no relative control/data refs.
    target = kernel.VirtualAlloc(None, 4096, 0x3000, 0x40)
    assert target
    write(target, prefix+b'\xff\x25\0\0\0\0'+struct.pack('<Q',base+rva+prefix_length))
    original = C.CFUNCTYPE(C.c_uint64,*([C.c_uint64]*count))(target)
    def wrapper(*args):
        before(*args)
        result = original(*args)
        if after is not None:
            after(result,*args)
        return result
    patch_jump(rva,callback('observe original '+hex(rva),count,wrapper),'observe original '+hex(rva))

def setup_class(guid, enumerator, parent, flags):
    assert C.string_at(guid, 16).hex() == '78e9364d25e3ce11bfc108002be10318'
    assert enumerator == parent == 0 and flags == 2
    result = 0x1eb2 if options.get('classes_valid',True) else 0xffffffffffffffff
    emit('SetupDiGetClassDevsW', flags=flags, result=result)
    return result

def enum_device(handle, index, info):
    assert handle == 0x1eb2 and 0 <= index <= len(profiles)
    assert C.c_uint32.from_address(info).value == 32
    state['index'] = index
    if index < len(profiles):
        write(info, struct.pack('<I', 32)+bytes.fromhex('78e9364d25e3ce11bfc108002be10318')+struct.pack('<IQ', 42+index, 0))
    emit('SetupDiEnumDeviceInfo', index=index, result=int(index<len(profiles)))
    return int(index<len(profiles))

def property_a(handle, info, prop, regtype, output, capacity, required):
    prop &= 0xffffffff
    capacity &= 0xffffffff
    assert handle == 0x1eb2 and regtype == required == 0
    assert (prop, capacity) in [(0x16, 8), (0xc, 64)]
    profile = profiles[state['index']]
    value = profile[0 if prop == 0x16 else 1]
    result = int(len(value.encode('latin1'))+1<=capacity)
    if len(profile)>2:
        result &= profile[2 if prop==0x16 else 3]
    if not result:
        emit('SetupDiGetDeviceRegistryPropertyA', property=prop, value=value, result=0)
        return 0
    write(output, value.encode('latin1')+b'\0')
    emit('SetupDiGetDeviceRegistryPropertyA', property=prop, value=value, result=1)
    return 1

def destroy(handle):
    assert handle == 0x1eb2
    emit('SetupDiDestroyDeviceInfoList', result=1)
    return 1

def open_file(path, access, share, security, disposition, flags, template):
    access &= 0xffffffff
    share &= 0xffffffff
    disposition &= 0xffffffff
    flags &= 0xffffffff
    name = C.string_at(path).decode('ascii')
    assert name.startswith('\\\\.\\COM')
    assert access == 0xc0000000 and share == security == template == 0
    assert disposition == 3 and flags == 0x40000000
    allowed=options.get('open_success_bauds',[state.get('baud')])
    if state.get('configured') and 'open_bauds_after_config' in options:
        allowed=options['open_bauds_after_config']
    baud_allowed=state.get('baud') in allowed
    state['opens']=state.get('opens',0)+1
    result = 0x2eb2 if serial_open=='success' and baud_allowed and not (options.get('fail_reopen') and state['opens']>1) else -1
    emit('CreateFileA', path=name, baud=state.get('baud'), result=result)
    return result & 0xffffffffffffffff

def sort_items(ptr, count, size, comparator):
    assert count <= 32 and size == 12 and comparator == base+0x8380
    # Execute the same OS export and the real 8380 comparator, including tie
    # ordering. Python's stable sort is not an original qsort implementation.
    system_crt.qsort(ptr,count,size,comparator)
    items = [C.string_at(ptr+i*12, 12) for i in range(count)]
    emit('qsort', count=count, after=[item.split(b'\0')[0].decode('ascii') for item in items])
    return 0

def sleep(ms):
    assert ms == 100 and state['sleeps'] < 80
    state['sleeps'] += 1
    emit('Sleep', milliseconds=ms)
    change=options.get('sleep_changes',{}).get(str(state['sleeps']),{})
    for name,rva in [('buttons',0x28dc91),('connected',0x28dc92)]:
        if name in change:
            write(base+rva,bytes([change[name]]));emit('external_state_input',field=name,value=change[name])
    return 0

def read_setting(key, dest, length, flag):
    key = C.string_at(key).decode('ascii')
    assert key.startswith('kmbox_history_') and length == 33 and flag&255 == 1
    records=registry
    data=bytes.fromhex(records[key]) if key in records else bytes(33)
    found=int(key in records) if 'history' in options else initial
    assert len(data)==33
    if found:write(dest,data)
    emit('read_setting', key=key, found=found, data=data.hex() if found else None)
    return found

def write_setting(key, source, length):
    key = C.string_at(key).decode('ascii')
    assert (key == 'kmboxnet_data' or key.startswith('kmbox_history_')) and length == 33
    data=C.string_at(source,length).hex();result=int(options.get('write_setting_ok',True))
    if result:registry[key]=data
    emit('write_setting', key=key, data=data, result=result)
    return result

def delete_setting(key):
    key=C.string_at(key).decode('ascii');result=int(options.get('delete_setting_ok',True))
    if result:registry.pop(key,None)
    emit('delete_setting', key=key, result=result)
    return result

def memcpy(dest, source, length):
    assert length <= 65536
    C.memmove(dest, source, length)
    return dest

def memset(dest, byte, length):
    assert length <= 65536
    C.memset(dest, byte&255, length)
    return dest

def memcmp(left,right,length):
    assert length<=65536
    a=C.string_at(left,length);b=C.string_at(right,length)
    result=next((x-y for x,y in zip(a,b) if x!=y),0)
    emit('memcmp',left=a.hex(),right=b.hex(),length=length,result=result)
    return result&0xffffffff

def event(a,b,c,d):
    assert a==b==c==d==0
    result=0 if options.get('fail_api')=='CreateEventA' else 0x3eb2
    emit('CreateEventA', result=result)
    return result

def setup_comm(handle, insize, outsize):
    assert handle==0x2eb2 and insize==outsize==1024
    emit('SetupComm', input_buffer=insize, output_buffer=outsize)
    return int(options.get('fail_api')!='SetupComm')

def timeouts(handle, pointer):
    assert handle==0x2eb2
    emit('SetCommTimeouts', data=C.string_at(pointer,20).hex())
    return int(options.get('fail_api')!='SetCommTimeouts')

def get_dcb(handle, pointer):
    assert handle==0x2eb2
    data=bytearray(28);struct.pack_into('<III',data,0,28,9600,1);data[18]=8
    write(pointer,bytes(data));emit('GetCommState', data=data.hex())
    return int(options.get('fail_api')!='GetCommState')

def set_dcb(handle, pointer):
    assert handle==0x2eb2
    emit('SetCommState',data=C.string_at(pointer,28).hex())
    return int(options.get('fail_api')!='SetCommState')

def purge(handle, flags):
    assert handle==0x2eb2 and flags==15
    emit('PurgeComm',flags=flags)
    return int(options.get('fail_api')!='PurgeComm')

def counter(pointer):
    divisor=C.c_int64.from_address(base+0x28f020).value
    assert divisor>0
    state['clock']=state.get('clock',0)+1
    ticks=state['clock']*divisor*10
    write(pointer,struct.pack('<q',ticks));emit('QueryPerformanceCounter',ticks=ticks)
    return 1

def serial_write(handle, data, length, count, overlapped):
    length &= 0xffffffff
    assert handle==0x2eb2 and length<=1024 and overlapped==base+0x28e1e0
    payload=C.string_at(data,length)
    state.update(last_write=payload,last_write_length=length,reads_since_write=0)
    state['configured']=state.get('configured',False) or payload.startswith(bytes.fromhex('dead0500a5'))
    state['write_number']=state.get('write_number',0)+1
    counts=state.setdefault('write_counts',{});counts[payload.hex()]=counts.get(payload.hex(),0)+1
    fault=options.get('fault_by_write',{}).get(payload.hex(),options.get('fault',{}))
    state['fault']=fault
    state['error']=fault.get('error',5)
    write(count,struct.pack('<I',length));emit('WriteFile',data=payload.hex(),length=length)
    return int(fault.get('write_ok',True))

def serial_read(handle, output, capacity, count, overlapped):
    capacity &= 0xffffffff
    assert handle==0x2eb2 and capacity<=1023 and count==base+0x28e198
    replies={'empty':b'', 'prompt':b'>>> ', 'version':b'km.version()\r\nkmbox: 1.0\r\n>>> ',
             'ferrum':b'kmbox: Ferrum\r\n>>> ', 'makcu':b'km.MAKCU\r\n>>> ',
             'nb':b".nb'\r\n>>> ", 'kmbox':b'kmbox:   \r\n>>> '}
    data=replies[serial_reply] if not state.get('reads_since_write',0) else b''
    if not state.get('reads_since_write',0) and 'reply_hex' in options:
        data=bytes.fromhex(options['reply_hex'])
    if not state.get('reads_since_write',0) and 'reply_by_write' in options:
        hexdata=options['reply_by_write'].get(state.get('last_write',b'').hex(),data.hex())
        data=bytes.fromhex(hexdata)
    sequence=options.get('replies_by_occurrence',{}).get(state.get('last_write',b'').hex())
    if not state.get('reads_since_write',0) and sequence:
        index=min(state['write_counts'][state['last_write'].hex()]-1,len(sequence)-1);data=bytes.fromhex(sequence[index])
    chunks=options.get('read_chunks_by_write',{}).get(state.get('last_write',b'').hex())
    if chunks is not None:
        data=bytes.fromhex(chunks[state.get('reads_since_write',0)]) if state.get('reads_since_write',0)<len(chunks) else b''
    assert len(data)<=capacity
    state['reads_since_write']=state.get('reads_since_write',0)+1
    if data:write(output,data)
    write(count,struct.pack('<I',len(data)));emit('ReadFile',data=data.hex())
    return int(state.get('fault',{}).get('read_ok',True))

def overlapped_result(handle, overlapped, count, wait):
    assert handle==0x2eb2 and overlapped==base+0x28e1e0 and wait&0xffffffff==1
    length=state.get('fault',{}).get('transferred',state['last_write_length']);write(count,struct.pack('<I',length))
    emit('GetOverlappedResult',length=length)
    return int(state.get('fault',{}).get('result_ok',True))

def close(handle):
    assert handle in [0x2eb2,0x3eb2]
    emit('CloseHandle',handle=handle)
    return 1

def toast(fmt,a,b,c):
    value=C.wstring_at(fmt)
    emit('toast',format=value,format_rva=hex(fmt-base),label=C.string_at(a).decode('ascii') if '%S' in value else None,
         arguments=[hex(a),hex(b),hex(c)])
    return 0

def allocate(size):
    assert 0<size<=65536
    if not state.get('persistent_initialized'):
        write(base+0x2e7ff8,bytes(8));write(base+0x2e8200,bytes(1));state['persistent_initialized']=True
    item=C.create_string_buffer(size);heap.append(item);ptr=C.addressof(item)
    C.memset(ptr,0xcd,size);emit('allocate',size=size)
    return ptr

def critical(pointer):
    assert pointer==base+0x2e8e30
    return 0

api = {
    'SetupDiGetClassDevsW': (4, setup_class),
    'SetupDiEnumDeviceInfo': (3, enum_device),
    'SetupDiGetDeviceRegistryPropertyA': (7, property_a),
    'SetupDiDestroyDeviceInfoList': (1, destroy),
    'CreateFileA': (7, open_file),
    'qsort': (4, sort_items),
    'Sleep': (1, sleep),
    'GetLastError': (0, lambda: state.get('error',259 if enumeration == 'empty' else 5)),
    'CreateEventA': (4,event), 'SetupComm': (3,setup_comm), 'SetCommTimeouts': (2,timeouts),
    'GetCommState': (2,get_dcb), 'SetCommState': (2,set_dcb), 'PurgeComm': (2,purge),
    'QueryPerformanceCounter': (1,counter), 'WriteFile': (5,serial_write), 'ReadFile': (5,serial_read),
    'GetOverlappedResult': (4,overlapped_result), 'CloseHandle': (1,close),
    'RtlEnterCriticalSection': (1,critical), 'RtlLeaveCriticalSection': (1,critical),
    'atoi': (1,lambda pointer:system_crt.atoi(pointer)&0xffffffff),
}
names = {int(e['va'], 16): m['module']+'!'+e['names'][0]
         for m in json.loads((root/'module-exports-01.json').read_text(encoding='utf8'))
         for e in m['exports'] if e['names']}
wrappers = json.loads((root/'wrapper-resolution-live-170.json').read_text(encoding='utf8'))['results']
wrapped_slots = {}
for entry in wrappers:
    samples = entry['samples']
    if entry.get('same_named_dispatch') and samples[0].get('candidate_api_names'):
        wrapped_slots[int(entry['slotRVA'], 16)] = (samples[0]['candidate_api_names'][0], int(entry['wrapper_va'], 16))

for slot in range(0x10b000, 0x10ba00, 8):
    value = struct.unpack_from('<Q', raw, slot)[0]
    wrapped = wrapped_slots.get(slot)
    name = wrapped[0] if wrapped else names.get(value)
    if name is None:
        continue
    short = name.split('!')[-1]
    count, fn = api.get(short, (4, None))
    target = callback(name, count, fn)
    write(base+slot, struct.pack('<Q', target))
    patches.append({'rva': hex(slot), 'name': name, 'kind': 'test-only import boundary', 'before': hex(value), 'after': hex(target)})
    # Change only the IAT slot. Protector wrappers can share native handlers;
    # overwriting their entry bytes would invalidate unrelated VM operations.

for rva, name, count, fn in [
        (0x108f80, 'CRT memcpy', 3, memcpy), (0x109620, 'CRT memset', 3, memset),
        (0xb2580, 'registry read', 4, read_setting), (0xb2654, 'registry write', 3, write_setting),
        (0xb2468, 'registry delete', 1, delete_setting), (0xa77a0,'toast boundary',4,toast),
        (0xb46f0,'heap boundary',1,allocate),(0x1099c0,'CRT memcmp',3,memcmp),
        (0xa918c,'persistent message boundary',2,lambda kind,fmt:emit('persistent_message',kind=kind&255,text=C.wstring_at(fmt)) or 0)]:
    patch_jump(rva, callback(name, count, fn), name)
def before_open(path, baud, overlapped):
    state['baud']=baud&0xffffffff
    emit('open_serial',path=C.string_at(path).decode('ascii'),baud=state['baud'],overlapped=overlapped&0xffffffff)
observe_original(0x95c4,3,15,'4c8bdc49895b084989731049897b18',before_open)
observe_original(0xb5a8,2,15,'48895c241048896c241866894c2408',
                 lambda value,rate:emit('publish_status',value=value&0xffff,rate=rate&0xffffffff))
observe_original(0xf9b50,2,16,'48895c240848897c24100fb61a488bfa',
                 lambda a,b:emit('strstr',haystack=C.string_at(a).decode('ascii',errors='backslashreplace'),needle=C.string_at(b).decode('ascii',errors='backslashreplace')))
observe_original(0x944c,2,15,'48895c24084889742410574883ec30',
                 lambda data,length:emit('send_serial',data=C.string_at(data,length&0xffffffff).hex()),
                 lambda result,data,length:emit('send_serial_return',result=C.c_int32(result).value))
observe_original(0xa90c,2,15,'488bc4488958084889681048897018',
                 lambda wait,parser:emit('poll_serial',wait=wait&255,parser=hex(parser-base)),
                 lambda result,wait,parser:emit('poll_serial_return',result=C.c_int32(result).value,
                     received=C.c_int32.from_address(base+0x28dd08).value,
                     bytes=C.string_at(base+0x28dd10,max(0,min(1024,C.c_int32.from_address(base+0x28dd08).value))).hex()))
# Optional, explicit unit-test seam for 8694 only. Production recovered source
# never uses these return models. Individual transports have separate original
# instruction regressions; the coordinator's own protected instructions remain.
if 'connections' in options:
    assert options.get('entry')=='connect'
    def modeled_connection(kind):
        def invoke(*args):
            counts=state.setdefault('connection_counts',{});index=counts.get(kind,0);counts[kind]=index+1
            sequence=options['connections'].get(kind,[{'result':-901,'status':0x700}])
            item=sequence[min(index,len(sequence)-1)]
            strings=[C.string_at(ptr).decode('ascii') for ptr in args] if kind!='serial' else []
            emit('connection_input_model',kind=kind,index=index,strings=strings,result=item['result'],status=item['status'])
            C.CFUNCTYPE(C.c_uint64,C.c_uint64,C.c_uint64)(base+0xb5a8)(item['status'],0)
            return item['result']&0xffffffff
        return invoke
    for rva,kind,count in [(0xbaf8,'network',3),(0x8fb4,'nbnet',3),(0xaca8,'dhz',3),(0x976c,'serial',0)]:
        patch_jump(rva,callback('connection input '+kind,count,modeled_connection(kind)),'explicit coordinator unit input '+kind)

# Current-thread hardware observation of known type24 bytecode target references.
# No predicate or return is forced; addresses are only read by the original CPU.
assert options.get('entry')=='serial'
watch={'armed':False,'events':0,'addresses':[]}
watch_entry_byte=C.string_at(base+0x976c,1)
assert watch_entry_byte==b'\x40'
patches.append({'rva':'0x976c','name':'owned type24 target-reference observation entry','before':watch_entry_byte.hex(),'after':'cc'})
write(base+0x976c,b'\xcc')
(out/'patches.json').write_text(json.dumps(patches, indent=2)+'\n', encoding='utf8')
assert kernel.FlushInstructionCache(kernel.GetCurrentProcess(), base, len(raw))
arg = C.create_string_buffer(65536)
@C.WINFUNCTYPE(C.c_long, C.c_void_p)
def first_fault(pointers):
    record, context = struct.unpack('<QQ', C.string_at(pointers, 16))
    exception = C.string_at(record, 152)
    code, flags, linked, pc, count = struct.unpack_from('<IIQQI', exception)
    info = list(struct.unpack_from('<15Q', exception, 32))[:count]
    if code==0xe0424242:
        C.c_uint32.from_address(context+48).value|=0x10
        C.c_uint64.from_address(context+112).value=0
        C.c_uint64.from_address(context+104).value=0
        watch['armed']=False;emit('target_watch_disarmed',reason='owned_function_return')
        return -1
    if code==0x80000003 and pc==base+0x976c and not watch['armed']:
        assert C.c_uint64.from_address(context+112).value==0, 'Preserve an existing debugger owner'
        rsp=C.c_uint64.from_address(context+152).value
        C.c_uint32.from_address(context+48).value|=0x10
        watch['addresses']=[base+int(v,0) for v in options['watch_rvas']]
        assert 1<=len(watch['addresses'])<=4
        for i,address in enumerate(watch['addresses']):C.c_uint64.from_address(context+72+i*8).value=address
        C.c_uint64.from_address(context+104).value=0
        # Local read/write byte watch; no instruction single-stepping.
        C.c_uint64.from_address(context+112).value=sum((1<<(i*2))|(3<<(16+i*4)) for i in range(len(watch['addresses'])))
        write(pc,watch_entry_byte);C.c_uint64.from_address(context+248).value=pc
        watch['armed']=True
        emit('target_watch_armed',addresses=[hex(v) for v in watch['addresses']],context_flags=hex(C.c_uint32.from_address(context+48).value))
        assert kernel.FlushInstructionCache(kernel.GetCurrentProcess(),pc,1)
        return -1
    if code==0x80000004 and watch['armed']:
        dr6=C.c_uint64.from_address(context+104).value
        if dr6&15:
            C.c_uint64.from_address(context+104).value=0
            if not base<=pc<base+len(raw):
                C.c_uint64.from_address(context+112).value=0
                emit('target_watch_disarmed',pc=hex(pc));watch['armed']=False
                return -1
            watch['events']+=1
            assert watch['events']<=80,'Bounded target-reference observation'
            values=list(struct.unpack('<17Q',C.string_at(context+120,136)))
            emit('target_reference_read',pc=hex(pc),dr6=hex(dr6),
                 addresses=[hex(v) for v in watch['addresses']],
                 last_command=state.get('last_write',b'').hex(),
                 registers={k:hex(v) for k,v in zip(['rax','rcx','rdx','rbx','rsp','rbp','rsi','rdi','r8','r9','r10','r11','r12','r13','r14','r15','rip'],values)},
                 nearby_code=C.string_at(pc-16,32).hex())
            return -1
    if code == 0xc0000005 and len(info) > 1 and info[0] == 8 and pc in names:
        name = names[pc]
        short = name.split('!')[-1]
        if short not in api:
            fail('unmodeled historical API', name)
        argc, fn = api[short]
        target = callback(name, argc, fn)
        C.c_uint64.from_address(context+248).value = target
        emit('historical_api_dispatch', api=name)
        return -1
    # Windows x64 CONTEXT register fields (Rax through Rip).
    register_names = ['rax','rcx','rdx','rbx','rsp','rbp','rsi','rdi','r8','r9','r10','r11','r12','r13','r14','r15','rip']
    regs = dict(zip(register_names, [hex(x) for x in struct.unpack('<17Q', C.string_at(context+120, 136))]))
    code_bytes = C.string_at(pc, 32).hex() if base <= pc < base+len(raw)-32 else None
    emit('first_native_exception', code=hex(code), flags=flags, pc=hex(pc), info=[hex(x) for x in info], registers=regs, instruction_bytes=code_bytes)
    print(json.dumps(events[-1]), flush=True)
    os._exit(87)
kernel.AddVectoredExceptionHandler.argtypes = [C.c_uint32, C.c_void_p]
kernel.AddVectoredExceptionHandler.restype = C.c_void_p
assert kernel.AddVectoredExceptionHandler(1, C.cast(first_fault, C.c_void_p))
entry_rva=0x976c if options.get('entry')=='serial' else 0x8694
if 'language' in options:
    write(base+0x28eff4,struct.pack('<I',options['language']))
if 'saved' in options:
    data=bytes.fromhex(options['saved']);assert len(data)==33
    write(base+0x28e208,data)
if 'testing_lock' in options:
    write(base+0x28e200,struct.pack('<Q',options['testing_lock']))
for name,rva in [('buttons',0x28dc91),('connected',0x28dc92)]:
    if name in options:write(base+rva,bytes([options[name]]))
capture_ranges=[(0x28dc30,96),(0x28dc80,128),(0x28dcf8,24),(0x28dd10,1024),(0x28e194,80),(0x28e208,33),(0x28e200,8),(0x28e230,62),(0x209450,16)]
if options.get('capture_status'):capture_ranges += [(0x28e2d8,4),(0x28e2e0,3328)]
initial_state = {hex(rva):C.string_at(base+rva,size).hex() for rva,size in capture_ranges}
entry = C.CFUNCTYPE(C.c_uint64, C.c_void_p, C.c_uint64)(base+entry_rva)
emit('begin_original_function', entry_rva=hex(entry_rva),initial=initial, enumeration=enumeration)
start = time.perf_counter()
result = entry(C.addressof(arg), initial)
kernel.RaiseException(0xe0424242,0,0,None)
if options.get('reconnect_after') and C.c_int32(result).value>=0:
    emit('begin_reconnect',entry_rva='0xa8d4')
    result=C.CFUNCTYPE(C.c_uint64)(base+0xa8d4)()
elapsed = time.perf_counter()-start
report = {
    'execution_vm': socket.gethostname(), 'utc': datetime.datetime.now(datetime.timezone.utc).isoformat(),
    'image_sha256': digest, 'script_sha256': hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),
    'scope': 'test-only private original CPU oracle with explicit API/CRT boundaries, not production source',
    'initial': initial, 'enumeration': enumeration, 'entry_rva':hex(entry_rva),'options':options, 'seconds': elapsed, 'result': result,
    'events': events, 'initial_state':initial_state, 'device_state': {hex(rva): C.string_at(base+rva, size).hex() for rva,size in capture_ranges},
    'registry_after':registry,'whole_application': False, 'physical_device': False,
}
(out/'result.json').write_text(json.dumps(report, indent=2)+'\n', encoding='utf8', newline='\n')
print(json.dumps({'result':result,'seconds':elapsed,'events':len(events),'output':str(out)}),flush=True)
