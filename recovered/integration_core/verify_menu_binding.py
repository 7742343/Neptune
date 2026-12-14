"""Actual menu-owner action to original WinHTTP protocol, EB2 loopback only."""
import argparse, http.server, json, pathlib, socket, subprocess, threading
assert socket.gethostname().upper() == 'PC-20260922EB2'
p=argparse.ArgumentParser();p.add_argument('--probe',type=pathlib.Path,required=True);p.add_argument('--output',type=pathlib.Path,required=True)
a=p.parse_args();a.output.mkdir();rows=[]
for positive in (True, False):
    requests=[]
    class Handler(http.server.BaseHTTPRequestHandler):
        def do_POST(self):
            body=self.rfile.read(int(self.headers['Content-Length']))
            requests.append({'path':self.path,'type':self.headers.get('Content-Type'),'body':body.decode('ascii'),'peer':self.client_address[0]})
            response=('{"code":200,"msg":"添加成功!"}' if positive else '{"code":200,"msg":"different"}').encode('utf-8')
            self.send_response(200);self.send_header('Content-Length',str(len(response)));self.end_headers();self.wfile.write(response)
        def log_message(self,*args):pass
    server=http.server.HTTPServer(('127.0.0.1',0),Handler)
    thread=threading.Thread(target=server.serve_forever,daemon=True);thread.start()
    try:child=subprocess.run([str(a.probe),str(a.output),str(server.server_port),str(int(positive))],capture_output=True,text=True,timeout=20)
    finally:server.shutdown();thread.join();server.server_close()
    row={'positive_ack':positive,'exit_code':child.returncode,'stdout':child.stdout,'stderr':child.stderr,'requests':requests};rows.append(row)
    (a.output/'cases.json').write_text(json.dumps(rows,ensure_ascii=False,indent=2),encoding='utf-8')
    assert child.returncode==0,row
    result=json.loads(child.stdout);row['result']=result
    assert result['status']=='PASS' and requests,row
    assert all(r=={'path':'/pudm','type':'application/json','body':'{"_":[[0],[],[]]}','peer':'127.0.0.1'} for r in requests),row
report={'status':'PASS','cases':2,'typed_fields':rows[0]['result']['typed_fields'],
        'checks':[r['result']['checks'] for r in rows],'actual_winhttp_and_registry':True,
        'ack_mismatch_rejected':True,'loopback_requests':sum(len(r['requests']) for r in rows),
        'whole_application':False,'real_DMA':False}
(a.output/'cases.json').write_text(json.dumps(rows,ensure_ascii=False,indent=2),encoding='utf-8')
(a.output/'verification.json').write_text(json.dumps(report,indent=2),encoding='utf-8');print(json.dumps(report))
