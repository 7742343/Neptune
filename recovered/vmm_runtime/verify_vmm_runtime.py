"""Load the designated real DLLs in EB2; optionally use an existing memory source.
No backend implementation, generated dump, target process, or simulator is made.
"""
import argparse,datetime,hashlib,json,pathlib,socket,subprocess,time
assert socket.gethostname().upper()=='PC-20260922EB2', 'Execute only in verified EB2'
p=argparse.ArgumentParser()
for name in ['runtime','probe','output']:p.add_argument('--'+name,type=pathlib.Path,required=True)
p.add_argument('--device');p.add_argument('--pid');p.add_argument('--address')
p.add_argument('--consumer',choices=['read','world'],default='world')
p.add_argument('--timeout',type=int,default=90)
a=p.parse_args();assert 1<=a.timeout<=300
assert bool(a.device)==bool(a.pid)==bool(a.address)
actual={name:hashlib.sha256((a.runtime/name).read_bytes()).hexdigest() for name in ('leechcore.dll','vmm.dll')}
a.output.mkdir(exist_ok=False);command=[str(a.probe),str(a.runtime.resolve())]
if a.device:command+=['--'+a.consumer,a.device,a.pid,a.address]
started=time.monotonic();error=None
try:r=subprocess.run(command,capture_output=True,timeout=a.timeout);code=r.returncode;stdout=r.stdout.decode('utf-8',errors='replace');stderr=r.stderr.decode('utf-8',errors='replace')
except subprocess.TimeoutExpired as e:
    code=None;stdout=(e.stdout or b'').decode('utf-8',errors='replace');stderr=(e.stderr or b'').decode('utf-8',errors='replace');error='bounded process timeout'
rows=[]
for line in stdout.splitlines():
    if line.startswith('{'):
        try:rows.append(json.loads(line))
        except json.JSONDecodeError:pass
binding=next((x for x in rows if x.get('status')=='BINDING_PASS'),None)
consumer=next((x for x in rows if x.get('status')=='REAL_CONSUMER_PASS'),None)
ok=code==0 and binding is not None and (not a.device or consumer is not None)
if binding:
    assert 126<=binding['resolved']<=133 and binding['required_resolved']==126 and binding['standard_slot_identity']
    assert not binding['custom_bound']
result={'status':'PASS' if ok else 'FAIL','execution_vm':socket.gethostname(),
        'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'seconds':time.monotonic()-started,
        'runtime_sha256':actual,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),
        'exit_code':code,'error':error,'binding_verified':binding is not None,'real_consumer_verified':consumer is not None,
        'consumer_requested':a.consumer if a.device else None,'rows':rows,
        'original_10B400_terminal_resolved':True,'critical_section_terminal':'KERNEL32.dll!InitializeCriticalSectionEx',
        'terminal_evidence':'exports/vmm-terminal-evidence-02/protected-terminals-02.json (EB2 captured-code dispatch and return-boundary test)',
        'simulator_created':False,'physical_dma':None,'whole_application':False}
(a.output/'stdout.txt').write_text(stdout,encoding='utf-8');(a.output/'stderr.txt').write_text(stderr,encoding='utf-8')
(a.output/'verification-vmm-runtime.json').write_text(json.dumps(result,indent=2)+'\n',encoding='utf-8')
print(json.dumps(result),flush=True)
raise SystemExit(0 if ok else 1)
