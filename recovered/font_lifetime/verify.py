"""EB2-only original font ownership routines vs rebuilt C++, not an app test.

The original SFNT parser, bsearch and tag comparator execute unmodified.
Only allocation/free, CRT memset/memcmp and CFG validation are modeled.
Native and emulated executions use identical pointers and allocation contents.
"""
import argparse, ctypes as C, datetime, hashlib, json, pathlib, random, socket, struct, sys
if socket.gethostname().upper() != 'PC-20260922EB2':
    raise SystemExit('Identity-verified EB2 only; never execute target code on host')
sys.path.insert(0, r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p = argparse.ArgumentParser()
for key in ('image', 'probe', 'font', 'output'):
    p.add_argument('--' + key, type=pathlib.Path, required=True)
a = p.parse_args()
a.output.mkdir(exist_ok=False)
(a.output / 'failures').mkdir()
raw, font = a.image.read_bytes(), a.font.read_bytes()
image_sha, font_sha = hashlib.sha256(raw).hexdigest(), hashlib.sha256(font).hexdigest()
assert image_sha == '0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
assert font_sha == '84b867b8d36c99ce06c423eb50a3f05fd8d519c2e7fbe5fe99c035738f80be57'
base, stack, trap = 0x140000000, 0x7f000000000, 0x7d000000000
capacity = 0x400000
storage = C.create_string_buffer(capacity + 4096)
arena = (C.addressof(storage) + 4095) & ~4095
font_size = (len(font) + 4095) & ~4095
font_storage = C.create_string_buffer(font_size + 4096)
font_address = (C.addressof(font_storage) + 4095) & ~4095
C.memmove(font_address, font, len(font))
u = U.Uc(U.UC_ARCH_X86, U.UC_MODE_64)
for address, size in ((base, (len(raw) + 4095) & ~4095), (stack, 0x100000), (trap, 4096), (arena, capacity), (font_address, font_size)):
    u.mem_map(address, size)
u.mem_write(base, raw)
u.mem_write(font_address, font)
u.mem_write(trap, b'\xc3' * 4096)
targets = {0: 0xaa718, 1: 0xaa594, 2: 0xa87dc, 3: 0xa86ac, 4: 0xa8a04, 5: 0xa8a8c}
owners = {0: 0x2d8c80, 1: 0x2d8c80, 2: 0x2e7f30, 3: 0x2e7f30, 4: 0x2e7f38, 5: 0x2e7f38}
nt = struct.unpack_from('<I', raw, 0x3c)[0]
pd, size = struct.unpack_from('<II', raw, nt + 24 + 112 + 24)
unwind = {s: e for s, e, _ in struct.iter_unpack('<III', raw[pd:pd + size])}
entries = list(targets.values()) + [0xa8c1c, 0xa8258, 0xffaf4]
allowed = [(base + s, base + unwind[s]) for s in entries] + [(base + 0xa6bbc, base + 0xa6bc7)]
top, original, fill = 0, False, 0xa5
events, unknown, rows, failures = [], [], [], []
returned, last_pc = False, 0
compared_bytes, compared_events = 0, 0
rng = random.Random(0x4e45504c)

def reset():
    global top, original, fill, events
    top, original, fill, events = 0, False, rng.randrange(256), []

def put(address, value):
    C.memmove(address, value, len(value))

def pack(address, fmt, *args):
    put(address, struct.pack(fmt, *args))

def allocate(size, log=False):
    global top
    before = top
    offset = (top + 15) & ~15
    top = offset + size + 32
    assert top < capacity
    if original:
        u.mem_write(arena + before, bytes([fill]) * (top - before))
    else:
        C.memset(arena + before, fill, top - before)
    if log:
        events.append(['allocate', size, offset])
    return arena + offset

def blob(data):
    address = allocate(len(data))
    put(address, data)
    return address

ALLOC = C.CFUNCTYPE(C.c_void_p, C.c_void_p, C.c_size_t)
FREE = C.CFUNCTYPE(None, C.c_void_p, C.c_void_p)
FAIL = C.CFUNCTYPE(None, C.c_void_p, C.c_char_p)

@ALLOC
def native_allocate(_, size):
    return allocate(size, True)

@FREE
def native_free(_, address):
    events.append(['free', address - arena if address else None])

@FAIL
def native_fail(_, message):
    raise AssertionError(message)

class Memory(C.Structure):
    _fields_ = [('user', C.c_void_p), ('allocate', ALLOC), ('release', FREE), ('fail_fast', FAIL)]

memory = Memory(None, native_allocate, native_free, native_fail)
library = C.CDLL(str(a.probe))
probe = library.lifetime_probe
probe.argtypes = [C.c_uint, C.c_uint64, C.c_uint64, C.c_uint64, C.POINTER(Memory)]
probe.restype = C.c_uint64

def reg(name):
    return u.reg_read(getattr(X, 'UC_X86_REG_' + name.upper()))

def setreg(name, value):
    u.reg_write(getattr(X, 'UC_X86_REG_' + name.upper()), value)

def ret(value):
    sp = reg('rsp')
    destination = struct.unpack('<Q', u.mem_read(sp, 8))[0]
    setreg('rax', value & 0xffffffffffffffff)
    setreg('rsp', sp + 8)
    setreg('rip', destination)

def code(emu, pc, size, _):
    global returned, last_pc
    last_pc = pc
    if pc == trap:
        returned = True
        emu.emu_stop()
    elif pc == base + 0xb46f0:
        ret(allocate(reg('rcx'), True))
    elif pc == base + 0xb4dd4:
        events.append(['free', reg('rcx') - arena if reg('rcx') else None])
        ret(0)
    elif pc == base + 0x109620:
        n = reg('r8')
        assert n <= capacity
        emu.mem_write(reg('rcx'), bytes([reg('rdx') & 255]) * n)
        ret(reg('rcx'))
    elif pc == base + 0x1099c0:
        assert reg('r8') == 4
        lhs, rhs = bytes(emu.mem_read(reg('rcx'), 4)), bytes(emu.mem_read(reg('rdx'), 4))
        ret((lhs > rhs) - (lhs < rhs))
    elif pc == base + 0x102584:
        ret(0)
    elif not any(lo <= pc < hi for lo, hi in allowed):
        unknown.append(hex(pc))
        emu.emu_stop()

u.hook_add(U.UC_HOOK_CODE, code)
log = (a.output / 'cases.jsonl').open('w', encoding='utf-8')

def check(name, mode, slot, data=0, size=0):
    global top, events, original, returned, compared_bytes, compared_events
    ident = f'lifetime{len(rows):04}'
    start_top = top
    before = C.string_at(arena, top)
    owner_before = C.string_at(slot, 8)
    events = []
    native_result = probe(mode, slot, data, size, C.byref(memory)) & 0xffffffff
    native_top = top
    native_bytes, native_events = C.string_at(arena, top), list(events)
    top, events, original, returned = start_top, [], True, False
    unknown.clear()
    u.mem_write(arena, before)
    u.mem_write(base + owners[mode], owner_before)
    sp = stack + 0x80008
    u.mem_write(sp, struct.pack('<Q', trap) + b'\0' * 128)
    for name_reg in ['rax', 'rbx', 'rcx', 'rdx', 'rsi', 'rdi', 'rbp', 'r8', 'r9', 'r10', 'r11', 'r12', 'r13', 'r14', 'r15']:
        setreg(name_reg, 0)
    setreg('rsp', sp)
    setreg('eflags', 2)
    if mode == 0:
        setreg('rcx', data)
        setreg('rdx', size)
    error = None
    try:
        u.emu_start(base + targets[mode], 0, timeout=3000000, count=300000)
    except Exception as ex:
        error = repr(ex)
    u.mem_write(slot, bytes(u.mem_read(base + owners[mode], 8)))
    original_result = reg('rax') & 0xffffffff
    original_bytes = bytes(u.mem_read(arena, top))
    ok = not error and not unknown and returned and native_bytes == original_bytes and native_events == events and (mode != 0 or native_result == original_result)
    row = dict(id=ident, name=name, mode=mode, match=ok, compared_bytes=max(native_top, top), events=len(events))
    if mode == 0:
        row['status'] = C.c_int32(native_result).value
    rows.append(row)
    log.write(json.dumps(row) + '\n')
    log.flush()
    compared_bytes += row['compared_bytes']
    compared_events += len(events)
    if not ok:
        bad = dict(row, error=error, unknown=list(unknown), last_pc=hex(last_pc), returned=returned, native_result=hex(native_result), original_result=hex(original_result), native_events=native_events, original_events=list(events), native_top=native_top, original_top=top, differences=[i for i, (x,y) in enumerate(zip(native_bytes, original_bytes)) if x != y][:32])
        failures.append(bad)
        (a.output / 'failures' / (ident + '.json')).write_text(json.dumps(bad, indent=2), encoding='utf-8')
        for suffix, content in [('input', before), ('cpp', native_bytes), ('original', original_bytes)]:
            (a.output / 'failures' / (ident + '-' + suffix + '.bin')).write_bytes(content)
    top, original, events = native_top, False, []
    if len(rows) % 40 == 0:
        print(json.dumps(dict(done=len(rows), mismatches=len(failures), latest=name)), flush=True)
    if failures:
        raise AssertionError(bad)

def fixture(tags=None, magic=0x10000):
    tags = tags if tags is not None else ['cmap', 'glyf', 'head', 'hhea', 'hmtx', 'loca']
    result = bytearray(1024)
    struct.pack_into('>IHHHH', result, 0, magic, len(tags), 0, 0, 0)
    for i, tag in enumerate(tags):
        offset = 256 + i * 80
        struct.pack_into('>4sIII', result, 12 + i * 16, tag.encode(), 0, offset, 64)
        if tag == 'head':
            struct.pack_into('>H', result, offset + 18, 2048)
            struct.pack_into('>H', result, offset + 50, 1)
        if tag == 'hhea':
            struct.pack_into('>H', result, offset + 34, 42)
    return result

fonts = [('sfnt-magic', fixture(magic=m)) for m in [0x10000, 0x74727565, 0x31, 0x4f54544f, 0, 0x10001, 0xdeadbeef]]
fonts += [('bounded-truncation', fixture()[:n]) for n in [0, 1, 4, 15, 16, 17, 64, 107, 108, 109, 300, 510, 511, 512]]
for missing in ['cmap', 'head', 'hhea', 'hmtx', 'glyf', 'loca']:
    fonts.append(('missing-' + missing, fixture(sorted(t if t != missing else 'zzzz' for t in ['cmap', 'glyf', 'head', 'hhea', 'hmtx', 'loca']))))
for i in range(64):
    tags = ['cmap', 'glyf', 'head', 'hhea', 'hmtx', 'loca']
    if i & 1:
        rng.shuffle(tags)
    if i % 3 == 0:
        tags.insert(rng.randrange(7), rng.choice(tags))
    fonts.append(('duplicate-or-unsorted-directory', fixture(tags)))
for field in [b'head', b'hhea']:
    for offset in [0, 1, 900, 970, 989, 1023, 1024, 1025]:
        data = fixture()
        struct.pack_into('>I', data, data.find(field, 12) + 8, offset)
        fonts.append(('table-end-' + field.decode(), data))
for version in [0x10000, 0x20000, 0, 0x30000]:
    for count in [0, 1, 2, 0x80000000]:
        data = bytearray(2048)
        struct.pack_into('>4sIII', data, 0, b'ttcf', version, count, 64)
        data[64:1088] = fixture()
        for i in range(6):
            at = 64 + 12 + i * 16 + 8
            struct.pack_into('>I', data, at, struct.unpack_from('>I', data, at)[0] + 64)
        fonts.append(('ttc-version-and-count', data))
for offset in [2040, 2048, 4096]:
    data = bytearray(2048)
    struct.pack_into('>4sIII', data, 0, b'ttcf', 0x10000, 1, offset)
    fonts.append(('ttc-face-out-of-range', data))
data = bytearray(2048)
struct.pack_into('>4sIII', data, 0, b'ttcf', 0x10000, 1, 64)
fonts.append(('ttc-invalid-face', data))
for name, data in fonts:
    reset()
    slot = blob(struct.pack('<Q', allocate(104)))
    data = bytes(data)
    address = blob(data)
    check(name, 0, slot, address, len(data))
    check('release-partial-or-complete-raster', 1, slot)
    check('release-raster-twice', 1, slot)
for cycle in range(4):
    reset()
    slot = blob(bytes(8))
    check('original-font-initialize', 0, slot, font_address, len(font))
    check('original-font-release', 1, slot)
for mask in range(32):
    reset()
    context = allocate(104)
    for i, offset in enumerate([48, 56, 64, 72, 96]):
        pack(context + offset, '<Q', allocate(32) if mask & (1 << i) else 0)
    slot = blob(struct.pack('<Q', context))
    check('release-null-field-mask', 1, slot)
for case in range(24):
    reset()
    slot = blob(struct.pack('<Q', allocate(64)))
    check('create-groups-does-not-release-previous-owner', 2, slot)
    groups = struct.unpack('<Q', C.string_at(slot, 8))[0]
    for i in range(512):
        occupied = (i == 0 if case == 0 else i == 511 if case == 1 else i % (case + 1) == 0)
        pack(groups + i * 96 + 4, '<B', (case + 1) if occupied else 0)
        # Unoccupied entries with pointers must be left untouched.
        if i % 3 != 0:
            pack(groups + i * 96 + 8, '<Q', allocate(8))
        if i % 5 != 0:
            pack(groups + i * 96 + 16, '<Q', allocate(8))
    check('release-groups-occupied-and-null-masks', 3, slot)
    check('release-groups-twice', 3, slot)
for size in [0, 1, 8, 32, 4096, 8192]:
    reset()
    slot = blob(struct.pack('<Q', allocate(size) if size else 0))
    adjacent_capacity = blob(struct.pack('<Q', 0x1122334455667788))
    check('release-texture-index-preserves-other-fields', 4, slot)
    check('release-texture-index-twice', 4, slot)
for cycle in range(16):
    reset()
    slot = blob(struct.pack('<Q', allocate(32) if cycle & 1 else 0))
    check('create-texture-index-does-not-release-old-owner', 5, slot)
    check('release-texture-index-after-create', 4, slot)
    check('release-texture-index-after-create-twice', 4, slot)
assert C.string_at(font_address, len(font)) == font
assert bytes(u.mem_read(font_address, len(font))) == font
log.close()
src = pathlib.Path(__file__).resolve().parent
report = dict(status='PASS', cases=len(rows), mismatches=len(failures), modes={str(m): sum(r['mode'] == m for r in rows) for m in targets}, statuses=sorted({r['status'] for r in rows if 'status' in r}), compared_arena_bytes=compared_bytes, allocation_release_events=compared_events, original_font_cases=4, execution_vm=socket.gethostname(), utc=datetime.datetime.now(datetime.timezone.utc).isoformat(), image_sha256=image_sha, font_sha256=font_sha, probe_sha256=hashlib.sha256(a.probe.read_bytes()).hexdigest(), source_identity={str(f.relative_to(src.parent)).replace('\\', '/'): hashlib.sha256(f.read_bytes()).hexdigest() for folder in [src, src.parent / 'startup_core'] for f in folder.iterdir() if f.is_file() and f.suffix in ['.cpp', '.hpp', '.py', '.txt']}, original_sfnt_parser_replaced=False, original_bsearch_replaced=False, boundary_models=['allocate/free with full event and arena comparison', 'CRT memset/memcmp', 'CFG validation'], out_of_view_inputs_excluded=True, whole_application=False)
for name in ['texture_lifetime.cpp','texture_lifetime.hpp']:
    f=src.parent/'resource_core'/name;report['source_identity']['resource_core/'+name]=hashlib.sha256(f.read_bytes()).hexdigest()
(a.output / 'verification.json').write_text(json.dumps(report, indent=2), encoding='utf-8')
print(json.dumps(report), flush=True)
