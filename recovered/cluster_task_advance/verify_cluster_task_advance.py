"""EB2 only: task11 advance, real compact and reference insertion, versus original."""
from pathlib import Path
import argparse, ctypes as C, datetime, hashlib, json, random, socket, struct, sys, time

assert socket.gethostname().upper() == 'PC-20260922EB2'
sys.path.insert(0, r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X

p = argparse.ArgumentParser()
for name in ['image', 'probe', 'output']:
    p.add_argument('--' + name, type=Path, required=True)
a = p.parse_args()
a.output.mkdir(exist_ok=False)
raw = a.image.read_bytes()
digest = hashlib.sha256(raw).hexdigest()
assert digest == '0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
B, P, S, T = 0x140000000, 0x7e000000000, 0x7f000000000, 0x7d000000000
MASK = (1 << 64) - 1
lib = C.CDLL(str(a.probe))
lib.cluster_task_advance_schema.argtypes = [C.c_void_p]
lib.cluster_task_advance_schema.restype = C.c_uint32
lib.cluster_task_advance_probe.argtypes = [C.c_uint32, C.c_void_p, C.c_void_p]
lib.cluster_task_advance_probe.restype = C.c_uint32
triples = (C.c_uint64 * 1024)()
number = lib.cluster_task_advance_schema(triples)
fields = [tuple(triples[i * 3:i * 3 + 3]) for i in range(number)]
packet_size = max(off + size for address, size, off in fields)
u = U.Uc(U.UC_ARCH_X86, U.UC_MODE_64)
for address, size in [(B, (len(raw) + 4095) & ~4095), (P, 0x200000), (S, 0x100000), (T, 4096)]:
    u.mem_map(address, size)
u.mem_write(B, raw)

def offset(address):
    for begin, size, off in fields:
        if begin <= address < begin + size:
            return off + address - begin
    raise KeyError(hex(address))

def write(packet, address, fmt, *values):
    struct.pack_into(fmt, packet, offset(address), *values)

def read_packet(packet, address, fmt):
    return struct.unpack_from(fmt, packet, offset(address))[0]

def reg(name):
    return u.reg_read(getattr(X, 'UC_X86_REG_' + name.upper()))

def setreg(name, value):
    u.reg_write(getattr(X, 'UC_X86_REG_' + name.upper()), value & MASK)

def put(address, fmt, *values):
    u.mem_write(address, struct.pack(fmt, *values))

def get(address, fmt):
    return struct.unpack(fmt, u.mem_read(address, struct.calcsize(fmt)))[0]

def ret(value=0):
    sp = reg('rsp')
    setreg('rip', get(sp, '<Q'))
    setreg('rsp', sp + 8)
    setreg('rax', value)

RVAS = [0x73eb8, 0x48dac, 0x48f0c, 0x4ac74]
NAMES = ['vote_73eb8', 'gather_48dac', 'commit_48f0c', 'advance_4ac74']
RANGES = [(0x73eb8, 0x740e8), (0x48dac, 0x49088), (0x4ac74, 0x4b2d4),
          (0x4885c, 0x48b39), (0x747d4, 0x74899)]
state, rows, failures, events, allocation_sizes = {}, [], [], [], {}
heap = P + 0xa0000
event_count = 0
start = time.monotonic()

def boundary(emu, pc, size, user):
    global heap
    if pc == T:
        state['done'] = True
        emu.emu_stop()
        return
    if pc in [B + 0xb46f0, B + 0xb4e5c]:
        resize = pc == B + 0xb4e5c
        old = reg('rcx') if resize else 0
        length = reg('rdx') if resize else reg('rcx')
        assert length <= 0x100000 and heap + length <= P + 0x100000
        out = heap
        heap += (length + 15) & ~15
        events.extend([4 if resize else 2, old, length, out, 0, 0, 0, 0])
        u.mem_write(out, b'\xcd' * length)
        if old:
            previous = allocation_sizes[old]
            if min(length, previous):
                u.mem_write(out, bytes(u.mem_read(old, min(length, previous))))
        allocation_sizes[out] = length
        ret(out)
        return
    if pc == B + 0x108f80:
        length = reg('r8')
        if length:
            u.mem_write(reg('rcx'), bytes(u.mem_read(reg('rdx'), length)))
        ret(reg('rcx'))
        return
    if pc == B + 0x109620:
        if reg('r8'):
            u.mem_write(reg('rcx'), bytes([reg('rdx') & 255]) * reg('r8'))
        ret(reg('rcx'))
        return
    if not any(B + lo <= pc < B + hi for lo, hi in RANGES):
        state['unknown'] = hex(pc)
        emu.emu_stop()

def fault(emu, access, address, size, value, user):
    state['fault'] = {'pc': hex(reg('rip')), 'address': hex(address), 'access': access, 'size': size}
    return False

u.hook_add(U.UC_HOOK_BLOCK, boundary)
u.hook_add(U.UC_HOOK_MEM_INVALID, fault)

def finish():
    result = {
        'status': 'FAIL' if failures else 'PASS', 'cases': len(rows), 'mismatches': len(failures),
        'execution_vm': socket.gethostname(), 'utc': datetime.datetime.now(datetime.timezone.utc).isoformat(),
        'seconds': time.monotonic() - start, 'allocator_events': event_count,
        'image_sha256': digest, 'probe_sha256': hashlib.sha256(a.probe.read_bytes()).hexdigest(),
        'source_identity': {path.name: hashlib.sha256(path.read_bytes()).hexdigest()
                            for path in Path(__file__).parent.iterdir() if path.is_file()},
        'functions': dict(zip(NAMES, [hex(value) for value in RVAS])),
        'actual_helpers': ['4885C cluster compaction and Shell sort', '747D4 reference insertion'],
        'boundaries': ['allocator and reallocator with exact previous allocation sizes',
                       'overlap-safe CRT copy', 'CRT memset'],
        'comparison': ['all exposed globals', 'full one MiB arena', 'allocation order and arguments',
                       'return byte', 'retain byte including unchanged incomplete paths'],
        'whole_application': False, 'real_vmm_io': False,
        'invalid_division_faults_tested': False,
    }
    for name, value in [('verification-cluster-task-advance.json', result), ('runs.json', rows),
                        ('failures.json', failures), ('schema.json', fields)]:
        (a.output / name).write_text(json.dumps(value, indent=2) + '\n', encoding='utf-8')
    print(json.dumps(result), flush=True)

def test(op, packet, label):
    global heap, event_count
    state.clear()
    state.update(done=False, unknown=None, fault=None)
    events.clear()
    allocation_sizes.clear()
    for address, size, off in fields:
        u.mem_write(address, bytes(packet[off:off + size]))
    heap = P + get(P + 0x1f0010, '<I')
    for ptr, cap, width in [(0x2a7148, 0x2a7154, 24), (0x2a7170, 0x2a7164, 32),
                            (0x2a7108, 0x2a7110, 8), (0x2a7128, 0x2a7130, 8),
                            (0x2a7138, 0x2a7140, 24)]:
        address = get(B + ptr, '<Q')
        if address:
            allocation_sizes[address] = max(0, get(B + cap, '<i')) * width
    for name in ['rax', 'rbx', 'rcx', 'rdx', 'rsi', 'rdi', 'rbp', 'r8', 'r9', 'r10', 'r11', 'r12', 'r13', 'r14', 'r15']:
        setreg(name, 0)
    setreg('rsp', S + 0x80008)
    setreg('eflags', 0x202)
    setreg('mxcsr', get(P + 0x1f0008, '<I'))
    put(reg('rsp'), '<Q', T)
    if op == 0:
        setreg('rcx', get(P + 0x1f0000, '<I'))
    elif op == 3:
        setreg('rcx', P + 0x1f0005)
    error = None
    try:
        u.emu_start(B + RVAS[op], 0, timeout=2000000, count=750000)
    except (U.UcError, AssertionError, KeyError) as exc:
        error = repr(exc)
    if not state['done'] or error:
        rows.append({'id': label, 'match': False})
        failures.append({'id': label, 'kind': 'original-boundary', 'state': dict(state), 'error': error,
                         'original_events': events[:]})
        (a.output / 'failed-input.bin').write_bytes(packet)
        finish()
        raise SystemExit(1)
    if op == 3:
        put(P + 0x1f0004, '<B', reg('al'))
    put(P + 0x1f0010, '<I', heap - P)
    expected = bytearray(packet)
    for address, size, off in fields:
        expected[off:off + size] = u.mem_read(address, size)
    data = C.create_string_buffer(bytes(packet))
    out_events = (C.c_uint64 * 32768)()
    count = lib.cluster_task_advance_probe(op, data, out_events)
    actual, actual_events = data.raw[:packet_size], list(out_events[:count])
    match = expected == actual and events == actual_events
    event_count += len(events) // 8
    rows.append({'id': label, 'match': match})
    if not match:
        differences = []
        for address, size, off in fields:
            x, y = expected[off:off + size], actual[off:off + size]
            if x != y:
                positions = [i for i, (left, right) in enumerate(zip(x, y)) if left != right]
                differences.append({'address': hex(address), 'differences': len(positions),
                                    'first': [{'offset': hex(i), 'original': x[i:i + 16].hex(),
                                               'recovered': y[i:i + 16].hex()} for i in positions[:24]]})
        failures.append({'id': label, 'kind': 'differential', 'fields': differences,
                         'original_events': events[:], 'recovered_events': actual_events})
        (a.output / 'failed-input.bin').write_bytes(packet)
        finish()
        raise SystemExit(1)
    if len(rows) % 256 == 0:
        print(json.dumps({'completed': len(rows), 'mismatches': len(failures)}), flush=True)
    return bytearray(actual)

rng = random.Random(0x4ac74)

def layout(capacity):
    history = (capacity * 13 + 7) & ~7
    destinations = (history + capacity * 14 + 7) & ~7
    return history, destinations, destinations + (capacity - 1) * 28

def position_hash(refs, xyz):
    value, factor = 1, 0x9e3779b97f4a7c15
    for reference, (x, y, z) in zip(refs, xyz):
        if reference:
            pair = (x << 32) | y
            value = (((pair ^ ((value ^ reference) * factor & MASK)) * factor & MASK) ^ z) * factor & MASK
    return value

def new(n, phase=None):
    data = bytearray(rng.randbytes(packet_size))
    def w(rva, fmt, *values): write(data, B + rva, fmt, *values)
    def a(off, fmt, *values): write(data, P + off, fmt, *values)
    phase = n % 7 if phase is None else phase
    due = n % 9
    w(0x2876b0, '<Q', [0, 1, MASK, 1 << 63, (1 << 63) - 1, 123456789][n % 6])
    w(0x209010, '<q', [1, 1000, 999999, 4000000, 4000001, -1, -1000000,
                       -4000001, (1 << 63) - 1, -(1 << 63)][n % 10])
    w(0x2a7000, '<Q', P + 0x30000)
    w(0x2a6f10, '<Q', P)
    w(0x2a7108, '<Q', P + 0x58000)
    w(0x2a7110, '<i', 8)
    w(0x2a7114, '<i', due)
    w(0x2a7118, '<I', n % 10)
    w(0x2a711c, '<i', due if n // 7 % 3 else max(0, due - 1))
    w(0x2a7120, '<I', 2)
    w(0x2a7144, '<I', [0, 1, 0xffffffff][n % 3])
    for ptr, cap, off in [(0x2a7128, 0x2a7130, 0x58400), (0x2a7138, 0x2a7140, 0x58800)]:
        capacity = [0, 1, 8, 32][n // 3 % 4]
        w(ptr, '<Q', 0 if not capacity and n % 2 else P + off)
        w(cap, '<i', capacity)
    w(0x2a6ff8, '<i', n % 10)
    w(0x2a6ffc, '<i', n % 33)
    class_capacity = [0, 1, 32, 256][n // 5 % 4]
    w(0x2a7148, '<Q', 0 if not class_capacity and n % 2 else P + 0x59000)
    w(0x2a7150, '<i', n % 33)
    w(0x2a7154, '<i', class_capacity)
    w(0x2a7158, '<I', n // 2 % 33)
    w(0x2a715c, '<i', n % 33 if n // 11 % 3 else max(0, n % 33 - 1))
    w(0x2a7160, '<i', 2)
    # One contiguous result allocation: addresses, owners, reference slots, XYZ slots.
    result_capacity = [0, 1, 32, 256][n // 13 % 4]
    result_base = 0 if not result_capacity and n % 2 else P + 0x5b000
    w(0x2a7164, '<i', result_capacity)
    for rva, index in [(0x2a7170, 0), (0x2a7178, 1), (0x2a7180, 2), (0x2a7188, 3)]:
        w(rva, '<Q', result_base + index * result_capacity * 8 if result_base else 0)
    w(0x2a7190, '<i', n % 33)
    w(0x2a7198, '<i', 1)
    w(0x2a71a8, '<I', phase)
    for rva, bit in [(0x2a5495, 0), (0x2a5496, 1), (0x2a5497, 2)]:
        w(rva, '<B', (n // 7 >> bit) & 1)
    primary_count = n % 17
    secondary_count = n // 17 % 9
    w(0x2a7008, '<i', primary_count)
    w(0x2a70d0, '<i', secondary_count)
    scores = [-2, -1, 0, 1, 3, 9, 10, 127, 128, 129, 0x7fffffff, -0x80000000]
    for i in range(16): w(0x2a7010 + i * 8, '<ii', 101 + i, scores[(n + i) % len(scores)])
    for i in range(8): w(0x2a7090 + i * 8, '<ii', 201 + i, scores[(n + i * 3) % len(scores)])
    w(0x2a70d4, '<i', [0, 101, 102, 201][n // 3 % 4])
    w(0x2a70d8, '<i', [-1, 0, 9, 10, 127, 128][n // 4 % 6])
    w(0x2a70dc, '<i', [0, 102, 201, 202][n // 2 % 4])
    w(0x2a70e0, '<i', [-0x80000000, -1, 0, 1, 2, 3, 31, 32, 33][n // 3 % 9])
    for i in range(2048):
        node = i * 0x30
        a(node, '<Q', 0)
        a(node + 0x18, '<Q', P + 0x70000)
        a(node + 0x28, '<Q', 0)
    a(0x70000, '<I', 0x11223344)
    for i in range(256):
        node = 0x30000 + i * 0xc8
        a(node, '<Q', 0)
        a(node + 0xc0, '<Q', 0)
    coords = [(0, 0, 0), (1, 0, 0), (0x80000000, 0, 0), (0x7fc12345, 1, 0),
              (0x7f812345, 0x7f800000, 0xff800000), (0x3f800000, 0x40000000, 0x40400000),
              (0x43960000, 0xc3960000, 0), (0x7f7fffff, 0xff7fffff, 0x3f800000)]
    patterns = [[0, 1, 1, 1, 4], [0, 3, 1, 1, 4], [0, 2, 1, 1, 4],
                [0, 3, 2, 1, 1], [0, 0, 1, 3, 1], [0, 3, 1, 3, 1],
                [0, 1, 2, 1, 4], [0, 1, 4, 1, 1]]
    total = 0
    for i in range(8):
        node, base, capacity = 0x30000 + i * 0xc8, 0x60000 + i * 0x2000, 32
        h, d, _ = layout(capacity)
        count = (n + i * 3) % 32
        results = (n // 2 + i * 7) % 32
        live = [0, 1, 2, 255][(n // 5 + i) % 4]
        a(0x58000 + i * 8, '<Q', P + node)
        a(node, '<QI', 0x23450000 + i * 0x1000, (n + i) & 0xffffffff)
        a(node + 0xc, '<BBBBB', [0, 1, 2][(n + i) % 3], 0x55, live, n % 2, 1)
        a(node + 0x28, '<Qii', 0x33450000 + i * 0x1000, count, capacity)
        a(node + 0x38, '<Qii', 0x33450000 + i * 0x1000, count, capacity)
        a(node + 0x48, '<i', results)
        for off, value in [(0x50, base), (0x58, base + capacity * 8), (0x60, base + capacity * 12),
                           (0x68, base + d), (0x70, base + d + (capacity - 1) * 8),
                           (0x78, base + d + (capacity - 1) * 16), (0x98, base + h),
                           (0xa0, base + h + capacity * 8), (0xa8, base + h + capacity * 12),
                           (0xb0, base + h + capacity * 13)]:
            a(node + off, '<Q', P + value)
        a(node + 0xb8, '<i', (n + i) % 5)
        a(node + 0xbc, '<i', capacity)
        ref_values, xyz_values = [], []
        pattern = patterns[(n // 7 + i) % len(patterns)]
        for j in range(capacity):
            prior = 0x34560000 + (i * 32 + j) * 16
            value = [0, prior, prior + 16][(n + i + j) % 3]
            # Some complete-list paths have no classification work and must continue.
            if n % 19 == 0: value = 0
            ident = [101, 101, 102, 201, 0, 202][(n + i + j) % 6]
            kind = pattern[j % len(pattern)]
            a(base + j * 8, '<Q', value)
            a(base + capacity * 8 + j * 4, '<I', ident)
            a(base + capacity * 12 + j, '<B', kind)
            a(base + h + j * 8, '<Q', prior)
            a(base + h + capacity * 8 + j * 4, '<I', ident if (n + j) % 2 else ident + 1)
            a(base + h + capacity * 12 + j, '<B', kind ^ 1)
            a(base + h + capacity * 13 + j, '<B', 0xa5)
            if j < capacity - 1:
                reference = 0 if (n + i + j) % 4 == 0 else 0x200000 + ((i * 7 + j) % 17) * 8
                xyz = coords[(n + i + j) % len(coords)]
                a(base + d + j * 8, '<Q', prior)
                a(base + d + (capacity - 1) * 8 + j * 8, '<Q', reference)
                a(base + d + (capacity - 1) * 16 + j * 12, '<III', *xyz)
                ref_values.append(reference)
                xyz_values.append(xyz)
        initial_hash = position_hash(ref_values[:results], xyz_values[:results]) if (n + i) % 2 else 0
        a(node + 0x20, '<Q', initial_hash)
        if i < due and live: total += results
    w(0x2a7168, '<I', total)
    w(0x2a7194, '<i', total if n // 7 % 3 else max(0, total - 1))
    # Capture the caller-owned byte unchanged whenever advance returns zero.
    a(0x1f0000, '<i', [0, 101, 102, 116, 201, 208, 999, -1][n % 8])
    a(0x1f0004, '<B', 0x5a)
    a(0x1f0005, '<B', [0, 0x55, 1, 0xff][n % 4])
    a(0x1f0008, '<I', [0x1f80, 0x9fc0, 0x3f80, 0x5f80, 0x7f80][n % 5])
    a(0x1f0010, '<I', 0xa0000)
    return data

for op, count in [(0, 256), (1, 128), (2, 128), (3, 768)]:
    for n in range(count):
        data = new(n)
        if op == 0:
            # Fill both tables regularly so replacements and ties are reached.
            if n % 3:
                write(data, B + 0x2a7008, '<i', 16)
                write(data, B + 0x2a70d0, '<i', 8)
        if op == 3 and read_packet(data, B + 0x2a71a8, '<I') <= 3:
            write(data, B + 0x2a7168, '<I', 0)
        test(op, data, f'{NAMES[op]}-{n}')

# Stateful vote saturation and candidate replacement, not independent resets.
data = new(0)
write(data, B + 0x2a7008, '<i', 0)
write(data, B + 0x2a70d0, '<i', 0)
for n in range(176):
    identifier = 101 if n >= 32 else 100 + n
    write(data, P + 0x1f0000, '<i', identifier)
    data = test(0, data, f'vote-sequence-{n}')

# Advance all three completion boundaries. Classification kinds and result bytes
# are the exact arena layout consumed by the separately verified prepare/consume
# module; this test does not pretend to perform remote VMM reads.
for n in range(24):
    data = new(n + 1, phase=2)
    write(data, B + 0x2a711c, '<i', read_packet(data, B + 0x2a7114, '<i'))
    write(data, B + 0x2a7168, '<I', 0)
    data = test(3, data, f'advance-sequence-{n}-collect')
    if read_packet(data, B + 0x2a71a8, '<I') == 3:
        write(data, B + 0x2a715c, '<i', read_packet(data, B + 0x2a7150, '<i'))
        data = test(3, data, f'advance-sequence-{n}-classified')
    if read_packet(data, B + 0x2a71a8, '<I') == 4:
        write(data, B + 0x2a7194, '<I', read_packet(data, B + 0x2a7168, '<I'))
        test(3, data, f'advance-sequence-{n}-results')
finish()
