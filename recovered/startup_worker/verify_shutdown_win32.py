"""Own child-process/thread tests of the real CAA4/CB08 Windows adapter; EB2 only."""
import argparse,datetime,json,pathlib,socket,subprocess,time
if socket.gethostname().upper()!='PC-20260922EB2':raise SystemExit('Verified EB2 only')
p=argparse.ArgumentParser()
p.add_argument('--probe',required=True,type=pathlib.Path)
p.add_argument('--output',required=True,type=pathlib.Path)
p.add_argument('--original-libraries',type=pathlib.Path)
a=p.parse_args();assert not a.output.exists()
rows=[]
cases=[('--repeat',),('--first',),('--delay',)]
if a.original_libraries:cases.append(('--loaded-first',str(a.original_libraries)))
for arguments in cases:
    started=time.monotonic()
    child=subprocess.run([str(a.probe),*arguments],capture_output=True,text=True,timeout=10)
    elapsed=time.monotonic()-started
    row={'arguments':arguments,'exit_code':child.returncode,'seconds':elapsed,
         'stdout':child.stdout,'stderr':child.stderr}
    row['pass']=child.returncode==0 and bool(child.stdout.strip())
    if arguments[0]=='--delay':row['pass'] &= elapsed>=0.45
    if arguments[0]=='--repeat':row['pass'] &= json.loads(child.stdout)['parent_survived']
    rows.append(row);print(json.dumps(row),flush=True)
report={'status':'PASS' if all(r['pass'] for r in rows) else 'FAIL',
    'guest':socket.gethostname(),'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),
    'cases':rows,'real_win32':True,'physical_dma':False,'whole_application':False,
    'scope':'Own child processes and own child thread only; optional original DLL CloseAll is unconnected'}
a.output.write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
raise SystemExit(report['status']!='PASS')
