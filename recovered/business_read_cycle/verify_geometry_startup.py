"""EB2-only comparison with retained, unmodified original28350 traces."""
import argparse,ctypes,json,pathlib,socket,struct

def integer(value):
    return int(value,0) if isinstance(value,str) else value

def expected(trace):
    result=[];handles={0:0};scenes=0
    for e in trace['state']['events']:
        names=' '.join(e['names']);r=e['registers'];a=integer(r['rcx']);b=integer(r['rdx']);c=integer(r['r8'])
        if 'rtcNewDevice' in names:
            # Pointer is the independently inspected owner, not an assumption
            # about undocumented caller-clobbered registers.
            owner=bytes.fromhex(trace['inspected_values']['0x2a4940:128'])
            handles[struct.unpack_from('<Q',owner,0x30)[0]]=1
            result.append([1,a,0,0,1])
        elif 'rtcGetDeviceProperty' in names:result.append([2,handles[a],b,0,e.get('explicit_property_input',e['native_result'])])
        elif 'rtcSetDeviceErrorFunction' in names:result.append([3,handles[a],int(b!=0),c,0])
        elif 'rtcNewScene' in names:
            owner=bytes.fromhex(trace['inspected_values']['0x2a4940:128']);p=struct.unpack_from('<Q',owner,0x38+8*scenes)[0]
            scenes+=1;handles[p]=scenes+1;result.append([4,handles[a],0,0,handles[p]])
        elif 'rtcSetSceneBuildQuality' in names:result.append([5,handles[a],b,0,0])
        elif 'rtcSetSceneFlags' in names:result.append([6,handles[a],b,0,0])
        elif 'rtcCommitScene' in names:result.append([7,handles[a],0,0,0])
        elif 'VMMDLL_Scatter_Initialize' in names:result.append([8,a,b,c,e['explicit_external_abi_input'][3]])
        elif 'CreateThread' in names:
            assert a==b==integer(r['r9'])==integer(e['stack_arguments'][0])==0
            assert c in (0x14002d4c0,0x1400299c8)
            result.append([9,int(c==0x1400299c8),0,0,e['explicit_external_handle']])
    return result

def main():
    assert socket.gethostname().upper()=='PC-20260922EB2'
    p=argparse.ArgumentParser();p.add_argument('case',type=pathlib.Path);p.add_argument('dll',type=pathlib.Path);p.add_argument('output',type=pathlib.Path);a=p.parse_args()
    assert not a.output.exists();a.output.parent.mkdir(parents=True,exist_ok=True)
    dll=ctypes.CDLL(str(a.dll));fn=dll.geometry_startup_probe;fn.argtypes=[ctypes.c_char_p,ctypes.POINTER(ctypes.c_uint64),ctypes.POINTER(ctypes.c_uint64)];fn.restype=ctypes.c_int
    paths=[a.case/'geometry-startup-original-32/complete.json']+sorted((a.case/'geometry-startup-original-33').glob('*.json'))
    rows=[];checks=0
    for path in paths:
        if path.name=='matrix.json':continue
        j=json.loads(path.read_text(encoding='utf-8'));assert j['state']['stop']=='returned' and j['error'] is None
        args=j['arguments'];scatters=json.loads(args['scatter_init_inputs']);threads=json.loads(args['thread_inputs']);props=dict(json.loads(args.get('property_inputs') or '[]'))
        old=0
        for assignment in args['set']:
            address,size,value=assignment.split(':')
            if integer(address)==0x2a4940:old=integer(value)
        inputs=[row[3] for row in scatters]+threads+[props.get(x,2**64-1) for x in (34,33,32)]+[old,0x2450]
        assert len(inputs)==9
        out=(ctypes.c_uint64*512)();assert fn(str(a.case/'embree-original-01').encode(),(ctypes.c_uint64*9)(*inputs),out)==0,path.name
        events=[list(out[32+i*5:37+i*5]) for i in range(out[16])];want=expected(j)
        assert events==want,(path.name,'events',events,want);checks+=len(want)
        b=bytes.fromhex(j['inspected_values']['0x2a4940:128'])
        head=[integer(j['registers']['rax'])&255,*struct.unpack_from('<II',b,0),struct.unpack_from('<Q',b,0x18)[0],
              *struct.unpack_from('<QQ',b,8),struct.unpack_from('<Q',b,0x58)[0],struct.unpack_from('<Q',b,0x68)[0],
              *[t['size'] for t in j['transfer_registries']],1,1,1,
              int(struct.unpack_from('<Q',b,0x30)[0]!=0),int(struct.unpack_from('<Q',b,0x38)[0]!=0),int(struct.unpack_from('<Q',b,0x40)[0]!=0)]
        assert list(out[:16])==head,(path.name,'state',list(out[:16]),head);checks+=16
        assert out[17]==0 and out[18]==j['scatter_inputs_consumed'] and out[19]==j['thread_inputs_consumed'];checks+=3
        rows.append({'case':path.stem,'return':out[0],'packet_width':out[2],'scatter_calls':out[18],'thread_calls':out[19],'events':len(events)})
    report={'status':'PASS','cases':len(rows),'checks':checks,'mismatches':0,'scope':'original28350 retained traces versus recovered source;real original Embree,explicit property/scatter/thread API inputs;not DMA/application acceptance','results':rows}
    a.output.write_text(json.dumps(report,indent=2),encoding='utf-8');print(json.dumps({k:v for k,v in report.items() if k!='results'}))

if __name__=='__main__':main()
