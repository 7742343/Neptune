"""EB2-only bounded captured-code evidence for B21DC/10B400 and F99F3/10B030.

External APIs are never executed. Named API dispatch is first observed without
modification. Explicit return-boundary values then test original wrapper return
propagation; these are not fabricated API success or application acceptance.
"""
import argparse
import datetime
import hashlib
import json
import pathlib
import socket
import struct
import sys
import time

if socket.gethostname().upper() != 'PC-20260922EB2':
    raise SystemExit('Execute only inside verified EB2')
sys.path.insert(0, r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X

p = argparse.ArgumentParser()
p.add_argument('--case', type=pathlib.Path, required=True)
p.add_argument('--output', type=pathlib.Path, required=True)
a = p.parse_args()
assert not a.output.exists(), 'Evidence output must be new'
data = (a.case / 'capture-01/mapped_image.bin').read_bytes()
image_hash = hashlib.sha256(data).hexdigest()
assert image_hash == '0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
module_data = (a.case / 'module-exports-01.json').read_bytes()
assert hashlib.sha256(module_data).hexdigest() == '3e5f35d1ef9f8f261689cd604f7962a270aca5312b9f26742e976c6df6e61d62'
modules = json.loads(module_data)
names = {}
for module in modules:
    for entry in module['exports']:
        if not entry['forwarder']:
            names.setdefault(int(entry['va'], 16), []).extend(
                module['module'] + '!' + n for n in entry['names'])

base = 0x140000000
stack = 0x7f000000000
argument = 0x7e000000000
sentinel = 0x7d000000000
mask = (1 << 64) - 1
reg_names = ['rax', 'rbx', 'rcx', 'rdx', 'rsi', 'rdi', 'rbp', 'r8', 'r9',
             'r10', 'r11', 'r12', 'r13', 'r14', 'r15']
reg_ids = {n: getattr(X, 'UC_X86_REG_' + n.upper()) for n in reg_names}
callee_saved = ['rbx', 'rbp', 'rsi', 'rdi', 'r12', 'r13', 'r14', 'r15']
observed_pages = []
# This page is present in the original external-module-pages.zip. Do not map
# arbitrary missing memory or silently pull pages from another live process.
page_path = a.case / 'external-module-pages/0x7ffe0b410000.bin'
page = page_path.read_bytes()
assert len(page) == 4096
assert hashlib.sha256(page).hexdigest() == 'd9ef9dcd62367031e9838ef6cfde6edb4ed52e2959a7ff5e915e5a3526944ab6'
observed_pages.append((int(page_path.stem, 16), page))

targets = [
    {'name': 'slot10B400', 'slot': 0x10b400},
    {'name': 'B21DC', 'slot': 0x10b400, 'entry': 0xb21dc},
    {'name': 'slot10B030', 'slot': 0x10b030},
    {'name': 'F99F3', 'slot': 0x10b030, 'entry': 0xf99f3},
]


def run(target, variant, return_value):
    uc = U.Uc(U.UC_ARCH_X86, U.UC_MODE_64)
    uc.mem_map(base, (len(data) + 4095) & ~4095)
    uc.mem_write(base, data)
    uc.mem_map(stack, 0x40000)
    uc.mem_map(argument, 0x10000)
    uc.mem_write(argument, bytes([0xcd]) * 0x10000)
    for address, content in observed_pages:
        uc.mem_map(address, 4096, U.UC_PROT_READ)
        uc.mem_write(address, content)
    initial = {n: argument + 0x1000 + i * 0x100 + variant * 0x10
               for i, n in enumerate(reg_names)}
    if target['name'] == 'F99F3':
        initial['rcx'] = 0xffffffff  # Original A461C call site uses ECX=-1.
    for n, value in initial.items():
        uc.reg_write(reg_ids[n], value)
    rsp = stack + 0x20000 - 8
    uc.reg_write(X.UC_X86_REG_RSP, rsp)
    uc.mem_write(rsp, struct.pack('<Q', sentinel))
    uc.reg_write(X.UC_X86_REG_EFLAGS, 0x202 | (0x40 if variant else 0))
    observed_slot = struct.unpack_from('<Q', data, target['slot'])[0]
    entry = base + target['entry'] if 'entry' in target else observed_slot
    state = {'instructions': 0, 'last': [], 'external': None, 'fault': None,
             'returned': False, 'nonstack_writes': []}

    def code(emu, address, size, user):
        if address == sentinel:
            state['returned'] = True
            emu.emu_stop()
            return
        if not base <= address < base + len(data):
            state['external'] = address
            emu.emu_stop()
            return
        state['instructions'] += 1
        state['last'].append(hex(address))
        state['last'] = state['last'][-16:]

    def invalid(emu, access, address, size, value, user):
        if access == U.UC_MEM_FETCH_UNMAPPED and address == sentinel:
            state['returned'] = True
        elif access == U.UC_MEM_FETCH_UNMAPPED and not base <= address < base + len(data):
            state['external'] = address
        else:
            state['fault'] = {'access': access, 'address': hex(address), 'size': size}
        return False

    def write(emu, access, address, size, value, user):
        if not stack <= address < stack + 0x40000:
            state['nonstack_writes'].append({'address': hex(address), 'size': size,
                                            'value': hex(value & mask),
                                            'pc': hex(emu.reg_read(X.UC_X86_REG_RIP))})

    uc.hook_add(U.UC_HOOK_CODE, code)
    uc.hook_add(U.UC_HOOK_MEM_INVALID, invalid)
    uc.hook_add(U.UC_HOOK_MEM_WRITE, write)
    error = None
    try:
        uc.emu_start(entry, 0, timeout=2000000, count=100000)
    except U.UcError as e:
        error = str(e)
    external = state['external']
    dispatch_rsp = uc.reg_read(X.UC_X86_REG_RSP)
    dispatch_registers = {n: uc.reg_read(reg) for n, reg in reg_ids.items()}
    dispatch_return = None
    if external and state['fault'] is None:
        dispatch_return = struct.unpack('<Q', uc.mem_read(dispatch_rsp, 8))[0]
    row = {
        'target': target['name'], 'slot': hex(target['slot']),
        'captured_slot_value': hex(observed_slot), 'entry': hex(entry),
        'variant': variant, 'initial_registers': {n: hex(v) for n, v in initial.items()},
        'dispatch': hex(external) if external else None,
        'api_names': names.get(external, []),
        'dispatch_rsp_delta': dispatch_rsp - rsp,
        'dispatch_return_address': hex(dispatch_return) if dispatch_return else None,
        'dispatch_registers': {n: hex(v) for n, v in dispatch_registers.items()},
        'dispatch_instructions': state['instructions'],
        'dispatch_tail': state['last'][:], 'dispatch_error': error,
        'return_boundary_input': hex(return_value),
    }
    return_error = None
    if row['api_names'] and state['fault'] is None:
        # Pop exactly the observed return slot, as RET at the API boundary.
        # No API body, real side effect, or permission/auth state is modeled.
        uc.reg_write(X.UC_X86_REG_RAX, return_value)
        uc.reg_write(X.UC_X86_REG_RSP, dispatch_rsp + 8)
        uc.reg_write(X.UC_X86_REG_RIP, dispatch_return)
        state['external'] = None
        if dispatch_return == sentinel:
            state['returned'] = True
        else:
            try:
                uc.emu_start(dispatch_return, 0, timeout=2000000, count=100000)
            except U.UcError as e:
                return_error = str(e)
    final = {n: uc.reg_read(reg) for n, reg in reg_ids.items()}
    row.update({
        'returned_to_caller': state['returned'], 'return_error': return_error,
        'return_rax': hex(final['rax']), 'rax_preserved': final['rax'] == return_value,
        'return_rsp_delta': uc.reg_read(X.UC_X86_REG_RSP) - rsp,
        'callee_saved_preserved': {n: final[n] == initial[n] for n in callee_saved},
        'fault': state['fault'], 'total_instructions': state['instructions'],
        'return_tail': state['last'], 'nonstack_writes': state['nonstack_writes'],
        'argument_memory_unchanged': bytes(uc.mem_read(argument, 0x10000)) == bytes([0xcd]) * 0x10000,
        'second_external': hex(state['external']) if state['external'] else None,
    })
    expected_dispatch = {0x10b400: 0x7ffe0b431f70, 0x10b030: 0x7ffe0aac5320}[target['slot']]
    expected_arguments = {n: initial[n] for n in ['rcx', 'rdx', 'r8', 'r9']}
    if target['name'] == 'B21DC':
        expected_arguments.update(rdx=0xffffff, r8=0x1000000)
    row['terminal_identity_matches'] = external == expected_dispatch
    row['argument_forwarding_matches'] = all(dispatch_registers[n] == v for n, v in expected_arguments.items())
    row['dispatch_abi_preserved'] = dispatch_rsp == rsp and dispatch_return == sentinel \
        and all(dispatch_registers[n] == initial[n] for n in callee_saved)
    row['protected_counter_only'] = (not state['nonstack_writes'] if target['slot'] == 0x10b030 else
        len(state['nonstack_writes']) == 1 and
        all(state['nonstack_writes'][0][k] == v for k, v in
            {'address': '0x140cf9af2', 'size': 4, 'value': '0x6180'}.items()))
    row['pass'] = bool(row['api_names']) and row['fault'] is None and row['returned_to_caller'] \
        and row['rax_preserved'] and row['return_rsp_delta'] == 8 \
        and all(row['callee_saved_preserved'].values()) and row['argument_memory_unchanged'] \
        and row['terminal_identity_matches'] and row['argument_forwarding_matches'] \
        and row['dispatch_abi_preserved'] and row['protected_counter_only']
    return row


start = time.monotonic()
rows = []
for target in targets:
    for variant in range(2):
        for return_value in [0, 1, 0xffffffff, 0xfedcba9876543210]:
            row = run(target, variant, return_value)
            rows.append(row)
            print(json.dumps({k: row[k] for k in ['target', 'variant', 'return_boundary_input',
                                                'api_names', 'dispatch_instructions', 'pass', 'fault']}), flush=True)
result = {
    'status': 'PASS' if all(r['pass'] for r in rows) else 'PARTIAL',
    'execution_vm': socket.gethostname(), 'utc': datetime.datetime.now(datetime.timezone.utc).isoformat(),
    'seconds': time.monotonic() - start, 'unicorn_version': U.__version__,
    'image_sha256': image_hash, 'module_exports_sha256': hashlib.sha256(module_data).hexdigest(),
    'external_pages': [{'address': hex(address), 'sha256': hashlib.sha256(content).hexdigest()}
                       for address, content in observed_pages],
    'limits_per_phase': {'timeout_microseconds': 2000000, 'instructions': 100000},
    'scope': 'Captured original instructions only; no external API execution; explicit return-boundary inputs; finite sampled ABI evidence, not application or hardware acceptance',
    'rows': rows,
}
a.output.write_text(json.dumps(result, indent=2) + '\n', encoding='utf-8')
print(json.dumps({'output': str(a.output), 'status': result['status'], 'rows': len(rows),
                  'passed': sum(r['pass'] for r in rows), 'seconds': result['seconds']}), flush=True)
raise SystemExit(0 if result['status'] == 'PASS' else 1)
