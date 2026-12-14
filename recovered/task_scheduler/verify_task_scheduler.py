"""EB2 only: nine actual advance bodies and 4C570, without missing-task stubs."""
from pathlib import Path
import argparse, ctypes as C, datetime, hashlib, json, random, socket, struct, sys, time

assert socket.gethostname().upper() == 'PC-20260922EB2'
sys.path.insert(0, r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p = argparse.ArgumentParser()
for name in ['image', 'probe', 'output']: p.add_argument('--' + name, type=Path, required=True)
a = p.parse_args(); a.output.mkdir(exist_ok=False)
raw = a.image.read_bytes(); digest = hashlib.sha256(raw).hexdigest()
assert digest == '0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
B, P, S, T, R = 0x140000000, 0x7e000000000, 0x7f000000000, 0x7d000000000, 0x50000000
MASK = (1 << 64) - 1
lib = C.CDLL(str(a.probe))
lib.task_scheduler_schema.argtypes = [C.c_void_p]; lib.task_scheduler_schema.restype = C.c_uint32
lib.task_scheduler_probe.argtypes = [C.c_uint32, C.c_void_p, C.c_void_p]; lib.task_scheduler_probe.restype = C.c_uint32
triples = (C.c_uint64 * 2048)(); number = lib.task_scheduler_schema(triples)
fields = [tuple(triples[i * 3:i * 3 + 3]) for i in range(number)]
packet_size = max(off + size for address, size, off in fields)
u = U.Uc(U.UC_ARCH_X86, U.UC_MODE_64)
for address, size in [(B, (len(raw) + 4095) & ~4095), (P, 0x200000), (S, 0x100000), (T, 4096)]: u.mem_map(address, size)
u.mem_write(B, raw)

def offset(address):
    for begin, size, off in fields:
        if begin <= address < begin + size: return off + address - begin
    raise KeyError(hex(address))
def write(packet, address, fmt, *values): struct.pack_into(fmt, packet, offset(address), *values)
def packet_value(packet, address, fmt): return struct.unpack_from(fmt, packet, offset(address))[0]
def reg(name): return u.reg_read(getattr(X, 'UC_X86_REG_' + name.upper()))
def setreg(name, value): u.reg_write(getattr(X, 'UC_X86_REG_' + name.upper()), value & MASK)
def put(address, fmt, *values): u.mem_write(address, struct.pack(fmt, *values))
def get(address, fmt): return struct.unpack(fmt, u.mem_read(address, struct.calcsize(fmt)))[0]
def ret(value=0):
    sp = reg('rsp'); setreg('rip', get(sp, '<Q')); setreg('rsp', sp + 8); setreg('rax', value)

RVAS = {0: 0x4c570, 1: 0x4e0bc, 2: 0x4f0b0, 3: 0x4d964, 4: 0x53420, 5: 0x74b6c,
        6: 0x4868c, 8: 0x51094, 9: 0x4d268, 10: 0x4c0f4, 12: 0x53b40, 13: 0x4a74c}
NAMES = {0: 'finish', 1: 'world', 2: 'controls', 3: 'entity', 4: 'object', 5: 'cache_entity_kind',
         6: 'select_object_count', 8: 'primary', 9: 'secondary', 10: 'spatial', 12: 'reference', 13: 'split'}
TASKS = [1, 2, 3, 4, 8, 9, 10, 12, 13]
RANGES = [(0x4c570, 0x4c5c8), (0x4e0bc, 0x4e1a8), (0x4f0b0, 0x4f148), (0x4d964, 0x4dbc0),
          (0x53420, 0x534d8), (0x74b6c, 0x74c38), (0x4868c, 0x4885c), (0x51094, 0x510f8),
          (0x4d268, 0x4d2e0), (0x4c0f4, 0x4c158), (0x53b40, 0x53ba0), (0x4a74c, 0x4a86c),
          (0x740e8, 0x742c0), (0x54498, 0x54654), (0x49200, 0x494bf), (0x747d4, 0x748d8),
          (0x6b210, 0x72bdb), (0x46f4c, 0x471ca), (0x40f4, 0x41fe), (0x73e84, 0x73eb8)]
state, rows, failures, events, allocation_sizes = {}, [], [], [], {}
heap = P + 0xa0000; calls = 0; event_count = 0; sort_calls = 0; comparisons = 0; start = time.monotonic()

# Reuse the verified secondary_tasks bridge: actual ntdll!qsort calls the
# original machine-code comparator in an independent bounded emulator.
qsort_pointer = struct.unpack_from('<Q', raw, 0x5eab70)[0]
u.mem_map(qsort_pointer & ~4095, 4096)
callback_type = C.CFUNCTYPE(C.c_int, C.c_void_p, C.c_void_p)
native_sort = C.WinDLL('ntdll.dll').qsort
native_sort.argtypes = [C.c_void_p, C.c_size_t, C.c_size_t, callback_type]; native_sort.restype = None
cmpu = U.Uc(U.UC_ARCH_X86, U.UC_MODE_64)
for address, size in [(B + 0x32000, 0x2000), (P, 0x200000), (S, 0x10000), (T, 4096)]: cmpu.mem_map(address, size)
cmpu.mem_write(B + 0x32000, raw[0x32000:0x34000]); callback_error = None
@callback_type
def original_compare(pa, pb):
    global comparisons, callback_error
    try:
        aa, bb = C.c_uint64.from_address(pa).value, C.c_uint64.from_address(pb).value
        cmpu.mem_write(P + 0x1f1000, struct.pack('<QQ', aa, bb)); cmpu.mem_write(S + 0x8008, struct.pack('<Q', T))
        for name, value in [('RSP', S + 0x8008), ('RCX', P + 0x1f1000), ('RDX', P + 0x1f1008),
                            ('EFLAGS', 0x202), ('MXCSR', reg('mxcsr'))]: cmpu.reg_write(getattr(X, 'UC_X86_REG_' + name), value)
        cmpu.emu_start(B + 0x32f38, T, count=1000)
        assert cmpu.reg_read(X.UC_X86_REG_RIP) == T
        comparisons += 1
        return C.c_int32(cmpu.reg_read(X.UC_X86_REG_EAX)).value
    except Exception as exc:
        callback_error = repr(exc)
        return 0
def original_sort():
    global sort_calls, callback_error
    address, count, width = reg('rcx'), reg('rdx'), reg('r8')
    assert width == 8 and count <= 96 and reg('r9') == B + 0x32f38
    array = (C.c_uint64 * count).from_buffer_copy(bytes(u.mem_read(address, count * 8)))
    cmpu.mem_write(P, bytes(u.mem_read(P, 0x100000))); callback_error = None
    native_sort(array, count, width, original_compare)
    assert callback_error is None, callback_error
    if count: u.mem_write(address, bytes(array))
    sort_calls += 1; ret()

def boundary(emu, pc, size, user):
    global heap, calls
    if pc == T:
        state['done'] = True; emu.emu_stop(); return
    if T + 0x100 <= pc < T + 0x1e0 and (pc - T - 0x100) % 16 == 0:
        task = (pc - T - 0x100) // 16
        assert task in TASKS
        mutation = get(P + 0x1f0018, '<B')
        events.extend([5, task, mutation, 0, 0, 0, 0, 0])
        if mutation != 0xff: put(B + 0x2a5499, '<B', mutation)
        setreg('rip', B + RVAS[task]); return
    if pc == qsort_pointer: original_sort(); return
    if pc in [B + 0xb46f0, B + 0xb4e5c]:
        resize = pc == B + 0xb4e5c; old = reg('rcx') if resize else 0
        length = reg('rdx') if resize else reg('rcx')
        assert length <= 0x100000 and heap + length <= P + 0x100000
        out = heap; heap += (length + 15) & ~15
        events.extend([4 if resize else 2, old, length, out, 0, 0, 0, 0]); u.mem_write(out, b'\xcd' * length)
        if old:
            previous = allocation_sizes[old]
            if min(length, previous): u.mem_write(out, bytes(u.mem_read(old, min(length, previous))))
        allocation_sizes[out] = length; ret(out); return
    if pc == B + 0x108f80:
        if reg('r8'): u.mem_write(reg('rcx'), bytes(u.mem_read(reg('rdx'), reg('r8'))))
        ret(reg('rcx')); return
    if pc == B + 0x109620:
        if reg('r8'): u.mem_write(reg('rcx'), bytes([reg('rdx') & 255]) * reg('r8'))
        ret(reg('rcx')); return
    if pc == T + 0x300:
        calls += 1; sp = reg('rsp'); vmm, pid, address, out = reg('rcx'), reg('edx'), reg('r8'), reg('r9')
        length, flags = get(sp + 0x28, '<I'), get(sp + 0x38, '<Q')
        assert get(sp + 0x30, '<Q') == 0
        destination = out if P <= out < P + 0x200000 or B <= out < B + 0x2700000 else 0
        events.extend([1, vmm, pid, address, destination, length, flags, calls])
        api = get(P + 0x1f0034, '<I')
        if calls == get(P + 0x1f0030, '<I') or not api or address < R or address - R + length > 0x40000: ret(0); return
        if length: u.mem_write(out, bytes(u.mem_read(P + 0x110000 + address - R, length)))
        ret(api); return
    if not any(B + lo <= pc < B + hi for lo, hi in RANGES):
        state['unknown'] = hex(pc); emu.emu_stop()
def fault(emu, access, address, size, value, user):
    state['fault'] = {'pc': hex(reg('rip')), 'address': hex(address), 'access': access, 'size': size}; return False
u.hook_add(U.UC_HOOK_BLOCK, boundary); u.hook_add(U.UC_HOOK_MEM_INVALID, fault)
put(B + 0x5eac98, '<Q', T + 0x300)
for task in TASKS: put(B + 0x16f480 + task * 8, '<Q', T + 0x100 + task * 16)

def finish():
    result = {'status': 'FAIL' if failures else 'PASS', 'cases': len(rows), 'mismatches': len(failures),
              'execution_vm': socket.gethostname(), 'utc': datetime.datetime.now(datetime.timezone.utc).isoformat(),
              'seconds': time.monotonic() - start, 'allocator_events': event_count,
              'native_sort_calls': sort_calls, 'original_comparator_calls': comparisons,
              'image_sha256': digest, 'probe_sha256': hashlib.sha256(a.probe.read_bytes()).hexdigest(),
              'source_identity': {path.name: hashlib.sha256(path.read_bytes()).hexdigest()
                                  for path in Path(__file__).parent.iterdir() if path.is_file()},
              'functions': {NAMES[key]: hex(value) for key, value in RVAS.items()},
              'actual_helpers': ['expire_entity', 'object_catalog lookup and failed remote misses',
                                 'primary/secondary/spatial compact', 'reference insert and count',
                                 'ntdll qsort with original comparator'],
              'boundaries': ['exact-size allocator/reallocator', 'CRT copy/memset',
                             'VMM read ABI with explicit data/failure',
                             'finish test callback wrapper mutates current then runs real task'],
              'unsupported_tasks': [0, 5, 6, 7, 11], 'all_14_tasks': False,
              'whole_application': False, 'real_vmm_io': False}
    for name, value in [('verification-task-scheduler.json', result), ('runs.json', rows),
                        ('failures.json', failures), ('schema.json', fields)]:
        (a.output / name).write_text(json.dumps(value, indent=2) + '\n', encoding='utf-8')
    print(json.dumps(result), flush=True)

def test(op, packet, label):
    global heap, calls, event_count
    state.clear(); state.update(done=False, unknown=None, fault=None)
    events.clear(); allocation_sizes.clear(); calls = 0
    for address, size, off in fields: u.mem_write(address, bytes(packet[off:off + size]))
    heap = P + get(P + 0x1f0010, '<I')
    for ptr, cap, width in [(0x2a6e98, 0x2a6ea0, 8), (0x2a6f70, 0x2a6f78, 8),
                            (0x2a6fb0, 0x2a6fb8, 8), (0x2a6fc0, 0x2a6fc8, 24)]:
        address = get(B + ptr, '<Q')
        if address: allocation_sizes[address] = max(0, get(B + cap, '<i')) * width
    for name in ['rax', 'rbx', 'rcx', 'rdx', 'rsi', 'rdi', 'rbp', 'r8', 'r9', 'r10', 'r11', 'r12', 'r13', 'r14', 'r15']: setreg(name, 0)
    setreg('rsp', S + 0x80008); setreg('eflags', 0x202); setreg('mxcsr', get(P + 0x1f0008, '<I')); put(reg('rsp'), '<Q', T)
    if op in TASKS: setreg('rcx', P + 0x1f0001)
    elif op == 5:
        setreg('rcx', get(P + 0x1f0020, '<Q')); setreg('rdx', get(P + 0x1f0028, '<B'))
    error = None
    try: u.emu_start(B + RVAS[op], 0, timeout=2000000, count=750000)
    except (U.UcError, AssertionError, KeyError) as exc: error = repr(exc)
    if not state['done'] or error:
        rows.append({'id': label, 'match': False})
        failures.append({'id': label, 'kind': 'original-boundary', 'state': dict(state), 'error': error, 'original_events': events[:]})
        (a.output / 'failed-input.bin').write_bytes(packet); finish(); raise SystemExit(1)
    if op in TASKS: put(P + 0x1f0000, '<B', reg('al'))
    put(P + 0x1f0010, '<I', heap - P)
    expected = bytearray(packet)
    for address, size, off in fields: expected[off:off + size] = u.mem_read(address, size)
    data = C.create_string_buffer(bytes(packet)); out_events = (C.c_uint64 * 32768)()
    count = lib.task_scheduler_probe(op, data, out_events)
    actual, actual_events = data.raw[:packet_size], list(out_events[:count])
    match = expected == actual and events == actual_events
    event_count += sum(events[i] in [2, 4] for i in range(0, len(events), 8)); rows.append({'id': label, 'match': match})
    if not match:
        differences = []
        for address, size, off in fields:
            x, y = expected[off:off + size], actual[off:off + size]
            if x != y:
                positions = [i for i, (left, right) in enumerate(zip(x, y)) if left != right]
                differences.append({'address': hex(address), 'differences': len(positions),
                                    'first': [{'offset': hex(i), 'original': x[i:i + 16].hex(), 'recovered': y[i:i + 16].hex()} for i in positions[:24]]})
        failures.append({'id': label, 'kind': 'differential', 'fields': differences,
                         'original_events': events[:], 'recovered_events': actual_events})
        (a.output / 'failed-input.bin').write_bytes(packet); finish(); raise SystemExit(1)
    if len(rows) % 256 == 0: print(json.dumps({'completed': len(rows), 'mismatches': len(failures)}), flush=True)
    return bytearray(actual)

rng = random.Random(0x4c570)
def new(n):
    data = bytearray(rng.randbytes(packet_size))
    def w(rva, fmt, *values): write(data, B + rva, fmt, *values)
    def a(off, fmt, *values): write(data, P + off, fmt, *values)
    now = [0, 1, 2000, 2001, MASK, 1 << 63, (1 << 63) - 1][n % 7]
    generation = [0, 1, 2, 0xffffffff, 0xfffffffe][n % 5]
    w(0x2876b0, '<Q', now); w(0x2876c8, '<I', generation)
    w(0x2a5499, '<B', TASKS[n % len(TASKS)])
    for i in range(14): w(0x2a7238 + i, '<B', [0, 1, 2, 255][(n + i) % 4]); w(0x2a7250 + i * 8, '<Q', (now - i - 1) & MASK)
    for rva in [0x2a75e0, 0x2a75e8, 0x2a75f0, 0x2a7618]:
        w(rva, '<Q', (now - [0, 1999, 2000, 2001, 1 << 63, MASK][n // 3 % 6]) & MASK)
    for rva in [0x2a52ee, 0x2a52fc, 0x2a5385]: w(rva, '<BB', n % 6, [0, 0, 0, 1, 255][n // 6 % 5])
    w(0x2a4a64, '<i', n % 3); w(0x2a4a30, '<Qii', R + 0x1000, n % 3, 2)
    w(0x2a5398, '<Q', 0 if n % 4 == 0 else 0x12340000); w(0x2a53a0, '<Q', 0 if n % 4 == 1 else 0x23450000)
    w(0x2a5410, '<I', generation); w(0x2a53b0, '<i', n % 9); w(0x2a53cc, '<i', n % 9 if n % 3 else n % 9 + 1)
    w(0x2a5384, '<B', n // 6 % 8); w(0x2a52fe, '<B', n // 8 % 2); w(0x2a52ff, '<B', n // 9 % 3)
    w(0x2a53d0, '<QQ', 0x34560000, 0x34560010)
    w(0x2a53e0, '<II', [0, 7, 8, 1, 39, 1025][n % 6], [8, 7, 0, 1, 1026, 39][n // 2 % 6])
    w(0x2a5418, '<Q', P + 0x40000)
    for rva in [0x2a53e8, 0x2a53f0, 0x2a5400, 0x2a5408]: w(rva, '<Q', 0x12340000 + rva)
    for rva in [0x2a5494, 0x2a5487, 0x2a53b6]: w(rva, '<B', n // 7 % 3)
    w(0x2a5420, '<I', n % 8); w(0x2a5424, '<I', [0, 1, 2, 0xffffffff, 0x80000000][n // 3 % 5])
    w(0x2a5428, '<I', [0, 1, 2, 199, 200][n // 5 % 5]); w(0x2a5440, '<I', [0, 1, 2, 199, 200, 201, 0xffffffff, 0x80000000][n % 8])
    w(0x2a5430, '<Q', (now - [0, 9999, 10000, 10001, 1 << 63][n // 5 % 5]) & MASK)
    w(0x2a5438, '<Q', 0 if n // 3 % 4 == 0 else 0x34560000)
    w(0x2a53b4, '<BB', n // 4 % 2, n // 8 % 2); w(0x2a5397, '<B', n % 4); w(0x2a5490, '<i', n // 9 % 3)
    w(0x2a7570, '<Q', P + 0x74000); a(0x74008, '<I', [0, 1, 1920, 16777217, 0x7fffffff, 0xffffffff][n % 6])
    w(0x2a5d80, '<Q', P + 0x42000)
    for i in range(128):
        node = 0x42000 + i * 0x1a0
        a(node, '<Q', 0 if (i + n) % 5 == 0 else 0x56780000 + i * 8)
        a(node + 0xc, '<B', (i + n) % 3); a(node + 0x29, '<I', (i + n) % 4); a(node + 0x48, '<I', [0, 1, 2, 198, 200, 201][i % 6]); a(node + 0x198, '<Q', 0)
    w(0x2a5498, '<B', [0, 1, 2, 255][n // 5 % 4]); w(0x2a7220, '<I', n % 5)
    for rva in [0x2a71ac, 0x2a71b4, 0x2a71e8]: w(rva, '<I', [0, 1, 2, 16, 0xffffffff, 0x80000000][(n + rva) % 6])
    w(0x2a71b8, '<Q', R + 0x20000); w(0x2a71c0, '<i', n % 17); w(0x2a71c8, '<Q', P + 0x70000)
    w(0x2a71f0, '<Q', R + 0x20000); w(0x2a71fc, '<i', [-1, 0, 1, 16][n % 4])
    w(0x2a71f8, '<i', [-1, 0, 1, 16][n % 4] if n // 4 % 2 else n % 17); w(0x2a7200, '<Q', P + 0x70000)
    w(0x2a7208, '<i', n % 5); w(0x2a720c, '<i', n % 5); w(0x2a7210, '<i', n % 5 if n // 3 % 2 else n % 5 + 1)
    for active, phase, count, end in [(0x2a5475, 0x2a6eb0, 0x2a6e84, 0x2a6e8c),
                                     (0x2a5477, 0x2a6f7c, 0x2a6f5c, 0x2a6f64),
                                     (0x2a5484, 0x2a6fd0, 0x2a6f9c, 0x2a6fa4),
                                     (0x2a5476, 0x2a6f34, 0x2a6f20, 0x2a6f28)]:
        w(active, '<B', [0, 1, 2, 255][n // 4 % 4]); w(phase, '<I', n % 4); w(count, '<i', n % 17)
        w(end, '<I', n % 17 if n // 8 % 2 else n % 17 + 1)
    for ptr, cap, off in [(0x2a6e98, 0x2a6ea0, 0x64000), (0x2a6f70, 0x2a6f78, 0x64800),
                          (0x2a6fb0, 0x2a6fb8, 0x65000), (0x2a6fc0, 0x2a6fc8, 0x66000)]:
        capacity = [0, 1, 16, 128][n // 7 % 4]
        w(ptr, '<Q', 0 if not capacity and n % 2 else P + off); w(cap, '<i', capacity)
    w(0x2a6e70, '<Q', P + 0x50000); w(0x2a6f48, '<Q', P + 0x58000); w(0x2a6f88, '<Q', P + 0x60000)
    w(0x2a6f10, '<Q', P + 0x20000); w(0x2a6f38, '<I', generation); w(0x2a6fcc, '<I', generation)
    coords = [0, 0x80000000, 1, 0x3f800000, 0xbf800000, 0x43960000, 0xc3960000, 0x7f800000, 0xff800000, 0x7fc12345, 0x7f812345, 0x7f7fffff]
    for i in range(64):
        node = 0x50000 + i * 0x160; a(node, '<Q', 0 if (n + i) % 4 == 0 else 0x12340000 + i * 16); a(node + 0x158, '<Q', 0)
        node = 0x60000 + i * 0x48; a(node, '<Q', 0 if (n + i) % 4 == 0 else 0x34560000 + ((i * 17) % 64) * 16)
        a(node + 0x30, '<Q', 0x200000 + i % 17 * 8); a(node + 0x40, '<Q', 0)
        for j in range(3): a(node + 0x20 + j * 4, '<I', coords[(n + i + j) % len(coords)])
    for i in range(32):
        node = 0x58000 + i * 0x90; a(node, '<Q', 0 if (n + i) % 4 == 0 else 0x23450000 + i * 16)
        a(node + 0xc, '<B', [0, 1, 0x1d, 255][(n + i) % 4]); a(node + 0x78, '<Qi', P + 0x68000 + i * 32, (n + i) % 5); a(node + 0x88, '<Q', 0)
        for j in range(3): a(node + 0x50 + j * 4, '<I', coords[(n + i + j) % len(coords)])
        for j in range(4): a(0x68000 + i * 32 + j * 8, '<Q', 0x300000 + (i + j) % 17 * 8)
    for i in range(2048):
        node = 0x20000 + i * 0x30
        a(node, '<Q', 0 if (n + i) % 19 else 0x78900000 + i * 8); a(node + 0x18, '<Q', P + 0x75000); a(node + 0x28, '<Q', 0)
    a(0x75000, '<I', generation)
    w(0x2a6480, '<Q', R); w(0x2a6f00, '<Q', P + 0x10000); w(0x2a6f08, '<Q', P + 0x11000); w(0x2a7538, '<Q', P)
    w(0x28eff4, '<i', n % 2); w(0x28f038, '<Q', 0x12345); w(0x28f054, '<I', 789)
    for i in range(1024): a(i * 0x30, '<IBB', i, 1, i % 40); a(i * 0x30 + 0x28, '<Q', 0); a(0x11000 + i * 16, '<QQ', 0, 0)
    for i in range(120): a(0x10000 + i * 8, '<Q', 0)
    for i in range(128):
        node = 0x40000 + i * 0x20; a(node, '<Q', 0); a(node + 0x18, '<Q', 0)
    query = 0x34560000; bucket = (((query >> 3) * 0x397f4a7c15 & MASK) >> 32) & 127
    node = 0x40000 + bucket * 32
    a(node, '<Q', [0, query, query + 8][n % 3]); a(node + 8, '<BB', [7, 8, 1][n % 3], n // 3 % 2)
    a(node + 0xc, '<I', [generation, (generation - 1) & 0xffffffff, (generation - 2) & 0xffffffff][n // 5 % 3])
    if n % 7 == 0:
        a(node + 0x18, '<Q', P + 0x41000); a(0x41000, '<Q', query); a(0x41008, '<BB', 7, 0)
        a(0x4100c, '<I', generation); a(0x41018, '<Q', 0)
    a(0x1f0000, '<B', 0x5a); a(0x1f0001, '<B', [0, 1, 0x55, 0xff][n % 4])
    a(0x1f0008, '<I', [0x1f80, 0x9fc0, 0x3f80, 0x5f80, 0x7f80][n % 5]); a(0x1f0010, '<I', 0xa0000)
    a(0x1f0018, '<B', 0xff); a(0x1f0020, '<Q', query); a(0x1f0028, '<B', [0, 1, 7, 8, 255][n % 5])
    a(0x1f0030, '<I', 0); a(0x1f0034, '<I', 0)
    return data

for op in [1, 2, 3, 4, 5, 6, 8, 9, 10, 12, 13]:
    for n in range(160): test(op, new(n), f'{NAMES[op]}-{n}')
for task in TASKS:
    for n in range(48):
        data = new(n); write(data, B + 0x2a5499, '<B', task)
        write(data, P + 0x1f0018, '<B', 0xff if n % 3 else TASKS[(TASKS.index(task) + 1) % len(TASKS)])
        test(0, data, f'finish-task{task}-{n}')
for n in range(8):
    data = new(n); write(data, B + 0x2a5499, '<B', 15); test(0, data, f'finish-idle-{n}')

# Repeated actual task calls exercise retained state and initial timestamp clearing.
for task in TASKS:
    data = new(47)
    write(data, B + 0x2a5499, '<B', task)
    for step in range(4): data = test(0, data, f'finish-sequence-task{task}-{step}')
finish()
