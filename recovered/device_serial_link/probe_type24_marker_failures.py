"""EB2-only causal inputs for the original 976C device-marker predicate.

Reuses the retained Win32/API oracle; no physical serial/network I/O, new
backend, forced classification state, or replacement business implementation.
"""
from pathlib import Path
import argparse
import json
import socket
import subprocess
import sys

assert socket.gethostname().upper() == 'PC-20260922EB2'
p = argparse.ArgumentParser()
p.add_argument('--case', type=Path, required=True)
p.add_argument('--oracle', type=Path, required=True)
p.add_argument('--output', type=Path, required=True)
a = p.parse_args()
a.output.mkdir(exist_ok=False)

def hx(s):
    return s.encode('ascii').hex()

rows = []
for cmd in ['km.mt1kc()\r\n','net.mode()\r\n','km.move(1,1)\r\n','km.left(0)\r\n','km.lock_ml(0)\r\n','km.right(0)\r\n','km.wheel(0)\r\n']:
    for error in ['write', 'timeout']:
        name=f'{len(rows):02}-{error}'
        options={'entry':'serial','serial_open':'success','serial_reply':'prompt','open_success_bauds':[4000000],
                 'reply_by_write':{hx('km.version()\r\n'):hx('km.MAKCU\r\n>>> '),hx('km.device()\r\n'):hx('km.device\r\n>>> ')}}
        if error=='write':options['fault_by_write']={hx(cmd):{'write_ok':False}}
        else:options['reply_by_write'][hx(cmd)]=''
        path=a.output/(name+'.input.json');path.write_text(json.dumps(options,indent=2)+'\n',encoding='utf8')
        folder=a.output/name
        command=[sys.executable,'-B','-X','utf8',str(a.oracle),str(a.case),str(folder),'one','0',str(path)]
        result=subprocess.run(command,capture_output=True,text=True,timeout=15)
        (a.output/(name+'.log')).write_text(result.stdout+result.stderr,encoding='utf8')
        assert result.returncode==0,(name,result.returncode,result.stdout,result.stderr)
        report=json.loads((folder/'result.json').read_text());device=bytes.fromhex(report['device_state']['0x28dc80'])
        row={'name':name,'command':cmd,'error':error,'type':int.from_bytes(device[20:22],'little'),'result':report['result'],
             'events':[e for e in report['events'] if e['name'] in ['send_serial','poll_serial_return','memcmp','publish_status','toast']]}
        rows.append(row);(a.output/'matrix.json').write_text(json.dumps(rows,ensure_ascii=False,indent=2)+'\n',encoding='utf8')
        print(json.dumps({k:v for k,v in row.items() if k!='events'}),flush=True)
