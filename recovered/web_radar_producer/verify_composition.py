"""Validate only the new producer-to-HTTP connection, not repeat old matrices."""
import argparse,datetime,hashlib,http.server,json,pathlib,socket,subprocess,threading
assert socket.gethostname().upper()=='PC-20260922EB2'
p=argparse.ArgumentParser();p.add_argument('--probe',type=pathlib.Path,required=True)
p.add_argument('--output',type=pathlib.Path,required=True);a=p.parse_args();a.output.mkdir()
requests=[];matched=set();ack='{"code":200,"msg":"添加成功!"}'.encode('utf-8')
class Handler(http.server.BaseHTTPRequestHandler):
    def do_POST(self):
        data=self.rfile.read(int(self.headers['Content-Length']))
        requests.append({'path':self.path,'content_type':self.headers.get('Content-Type'),'body':data.decode('ascii'),'peer':self.client_address[0]})
        for stage in (1,2,3):
            expected=a.output/f'{stage}.expected'
            if expected.exists() and expected.read_bytes()==data:
                (a.output/f'{stage}.received').write_bytes(data);matched.add(stage)
        self.send_response(200);self.send_header('Content-Length',str(len(ack)));self.end_headers();self.wfile.write(ack)
    def log_message(self,*args):pass
server=http.server.HTTPServer(('127.0.0.1',0),Handler)
thread=threading.Thread(target=server.serve_forever,daemon=True);thread.start()
command=[str(a.probe),str(server.server_port),str(a.output)]
try:child=subprocess.run(command,capture_output=True,text=True,timeout=25)
finally:server.shutdown();thread.join();server.server_close()
result={'command':command,'exit_code':child.returncode,'stdout':child.stdout,'stderr':child.stderr,'requests':requests}
(a.output/'run.json').write_text(json.dumps(result,ensure_ascii=False,indent=2),encoding='utf-8')
assert child.returncode==0,result
assert json.loads(child.stdout)['status']=='PASS' and matched=={1,2,3},result
assert all(r['path']=='/pudm' and r['content_type']=='application/json' and r['peer']=='127.0.0.1' for r in requests)
payloads=[json.loads((a.output/f'{i}.received').read_bytes())['_'] for i in (1,2,3)]
assert payloads[1]==[[1],[],[]],payloads[1]
for i in (0,2):
    body=payloads[i]
    assert body[0]==[2,'LocalMap',1000,2000,800,1100,2100,400],body[0]
    assert len(body[1])==1 and body[1][0][:2]==['LocalActor','Team'],body[1]
    assert body[1][0][2:4]==[1012.5 if i==0 else 1100.5,1979.75],body[1]
    assert body[1][0][13:16]==[72,33,True],body[1]
    assert body[2]==[[1001,20 if i==0 else 21,30],[1002,-25,75]],body[2]
    assert body[3]==[[0,150,275]],body[3]
    assert body[4]==[[1,2,3],[4,5,6],[7,8,9],[10,11,12]] and body[5]==[],body
report={'status':'PASS','published_frames':3,'full_business_payloads':2,'blocked_world_payloads':1,
        'loopback_requests':len(requests),'producer_buffer_http_body_byte_identical':True,
        'real_threads_events_winhttp':True,'record_source':'deterministic decoded owner input',
        'execution_vm':socket.gethostname(),'physical_device_or_game':False,'whole_application':False,
        'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),
        'utc':datetime.datetime.now(datetime.timezone.utc).isoformat()}
(a.output/'verification.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
print(json.dumps(report),flush=True)
