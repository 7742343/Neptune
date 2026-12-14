"""EB2: actual frame producer -> recovered publisher -> actual WinHTTP consumer.

Reuse the existing bounded main-frame regression; decoded map and memory-read
inputs remain explicit. Only the receiver is loopback, with the original ACK.
"""
import argparse
import http.server
import json
import pathlib
import socket
import subprocess
import threading

assert socket.gethostname().upper() == 'PC-20260922EB2'
parser = argparse.ArgumentParser()
parser.add_argument('--probe', type=pathlib.Path, required=True)
parser.add_argument('--embree', type=pathlib.Path, required=True)
parser.add_argument('--output', type=pathlib.Path, required=True)
args = parser.parse_args()
args.output.mkdir()
ack = '{"code":200,"msg":"添加成功!"}'.encode('utf-8')
matched, bodies = set(), set()
requests = 0
bad_requests = []

class Handler(http.server.BaseHTTPRequestHandler):
    def do_POST(self):
        global requests
        body = self.rfile.read(int(self.headers['Content-Length']))
        requests += 1
        bodies.add(body.decode('ascii'))
        if (self.path != '/pudm' or self.headers.get('Content-Type') != 'application/json'
                or self.client_address[0] != '127.0.0.1'):
            bad_requests.append([self.path, dict(self.headers), self.client_address])
        for stage in (1, 2, 3):
            expected = args.output / f'{stage}.expected'
            if expected.exists() and expected.read_bytes() == body:
                (args.output / f'{stage}.received').write_bytes(body)
                matched.add(stage)
        if (args.output / 'inactive.requested').exists() and body == b'{"_":[[0],[],[]]}':
            (args.output / 'inactive.received').write_bytes(body)
        self.send_response(200)
        self.send_header('Content-Length', str(len(ack)))
        self.end_headers()
        self.wfile.write(ack)

    def log_message(self, *_args):
        pass

server = http.server.HTTPServer(('127.0.0.1', 0), Handler)
worker = threading.Thread(target=server.serve_forever, daemon=True)
worker.start()
command = [str(args.probe), str(args.embree), str(server.server_port), str(args.output)]
try:
    result = subprocess.run(command, capture_output=True, text=True, timeout=85)
finally:
    server.shutdown()
    worker.join()
    server.server_close()
run = dict(command=command, exit_code=result.returncode, stdout=result.stdout,
           stderr=result.stderr, requests=requests, bodies=sorted(bodies),
           matched=sorted(matched), bad_requests=bad_requests)
(args.output / 'run.json').write_text(json.dumps(run, indent=2), encoding='utf-8')
assert result.returncode == 0, run
native = json.loads(result.stdout)
assert native['pass'] and native['radar_publications'] == 3, native
assert matched == {1, 2, 3} and not bad_requests, run
assert (args.output / 'inactive.received').read_bytes() == b'{"_":[[0],[],[]]}'
for stage, x in ((1, 100), (2, 667), (3, 2000)):
    received = (args.output / f'{stage}.received').read_bytes()
    assert received == (args.output / f'{stage}.expected').read_bytes()
    body = json.loads(received)['_']
    assert body[0] == [2, 'FrameIntegrationMap', x, 0, 0, 0, 0, 0], body
    assert body[1:4] == [[], [], []] and body[5] == [], body
    assert body[4] == [[0, 0, 0]] * 4, body
report = dict(status='PASS', native=native, loopback_requests=requests,
              main_frame_publications=3, packet_bytes_equal=True,
              original_http_ack=True, disconnected_and_cadence_gates=True,
              cleanup_does_not_publish=True, actual_winhttp=True,
              canonical_activity_transition=True,
              decoded_map_input=True, real_DMA=False, whole_application=False)
(args.output / 'verification.json').write_text(json.dumps(report, indent=2), encoding='utf-8')
print(json.dumps(report), flush=True)
