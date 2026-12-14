"""Run only in EB2. Compare discovery to actual original protected worker.

The original oracle uses a private reference image with explicit operating
system boundaries, never a production wrapper or a connected device.
"""
import argparse
import ctypes as C
import datetime
import hashlib
import json
from pathlib import Path
import random
import socket
import subprocess
import sys

assert socket.gethostname().upper()=='PC-20260922EB2'
parser=argparse.ArgumentParser()
parser.add_argument('--root',type=Path,required=True)
parser.add_argument('--oracle',type=Path,required=True)
parser.add_argument('--probe',type=Path,required=True)
parser.add_argument('--output',type=Path,required=True)
args=parser.parse_args();args.output.mkdir(exist_ok=False)
class Input(C.Structure):
    _fields_=[('enumerator',C.c_char*128),('friendly',C.c_char*128),('enum_ok',C.c_int32),('name_ok',C.c_int32)]
class Event(C.Structure):
    _fields_=[('kind',C.c_uint32),('index',C.c_uint32),('property',C.c_uint32),('capacity',C.c_uint32),('result',C.c_uint32)]
class Port(C.Structure):
    _fields_=[('path',C.c_char*12)]
class Result(C.Structure):
    _fields_=[('available',C.c_uint32),('count',C.c_uint32),('bad',C.c_uint32),('event_count',C.c_uint32),('ports',Port*16),('events',Event*512)]
dll=C.CDLL(str(args.probe));dll.enumeration_probe.argtypes=[C.POINTER(Input),C.c_uint32,C.c_uint32,C.POINTER(Result)]
dll.enumeration_probe.restype=None

def original_trace(events):
    active=False;index=0;trace=[]
    for e in events:
        name=e['name']
        if name=='SetupDiGetClassDevsW':
            if active:break
            active=True;valid=e['result']!=0xffffffffffffffff;trace.append([1,0,0,2,int(valid)])
            if not valid:break
        elif active and name=='SetupDiEnumDeviceInfo':
            index=e['index'];trace.append([2,index,0,0,e['result']])
        elif active and name=='SetupDiGetDeviceRegistryPropertyA':
            prop=e['property'];trace.append([3,index,prop,8 if prop==22 else 64,e['result']])
        elif active and name=='SetupDiDestroyDeviceInfoList':
            trace.append([4,0,0,0,0]);break
    return trace

cases=[('empty',[]),('no-set',[])]
enums=['USB','PCI','ACPI','acpi','Acpi','ACPIx','ROOT','BTHENUM','FTDIBUS','','TOO-LONG']
cases.append(('enumerators',[[x,f'Device (COM{i})'] for i,x in enumerate(enums)]))
boundary=['(COM)','(COM0)','(COM0000)','(COM9999)','(COM10000)','(COMa)','(COM-1)','(COM+1)',
          '(COM 1)','( COM1)','(com1)','COM1','(COM1) ','(COM1)\r','(COM1)\n','(COM1))',
          '(COM1)(COM2)','(COM1)(bad)','prefix((COM2)','(COM1.2)','(COM\t1)','prefix(COM0001)',
          '\xb4\xae\xbf\xda(COM3)','x'*56+'(COM4)','x'*57+'(COM4)']
cases.append(('friendly-boundaries',[['USB',n] for n in boundary]))
cases.append(('property-failures',[['USB','(COM1)',0,1],['USB','(COM2)',1,0],['USB','(COM3)',0,0],['USB','(COM4)',1,1]]))
for n in [15,16,17,32,65]:cases.append((f'count-{n}',[['USB',f'(COM{i+1})'] for i in range(n)]))
cases.append(('valid-limit-after-rejections',[['ACPI',f'(COM{i+1})'] for i in range(30)]+[['USB',f'(COM{i+31})'] for i in range(20)]))
cases.append(('duplicates',[['USB',x] for x in ['(COM2)','(COM0002)','(COM1)','(COM2)','(COM)','(COM0)']]))
rng=random.Random(0x976c8380)
for i in range(64):
    rows=[]
    for j in range(rng.randrange(0,49)):
        enum=rng.choice(enums)
        name=rng.choice(boundary) if rng.randrange(2) else rng.choice(['','USB ','Device '])+f'(COM{rng.randrange(0,12000)})'
        rows.append([enum,name,int(rng.randrange(8)!=0),int(rng.randrange(8)!=0)])
    cases.append((f'random-{i:02}',rows))

rows=[];mismatches=[];events_compared=0
for i,(name,profiles) in enumerate(cases):
    options={'profiles':profiles,'classes_valid':name!='no-set'}
    input_path=args.output/f'{i:03}-{name}.input.json';input_path.write_text(json.dumps(options),encoding='utf8')
    original_dir=args.output/f'{i:03}-{name}.original'
    command=[sys.executable,'-X','utf8',str(args.oracle),str(args.root),str(original_dir),'mixed','0',str(input_path)]
    run=subprocess.run(command,capture_output=True,text=True,timeout=20)
    (args.output/f'{i:03}-{name}.log.txt').write_text(run.stdout+run.stderr,encoding='utf8')
    assert run.returncode==0,(name,run.returncode,run.stdout,run.stderr)
    original=json.loads((original_dir/'result.json').read_text(encoding='utf8'))
    assert original['image_sha256']=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
    data=(Input*len(profiles))()
    for j,profile in enumerate(profiles):
        data[j].enumerator=profile[0].encode('latin1');data[j].friendly=profile[1].encode('latin1')
        data[j].enum_ok=profile[2] if len(profile)>2 else 1;data[j].name_ok=profile[3] if len(profile)>3 else 1
    result=Result();dll.enumeration_probe(data,len(data),options['classes_valid'],C.byref(result))
    expected=next((e['after'] for e in original['events'] if e['name']=='qsort'),[])
    actual=[result.ports[j].path.decode('ascii') for j in range(result.count)]
    trace=original_trace(original['events']);actual_trace=[[e.kind,e.index,e.property,e.capacity,e.result] for e in result.events[:result.event_count]]
    events_compared+=len(trace)
    equal=not result.bad and expected==actual and trace==actual_trace and result.available==int(options['classes_valid'])
    row={'name':name,'equal':equal,'ports':actual,'events':len(trace),'original_seconds':original['seconds']};rows.append(row)
    if not equal:mismatches.append({'name':name,'bad':result.bad,'expected_ports':expected,'actual_ports':actual,'expected_trace':trace,'actual_trace':actual_trace})
    if (i+1)%8==0:print(json.dumps({'cases':i+1,'mismatches':len(mismatches)}),flush=True)

source=Path(__file__).parent
report={'status':'PASS' if not mismatches else 'FAIL','cases':len(rows),'events':events_compared,'mismatches':len(mismatches),
        'details':mismatches,'rows':rows,'execution_vm':socket.gethostname(),'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),
        'source_identity':{p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in source.iterdir() if p.is_file()},
        'probe_sha256':hashlib.sha256(args.probe.read_bytes()).hexdigest(),'oracle_sha256':hashlib.sha256(args.oracle.read_bytes()).hexdigest(),
        'original_protected_discovery_executed':True,'api_inputs_synthetic':True,'whole_application':False,'physical_device':False,
        'coverage':'discovery stage inside 976C, not complete serial connection or 8694 worker; exact ntdll qsort ordering compared'}
(args.output/'verification-device-enumeration.json').write_text(json.dumps(report,ensure_ascii=False,indent=2)+'\n',encoding='utf8',newline='\n')
print(json.dumps({k:report[k] for k in ['status','cases','events','mismatches']}),flush=True)
raise SystemExit(bool(mismatches))
