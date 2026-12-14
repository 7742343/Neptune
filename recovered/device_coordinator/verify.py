"""Original protected 8694/8484/8C8C versus source. EB2 only."""
import argparse,collections,ctypes as C,datetime,hashlib,json,pathlib,socket,struct,subprocess,sys
assert socket.gethostname().upper()=='PC-20260922EB2'
KINDS=['network','nbnet','dhz','serial']
EVENTS=['connection_input_model','read_setting','write_setting','delete_setting','Sleep','external_state_input','toast']
def byte_input(options,initial,reference):
    before=reference['initial_state'];d=bytes.fromhex(before['0x28dc80']);s=bytes.fromhex(before['0x28dc30']);cache=s[64:80]+d[:6]+d[8:17]
    data=struct.pack('<7IQ',0x434f4f52,initial,options.get('language',0),d[17],d[18],options.get('write_setting_ok',True),options.get('delete_setting_ok',True),int.from_bytes(bytes.fromhex(before['0x28e200']),'little'))
    data+=bytes.fromhex(before['0x28e208'])+bytes.fromhex(before['0x28e230'])+cache+bytes.fromhex(before['0x28e2e0'])+bytes.fromhex(before['0x28e2d8'])+d[20:22]
    registry=options.get('history',{});data+=struct.pack('<I',len(registry))
    for key,value in registry.items():k=key.encode();data+=struct.pack('<H',len(k))+k+bytes.fromhex(value)
    for kind in KINDS:
        sequence=options['connections'].get(kind,[dict(result=-901,status=0x700)]);data+=struct.pack('<I',len(sequence))
        for item in sequence:data+=struct.pack('<iH',item['result'],item['status'])
    changes=options.get('sleep_changes',{});data+=struct.pack('<I',len(changes))
    for tick,change in changes.items():data+=struct.pack('<IBBB',int(tick),int('buttons' in change)+2*int('connected' in change),change.get('buttons',0),change.get('connected',0))
    # Native pending records have uninitialized stack tails only AFTER each
    # terminator. Seed exactly those bytes as explicit input, never normalize
    # the fields, record headers, saved state, or subsequent registry reads.
    scratch={kind:bytearray(b'\xa5'*33) for kind in KINDS[:3]};last=None
    saved=bytes.fromhex(before['0x28e208']);current=[saved[a:b].split(b'\0')[0].decode('ascii') for a,b in [(2,18),(18,24),(24,33)]]
    for event in reference['events']:
        if event['name']=='connection_input_model':last=event
        if event['name']=='write_setting' and event['key'].startswith('kmbox_history_') and last and last['kind']!='serial' and last['result']>=0 and last['strings']==current:
            record=bytes.fromhex(event['data']);target=scratch[last['kind']]
            for a,b in [(2,18),(18,24),(24,33)]:
                zero=record.index(0,a,b);target[zero+1:b]=record[zero+1:b]
    return data+b''.join(scratch[kind] for kind in KINDS[:3])
def expected(reference):
    state=reference['device_state'];d=bytes.fromhex(state['0x28dc80']);s=bytes.fromhex(state['0x28dc30']);cache=s[64:80]+d[:6]+d[8:17]
    return dict(return_=reference['result'],status=int.from_bytes(d[20:22],'little'),connected=d[18],buttons=d[17],testing_lock=int.from_bytes(bytes.fromhex(state['0x28e200']),'little'),buffer_index=int.from_bytes(bytes.fromhex(state['0x28e2d8']),'little'),buffers=state['0x28e2e0'],saved=state['0x28e208'],fields=state['0x28e230'],caches=cache.hex(),cache_copies_equal=True,registry=reference['registry_after'],events=[e for e in reference['events'] if e['name'] in EVENTS])
def main():
    p=argparse.ArgumentParser()
    for key in ['root','oracle','probe','output']:p.add_argument('--'+key,type=pathlib.Path,required=True)
    p.add_argument('--matrix',type=pathlib.Path,action='append',required=True);a=p.parse_args();a.output.mkdir(exist_ok=False)
    cases=[]
    for path in a.matrix:
        for row in json.loads(path.read_text(encoding='utf8')):cases.append((path.parent.name+'-'+row['name'],row['initial'],dict(row['options'])))
    lib=C.CDLL(str(a.probe));probe=lib.coordinator_probe;probe.argtypes=[C.c_void_p,C.c_size_t,C.c_void_p,C.c_size_t];probe.restype=C.c_int;out=C.create_string_buffer(262144);rows=[];failures=[];events=0
    for index,(name,initial,options) in enumerate(cases):
        options['capture_status']=True;input_path=a.output/f'{index:04}.input.json';input_path.write_text(json.dumps(options),encoding='utf8');folder=a.output/f'{index:04}-original'
        run=subprocess.run([sys.executable,'-X','utf8',str(a.oracle),str(a.root),str(folder),'one',str(initial),str(input_path)],capture_output=True,text=True,timeout=15)
        (a.output/f'{index:04}.log').write_text(run.stdout+run.stderr,encoding='utf8')
        if run.returncode:raise RuntimeError((index,run.stdout,run.stderr))
        reference=json.loads((folder/'result.json').read_text(encoding='utf8'));binary=byte_input(options,initial,reference);inp=C.create_string_buffer(binary);rc=probe(inp,len(binary),out,len(out));assert rc==0,(index,rc)
        actual=json.loads(out.value);want=expected(reference);want['return']=want.pop('return_');equal=actual==want;events+=len(want['events']);rows.append({'index':index,'name':name,'equal':equal})
        if not equal:
            failures.append({'index':index,'name':name,'different_keys':[k for k in actual if actual[k]!=want[k]],'actual':actual,'expected':want});(a.output/f'{index:04}.bin').write_bytes(binary)
            if len(failures)>=3:break
        if index%16==15:print(index+1,'cases','mismatches',len(failures),flush=True)
    root=pathlib.Path(__file__).parents[1];files=[f for m in ['device_coordinator','device_history','device_network_history','device_connection'] for f in (root/m).iterdir() if f.is_file() and f.suffix in ['.cpp','.hpp','.py','.txt']]
    report={'status':'FAIL' if failures else 'PASS','cases':len(rows),'planned_cases':len(cases),'mismatches':len(failures),'events':events,'execution_vm':socket.gethostname(),'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'source_identity':{f.relative_to(root).as_posix():hashlib.sha256(f.read_bytes()).hexdigest() for f in files},'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'oracle_sha256':hashlib.sha256(a.oracle.read_bytes()).hexdigest(),'original_protected_coordinator_and_history_executed':True,'transport_results_are_explicit_unit_inputs':True,'undefined_stack_tail_inputs':'Only bytes after existing NULs in pending current-endpoint records are supplied from the native run; all remaining bytes are exact comparisons','whole_application':False,'physical_device':False}
    for name,obj in [('runs.json',rows),('failures.json',failures),('verification-coordinator.json',report)]: (a.output/name).write_text(json.dumps(obj,ensure_ascii=False,indent=2)+'\n',encoding='utf8')
    print(json.dumps({k:v for k,v in report.items() if k!='source_identity'}),flush=True)
    if failures:raise SystemExit(1)
if __name__=='__main__':main()
