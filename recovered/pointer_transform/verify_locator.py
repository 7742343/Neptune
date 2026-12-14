"""EB2-only interface tests; explicit target-reader model, not real game I/O."""
from pathlib import Path
import argparse,ctypes as C,datetime,hashlib,json,socket,struct,time
assert socket.gethostname().upper()=='PC-20260922EB2'
p=argparse.ArgumentParser();p.add_argument('--probe',type=Path,required=True);p.add_argument('--output',type=Path,required=True);a=p.parse_args();a.output.mkdir(exist_ok=False)
lib=C.CDLL(str(a.probe));Reader=C.CFUNCTYPE(C.c_bool,C.c_void_p,C.c_uint64,C.c_void_p,C.c_size_t)
fn=lib.pointer_locator_probe;fn.argtypes=[Reader,C.c_void_p,C.c_void_p,C.c_void_p,C.c_uint64,C.c_void_p,C.c_uint];fn.restype=C.c_uint
B=0x140000000;T=0x240000123;G=B+0x122f0500;S=B+0x122f0528
site_a=bytes.fromhex('488b05d7b7de13488944246848833d5afa0312000f84aef7390d');site_b=bytes.fromhex('488bd0b991c93e48488b05bf02ca04ffd0488bd0e95e08c6f2')
identity=bytes.fromhex('173d3a72e5af00df5e39d9b5daec592c414fecc5a6ef0051cafc4b167065f69d')
code=bytes.fromhex('488d0501000000488bca4833c8488bc1c3');rows=[];failures=[];start=time.monotonic()
tests=[('valid',0),('valid-revalidate',0),('wrong-size',12),('wrong-timestamp',12),('wrong-header',12),('wrong-site-a',14),('wrong-site-b',14),('gate',15),('bad-slot',2),('slot-change',16),('code-change',16),('code-memory',7)]
tests += [(f'read-fail-{i}',13) for i in range(1,12)]
for name,expected in tests:
    calls=[];error=[];reads={}
    def reader(user,address,out,size):
        try:
            calls.append([address,size]);reads[address]=reads.get(address,0)+1
            if name.startswith('read-fail-') and len(calls)==int(name.rsplit('-',1)[1]):return False
            if address==B+0x2b0a92:data=site_a if name!='wrong-site-a' else bytes(len(site_a))
            elif address==B+0xd65025a:data=site_b if name!='wrong-site-b' else bytes(len(site_b))
            elif address==G:data=struct.pack('<Q',int(name=='gate'))
            elif address==S:data=struct.pack('<Q',1 if name=='bad-slot' else T+8 if name=='slot-change' and reads[address]>1 else T)
            elif address==T:
                value=code
                if name=='code-memory':value=code[:10]+bytes.fromhex('488b09')+code[-4:]
                elif name=='code-change' and reads[address]>1:value=bytes(len(code))
                data=value+b'\xcc'*max(0,size-len(value));data=data[:size]
            else:raise ValueError(f'unexpected read {address:x}/{size}')
            if len(data)!=size:raise ValueError(f'wrong length {address:x}/{size}/{len(data)}')
            C.memmove(out,data,size);return True
        except Exception as e:error.append(str(e));return False
    cb=Reader(reader);fields=(C.c_uint64*3)(B,469450752+int(name=='wrong-size'),0x6af2bc99+int(name=='wrong-timestamp'))
    h=C.create_string_buffer(bytes(32) if name=='wrong-header' else identity);output=(C.c_uint64*5)();input=0x123456789abcdef0
    # Extra revalidation is exercised in all read-failure cases to cover 11 reads.
    again=int(name=='valid-revalidate' or name.startswith('read-fail-'))
    result=fn(cb,None,fields,h,input,output,again);out=list(output)
    match=result==expected and not error
    if expected==0:match=match and out[0]==input^(T+8) and out[2]==len(code) and out[3]==T and out[4]==1
    rows.append({'name':name,'match':match,'error':result,'outputs':out,'reads':calls,'reader_errors':error})
    if not match:failures.append(rows[-1])
result={'status':'FAIL' if failures else 'PASS','cases':len(rows),'mismatches':len(failures),'reader_calls':sum(len(r['reads']) for r in rows),'execution_vm':socket.gethostname(),'seconds':time.monotonic()-start,'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),
  'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'source_identity':{p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in Path(__file__).parent.iterdir() if p.is_file()},
  'identity_input':'caller-supplied actual image metadata required; tests supply explicit modeled identity','reader':'modeled exact read result/failure/change sequence','current_game_observed':False,'original_server_choice_recovered':False,'whole_application':False}
for name,value in [('verification-pointer-locator.json',result),('runs.json',rows),('failures.json',failures)]:
    (a.output/name).write_text(json.dumps(value,indent=2)+'\n',encoding='utf-8')
print(json.dumps(result),flush=True)
raise SystemExit(bool(failures))
