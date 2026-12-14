"""EB2-only differential verification, explicit OS/notification input models.

The private original image and oracle are supplied separately, never linked
into or distributed as the recovered application implementation.
"""
import argparse,ctypes as C,datetime,hashlib,json,os,socket,struct,subprocess,sys
from pathlib import Path
assert socket.gethostname().upper()=='PC-20260922EB2'
p=argparse.ArgumentParser()
for n in ['root','oracle','probe','output']:p.add_argument('--'+n,type=Path,required=True)
p.add_argument('--inputs',type=Path,nargs='+',required=True)
a=p.parse_args();a.output.mkdir(exist_ok=False)
class Input(C.Structure):
    _fields_=[('language',C.c_uint32),('mode',C.c_uint32),('notification',C.c_uint32),('device',C.c_ubyte*128),('timing',C.c_ubyte*24),('reply',C.c_ubyte*1024),('serial',C.c_ubyte*80),('handles',C.c_ubyte*16)]
dll=C.CDLL(str(a.probe));dll.serial_link_probe.argtypes=[C.POINTER(Input),C.POINTER(C.c_void_p),C.c_void_p,C.c_size_t];dll.serial_link_probe.restype=C.c_int
keep={'open_serial','SetupDiGetClassDevsW','SetupDiEnumDeviceInfo','SetupDiGetDeviceRegistryPropertyA','SetupDiDestroyDeviceInfoList',
      'CreateFileA','CreateEventA','SetupComm','SetCommTimeouts','GetCommState','SetCommState','PurgeComm','WriteFile','ReadFile','GetOverlappedResult','CloseHandle','QueryPerformanceCounter','toast','persistent_message'}
def normalized(es):
    result=[]
    for e in es:
        if e['name'] not in keep:continue
        e=e.copy()
        if e['name']=='toast':e={k:e.get(k) for k in ['name','format','label']}
        result.append(e)
    return result
class Model:
    def __init__(self,o):self.o=o;self.state={};self.events=[];self.callbacks=[];self.errors=[]
    def emit(self,name,**kw):self.events.append({'name':name,**kw})
    def write(self,ptr,data):C.memmove(ptr,data,len(data))
    def callback(self,name,count,fn):
        def call(*args):
            try:return fn(*args)
            except BaseException as exc:
                print(json.dumps({'model_error':name,'detail':str(exc),'arguments':list(args)}),flush=True);os._exit(86)
        cb=C.CFUNCTYPE(C.c_uint64,*([C.c_uint64]*count))(call);self.callbacks.append(cb);return C.cast(cb,C.c_void_p).value
    def observe_open(self,path,baud,overlap):self.state['baud']=baud&0xffffffff;self.emit('open_serial',path=C.string_at(path).decode(),baud=baud&0xffffffff,overlapped=overlap&0xffffffff);return 0
    def open(self,path,access,share,security,disposition,flags,template):
        assert access&0xffffffff==0xc0000000 and share==security==template==0 and disposition&0xffffffff==3 and flags&0xffffffff==0x40000000
        allowed=self.o.get('open_success_bauds',[self.state['baud']])
        if self.state.get('configured') and 'open_bauds_after_config' in self.o:allowed=self.o['open_bauds_after_config']
        self.state['opens']=self.state.get('opens',0)+1
        value=0x2eb2 if self.o.get('serial_open','fail')=='success' and self.state['baud'] in allowed and not (self.o.get('fail_reopen') and self.state['opens']>1) else -1
        self.emit('CreateFileA',path=C.string_at(path).decode(),baud=self.state['baud'],result=value);return value&0xffffffffffffffff
    def event(self,a,b,c,d):
        assert a==b==c==d==0
        result=0 if self.o.get('fail_api')=='CreateEventA' else 0x3eb2;self.emit('CreateEventA',result=result);return result
    def setup(self,h,i,o):assert h==0x2eb2 and i==o==1024;self.emit('SetupComm',input_buffer=i,output_buffer=o);return int(self.o.get('fail_api')!='SetupComm')
    def timeouts(self,h,p):assert h==0x2eb2;self.emit('SetCommTimeouts',data=C.string_at(p,20).hex());return int(self.o.get('fail_api')!='SetCommTimeouts')
    def get_dcb(self,h,p):
        assert h==0x2eb2
        data=bytearray(28);struct.pack_into('<III',data,0,28,9600,1);data[18]=8;self.write(p,bytes(data));self.emit('GetCommState',data=data.hex());return int(self.o.get('fail_api')!='GetCommState')
    def set_dcb(self,h,p):assert h==0x2eb2;self.emit('SetCommState',data=C.string_at(p,28).hex());return int(self.o.get('fail_api')!='SetCommState')
    def purge(self,h,f):assert h==0x2eb2 and f==15;self.emit('PurgeComm',flags=f);return int(self.o.get('fail_api')!='PurgeComm')
    def send(self,h,p,n,count,overlap):
        n&=0xffffffff;assert h==0x2eb2 and n<=1024
        data=C.string_at(p,n);self.state.update(last_write=data,last_write_length=n,reads_since_write=0)
        counts=self.state.setdefault('write_counts',{});counts[data.hex()]=counts.get(data.hex(),0)+1
        self.state['configured']=self.state.get('configured',False) or data.startswith(bytes.fromhex('dead0500a5'))
        fault=self.o.get('fault_by_write',{}).get(data.hex(),self.o.get('fault',{}));self.state.update(fault=fault,error=fault.get('error',5))
        self.write(count,struct.pack('<I',n));self.emit('WriteFile',data=data.hex(),length=n);return int(fault.get('write_ok',True))
    def receive(self,h,p,n,count,overlap):
        n&=0xffffffff;assert h==0x2eb2 and n<=1023
        replies={'empty':b'','prompt':b'>>> ','version':b'km.version()\r\nkmbox: 1.0\r\n>>> ','ferrum':b'kmbox: Ferrum\r\n>>> ','makcu':b'km.MAKCU\r\n>>> ','nb':b".nb'\r\n>>> ",'kmbox':b'kmbox:   \r\n>>> '}
        first=not self.state.get('reads_since_write',0);data=replies[self.o.get('serial_reply','empty')] if first else b''
        if first and 'reply_hex' in self.o:data=bytes.fromhex(self.o['reply_hex'])
        if first and 'reply_by_write' in self.o:data=bytes.fromhex(self.o['reply_by_write'].get(self.state.get('last_write',b'').hex(),data.hex()))
        sequence=self.o.get('replies_by_occurrence',{}).get(self.state.get('last_write',b'').hex())
        if first and sequence:data=bytes.fromhex(sequence[min(self.state['write_counts'][self.state['last_write'].hex()]-1,len(sequence)-1)])
        chunks=self.o.get('read_chunks_by_write',{}).get(self.state.get('last_write',b'').hex())
        if chunks is not None:data=bytes.fromhex(chunks[self.state.get('reads_since_write',0)]) if self.state.get('reads_since_write',0)<len(chunks) else b''
        assert len(data)<=n
        self.state['reads_since_write']=self.state.get('reads_since_write',0)+1
        if data:self.write(p,data)
        self.write(count,struct.pack('<I',len(data)));self.emit('ReadFile',data=data.hex());return int(self.state.get('fault',{}).get('read_ok',True))
    def error(self):return self.state.get('error',5)
    def result(self,h,overlap,count,wait):
        assert h==0x2eb2 and wait&0xffffffff==1
        n=self.state.get('fault',{}).get('transferred',self.state['last_write_length']);self.write(count,struct.pack('<I',n));self.emit('GetOverlappedResult',length=n);return int(self.state.get('fault',{}).get('result_ok',True))
    def cancel(self,h,overlap):raise AssertionError('unmodeled cancel')
    def close(self,h):assert h in [0x2eb2,0x3eb2];self.emit('CloseHandle',handle=h);return 1
    def counter(self,p):
        self.state['clock']=self.state.get('clock',0)+1;ticks=self.state['clock']*100000;assert ticks<500000000;self.write(p,struct.pack('<q',ticks));self.emit('QueryPerformanceCounter',ticks=ticks);return 1
    def classes(self,g,e,p,f):
        assert C.string_at(g,16).hex()=='78e9364d25e3ce11bfc108002be10318' and e==p==0 and f==2
        v=0x1eb2 if self.o.get('classes_valid',True) else 0xffffffffffffffff;self.emit('SetupDiGetClassDevsW',flags=f,result=v);return v
    def next(self,h,i,p):
        assert h==0x1eb2 and C.c_uint32.from_address(p).value==32
        self.state['index']=i;profiles=self.o.get('profiles',[['USB','USB Serial Device (COM7)']]);ok=int(i<len(profiles))
        if ok:self.write(p,struct.pack('<I',32)+bytes.fromhex('78e9364d25e3ce11bfc108002be10318')+struct.pack('<IQ',42+i,0))
        self.emit('SetupDiEnumDeviceInfo',index=i,result=ok);return ok
    def property(self,h,info,prop,t,p,cap,req):
        prop&=0xffffffff;cap&=0xffffffff;assert h==0x1eb2 and t==req==0 and (prop,cap) in [(22,8),(12,64)]
        profile=self.o.get('profiles',[['USB','USB Serial Device (COM7)']])[self.state['index']];value=profile[0 if prop==22 else 1];ok=int(len(value.encode('latin1'))+1<=cap)
        if len(profile)>2:ok&=profile[2 if prop==22 else 3]
        if ok:self.write(p,value.encode('latin1')+b'\0')
        self.emit('SetupDiGetDeviceRegistryPropertyA',property=prop,value=value,result=ok);return ok
    def destroy(self,h):assert h==0x1eb2;self.emit('SetupDiDestroyDeviceInfoList',result=1);return 1
    def toast(self,user,fmt,args,count):
        value=C.wstring_at(fmt);label=C.string_at(C.c_uint64.from_address(args).value).decode() if count else None
        self.emit('toast',format=value,label=label);return 0
    def message(self,user,kind,fmt):self.emit('persistent_message',kind=kind,text=C.wstring_at(fmt));return 0
    def api(self):
        methods=[('open',7),('event',4),('setup',3),('timeouts',2),('get_dcb',2),('set_dcb',2),('purge',2),('send',5),('receive',5),('error',0),('result',4),('cancel',2),('close',1),('counter',1),('classes',4),('next',3),('property',7),('destroy',1),('toast',4),('message',3),('observe_open',3)]
        return (C.c_void_p*len(methods))(*(self.callback(name,n,getattr(self,name)) for name,n in methods))
def expected(r):
    d=bytes.fromhex(r['device_state']['0x28dc80']);t=bytes.fromhex(r['device_state']['0x28dcf8']);s=bytes.fromhex(r['device_state']['0x28e194']);h=bytes.fromhex(r['device_state']['0x209450'])
    return dict(result=C.c_int32(r['result']).value,type=struct.unpack_from('<H',d,20)[0],connected=d[18],testing=d[19],awaiting=d[6],pending=d[1],buttons=d[17],serial=struct.unpack_from('<Q',h)[0],
        saved_path=d[24:40].hex(),baud=struct.unpack_from('<I',d,40)[0],overlapped=struct.unpack_from('<i',d,44)[0],saved_interval=struct.unpack_from('<q',d,48)[0],sent_at=struct.unpack_from('<q',t)[0],interval=struct.unpack_from('<q',t,8)[0],received=struct.unpack_from('<i',t,16)[0],transferred=struct.unpack_from('<I',s,4)[0],reply=r['device_state']['0x28dd10'],dispatch=[v-0x140000000 for v in struct.unpack_from('<7Q',d,56)])
paths=[]
for folder in a.inputs:paths.extend(sorted(folder.glob('*.input.json')))
rows=[];mismatches=[];event_count=0
for index,path in enumerate(paths):
    options=json.loads(path.read_text());case=a.output/f'{index:04}';command=[sys.executable,'-X','utf8',str(a.oracle),str(a.root),str(case),'one','0',str(path)]
    run=subprocess.run(command,capture_output=True,text=True,timeout=15)
    (a.output/f'{index:04}.log').write_text(run.stdout+run.stderr,encoding='utf8')
    assert run.returncode==0,(str(path),run.returncode,run.stdout,run.stderr)
    original=json.loads((case/'result.json').read_text());data=Input();data.language=options.get('language',0);data.notification=1;data.mode=2 if options.get('reconnect_after') else 0
    for name,key in [('device','0x28dc80'),('timing','0x28dcf8'),('reply','0x28dd10'),('serial','0x28e194'),('handles','0x209450')]:
        raw=bytes.fromhex(original['initial_state'][key]);C.memmove(C.addressof(data)+getattr(Input,name).offset,raw,len(raw))
    model=Model(options);api=model.api();output=C.create_string_buffer(65536);code=dll.serial_link_probe(C.byref(data),api,output,len(output));assert code==0,code
    actual=json.loads(output.value);exp=expected(original);fields={k:{'expected':v,'actual':actual.get(k)} for k,v in exp.items() if actual.get(k)!=v}
    es=normalized(original['events']);act=normalized(model.events);event_count+=len(es)
    first=next((i for i,(l,r) in enumerate(zip(es,act)) if l!=r),None)
    if first is None and len(es)!=len(act):first=min(len(es),len(act))
    if fields or first is not None:
        detail={'input':str(path),'fields':fields,'expected_event_count':len(es),'actual_event_count':len(act),'first_event':first,'expected_events':es[max(0,(first or 0)-1):(first or 0)+4],'actual_events':act[max(0,(first or 0)-1):(first or 0)+4]}
        mismatches.append(detail);(case/'difference.json').write_text(json.dumps(detail,ensure_ascii=False,indent=2)+'\n',encoding='utf8')
    (case/'recovered.json').write_text(json.dumps({'state':actual,'events':model.events},ensure_ascii=False,indent=2)+'\n',encoding='utf8')
    rows.append({'input':str(path),'equal':not fields and first is None})
    if (index+1)%16==0:print(json.dumps({'cases':index+1,'mismatches':len(mismatches)}),flush=True)
report={'status':'PASS' if not mismatches else 'FAIL','cases':len(rows),'events':event_count,'mismatches':len(mismatches),'details':mismatches,'rows':rows,
        'execution_vm':socket.gethostname(),'source_identity':{p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in Path(__file__).parent.iterdir() if p.is_file()},
        'oracle_sha256':hashlib.sha256(a.oracle.read_bytes()).hexdigest(),'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),
        'whole_application':False,'physical_device':False,'input_models':['SetupAPI','serial Win32 API','QPC','toast','persistent messages'],
        'original_protected_control_flow_executed':True,'utc':datetime.datetime.now(datetime.timezone.utc).isoformat()}
(a.output/'verification-serial-link.json').write_text(json.dumps(report,ensure_ascii=False,indent=2)+'\n',encoding='utf8')
print(json.dumps({k:report[k] for k in ['status','cases','events','mismatches']}),flush=True)
raise SystemExit(bool(mismatches))
