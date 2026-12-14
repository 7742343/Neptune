"""EB2 native/C++ preset-table differential. No registry or network mutation."""
import argparse,datetime,hashlib,json,pathlib,random,socket,struct,subprocess,sys
if socket.gethostname().upper()!='PC-20260922EB2':raise SystemExit('Verified EB2 only')
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for n in ['image','probe','output']:p.add_argument('--'+n,type=pathlib.Path,required=True)
a=p.parse_args();a.output.mkdir(exist_ok=False)
data=a.image.read_bytes();digest=hashlib.sha256(data).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
base,arg,stack,trap=0x140000000,0x7e000000000,0x7f000000000,0x7d000000000
table=arg;values=arg+0x10000;name=arg+0x20000
ranges=[(0x7abc,0x7b1e),(0xa66b4,0xa66f4),(0xa6704,0xa677a),(0xa80ac,0xa818b),(0xa818c,0xa8256),(0x4d68,0x7aad)]
starts=[0x7abc,0xa66b4,0xa6704,0xa818c,0xa80ac,0x4d68]
rng=random.Random(2026111303)
cases=[]
def make(mode,n,read_ok=True,write_ok=True,full=False):
    metadata=bytearray(rng.randbytes(2048));incoming=bytearray(2048)
    bindings=[i*3 for i in range(256)]
    for i in range(256):metadata[i*8+4]=0
    hashes=[]
    count=256 if full else [0,1,8,100,240][n%5]
    for j in range(count):
        h=(0x12000000+j*256+255) if n%2 else (0x34000000+j)
        i=h&255
        while metadata[i*8+4]:i=(i+1)&255
        width=[1,2,3,0,2][j%5]
        struct.pack_into('<IBBH',metadata,i*8,h,1 if j%2 else 255,width,rng.randrange(65536))
        hashes.append((h,width))
    for j,(h,width) in enumerate(hashes[:35]):
        struct.pack_into('<IBBH',incoming,j*8,h,1,width if n%3 else (width+1)%4,rng.randrange(65536))
    if n%4==0:struct.pack_into('<IBBH',incoming,200*8,0x76543210,1,2,0x4321)
    v=bytearray(rng.randbytes(1024))
    if mode==2 and n%3==0:
        for i in range(256):
            width=metadata[i*8+5]
            if metadata[i*8+4] and width in [1,2]:v[bindings[i]:bindings[i]+width]=metadata[i*8+6:i*8+6+width]
    h=hashes[0][0] if hashes and n%3==1 else 0x818181ff
    case={'id':f'm{mode}_{n:02d}','mode':mode,'read_ok':read_ok,'write_ok':write_ok,'full':full,
          'hash':h,'offset':900,'width':[1,2,3][n%3],'seed':(n*29)%256}
    raw=struct.pack('<7I',0x5442434e,mode,int(read_ok)|int(write_ok)*2,h,900,case['width'],case['seed'])+bytes(v)+bytes(metadata)+struct.pack('<256H',*bindings)+bytes(incoming)
    case['raw']=raw;case['metadata']=bytes(metadata);case['values']=bytes(v);case['bindings']=bindings;case['incoming']=bytes(incoming)
    cases.append(case)
for mode in range(5):
    for n in range(18):make(mode,n,read_ok=(n%5!=2),write_ok=(n%3!=1),full=(n in [12,13,16]))
for n in range(8):make(5,n)

reports=[];mismatches=[]
for c in cases:
    casepath=a.output/(c['id']+'.bin');casepath.write_bytes(c['raw'])
    cpp_run=subprocess.run([str(a.probe),str(casepath)],capture_output=True,text=True,encoding='utf-8',check=True,timeout=10)
    cpp=json.loads(cpp_run.stdout)
    u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
    pages=set()
    for start,end in ranges:
        for page in range(start&~4095,(end+4095)&~4095,4096):pages.add(page)
    for page in [0xb1000,0xb2000,0xb4000,0x108000,0x10e000,0x2a6000]:pages.add(page)
    for page in sorted(pages):u.mem_map(base+page,4096);u.mem_write(base+page,data[page:page+4096])
    u.mem_map(arg,0x100000);u.mem_map(stack,0x100000);u.mem_map(trap,4096);u.mem_write(trap,b'\xcc'*4096)
    u.mem_write(table,c['metadata']);u.mem_write(table+0x800,struct.pack('<256Q',*[values+x for x in c['bindings']]))
    u.mem_write(values,c['values']);u.mem_write(name,b'preset\0')
    if c['mode']==5:u.mem_write(base+0x2a60e0,c['values'][:0x2a1])
    events=[];allocations=[];failed=[False];returned=[False];unknown=[];writes=[]
    def reg(n):return u.reg_read(getattr(X,'UC_X86_REG_'+n.upper()))
    def ret(v):
        sp=reg('rsp');dest=struct.unpack('<Q',u.mem_read(sp,8))[0]
        u.reg_write(X.UC_X86_REG_RAX,v);u.reg_write(X.UC_X86_REG_RSP,sp+8);u.reg_write(X.UC_X86_REG_RIP,dest)
    def read_ascii(addr):return bytes(u.mem_read(addr,64)).split(b'\0')[0].decode('ascii')
    def code(emu,pc,size,user):
        if pc==trap:returned[0]=True;emu.emu_stop();return
        rva=pc-base
        if rva==0xb46f0:
            length=reg('rcx');assert length==(4096 if c['mode']==5 else 2048)
            ptr=arg+0x40000+len(allocations)*0x4000
            pattern=(c['seed']+len(allocations)*17)%256 if c['mode']==5 else 0x5a
            emu.mem_write(ptr,bytes([pattern])*length);allocations.append(ptr)
            if c['mode']!=5:events.append('alloc:'+str(length))
            ret(ptr);return
        if rva==0xb4dd4:
            assert reg('rcx') in allocations;events.append('release');ret(0);return
        if rva in [0xb153c,0xb2580]:
            assert reg('r8')==2048 and (reg('r9')&255)==1
            events.append(('file' if rva==0xb153c else 'registry')+':'+read_ascii(reg('rcx'))+':2048:1')
            if c['read_ok']:emu.mem_write(reg('rdx'),c['incoming'])
            ret(int(c['read_ok']));return
        if rva==0xb2654:
            assert reg('r8')==2048
            events.append('write:'+read_ascii(reg('rcx'))+':'+bytes(emu.mem_read(reg('rdx'),2048)).hex())
            ret(int(c['write_ok']));return
        if rva==0x108f80:
            assert c['mode']==5 and reg('r8')==4096
            emu.mem_write(reg('rcx'),bytes(emu.mem_read(reg('rdx'),4096)));ret(reg('rcx'));return
        if not any(base+s<=pc<base+e for s,e in ranges):
            unknown.append(hex(pc));emu.emu_stop()
    def interrupt(emu,num,user):
        assert num==0x29 and reg('ecx')==0
        failed[0]=True;emu.emu_stop()
    def write(emu,access,addr,size,value,user):
        if not stack<=addr<stack+0x100000:writes.append([hex(addr),size])
    u.hook_add(U.UC_HOOK_CODE,code);u.hook_add(U.UC_HOOK_INTR,interrupt);u.hook_add(U.UC_HOOK_MEM_WRITE,write)
    sp=stack+0x80008;u.reg_write(X.UC_X86_REG_RSP,sp);u.mem_write(sp,struct.pack('<Q',trap))
    u.reg_write(X.UC_X86_REG_RCX,table);u.reg_write(X.UC_X86_REG_RDX,c['hash'] if c['mode']==0 else name)
    u.reg_write(X.UC_X86_REG_R8,values+c['offset']);u.reg_write(X.UC_X86_REG_R9,c['width'])
    error=None
    try:u.emu_start(base+starts[c['mode']],0,timeout=5000000,count=2000000)
    except Exception as ex:error=repr(ex)
    table_ptrs=allocations if c['mode']==5 else [table]
    vbase=base+0x2a60e0 if c['mode']==5 else values
    tables=[]
    for ptr in table_ptrs:
        meta=bytes(u.mem_read(ptr,2048));bind=struct.unpack('<256Q',u.mem_read(ptr+2048,2048))
        tables.append({'metadata':meta.hex(),'bindings':[bind[i]-vbase if meta[i*8+4] else -1 for i in range(256)]})
    original={'failed':failed[0],'values':bytes(u.mem_read(vbase,0x2a1 if c['mode']==5 else 1024)).hex(),'tables':tables,'events':events}
    ok=error is None and not unknown and (failed[0] or returned[0]) and original==cpp
    if not ok:mismatches.append({'id':c['id'],'error':error,'unknown':unknown,'returned':returned[0],'original':original,'cpp':cpp})
    reports.append({'id':c['id'],'mode':c['mode'],'match':ok,'fail_fast':failed[0],'native_writes':len(writes),'native_returned':returned[0]})
    print(c['id'],ok,flush=True)
(a.output/'mismatches.json').write_text(json.dumps(mismatches,indent=2),encoding='utf-8')
(a.output/'runs.json').write_text(json.dumps(reports,indent=2),encoding='utf-8')
src=pathlib.Path(__file__).resolve().parent
report={'cases':len(cases),'mismatches':len(mismatches),'execution_vm':socket.gethostname(),'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),
        'full_table_fail_fast_cases':sum(x['fail_fast'] for x in reports),'registration_table_sets':8,
        'original_native_functions':['7ABC','A66B4','A6704','A80AC','A818C'],
        'registration_scope':'4D68 table registration/copies only, not allocation API equivalence or ancillary key/global lifecycle',
        'allocator_file_registry_crt_boundaries':'explicit input and callback models; no real persistent state changed',
        'source_identity':{f.name:hashlib.sha256(f.read_bytes()).hexdigest() for f in src.iterdir() if f.is_file() and f.name in ['config_tables.hpp','config_tables.cpp','tables_probe.cpp','verify_tables.py','config_defaults.hpp','config_defaults.cpp']},
        'descriptor_sha256':hashlib.sha256((src.parent/'data/recovered_config_descriptors.h').read_bytes()).hexdigest(),
        'image_sha256':digest,'whole_program_acceptance':False}
(a.output/'verification.json').write_text(json.dumps(report,indent=2),encoding='utf-8');print(json.dumps(report),flush=True)
if mismatches:raise SystemExit(1)
