"""EB3-only C++ comparison against retained bounded protected-code replays."""
import ctypes
import datetime
import hashlib
import json
import pathlib
import socket
import subprocess
import sys

if socket.gethostname().upper() != 'PC-20260922EB3':
    raise SystemExit('Verified EB3 only')
source, probe, original_root, output = map(pathlib.Path, sys.argv[1:5])
output.mkdir(exist_ok=False)
files = json.loads((original_root / 'init-boundaries-models-07/results.json').read_text())['results']
login = json.loads((original_root / 'init-boundaries-models-08/results.json').read_text())['results']
login += json.loads((original_root / 'init-boundaries-models-13/results.json').read_text())['results']
mismatches = []
checks = 0


def compare(label, got, expected):
    global checks
    checks += 1
    if got != expected:
        mismatches.append({'check': label, 'actual': got, 'expected': expected})


for command, originals in [('files', [r for r in files if r['site'] == '0xcce7']), ('login', login)]:
    run = subprocess.run([str(probe), command], capture_output=True, text=True, check=True)
    (output / (command + '-cpp.jsonl')).write_text(run.stdout, encoding='utf-8')
    rows = [json.loads(line) for line in run.stdout.splitlines()]
    assert len(rows) == len(originals)
    for actual, old in zip(rows, originals):
        assert old['state']['stop'] == 'startup_native_continuation' and old['rsp_delta'] == 0
        tag = command + ':' + str(old['variant'])
        compare(tag + ':variant', actual['variant'], old['variant'])
        if command == 'files':
            flags = bytes.fromhex(old['watch_final']['0x28eff0'])
            compare(tag + ':flags', [actual['custom'], actual['test']], list(flags))
            paths = [e['path_input'].encode().hex() for e in old['state']['events'] if 'path_input' in e]
            compare(tag + ':path_order', actual['paths_hex'], paths)
        else:
            for key in ['username', 'password', 'machine', 'username_wide', 'password_wide']:
                expected = old['synthetic_account_output'][key]
                if key == 'machine': expected = expected[:64]
                compare(tag + ':' + key, actual[key], expected)
            compare(tag + ':length', actual['length'], int(old['watch_final']['0x28f3c8'], 16))
            compare(tag + ':flags', [actual['status_a'], actual['status_b']], [0, 0])
            rng = [int(e['value'], 16) for e in old['state']['writes'] if e['rva'] == '0x5ea9e0']
            compare(tag + ':random', actual['random'], rng[-1] if rng else 0x4662c07b)
            cleared = old['synthetic_cleared_buffers']
            compare(tag + ':other_narrow', actual['other_narrow'],
                    [cleared[hex(a)] for a in [0x28f2e2, 0x28f302, 0x28f342, 0x28f322]])
            compare(tag + ':other_wide', actual['other_wide'],
                    [cleared[hex(a)] for a in [0x291c20, 0x291c60, 0x291ca0, 0x291d20, 0x291da0]])
            expected_events = []
            for event in old['state']['events']:
                name = event['name']
                area = 'N' if event['args']['rdx'] == '0x1401ea250' else 'M'
                if 'thread_create' in name: expected_events.append('thread')
                elif name.endswith('!CloseHandle'): expected_events.append('close:' + str(int(event['args']['rcx'], 16)))
                elif '!RegDelete' in name: expected_events.append('delete:N:key')
                elif '!RegGetValueA' in name:
                    expected_events.append('get:' + area + ':' + event['registry_name'] +
                                           (':data' if event.get('model_data_write') else ':size'))
                elif '!RegSetKeyValueA' in name:
                    expected_events.append('set:' + area + ':' + event['registry_name'] + ':' + str(event['data_size_u32']))
            compare(tag + ':ordered_external_calls', actual['events'], expected_events)

report = {'status': 'PASS' if not mismatches else 'FAIL', 'guest': socket.gethostname(),
          'cases': 20, 'checks': checks, 'mismatches': mismatches,
          'source_sha256': {p.name: hashlib.sha256(p.read_bytes()).hexdigest()
                            for p in sorted(source.iterdir()) if p.suffix in ['.cpp', '.hpp', '.py', '.txt']},
          'original_evidence': ['models-07: file probes only', 'models-08: gap 2 synthetic registry cases', 'models-13: character and length boundaries'],
          'scope': 'Protected-code replay with explicit environment models compared to new C++; not live application or real registry/thread validation',
          'exclusions': ['gap 1 process/address word write', 'worker body RVA C8D0', 'concurrency', 'unterminated registry text', 'original out-of-buffer reads',
                         'complete application', 'login/server behavior'],
          'utc': datetime.datetime.now(datetime.timezone.utc).isoformat()}
(output / 'verification.json').write_text(json.dumps(report, indent=2), encoding='utf-8')
print(json.dumps(report, indent=2))
raise SystemExit(bool(mismatches))
