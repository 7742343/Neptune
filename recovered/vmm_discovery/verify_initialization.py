"""EB2: recovered E9AA0 source vs retained original CPU observations.

The compile-time stage probe uses the SAME flow as production. Named helper
outputs are explicit parent-control inputs, not replacements for production
helpers; their implementation evidence is maintained separately.
"""
import argparse,ctypes as C,datetime,hashlib,json,pathlib,socket,struct,zipfile
assert socket.gethostname().upper()=='PC-20260922EB2'
p=argparse.ArgumentParser()
for key in ['case','probe','output']:p.add_argument('--'+key,type=pathlib.Path,required=True)
p.add_argument('--archive',type=pathlib.Path,action='append',required=True)
a=p.parse_args();assert not a.output.exists()
raw=(a.case/'capture-01/mapped_image.bin').read_bytes()
assert hashlib.sha256(raw).hexdigest()=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
Read=C.CFUNCTYPE(C.c_int32,C.c_uint64,C.c_uint32,C.c_uint64,C.c_void_p,C.c_uint32,C.POINTER(C.c_uint32),C.c_uint64)
Info=C.CFUNCTYPE(C.c_int32,C.c_uint64,C.c_uint32,C.c_void_p,C.POINTER(C.c_uint64))
Get=C.CFUNCTYPE(C.c_int32,C.c_void_p,C.c_int32,C.c_char_p,C.c_void_p,C.POINTER(C.c_uint32))
Set=C.CFUNCTYPE(C.c_int32,C.c_void_p,C.c_int32,C.c_char_p,C.c_void_p,C.c_uint32)
Current=C.WINFUNCTYPE(C.c_uint32);Sleep=C.WINFUNCTYPE(None,C.c_uint32)
Config=C.CFUNCTYPE(C.c_int32,C.c_uint64,C.c_uint64,C.c_uint64)
Stage=C.CFUNCTYPE(C.c_int64,C.c_void_p,C.c_uint32,C.POINTER(C.c_uint64),C.c_uint32)
class Registry(C.Structure):_fields_=[('context',C.c_void_p),('attributes',C.c_void_p),('get',Get),('set',Set),('delete',C.c_void_p),('create',C.c_void_p),('close',C.c_void_p)]
lib=C.CDLL(str(a.probe));lib.initialization_control_probe.argtypes=[C.POINTER(C.c_uint64),C.c_char_p,Read,Info,C.POINTER(Registry),Current,Sleep,Config,C.c_void_p,Stage];lib.initialization_control_probe.restype=C.c_int32
locations=[(0x28f038,8),(0x5eb124,4),(0x5eb11d,1),(0x5eb12c,4),(0x5eaf90,8),(0x5eaf98,8),(0x5eafa0,8),
 (0x5eafa8,4),(0x5eafac,4),(0x5eafb0,4),(0x5eafb8,8),(0x5eafc0,4),(0x5eafc4,4),
 *[(0x2e87a8+i*4,4) for i in range(4)],(0x5eb128,4),(0x5eb130,4),(0x5eb344,4),(0x5eb350,8),(0x5eb11e,1),
 (0x5eb338,8),(0x5eb348,8),(0x5eb340,4),(0x5eb7dc,2),(0x5eb11f,1),*[(0x5eb358+i*4,4) for i in range(10)],(0x5eb144,4),
 *[(r,4) for i in range(3) for r in [0x5eb388+i*8,0x5eb38c+i*8,0x5eb7e0+i*8,0x5eb7e4+i*8]]]
assert len(locations)==50
all_results=[];excluded=[];errors=[];totals=0
def normalize_control(event):
 event=list(event)
 if event[0]=='date':event[2]=0 # output-buffer address is deliberately relocated
 return event
def normalize_registry(event):
 model=event.get('explicit_boundary_model');names=event.get('names',[])
 if not model:return None
 if any(n.endswith('!RegGetValueA') for n in names):
  return ['get',model['value'],int(event['stack_arguments'][1],16)!=0,model['status'],model['data']]
 if any(n.endswith('!RegSetKeyValueA') for n in names):return ['set',model['value'],model['status'],model['data']]
 return None
for archive in a.archive:
 with zipfile.ZipFile(archive) as z:
  for member in sorted(z.namelist()):
   if not member.endswith('-result.json'):continue
   d=json.loads(z.read(member));s=d['state'];label=archive.name+':'+member
   if s.get('stop')!='returned' or s.get('fault') or d.get('error') or s.get('native'):
    excluded.append({'case':label,'reason':'retained original observation not terminal'});continue
   f=s['control_fixture'];calls={};events=[];ordered=[];registry_events=[]
   original_controls=[normalize_control(e) for e in s['control_events']]
   original_registry=[v for e in s['events'] if (v:=normalize_registry(e)) is not None]
   original_order=[['control',normalize_control(e['control'])] if 'control' in e else ['registry',v] for e in s['events'] if 'control' in e or (v:=normalize_registry(e)) is not None]
   has_order=any('control' in e for e in s['events'])
   image=bytearray(raw)
   for rva,data in f.get('initial',{}).items():
    at=int(rva,0);blob=bytes.fromhex(data);image[at:at+len(blob)]=blob
   w=(C.c_uint64*50)(*[int.from_bytes(image[r:r+n],'little') for r,n in locations]);w[0]=0x12340000
   processes=f.get('processes',[{'address':0xffff800010000000,'name':'System','pid':4},
     {'address':0xffff800020000000,'name':'winlogon.exe','pid':0x1700,'session':1}])
   # offset_probe is already independently verified. The C++ flow updates its
   # own offsets, so read the original configured values only for this fixture.
   expected_bytes={}
   for rva,data in d['control_globals'].items():
    expected_bytes.update({int(rva,0)+i:b for i,b in enumerate(bytes.fromhex(data))})
   for e in s['writes']:
    r=int(e['rva'],0)
    if r==0x5eb144:expected_bytes.update({r+i:b for i,b in enumerate(int(e['value'],0).to_bytes(e['size'],'little'))})
   offsets=[int.from_bytes(bytes(expected_bytes[0x5eb358+i*4+j] for j in range(4)),'little') for i in range(10)]
   def sequence(name,default):
    value=f.get(name,default);index=calls.get(name,0);calls[name]=index+1
    return value[min(index,len(value)-1)] if isinstance(value,list) else value
   def control(kind,detail,value):
    event=normalize_control([kind,detail,value]);events.append(event);ordered.append(['control',event]);return value
   def reg_event(event):registry_events.append(event);ordered.append(['registry',event])
   def guarded(function):
    def wrapper(*args):
     try:return function(*args)
     except Exception as ex:errors.append({'case':label,'callback':function.__name__,'error':repr(ex)});return 0
    return wrapper
   @Read
   @guarded
   def read(handle,pid,address,dest,n,count,flags):
    assert handle==0x12340000 and flags==0
    payload=None;kind=None;selected=None
    for i,process in enumerate(processes):
     if address==process.get('session_pointer',process['address']+0x100000)+8:
      kind='session_id';selected=process;payload=struct.pack('<I',process.get('session',1));break
     for slot,fmt,name in [(1,'I','status'),(3,'I','session'),(4,'Q','session_pointer'),(6,'I','session_flags'),(7,'Q','pid'),(8,'Q','next'),(9,None,'name')]:
      if address!=process['address']+offsets[slot]:continue
      kind=name;selected=process
      if name=='name':payload=process['name'].encode().ljust(15,b'\0')[:15]
      elif name=='next':payload=struct.pack('<Q',processes[(i+1)%len(processes)]['address']+offsets[slot])
      else:payload=struct.pack('<'+fmt,process.get(name,process['address']+0x100000 if name=='session_pointer' else 0x103 if name=='status' else 0))
      break
     if payload is not None:break
    assert payload is not None and len(payload)==n,(hex(address),n)
    ok=not selected.get('fail_'+kind,False)
    if ok:C.memmove(dest,payload,n)
    if count:count[0]=selected.get(kind+'_count',n if ok else 0)
    return control('read',[pid,selected['address'],kind,n,bool(count)],int(ok))
   @Info
   @guarded
   def information(handle,pid,pointer,capacity):
    assert handle==0x12340000 and capacity[0]==448
    assert C.string_at(pointer,10)==bytes.fromhex('1e30f93d66eeffc00700')
    candidate=next((x for x in processes if x.get('pid',0)==(pid&0x7fffffff)),None)
    success=sequence('system_information',1) if pid==4 else sequence('candidate_information',1)
    success=int(bool(candidate) and bool(success))
    if success:
     blob=bytearray(448);struct.pack_into('<QH',blob,0,0xc0ffee663df9301e,7)
     struct.pack_into('<Q',blob,0x88,sequence('head',candidate['address']) if pid==4 else sequence('matched_address',candidate['address']))
     struct.pack_into('<I',blob,0xa0,candidate.get('session',0));C.memmove(pointer,bytes(blob),448);capacity[0]=448
    return control('information',pid,success)
   @Current
   def current():return control('current_pid',None,f.get('current_pid',0x1900))
   @Sleep
   def sleep(ms):control('sleep',ms,0)
   @Config
   @guarded
   def config(handle,option,value):
    assert handle==0x12340000 and value==0
    return control('refresh',option,1)
   @Get
   @guarded
   def get(user,area,name,out,size):
    assert area==0;name=name.decode();data=f.get('registry',{}).get(name);status=2
    if data is not None:
     payload=bytes.fromhex(data);capacity=size[0];size[0]=len(payload);status=0 if not out or capacity>=len(payload) else 234
     if out and not status:C.memmove(out,payload,len(payload))
    reg_event(['get',name,bool(out),status,data]);return status
   @Set
   @guarded
   def set_value(user,area,name,data,size):
    assert area==0;reg_event(['set',name.decode(),0,C.string_at(data,size).hex()]);return 0
   @Stage
   @guarded
   def stage(user,kind,values,n):
    if kind==0:
     result=f.get('shared_result',0)
     if not result:
      for i,value in enumerate([f.get('build',19045),0xfff7d,f.get('boot',1),f.get('time',0x1dd6cdb39032812),f.get('cache_valid',0)]):values[i]=value
     return control('shared',None,result)
    if kind==1:return control('date',values[0],0)
    if 2<=kind<=5:
     name=['session','keyboard','cursor','display'][kind-2];rva=[0x5eb348,0x5eaf90,0x5eaf98,0x5eafa0][kind-2]
     result=f.get(name+'_result',1);detail={'pid':values[0],'cached':values[1],'session':values[2],'output_rva':hex(rva)}
     if result:
      values[3]=0xffff900000000000+(kind-2)*0x1000
      if kind==5:values[4]=0x60;values[5]=0x28;values[6]=0x1c
     return control(name,detail,result)
    if kind==6:
     result=f.get('scatter_result',1)
     if result:values[3]=0x12346000;values[4]=0;values[5]=0
     return control('scatter',[values[0],values[1],values[2]],result)
    assert kind==7
    result=sequence('rectangle_result',1);rect=f.get('rectangles')
    if rect is not None:
     index=calls.get('rectangle_data',0);calls['rectangle_data']=index+1;rect=rect[min(index,len(rect)-1)]
    else:rect=f.get('rectangle',[0,0,2560,1600])
    if result:
     for i,v in enumerate(rect):values[i]=v&0xffffffff
    return control('rectangle',None,result)
   env=Registry(None,None,get,set_value,None,None,None)
   argv=d['arguments'];name=argv[argv.index('--process-name')+1] if '--process-name' in argv else 'Neptune1111D.exe'
   result=lib.initialization_control_probe(w,name.encode(),read,information,C.byref(env),current,sleep,config,None,stage)
   differences=[]
   expected_result=C.c_int32(int(d['registers']['rax'],0)&0xffffffff).value
   if result!=expected_result:differences.append(['result',expected_result,result])
   if events!=original_controls:
    first=next((i for i,(x,y) in enumerate(zip(original_controls,events)) if x!=y),min(len(events),len(original_controls)))
    differences.append(['controls',first,len(original_controls),len(events),original_controls[max(0,first-1):first+2],events[max(0,first-1):first+2]])
   if registry_events!=original_registry:differences.append(['registry',original_registry,registry_events])
   if has_order and ordered!=original_order:differences.append(['ordered',next((i for i,(x,y) in enumerate(zip(original_order,ordered)) if x!=y),min(len(ordered),len(original_order)))])
   checked=0
   for i,(r,n) in enumerate(locations):
    if all(r+j in expected_bytes for j in range(n)):
     expected=int.from_bytes(bytes(expected_bytes[r+j] for j in range(n)),'little');checked+=1
     if w[i]!=expected:differences.append(['global',hex(r),hex(expected),hex(w[i])])
   totals+=len(events)+len(registry_events)
   all_results.append({'case':label,'events':len(events)+len(registry_events),'cross_api_order':has_order,'checked_globals':checked,'differences':differences})
mismatches=sum(bool(r['differences']) for r in all_results)
report={'status':'PASS' if not mismatches and not errors else 'FAIL','scope':'One shared E9AA0 source control flow vs retained original CPU observations; explicit helper outputs only, not whole application/hardware acceptance',
 'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'cases':len(all_results),'events':totals,'mismatches':mismatches,'callback_errors':errors,'excluded':excluded,'results':all_results,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest()}
a.output.write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k not in ['results','excluded']},indent=2))
raise SystemExit(1 if mismatches or errors else 0)
