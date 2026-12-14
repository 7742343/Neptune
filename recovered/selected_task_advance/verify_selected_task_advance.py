"""EB2-only differential check of original 5173C/52D08/51A64 instructions.

Uses the remaining-task-stage VA/size/offset packet and catalog arena contract.
Catalog cache, classify, insert, resolve and ASCII readers execute their actual
original instructions, not a synthetic lookup implementation. VMM reads and
allocations are declared deterministic external boundaries; this is not real
DMA, live-game or whole-application acceptance.
"""
from pathlib import Path
import argparse
import ctypes as C
import datetime
import hashlib
import json
import random
import socket
import struct
import sys
import time

if socket.gethostname().upper() != 'PC-20260922EB2':
    raise SystemExit('Verified EB2 only')
sys.path.insert(0, r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X

parser = argparse.ArgumentParser()
for name in ['image', 'probe', 'output']:
    parser.add_argument('--' + name, type=Path, required=True)
parser.add_argument('--count', type=int, default=128,
                    help='Additional seeded mixed inputs per selected operation')
parser.add_argument('--op', type=int, choices=range(3))
args = parser.parse_args()
if not 0 <= args.count <= 10000:
    raise SystemExit('--count must be between 0 and 10000')
args.output.mkdir(exist_ok=False)
raw = args.image.read_bytes()
digest = hashlib.sha256(raw).hexdigest()
assert digest == '0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
B, P, S, T, R = 0x140000000, 0x7e000000000, 0x7f000000000, 0x7d000000000, 0x50000000
MASK = (1 << 64) - 1
INPUT = P + 0x1f0000
RETAIN = INPUT + 0x28
ACTOR = P + 0x74000
rvas = [0x52d08, 0x5173c, 0x51a64]
names = ['selected-merge', 'selected-advance', 'selected-expire']
allowed = [(0x5173c, 0x51b24), (0x52d08, 0x53420),
           (0x6b210, 0x72bdc), (0x46f4c, 0x471ca),
           (0x40f4, 0x41fe), (0x73e84, 0x73eb8)]
helper_rvas = {
    'advance': 0x5173c, 'merge': 0x52d08, 'expire': 0x51a64,
    'lookup': 0x72a78, 'insert': 0x72ae8, 'classify': 0x6b210,
    'resolve': 0x46f4c, 'read_ascii': 0x40f4, 'read_name': 0x73e84,
}
helper_calls = {name: 0 for name in helper_rvas}
library = C.CDLL(str(args.probe))
probe = library.selected_task_advance_probe
schema = library.selected_task_advance_schema
probe.argtypes = [C.c_uint32, C.c_void_p, C.c_void_p]
probe.restype = C.c_uint32
schema.argtypes = [C.c_void_p]
schema.restype = C.c_uint32
triples = (C.c_uint64 * 2048)()
number = schema(triples)
assert number * 3 <= len(triples)
fields = [tuple(triples[i * 3:i * 3 + 3]) for i in range(number)]
for i, (begin, size, _) in enumerate(fields):
    assert size > 0
    for other, other_size, _ in fields[i + 1:]:
        assert begin + size <= other or other + other_size <= begin, 'Overlapping schema fields'
packet_size = max(off + size for address, size, off in fields)


def offset(address):
    for begin, size, off in fields:
        if begin <= address < begin + size:
            return off + address - begin
    raise KeyError(hex(address))


def write(packet, address, fmt, *values):
    struct.pack_into(fmt, packet, offset(address), *values)


def fill(packet, address, data):
    off = offset(address)
    packet[off:off + len(data)] = data


def read(packet, address, fmt):
    return struct.unpack_from(fmt, packet, offset(address))[0]


def w(packet, rva, fmt, *values):
    write(packet, B + rva, fmt, *values)


uc = U.Uc(U.UC_ARCH_X86, U.UC_MODE_64)
for address, size in [(B, (len(raw) + 4095) & ~4095), (P, 0x200000),
                      (S, 0x100000), (T, 4096)]:
    uc.mem_map(address, size)
uc.mem_write(B, raw)


def reg(name):
    return uc.reg_read(getattr(X, 'UC_X86_REG_' + name.upper()))


def setreg(name, value):
    uc.reg_write(getattr(X, 'UC_X86_REG_' + name.upper()), value & MASK)


def put(address, fmt, *values):
    uc.mem_write(address, struct.pack(fmt, *values))


def get(address, fmt):
    return struct.unpack(fmt, uc.mem_read(address, struct.calcsize(fmt)))[0]


def ret(value=0):
    sp = reg('rsp')
    setreg('rip', get(sp, '<Q'))
    setreg('rsp', sp + 8)
    setreg('rax', value)


state, events, rows, failures, visited = {}, [], [], [], set()
heap, calls, event_total, mutation_total = P + 0x80000, 0, 0, 0
started = time.monotonic()


def hook(emu, pc, size, user):
    global calls, heap, mutation_total
    if pc == T:
        state['returned'] = True
        emu.emu_stop()
        return
    if pc == B + 0xb46f0:
        length = reg('rcx')
        assert length <= 0x40000 and heap + length <= P + 0x100000
        out = heap
        heap += (length + 15) & ~15
        if length:
            uc.mem_write(out, b'\xcd' * length)
        events.extend([2, length, out, 0, 0, 0, 0, 0])
        ret(out)
        return
    if pc == B + 0x109620:
        length = reg('r8')
        assert length <= 0x40000
        if length:
            uc.mem_write(reg('rcx'), bytes([reg('rdx') & 255]) * length)
        ret(reg('rcx'))
        return
    if pc == T + 0x100:
        calls += 1
        sp = reg('rsp')
        vmm, pid, address, out = reg('rcx'), reg('edx'), reg('r8'), reg('r9')
        length, flags = get(sp + 40, '<I'), get(sp + 56, '<Q')
        destination = out if P <= out < P + 0x200000 or B <= out < B + 0x2700000 else 0
        events.extend([1, vmm, pid, address, destination, length, flags, calls])
        if calls == get(INPUT + 0x30, '<I'):
            weapon = get(INPUT + 0x34, '<I')
            assert weapon < 3
            put(B + 0x2a6d38 + 4 * weapon, '<i', get(INPUT + 0x38, '<i'))
            mutation_total += 1
        api = get(INPUT + 0x24, '<I')
        if calls == get(INPUT + 0x20, '<I') or not api or address < R or address - R + length > 0x40000:
            ret(0)
            return
        if length:
            uc.mem_write(out, bytes(uc.mem_read(P + 0x110000 + address - R, length)))
        done = get(sp + 48, '<Q')
        if done:
            put(done, '<I', length)
        ret(api)
        return
    if any(B + lo <= pc < B + hi for lo, hi in allowed):
        visited.add(pc - B)
        for name, rva in helper_rvas.items():
            if pc == B + rva:
                helper_calls[name] += 1
        return
    state['unknown'] = hex(pc)
    emu.emu_stop()


def fault(emu, access, address, size, value, user):
    state['fault'] = {'pc': hex(reg('rip')), 'address': hex(address),
                      'access': access, 'size': size}
    return False


uc.hook_add(U.UC_HOOK_BLOCK, hook)
uc.hook_add(U.UC_HOOK_MEM_INVALID, fault)
put(B + 0x5eac98, '<Q', T + 0x100)


def finish():
    dependencies = [Path(__file__), Path(__file__).with_name('selected_task_advance.cpp'),
                    Path(__file__).with_name('selected_task_advance.hpp'),
                    Path(__file__).with_name('selected_task_advance_probe.cpp'),
                    Path(__file__).with_name('CMakeLists.txt')]
    root = Path(__file__).parent.parent
    for relative in ['read_tasks/read_tasks.cpp', 'read_tasks/read_tasks.hpp',
                     'object_catalog/object_catalog.cpp', 'object_catalog/object_catalog.hpp',
                     'object_catalog/catalog_data.inc', 'remaining_task_stages/selected_stages.hpp']:
        dependencies.append(root / relative)
    result = {
        'status': 'FAIL' if failures else 'PASS', 'cases': len(rows), 'mismatches': len(failures),
        'events': event_total, 'execution_vm': socket.gethostname(),
        'utc': datetime.datetime.now(datetime.timezone.utc).isoformat(),
        'seconds': time.monotonic() - started, 'image_sha256': digest,
        'probe_sha256': hashlib.sha256(args.probe.read_bytes()).hexdigest(),
        'source_identity': {str(p.relative_to(root)): hashlib.sha256(p.read_bytes()).hexdigest()
                            for p in dependencies},
        'operations': dict(zip(names, map(hex, rvas))), 'original_helper_calls': helper_calls,
        'catalog_helpers_executed': all(helper_calls[name] for name in
                                       ['lookup', 'insert', 'classify', 'resolve', 'read_ascii', 'read_name']),
        'callback_count_mutations': mutation_total,
        'basic_blocks_visited': sorted(map(hex, visited)),
        'boundaries': ['deterministic allocator', 'memset ABI',
                       'VMM read ABI with explicit target bytes/failures',
                       'declared VMM callback mutation of attachment_counts'],
        'whole_application': False, 'real_vmm_io': False, 'live_game': False,
        'reference': 'original native instructions in EB2 Unicorn',
    }
    for name, value in [('verification-selected-task-advance.json', result),
                        ('runs.json', rows), ('failures.json', failures), ('schema.json', fields)]:
        (args.output / name).write_text(json.dumps(value, indent=2) + '\n', encoding='utf-8')
    print(json.dumps(result), flush=True)


def test(op, packet, label):
    global heap, calls, event_total
    if args.op is not None and op != args.op:
        return packet
    state.clear()
    state['returned'] = False
    events.clear()
    heap, calls = P + 0x80000, 0
    for address, size, off in fields:
        uc.mem_write(address, bytes(packet[off:off + size]))
    for name in ['rax', 'rbx', 'rcx', 'rdx', 'rsi', 'rdi', 'rbp', 'r8', 'r9',
                 'r10', 'r11', 'r12', 'r13', 'r14', 'r15']:
        setreg(name, 0)
    for i in range(16):
        uc.reg_write(getattr(X, 'UC_X86_REG_XMM' + str(i)), 0)
    setreg('rsp', S + 0x80008)
    setreg('eflags', 0x202)
    setreg('mxcsr', get(INPUT + 0x2c, '<I'))
    put(reg('rsp'), '<Q', T)
    if op == 1:
        setreg('rcx', RETAIN)
    error = None
    try:
        uc.emu_start(B + rvas[op], 0, timeout=2000000, count=200000)
    except (U.UcError, ValueError, AssertionError) as exc:
        error = str(exc)
    if op == 1 and state['returned']:
        put(INPUT + 8, '<Q', reg('rax') & 255)
    expected = bytearray(packet)
    for address, size, off in fields:
        expected[off:off + size] = uc.mem_read(address, size)
    actual, actual_events = bytes(packet), []
    if state['returned'] and error is None:
        actual_buffer = C.create_string_buffer(bytes(packet))
        event_buffer = (C.c_uint64 * 32768)()
        count = probe(op, actual_buffer, event_buffer)
        assert count <= len(event_buffer) and count % 8 == 0
        actual_events = list(event_buffer[:count])
        actual = actual_buffer.raw[:packet_size]
    event_total += len(events) // 8
    match = bool(state['returned'] and error is None and expected == actual and events == actual_events)
    rows.append({'id': label, 'operation': names[op], 'match': match, 'events': len(events) // 8})
    if not match:
        differences = []
        for address, size, off in fields:
            x, y = expected[off:off + size], actual[off:off + size]
            if x == y:
                continue
            positions = [i for i, (left, right) in enumerate(zip(x, y)) if left != right]
            differences.append({'address': hex(address), 'differing_bytes': len(positions),
                                'first': [{'offset': hex(i), 'original': x[i:i + 16].hex(),
                                           'recovered': y[i:i + 16].hex()} for i in positions[:20]]})
        failures.append({'id': label, 'state': dict(state), 'error': error, 'fields': differences,
                         'original_events': events[:], 'recovered_events': actual_events})
        (args.output / 'failed-input.bin').write_bytes(packet)
        finish()
        raise SystemExit(1)
    if len(rows) % 64 == 0:
        print(json.dumps({'completed': len(rows), 'mismatches': 0, 'last': label}), flush=True)
    return bytearray(actual)


def decode32(value):
    x = value ^ 0xf6a4e94c
    return (((x >> 15) | (x << 17)) ^ ((x & 0xffff8000) << 1) ^ 0xa7c3c78b) & 0xffffffff


def encode32(value):
    target, basis = value ^ decode32(0), {}
    for i in range(32):
        v, bits = decode32(1 << i) ^ decode32(0), 1 << i
        while v:
            pivot = v.bit_length() - 1
            if pivot not in basis:
                basis[pivot] = (v, bits)
                break
            other, which = basis[pivot]
            v, bits = v ^ other, bits ^ which
    result = 0
    while target:
        other, which = basis[target.bit_length() - 1]
        target, result = target ^ other, result ^ which
    assert decode32(result) == value
    return result


def fbits(value):
    return struct.unpack('<I', struct.pack('<f', value))[0]


def cache(packet, index, key=None, kind=0, tag=0, payload=0, valid=1, next_node=0):
    address = P + index * 48
    write(packet, address, '<IBBH', index if key is None else key, valid, kind, tag)
    write(packet, address + 0x20, '<QQ', payload, next_node)


def build_template():
    packet = bytearray(packet_size)
    w(packet, 0x2a6480, '<Q', R)
    w(packet, 0x2a6f00, '<Q', P + 0x10000)
    w(packet, 0x2a6f08, '<Q', P + 0x11000)
    w(packet, 0x2a7538, '<Q', P)
    w(packet, 0x28f038, '<Q', 0x12345)
    w(packet, 0x28f054, '<I', 123)
    for i in range(1040):
        cache(packet, i)
    for i in range(18):
        cache(packet, i + 1, kind=1, tag=0x80 | i)
    for i in range(3):
        cache(packet, 128 + i, kind=38, payload=MASK ^ (0x55 << (i * 8)))
    fill(packet, P + 0x110000, struct.pack('<Q', R + 0x2000) * 120)
    fill(packet, P + 0x112000, struct.pack('<Q', R + 0x30000) * 16772)
    fill(packet, P + 0x140010, b'WeapAK47_C\0')
    w(packet, 0x2876b0, '<Q', 10000)
    w(packet, 0x2a7600, '<QQQ', 9500, 9500, 9500)
    w(packet, 0x2a5d88, '<I', 0x1234)
    w(packet, 0x2a6bc4, '<I', 0x5678)
    w(packet, 0x2a6bc8, '<I', 14)
    w(packet, 0x2a545f, '<B', 0x55)
    fill(packet, B + 0x2a6b00, bytes(range(0x90, 0x90 + 18)))
    fill(packet, B + 0x2a6b60, bytes(range(0xb0, 0xb0 + 11)))
    w(packet, 0x2a6b70, '<Q', 0xfedcba9876543210)
    for i in range(11):
        w(packet, 0x2a6b30 + 4 * i, '<I', 0xc0000100 + i)
    for i in range(3):
        w(packet, 0x2a6d48 + 8 * i, '<Q', 0xaabbccdd00112233 + i)
        w(packet, 0x2a6d70 + 8 * i, '<Q', 0x8877665544332211 + i)
        w(packet, 0x2a6b78 + 8 * i, '<Q', R + 0x8000 + i * 8)
        w(packet, 0x2a6d60 + 4 * i, '<I', encode32(128 + i))
        w(packet, 0x2a6ba0 + 12 * i, '<Qi', R + 0x9000 + i * 0x100, 6)
        w(packet, 0x2a6d38 + 4 * i, '<i', 6)
    for i in range(18):
        w(packet, 0x2a6bd0 + 8 * i, '<Q', R + 0x10000 + i * 8)
        w(packet, 0x2a6c60 + 8 * i, '<Q', R + 0x20000 + i * 8)
        w(packet, 0x2a6cf0 + 4 * i, '<I', i + 1)
    w(packet, 0x2a6948, '<Q', R + 0x4000)
    w(packet, 0x2a6b18, '<Q', P + 0x60000)
    w(packet, 0x2a6b20, '<Q', P + 0x64000)
    w(packet, 0x2a6d88, '<Q', P + 0x6c000)
    w(packet, 0x2a69b8, '<ii', 11, 16)
    w(packet, 0x2a6b28, '<i', 16)
    w(packet, 0x2a6974, '<i', 11)
    w(packet, 0x2a69b4, '<i', 11)
    for i in range(11):
        write(packet, P + 0x60000 + i * 8, '<Q', R + 0x4000 + i * 8)
        write(packet, P + 0x64000 + i * 24, '<QIBBHII',
              R + 0x5000 + i * 8, i + 1, i + 1, 1, 0, 5, 0)
    for i in range(5):
        w(packet, 0x2a69c0 + i * 64, '<BBHf', 1, 1 + i % 3, 0x4100 if i == 3 else 0, 50.0)
    for rva in [0x2a544f, 0x2a545c, 0x2a545d, 0x2a545e]:
        w(packet, rva, '<B', 1)
    w(packet, 0x2a6280, '<HBBH', 0, 1, 0x77, 1)
    for off in range(0x10, 0x2c, 2):
        w(packet, 0x2a6280 + off, '<h', 10)
    write(packet, ACTOR + 0x188, '<Qi', R + 0x6000, 3)
    write(packet, INPUT, '<IIQiIQII', 0, 0, 0x9988776655443322, 0, 0, 0, 0, 1)
    write(packet, RETAIN, '<B', 0xa5)
    write(packet, INPUT + 0x2c, '<I', 0x1f80)
    return packet


template = build_template()


def new():
    return bytearray(template)


def isolate(packet, equipment=0, inventory=0, weapons=0):
    for rva, value in [(0x2a544f, equipment), (0x2a545d, inventory), (0x2a545e, weapons)]:
        w(packet, rva, '<B', value)


# Every advance selector and every availability combination; no fabricated
# task callback is installed. Completion calls the actual merge body.
phases = [-0x80000000, -1] + list(range(17)) + [0x7fffffff]
for phase in phases:
    for flags in range(16):
        data = new()
        w(data, 0x2a6bc8, '<i', phase)
        for i, rva in enumerate([0x2a544f, 0x2a545c, 0x2a545d, 0x2a545e]):
            w(data, rva, '<B', (flags >> i) & 1)
        test(1, data, f'phase-{phase}-availability-{flags}')

# Actor-null, address validation, empty-list ready and unsigned count range.
for present in [False, True]:
    for address in [0, 1, 0xfff8, 0x10000, 0x10008, 0x800000000000]:
        for count in [-1, 0, 1, 100, 101]:
            data = new()
            isolate(data)
            w(data, 0x2a6bc8, '<I', 5)
            w(data, 0x2a6fe0, '<Q', ACTOR if present else 0)
            write(data, ACTOR + 0x188, '<Qi', address, count)
            test(1, data, f'actor-{int(present)}-address-{address:x}-count-{count}')

for phase, end_rva, index_rva in [(8, 0x2a6974, 0x2a5d8c), (9, 0x2a69b4, 0x2a699c)]:
    for end, count in [(-1, 0), (0, 0), (0, 1), (1, 1), (2, 1), (-0x80000000, 0x7fffffff)]:
        for unknown in [0, 1, -1]:
            data = new()
            isolate(data)
            w(data, 0x2a6bc8, '<I', phase)
            w(data, end_rva, '<i', end)
            w(data, index_rva, '<i', 0x12345678)
            w(data, 0x2a69b8, '<i', count)
            w(data, 0x2a6984, '<i', unknown)
            test(1, data, f'page-{phase}-{end}-{count}-unknown-{unknown}')

for slot in range(3):
    for count in [-1, 0, 1]:
        data = new()
        isolate(data)
        w(data, 0x2a6bc8, '<I', 11)
        for i in range(3):
            w(data, 0x2a6ba8 + i * 12, '<i', count if i == slot else 0)
        test(1, data, f'attached-list-{slot}-{count}')
for phase, rva in [(12, 0x2a6bd0), (13, 0x2a6c60)]:
    for ordinal in range(-1, 18):
        data = new()
        isolate(data)
        w(data, 0x2a6bc8, '<I', phase)
        fill(data, B + rva, bytes(18 * 8))
        if ordinal >= 0:
            w(data, rva + ordinal * 8, '<Q', R + 0x8000)
        test(1, data, f'attachment-presence-{phase}-{ordinal}')

# Equality, NaN, infinities and sign-bit cases for all equipment tiers.
float_bits = [0, 0x80000000, 1, fbits(-1), fbits(10.5), fbits(30),
              fbits(35), fbits(99.5), fbits(100), fbits(100.5),
              0x7fc12345, 0x7fa12345, 0x7f800000, 0xff800000]
for slot in range(3):
    for tier in range(8):
        for bits in float_bits:
            data = new()
            isolate(data, equipment=1)
            w(data, 0x2a69c1 + slot * 64, '<B', tier)
            w(data, 0x2a69c4 + slot * 64, '<I', bits)
            w(data, 0x2a6280, '<H', (tier + slot) % 3)
            test(0, data, f'tier-slot-{slot}-level-{tier}-float-{bits:08x}')
for valid in [0, 1]:
    for tag in [0, 0x4100, 0x5100, 0x4101]:
        for enabled in [0, 1, 255]:
            for mode in [0, 1, 2]:
                data = new()
                isolate(data, equipment=1)
                w(data, 0x2a6a80, '<BBH', valid, 7, tag)
                w(data, 0x2a6282, '<B', enabled)
                w(data, 0x2a6284, '<H', mode)
                test(0, data, f'equipment-tag-{valid}-{tag:x}-{enabled}-{mode}')
for invalid_slot in range(5):
    data = new()
    isolate(data, equipment=1)
    w(data, 0x2a69c0 + invalid_slot * 64, '<BB', 0, 0xa7)
    test(0, data, f'invalid-tier-clear-{invalid_slot}')

# Strict 2000ms boundary, unsigned subtraction and wrapping generations.
for now in [0, 10000, MASK]:
    for age in [0, 1999, 2000, 2001, 1 << 63, MASK]:
        for pending in [0, 1]:
            data = new()
            isolate(data)
            w(data, 0x2876b0, '<Q', now)
            w(data, 0x2a7600, '<QQQ', *((now - age) & MASK for _ in range(3)))
            w(data, 0x2a5d88, '<I', 0xffffffff)
            w(data, 0x2a6bc4, '<I', 0xffffffff)
            w(data, 0x2a5474, '<B', pending)
            test(1, data, f'advance-expiry-{now}-{age}-pending-{pending}')
            if not pending:
                test(2, data, f'direct-expiry-{now}-{age}')
                test(0, data, f'merge-expiry-{now}-{age}')
data = new()
isolate(data)
for now in [10000, 11500, 13000, 14500]:
    w(data, 0x2876b0, '<Q', now)
    data = test(0, data, f'unavailable-merge-refresh-{now}')

# Inventory extra kind and equipment validity interplay.
for equipment in [0, 1]:
    for valid in [0, 1]:
        for kind in [0, 1, 2, 6, 11, 12, 255]:
            data = new()
            isolate(data, equipment=equipment, inventory=1)
            w(data, 0x2a69b8, '<i', 0)
            w(data, 0x2a6ac0, '<BBH', valid, 0xa7, kind)
            test(0, data, f'extra-kind-{equipment}-{valid}-{kind}')
for item in range(11):
    for count in [0, 1, 32767, 32768, 0x7fffffff, 0x80000000, 0xffffffff]:
        for threshold in [-32768, -1, 0, 1, 32767]:
            data = new()
            isolate(data, inventory=1)
            fill(data, P + 0x60000, bytes(11 * 8))
            write(data, P + 0x60000 + item * 8, '<Q', R + 0x4000)
            write(data, P + 0x64000 + item * 24 + 0x10, '<I', count)
            for off in range(0x10, 0x2c, 2):
                w(data, 0x2a6280 + off, '<h', threshold)
            test(0, data, f'inventory-{item}-count-{count}-threshold-{threshold}')
for start, size in [(0, 2), (4, 2), (6, 5)]:
    for values in [[0x7fffffff] + [1] * (size - 1), [0xffffffff] * size,
                   [0x80000000] * size, [32767] * size]:
        data = new()
        isolate(data, inventory=1)
        fill(data, P + 0x60000, bytes(11 * 8))
        for i, count in enumerate(values, start):
            write(data, P + 0x60000 + i * 8, '<Q', R + 0x4000)
            write(data, P + 0x64000 + i * 24 + 0x10, '<I', count)
        test(0, data, f'inventory-wrap-group-{start}-{values}')

# Every attachment bit, including bits outside all five coverage groups.
for bit in range(64):
    data = new()
    isolate(data, weapons=1)
    w(data, 0x2a6b80, '<QQ', 0, 0)
    w(data, 0x2a6d38, '<iii', 1, 0, 0)
    cache(data, 128, kind=38, payload=MASK)
    cache(data, 1, kind=1, tag=0x80 | bit)
    test(0, data, f'attachment-bit-{bit}')
for tag in [0, 1, 0x7f, 0x80, 0xff, 0x180, 0x8000, 0xffbf]:
    data = new()
    isolate(data, weapons=1)
    cache(data, 1, kind=0, tag=tag)
    test(0, data, f'attachment-tag-{tag:x}')
for identifier in [0, encode32(0), encode32(128), encode32(2000001)]:
    for kind in [0, 1, 37, 38, 39]:
        data = new()
        isolate(data, weapons=1)
        w(data, 0x2a6d60, '<I', identifier)
        cache(data, 128, kind=kind, payload=MASK)
        test(0, data, f'weapon-identifier-{identifier:x}-kind-{kind}')
for absent in range(8):
    data = new()
    isolate(data, weapons=1)
    for i in range(3):
        if absent & (1 << i):
            w(data, 0x2a6b78 + i * 8, '<Q', 0)
    test(0, data, f'absent-weapons-{absent}')

# Real catalog cache hits, collision chains, misses, remote failures and
# classifications. The original helper instructions are never stubbed.
data = new()
isolate(data, weapons=1)
w(data, 0x2a6d60, '<I', encode32(1025))
cache(data, 1, kind=1, tag=0x80, next_node=P + 1024 * 48)
cache(data, 1024, key=1025, kind=38, payload=0xf0f0f0f0f0f0f0f0)
test(0, data, 'catalog-existing-collision')
catalog_names = [b'WeapAK47_C\0', b'PlayerMale_A\0', b'MouseX\0',
                 b'unknown_catalog_name\0', b'\0', b'Invalid\x80Name\0', b'x' * 90]
for source in catalog_names:
    for fail_at in [0, 1, 2, 3, 5]:
        data = new()
        isolate(data, weapons=1)
        cache(data, 128, kind=0xee, valid=0)
        fill(data, P + 0x140010, source)
        write(data, INPUT + 0x20, '<I', fail_at)
        test(0, data, f'catalog-name-{source[:12].hex()}-failure-{fail_at}')
for api in [0, 1, 0xffffffff]:
    for key in [1024, 2000000, 2000001]:
        data = new()
        isolate(data, weapons=1)
        w(data, 0x2a6d60, '<I', encode32(key))
        write(data, INPUT + 0x24, '<I', api)
        test(0, data, f'catalog-key-{key}-api-{api}')
for name_kind in ['weapon', 'attachment']:
    for mutation in [0, 1, 3, 6]:
        data = new()
        isolate(data, weapons=1)
        index = 128 if name_kind == 'weapon' else 1
        cache(data, index, kind=0xee, tag=0x81, valid=0)
        write(data, INPUT + 0x30, '<IIi', 1, 0, mutation)
        test(0, data, f'catalog-callback-count-{name_kind}-{mutation}')

# Seeded combinations of flags, signed phases, time wrap, IEEE float bits,
# inventory arithmetic, actual catalog types and partially absent weapons.
rng = random.Random(0x5173c52d08)
for n in range(args.count):
    data = new()
    phase = rng.choice(phases)
    w(data, 0x2a6bc8, '<i', phase)
    w(data, 0x2a5474, '<B', rng.randrange(7) == 0)
    for rva in [0x2a544f, 0x2a545c, 0x2a545d, 0x2a545e]:
        w(data, rva, '<B', rng.choice([0, 1, 255]))
    now = rng.getrandbits(64)
    w(data, 0x2876b0, '<Q', now)
    w(data, 0x2a7600, '<QQQ', *((now - rng.choice([0, 1999, 2000, 2001, MASK])) & MASK for _ in range(3)))
    w(data, 0x2a5d88, '<I', rng.getrandbits(32))
    w(data, 0x2a6bc4, '<I', rng.getrandbits(32))
    w(data, 0x2a6fe0, '<Q', ACTOR if n % 2 else 0)
    write(data, ACTOR + 0x188, '<Qi', rng.choice([0, 1, 0xfff8, 0x10000, R + 0x8000]),
          rng.choice([-1, 0, 1, 100, 101]))
    w(data, 0x2a69b8, '<i', rng.randrange(12))
    w(data, 0x2a6974, '<i', rng.randrange(-1, 13))
    w(data, 0x2a69b4, '<i', rng.randrange(-1, 13))
    w(data, 0x2a6984, '<i', rng.choice([-1, 0, 1]))
    for i in range(5):
        w(data, 0x2a69c0 + i * 64, '<BBHI', rng.randrange(2), rng.randrange(8),
          rng.choice([0, 1, 11, 12, 0x4100, 0x5100]), rng.choice(float_bits))
    w(data, 0x2a6280, '<H', rng.choice([0, 1, 2, 0xffff]))
    w(data, 0x2a6282, '<B', rng.choice([0, 1, 255]))
    w(data, 0x2a6284, '<H', rng.choice([0, 1, 2, 0xffff]))
    for off in range(0x10, 0x2c, 2):
        w(data, 0x2a6280 + off, '<h', rng.randrange(-32768, 32768))
    for i in range(11):
        write(data, P + 0x60000 + i * 8, '<Q', 0 if rng.randrange(5) == 0 else R + 0x4000 + i * 8)
        write(data, P + 0x64000 + i * 24 + 12, '<B', rng.randrange(1, 12))
        write(data, P + 0x64000 + i * 24 + 16, '<I', rng.getrandbits(32))
    for i in range(3):
        w(data, 0x2a6b78 + i * 8, '<Q', 0 if rng.randrange(4) == 0 else R + 0x8000 + i * 8)
        w(data, 0x2a6ba8 + i * 12, '<i', rng.choice([-1, 0, 1, 6]))
        w(data, 0x2a6d38 + i * 4, '<i', rng.randrange(-1, 7))
        cache(data, 128 + i, kind=rng.choice([0, 1, 38]), payload=rng.getrandbits(64))
    for i in range(18):
        cache(data, 1 + i, kind=rng.randrange(40), tag=rng.getrandbits(16))
        if rng.randrange(3) == 0:
            w(data, 0x2a6cf0 + i * 4, '<I', 0)
        if rng.randrange(3) == 0:
            w(data, 0x2a6bd0 + i * 8, '<Q', 0)
        if rng.randrange(3) == 0:
            w(data, 0x2a6c60 + i * 8, '<Q', 0)
    for op in range(3):
        test(op, data, f'mixed-{n}-{names[op]}')

finish()
