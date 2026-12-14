"""EB3-only independent C++/original protected clock-decision comparison."""
import argparse,datetime,hashlib,json,pathlib,socket,subprocess,sys
if socket.gethostname().upper()!='PC-20260922EB3': raise SystemExit('Verified EB3 only')
p=argparse.ArgumentParser()
p.add_argument('--case',type=pathlib.Path,required=True)
p.add_argument('--probe',type=pathlib.Path,required=True)
p.add_argument('--output',type=pathlib.Path,required=True)
a=p.parse_args();a.output.mkdir(exist_ok=False)
source=pathlib.Path(__file__).resolve().parent
mask=(1<<64)-1
# These are explicit API/global inputs; no real login/account/clock operations.
cases=[('zero',0,0,0),('first_boundary',61000,1000,mask),('first_above',61001,1000,1000),
 ('second_boundary',1201000,1000,1000),('second_above',1201001,1000,1000),
 ('regression',999,1000,1000),('wrap20',10,mask-9,mask-9),
 ('wrap60000',50000,(50000-60000)&mask,(50000-60000)&mask),
 ('wrap60001',50000,(50000-60001)&mask,(50000-60001)&mask),
 ('second_changed_recent',61001,1000,61000),('second_changed_future',61001,1000,100000),
 ('second_changed_boundary',1300000,0,100000),('second_changed_above',1300000,0,99999),
 ('highbit',1<<63,0,0),('near_max',mask,mask-60000,0),
 ('second_wrapped',50000,0x8000000000000000,(50000-100000)&mask)]
inp=''.join(f'{id} {now:#x} {first:#x} {second:#x}\n' for id,now,first,second in cases)
cpp_run=subprocess.run([str(a.probe)],input=inp,capture_output=True,text=True,encoding='utf-8',timeout=10,check=True)
(a.output/'cpp.jsonl').write_text(cpp_run.stdout,encoding='utf-8')
cpp={j['id']:j for j in map(json.loads,cpp_run.stdout.splitlines())}
rows=[];errors=[]
probe_script=a.case/'worker_probe_12.py'
assert hashlib.sha256(probe_script.read_bytes()).hexdigest()=='0d5e02fc87d321ba0eebdf9ee9e3335dd0a9ba1a1af36b17d68ac7538ebb39c7'
for id,now,first,second in cases:
    destination=a.output/('original-'+id)
    cmd=[sys.executable,str(probe_script),str(a.case),str(destination),'1','3',hex(now),hex(first),'','0',hex(second)]
    result=subprocess.run(cmd,capture_output=True,text=True,encoding='utf-8',timeout=70,check=True)
    original=json.loads(result.stdout)
    state=original['state'];branch=state['events'][-1].get('rva')
    expected=cpp[id]; loads=state.get('tick_read_models',[])
    comparison={'id':id,'now':hex(now),'first':hex(first),'second':hex(second),'original_branch':branch,'cpp_branch':expected['branch'],'original_loads':loads,'cpp_load_count':expected['loads'],'stop':state['stop'],'error':original['error'],'fault':state['fault']}
    comparison['match']=(state['stop']=='native_boundary' and state['fault'] is None and original['error'] is None and branch==expected['branch'] and len(loads)==expected['loads'] and not state['writes'])
    if branch=='0x1bc28':comparison['match'] &= int(state['events'][-1]['args']['rcx'],16)==now
    if not comparison['match']:errors.append(comparison)
    rows.append(comparison)
    (a.output/'progress.json').write_text(json.dumps({'completed':len(rows),'total':len(cases),'mismatches':len(errors)}),encoding='utf-8')
    print(json.dumps(comparison),flush=True)
report={'status':'PASS' if not errors else 'FAIL','scope':'Clock decision, exact edge target, one/two load count and unchanged native globals; not complete worker or real concurrency','cases':len(rows),'mismatches':len(errors),'image_sha256':'0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824','original_probe_sha256':hashlib.sha256(probe_script.read_bytes()).hexdigest(),'source_sha256':{f.name:hashlib.sha256(f.read_bytes()).hexdigest() for f in source.iterdir() if f.is_file() and f.suffix in ('.cpp','.hpp','.py','.ps1')},'results':rows,'utc':datetime.datetime.now(datetime.timezone.utc).isoformat()}
(a.output/'verification.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
print(json.dumps({k:report[k] for k in ['status','cases','mismatches','scope']}),flush=True)
if errors:raise SystemExit(1)
