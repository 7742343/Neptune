"""EB2: offline catalog, original protected readers, actual unchanged DLL consumer."""
import argparse,ctypes as C,hashlib,json,pathlib,random,socket,struct,sys,uuid
assert socket.gethostname().upper()=='PC-20260922EB2'
p=argparse.ArgumentParser()
for key in ('case','probe','catalog','output'):p.add_argument('--'+key,type=pathlib.Path,required=True)
p.add_argument('--mode',choices=['source','native'],default='source')
a=p.parse_args();assert not a.output.exists()
P=C.c_void_p;I=C.c_uint32;Q=C.c_uint64
Read=C.CFUNCTYPE(C.c_int32,Q,I,Q,P,I,C.POINTER(I),Q)
class Memory(C.Structure):_fields_=[('handle',Q),('pid',I),('read',Read)]
class Layout(C.Structure):_fields_=[(n,I) for n in ('vm','working_set_page','section_base','create_time','eprocess_size')]
class Encoded(C.Structure):_fields_=[(n,I) for n in ('vm','working_set_page','section_base','create_time')]
lib=C.CDLL(str(a.probe))
lib.layout_lookup_probe.argtypes=[P,I,C.c_char_p,C.POINTER(Layout)]
lib.layout_encode_probe.argtypes=[C.POINTER(Layout),I,C.POINTER(Encoded)]
lib.layout_read_probe.argtypes=[I,Q,C.POINTER(Encoded),I,C.POINTER(Memory)];lib.layout_read_probe.restype=Q
lib.layout_identity_probe.argtypes=[C.POINTER(Memory),Q,P,C.POINTER(I),P]
raw_catalog=a.catalog.read_bytes();assert hashlib.sha256(raw_catalog).hexdigest()=='1449fe2acf7370763aec8e83763765f7614422a8c84e334fb1247665c9a805c1'
rows=json.loads(raw_catalog)['records'];compatible=[r for r in rows if r['machine']==0x8664 and r['WorkingSetWidth']==8]
checks=0;observations=[]
def values(obj):return [getattr(obj,n) for n,_ in obj._fields_]
def expected(row):return [row['Vm'],row['Instance']+row['WorkingSet'],row['SectionBase'],row['CreateTime'],row['EprocessSize']]
def lookup(guid,age,name):
    out=Layout(*([0xa5a5a5a5]*5));ok=lib.layout_lookup_probe(guid,age,name.encode(),C.byref(out));return ok,values(out)
if a.mode=='source':
    for row in compatible:
        guid=uuid.UUID(row['guid']).bytes_le
        ok,out=lookup(guid,row['image_age'],row['pdb_name']);assert ok and out==expected(row);checks+=1
        ok,out=lookup(guid,row['image_age']+10000,row['pdb_name']);assert not ok and out==[0xa5a5a5a5]*5;checks+=1
        assert lookup(guid,row['image_age'],'wrong.pdb')[0]==0;checks+=1
        for word in (0,0x08a032e4,0xffffffff):
            layout=Layout(*expected(row));encoded=Encoded();lib.layout_encode_probe(C.byref(layout),word,C.byref(encoded))
            assert values(encoded)==[x^word for x in expected(row)[:4]];checks+=1
    # PE debug/RSDS path and short-read/invalid-identity boundaries are explicit
    # data tests; they do not stand in for a loaded real kernel.
    row=compatible[0];base=0xfffff80000000000;page=bytearray(4096);pe=0x100
    struct.pack_into('<H',page,0,0x5a4d);struct.pack_into('<I',page,0x3c,pe)
    struct.pack_into('<I',page,pe,0x4550);struct.pack_into('<H',page,pe+4,0x8664);struct.pack_into('<H',page,pe+24,0x20b)
    struct.pack_into('<I',page,pe+0x50,0x10000);struct.pack_into('<I',page,pe+0x84,16);struct.pack_into('<II',page,pe+0xb8,0x2000,28)
    cv=b'RSDS'+uuid.UUID(row['guid']).bytes_le+struct.pack('<I',row['image_age'])+b'X:\\symbols\\'+row['pdb_name'].upper().encode()+b'\0'
    entry=bytearray(28);struct.pack_into('<III',entry,12,2,len(cv),0x3000)
    data={base:bytes(page),base+0x2000:bytes(entry),base+0x3000:cv};bad_address=None
    @Read
    def read_identity(handle,pid,address,dest,size,count,flags):
        source=data.get(address)
        if source is None or len(source)!=size:return 0
        C.memmove(dest,source,size);count[0]=size-(address==bad_address);return 1
    mem=Memory(17,4,read_identity);guid=C.create_string_buffer(16);age=I();name=C.create_string_buffer(4096)
    for bad_address,status in [(None,0),(base,1),(base+0x2000,1),(base+0x3000,1)]:
        result=lib.layout_identity_probe(C.byref(mem),base,guid,C.byref(age),name);assert result==status,(result,status);checks+=1
    bad_address=None
    assert lookup(guid.raw,age.value,name.value.decode())[1]==expected(row);checks+=1
    # Protected E7498/E7374 are executed from captured bytes; external read is
    # the only modeled ABI and is compared in full with the compiled consumers.
    sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
    import unicorn as U
    from unicorn import x86_const as X
    raw=(a.case/'capture-01/mapped_image.bin').read_bytes();assert hashlib.sha256(raw).hexdigest()=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
    B,S,H,T=0x140000000,0x7f000000000,0x7e000000000,0x7d000000000
    u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
    for address,size in [(B,(len(raw)+4095)&~4095),(S,0x100000),(H,0x800000),(T,4096)]:u.mem_map(address,size)
    pages={}
    for directory in ['external-module-pages','protected-probe-short4','protected-probe-first1-final-budget','protected-probe-first1-live-private','startup-gap5-file-pages']:
        for f in (a.case/directory).glob('*.bin'):
            try:address=int(f.name.split('.')[0],16)
            except ValueError:continue
            data_page=f.read_bytes()
            if len(data_page)==4096:pages[address]=data_page
    for address,data_page in pages.items():u.mem_map(address,4096);u.mem_write(address,data_page)
    exports={int(e['va'],16):e['names'] for m in json.loads((a.case/'module-exports-01.json').read_text()) for e in m['exports'] if e['names']}
    api=next(address for address,names in exports.items() if 'VMMDLL_MemReadEx' in names)
    if not any(lo<=api<=hi for lo,hi,_ in u.mem_regions()):u.mem_map(api&~4095,4096)
    u.mem_write(api,b'\xc3');events=[];source_events=[];scenario={};faults=[]
    def reg(n):return u.reg_read(getattr(X,'UC_X86_REG_'+n.upper()))
    def setreg(n,v):u.reg_write(getattr(X,'UC_X86_REG_'+n.upper()),v)
    def original(uc,pc,size,_):
        if pc==T:uc.emu_stop();return
        if pc!=api:raise RuntimeError(('unexpected external',hex(pc),exports.get(pc)))
        n=int.from_bytes(u.mem_read(reg('rsp')+0x28,4),'little');count,flags=struct.unpack('<QQ',u.mem_read(reg('rsp')+0x30,16))
        events.append([reg('rcx'),reg('rdx')&0xffffffff,reg('r8'),n,bool(count),flags])
        if scenario['ok']:u.mem_write(reg('r9'),struct.pack('<Q',scenario['value']))
        if count:u.mem_write(count,struct.pack('<I',8))
        sp=reg('rsp');dest=int.from_bytes(u.mem_read(sp,8),'little');setreg('rax',scenario['ok']&0xffffffff);setreg('rsp',sp+8);setreg('rip',dest)
    u.hook_add(U.UC_HOOK_BLOCK,original,begin=1,end=B-1)
    u.hook_add(U.UC_HOOK_BLOCK,original,begin=B+len(raw),end=0xffffffffffffffff)
    @Read
    def source(handle,pid,address,dest,n,count,flags):
        source_events.append([handle,pid,address,n,bool(count),flags])
        if scenario['ok']:C.memmove(dest,struct.pack('<Q',scenario['value']),8)
        return scenario['ok']
    rng=random.Random(0xe7498)
    for kind,rva in enumerate((0xe7498,0xe7374)):
        for index in range(32):
            u.mem_write(B,raw)
            for address,data_page in pages.items():u.mem_write(address,data_page)
            u.mem_write(S,b'\xa5'*0x100000)
            for n in ['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:setreg(n,H+0x4000)
            setreg('rsp',S+0x80000);setreg('rbp',S+0x80100);setreg('eflags',0x246);u.reg_write(X.UC_X86_REG_GS_BASE,0x3ec000)
            u.mem_write(S+0x80000,struct.pack('<Q',T))
            process=rng.getrandbits(64);mix=rng.getrandbits(32);fields=[rng.getrandbits(32) for _ in range(4)];scenario={'ok':[0,1,-1,2][index%4],'value':rng.getrandbits(64)}
            setreg('rcx',process);u.mem_write(B+0x28f038,struct.pack('<Q',17));u.mem_write(B+0x5eb124,struct.pack('<I',0x80001090));u.mem_write(B+0x5eb12c,struct.pack('<I',mix));u.mem_write(B+0x5eb134,struct.pack('<4I',*fields));events.clear();source_events.clear()
            u.emu_start(B+rva,0,timeout=1000000,count=500000)
            assert reg('rip')==T,(kind,index,hex(reg('rip')))
            out=lib.layout_read_probe(kind,process,C.byref(Encoded(*fields)),mix,C.byref(Memory(17,0x80001090,source)))
            assert out==reg('rax') and events==source_events,(kind,index,out,reg('rax'),events,source_events)
            observations.append({'kind':kind,'index':index,'events':events,'return':out});checks+=1
    result={'status':'PASS','mode':a.mode,'catalog_rows':len(compatible),'checks':checks,'original_reader_cases':len(observations),'mismatches':0,'reader_observations':observations}
else:
    sys.path.insert(0,str(a.case));from snapshot_vmm_reads import Snapshot
    class Registry(C.Structure):_fields_=[(n,P) for n in ['context','attributes','get','set','delete','create','close']]
    class Discovery(C.Structure):_fields_=[('memory',Memory),*[(n,P) for n in ['module','exports','imports','free','context','allocate','release','log']],('registry',Registry)]
    def pointer(fn):return C.cast(fn,P).value
    snapshot=Snapshot(a.case);read=Read(('VMMDLL_MemReadEx',snapshot.vmm))
    e=Discovery();e.memory=Memory(snapshot.handle,4,read);e.module=pointer(snapshot.vmm.VMMDLL_Map_GetModuleFromNameU);e.free=pointer(snapshot.vmm.VMMDLL_MemFree)
    lib.layout_discover_probe.argtypes=[C.POINTER(Discovery),P,C.POINTER(I),P,C.POINTER(Layout)]
    guid=C.create_string_buffer(16);age=I();name=C.create_string_buffer(4096);layout=Layout()
    try:
        status=lib.layout_discover_probe(C.byref(e),guid,C.byref(age),name,C.byref(layout))
        assert status==0,('discover',status)
        actual_guid=uuid.UUID(bytes_le=guid.raw).hex.upper();row=next(r for r in compatible if r['guid']==actual_guid and r['image_age']==age.value and r['pdb_name'].lower()==name.value.decode().lower())
        assert values(layout)==expected(row)
        # The original consumer receives actual System EPROCESS from VMM v7.
        information=C.create_string_buffer(448);C.memmove(information,struct.pack('<QH',0xc0ffee663df9301e,7),10);size=Q(448)
        assert snapshot.process_information_native(snapshot.handle,4,C.addressof(information),C.byref(size))
        process=struct.unpack_from('<Q',information.raw,0x88)[0];encoded=Encoded();lib.layout_encode_probe(C.byref(layout),0x08a032e4,C.byref(encoded))
        for kind,address in [(0,process+layout.vm+layout.working_set_page),(1,process+layout.section_base)]:
            data=Q();count=I();ok=read(snapshot.handle,4,address,C.byref(data),8,C.byref(count),0);assert ok and count.value==8
            expected_value=((data.value<<12)&0xffffffffffffffff) if kind==0 else data.value
            actual=lib.layout_read_probe(kind,process,C.byref(encoded),0x08a032e4,C.byref(e.memory));assert actual==expected_value
            observations.append({'kind':kind,'address':hex(address),'raw':hex(data.value),'expected':hex(expected_value),'actual':hex(actual)})
        result={'status':'PASS','mode':a.mode,'pdb_name':name.value.decode(),'guid':actual_guid,'age':age.value,'layout':values(layout),'actual_reads':observations,'scope':'Original VMM/LeechCore read-only snapshot; not live hardware/game/application acceptance'}
    finally:snapshot.close()
result['probe_sha256']=hashlib.sha256(a.probe.read_bytes()).hexdigest();result['whole_application']=False
a.output.write_text(json.dumps(result,indent=2)+'\n');print(json.dumps({k:v for k,v in result.items() if k!='reader_observations'}))
