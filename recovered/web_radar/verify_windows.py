"""Real Win32 threads/events/WinHTTP to a bounded EB2-only loopback receiver.
Checks protocol ACK rather than treating HTTP 200 as application success.
"""
import argparse,datetime,hashlib,http.server,json,pathlib,socket,subprocess,threading
assert socket.gethostname().upper()=='PC-20260922EB2'
p=argparse.ArgumentParser();p.add_argument('--probe',type=pathlib.Path,required=True);p.add_argument('--output',type=pathlib.Path,required=True);a=p.parse_args();a.output.mkdir()
ack='{"code":200,"msg":"添加成功!"}'.encode('utf-8');rows=[]
for positive,automatic in [(True,False),(False,False),(True,True),(False,True)]:
    requests=[]
    class Handler(http.server.BaseHTTPRequestHandler):
        def do_POST(self):
            data=self.rfile.read(int(self.headers['Content-Length']))
            requests.append({'method':'POST','path':self.path,'content_type':self.headers.get('Content-Type'),'body':data.decode('ascii'),'peer':self.client_address[0]})
            body=ack if positive else b'{"code":200,"msg":"different"}'
            self.send_response(200);self.send_header('Content-Length',str(len(body)));self.end_headers();self.wfile.write(body)
        def log_message(self,*args):pass
    server=http.server.HTTPServer(('127.0.0.1',0),Handler);thread=threading.Thread(target=server.serve_forever,daemon=True);thread.start()
    command=[str(a.probe),str(server.server_port),str(int(positive)),str(int(automatic))]
    try:child=subprocess.run(command,capture_output=True,text=True,timeout=15)
    finally:server.shutdown();thread.join();server.server_close()
    parsed=json.loads(child.stdout);row={'ack_matches':positive,'automatic':automatic,'exit_code':child.returncode,'result':parsed,'requests':requests,'stderr':child.stderr}
    rows.append(row)
    (a.output/'cases.json').write_text(json.dumps(rows,ensure_ascii=False,indent=2),encoding='utf-8')
    assert child.returncode==0 and parsed['status']=='PASS',row
    assert requests and all(r=={'method':'POST','path':'/pudm','content_type':'application/json','body':'{"_":[[0],[],[]]}','peer':'127.0.0.1'} for r in requests),row
report={'status':'PASS','cases':len(rows),'actual_win32_threads_events_http':True,'loopback_requests':sum(len(r['requests']) for r in rows),'ack_mismatch_rejected_even_with_http200':True,'settings_boundary':'in-memory observation callback, not registry verification','execution_vm':socket.gethostname(),'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'physical_device_or_game':False,'whole_application':False}
(a.output/'verification.json').write_text(json.dumps(report,indent=2),encoding='utf-8');print(json.dumps(report),flush=True)
