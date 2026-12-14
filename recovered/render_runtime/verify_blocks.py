"""EB2-only differential of A461C inline blocks; not whole-application evidence."""
import argparse, ctypes as C, datetime, hashlib, json, pathlib, random, socket, struct, sys
if socket.gethostname().upper() != 'PC-20260922EB2':
    raise SystemExit('Verified EB2 only; do not execute on the host')
sys.path.insert(0, r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X

p = argparse.ArgumentParser()
for name in ('image', 'probe', 'output'):
    p.add_argument('--' + name, type=pathlib.Path, required=True)
a = p.parse_args()
a.output.mkdir(exist_ok=False)
raw = a.image.read_bytes()
digest = hashlib.sha256(raw).hexdigest()
assert digest == '0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
base, stack, trap = 0x140000000, 0x7f000000000, 0x7d000000000
u = U.Uc(U.UC_ARCH_X86, U.UC_MODE_64)
for address, size in ((base, (len(raw) + 4095) & ~4095), (stack, 0x100000), (trap, 4096)):
    u.mem_map(address, size)
u.mem_write(base, raw)
u.mem_write(trap, b'\xcc' * 4096)
nt = struct.unpack_from('<I', raw, 0x3c)[0]
pd, length = struct.unpack_from('<II', raw, nt + 24 + 112 + 24)
ranges = {start: end for start, end, _ in struct.iter_unpack('<III', raw[pd:pd + length])}
regions = ((0xa5b39, 0xa5bba), (0xa59aa, 0xa5af6), (0xa5afb, 0xa5b39))
events, unknown, async_values = [], [], []
stopped, stop, selected = False, 0, 0

def reg(n): return u.reg_read(getattr(X, 'UC_X86_REG_' + n.upper()))
def setreg(n, value): u.reg_write(getattr(X, 'UC_X86_REG_' + n.upper()), value)
def put(rva, data): u.mem_write(base + rva, data)
def get(rva, n): return bytes(u.mem_read(base + rva, n))
def ret(value=0):
    sp = reg('rsp')
    dest = struct.unpack('<Q', u.mem_read(sp, 8))[0]
    setreg('rax', value & ((1 << 64) - 1)); setreg('rsp', sp + 8); setreg('rip', dest)
def cstr(address):
    value = bytearray()
    while True:
        b = u.mem_read(address, 1)[0]
        if not b: return value.decode('ascii')
        value.append(b); address += 1

def code(uc, pc, size, _):
    global stopped
    rva = pc - base
    if pc == base + stop:
        stopped = True; uc.emu_stop(); return
    if selected == 1:
        if rva == 0xb2654:
            events.append(cstr(reg('rcx')) + ':' + bytes(u.mem_read(reg('rdx'), reg('r8'))).hex())
            ret(0); return
        if rva == 0x1099c0:
            left = bytes(u.mem_read(reg('rcx'), reg('r8')))
            right = bytes(u.mem_read(reg('rdx'), reg('r8')))
            ret((left > right) - (left < right)); return
        if rva == 0x108f80:
            uc.mem_write(reg('rcx'), bytes(uc.mem_read(reg('rdx'), reg('r8')))); ret(reg('rcx')); return
    if selected == 2 and pc == trap + 16:
        key = C.c_int32(reg('rcx')).value
        value = async_values[key]
        events.append(f'key:{key}:{value}'); ret(value); return
    allowed = [regions[selected]]
    # E9E80 is a leaf without a .pdata entry; use its observed code extent,
    # identical to the existing message UI differential's key-consumer range.
    if selected == 2: allowed += [(0xeb098, ranges[0xeb098]), (0xe9e80, 0xe9f0c)]
    if not any(lo <= rva < hi for lo, hi in allowed):
        unknown.append(hex(rva)); uc.emu_stop()

u.hook_add(U.UC_HOOK_CODE, code)
keys_rva = (0x5eafd0, 0x5eb010, 0x5eb050, 0x5eb0d0)

def original(binary):
    global stopped, stop, selected, async_values
    selected = struct.unpack_from('<I', binary)[0]
    data = binary[4:]
    if selected == 0:
        put(0x2a60e0, data[:0x2a1])
        target, available, first, second, blocker, optimization = struct.unpack('<4B2I', data[0x2a1:])
        for rva, value in ((0x28f3ca, target), (0x28eff1, available), (0x287685, first), (0x287686, second)):
            put(rva, bytes([value]))
        put(0x5e8ee4, struct.pack('<I', blocker)); put(0x5e8ee0, struct.pack('<I', optimization))
    elif selected == 1:
        offset = 0
        for rva, n in ((0x2a63de, 4), (0x2a63e2, 12), (0x2a63ee, 4),
                       (0x2a645e, 4), (0x2a6462, 16), (0x2a6472, 4)):
            put(rva, data[offset:offset + n]); offset += n
        assert offset == len(data)
    else:
        put(0x2e8dfa, data[:2]); put(0x2e8df8, data[2:4])
        for i, rva in enumerate(keys_rva): put(rva, data[4 + i * 64:4 + (i + 1) * 64])
        async_values = struct.unpack('<256H', data[260:])
        put(0x10b620, struct.pack('<Q', trap + 16))
    events.clear(); unknown.clear(); stopped = False
    for name in ('rax', 'rbx', 'rcx', 'rdx', 'rdi', 'rsi', 'r8', 'r9', 'r10', 'r11', 'r14', 'r15'):
        setreg(name, 0)
    setreg('rsp', stack + 0x70000 - 8); setreg('rbp', stack + 0x80000)
    setreg('r12', 1); setreg('r13', 0); setreg('eflags', 0x202)
    start, stop = regions[selected]
    u.emu_start(base + start, 0, count=20000)
    assert stopped and not unknown, (unknown, hex(reg('rip')))
    if selected == 0:
        result = {'configuration': get(0x2a60e0, 0x2a1).hex(), 'flags': get(0x287685, 2).hex(),
                  'optimization': struct.unpack('<I', get(0x5e8ee0, 4))[0]}
    elif selected == 1:
        result = {'previous': b''.join(get(rva, n) for rva, n in ((0x2a63e0, 2), (0x2a63e8, 6), (0x2a63f0, 2),
                         (0x2a6460, 2), (0x2a646a, 8), (0x2a6474, 2))).hex()}
    else:
        result = {'captured': (get(0x2e8dfa, 2) + get(0x2e8df8, 2)).hex(),
                  'keys': b''.join(get(rva, 64) for rva in keys_rva).hex()}
    result['events'] = events.copy()
    return result

lib = C.CDLL(str(a.probe)); probe = lib.render_blocks_probe
probe.argtypes = [C.c_void_p, C.c_size_t, C.c_void_p, C.c_size_t]; probe.restype = C.c_int
output = C.create_string_buffer(16384)
live_probe = lib.render_live_views_probe; live_probe.argtypes = []; live_probe.restype = C.c_uint32
live_checks = live_probe()
assert live_checks == 1023, f'Live-view alias checks failed: {live_checks:#x}'
rng = random.Random(0xA461C2026)
cases = []
for target in range(256):
    for number in range(4):
        values = bytearray(rng.randbytes(0x2a1))
        struct.pack_into('<h', values, 0x2a61a6 - 0x2a60e0, (-32768, 799, 800, 32767)[number])
        suffix = struct.pack('<4B2I', target, number & 1, rng.randrange(256), rng.randrange(256),
                             0 if number < 2 else rng.randrange(1, 1 << 32), rng.randrange(1 << 32))
        cases.append((f'mode-{target:03}-{number}', struct.pack('<I', 0) + values + suffix))
for number in range(256):
    data = bytearray()
    for width in (2, 6, 2, 2, 8, 2):
        current = rng.randbytes(width)
        old = current if rng.randrange(2) else rng.randbytes(width)
        data += current + old
    cases.append((f'persist-{number:03}', struct.pack('<I', 1) + data))
key_choices = (0, 1, 27, 35, 36, 254, 255, 256, 0x7fff, 0x8000, 0xffff)
for number in range(384):
    local, remote = rng.choice(key_choices), rng.choice(key_choices)
    keys = bytearray(rng.randbytes(256))
    if number % 2 == 0: keys[64:128] = keys[:64]; keys[128:192] = keys[:64]
    states = [0] * 256
    if 0 < local < 255: states[local] = 0x8000 if number % 3 else 0
    data = struct.pack('<2H', local, remote) + keys + struct.pack('<256H', *states)
    cases.append((f'capture-{number:03}', struct.pack('<I', 2) + data))
rows, failures = [], []
for index, (name, data) in enumerate(cases):
    inp = C.create_string_buffer(bytes(data))
    status = probe(inp, len(data), output, len(output)); assert status == 0, (name, status)
    actual = json.loads(output.value); expected = original(bytes(data))
    match = actual == expected; rows.append({'id': name, 'match': match})
    if not match:
        failures.append({'id': name, 'actual': actual, 'expected': expected})
        (a.output / (name + '.bin')).write_bytes(data)
        if len(failures) >= 8: break
    if (index + 1) % 256 == 0: print('blocks', index + 1, 'mismatches', len(failures), flush=True)
report = {'status': 'FAIL' if failures else 'PASS', 'cases': len(rows), 'mismatches': len(failures),
          'inline_regions': [[hex(start), hex(end)] for start, end in regions],
          'execution_vm': socket.gethostname(), 'utc': datetime.datetime.now(datetime.timezone.utc).isoformat(),
          'image_sha256': digest, 'probe_sha256': hashlib.sha256(a.probe.read_bytes()).hexdigest(),
          'original_key_consumers': True, 'boundary_models': ['registry write failure', 'memcmp', 'memcpy', 'GetAsyncKeyState'],
          'live_alias_checks': 10, 'shared_sample_temporary_stable_separated': True,
          'whole_application': False}
for name, data in (('runs.json', rows), ('failures.json', failures), ('verification-render-blocks.json', report)):
    (a.output / name).write_text(json.dumps(data, indent=2) + '\n', encoding='utf-8', newline='\n')
print(json.dumps(report), flush=True)
if failures: raise SystemExit(1)
