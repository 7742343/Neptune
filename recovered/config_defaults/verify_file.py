"""EB2 original B153C/B16F8 versus reconstructed Neptune.conf codec."""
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
def record(key,value):return key+b'>>>>'+struct.pack('<I',len(value))+value+b'<<<<'
rng=random.Random(2026111304)
valid=record(b'other',b'abc')+record(b'preset',b'\0\1\2\3')+record(b'last',b'tail')
files=[b'',b'junk',b'>>>>',record(b'preset',b''),record(b'preset',b'ABC'),valid,
       record(b'preset',b'ABC')+record(b'preset',b'ABCD'),
       record(b'other',b'>>>>x<<<<')+record(b'preset',b'Z'),
       record(b'',b'empty-name'),record(b'preset2',b'longer-key'),
       b'preset>>>>\xff\xff\xff\xff'+b'<<<<'+record(b'preset',b'OK'),
       record(b'other',b'abc')+b'broken>>>>\x02\0\0\0ab????'+record(b'preset',b'OK'),
       record(b'preset',bytes(range(256))),b'prefix>>>>inside'+record(b'preset',b'no')]
files += [valid[:i] for i in range(len(valid)+1)]
for _ in range(15):
    files.append(b''.join(record(rng.choice([b'preset',b'a',b'b']),rng.randbytes(rng.randrange(0,80))) for _ in range(rng.randrange(1,8))))
cases=[]
for i,file in enumerate(files):
    for exact,capacity in [(False,0),(False,4),(True,3),(True,4),(False,256)]:
        cases.append({'id':f'r_{len(cases):04d}','mode':0,'file':file,'key':b'preset','payload':b'',
                      'exact':exact,'capacity':capacity,'read_ok':True,'write_ok':True})
    cases.append({'id':f'w_{i:04d}','mode':1,'file':file,'key':b'preset','payload':rng.randbytes(i%33),
                  'exact':False,'capacity':0,'read_ok':True,'write_ok':i%4!=0})
for key in [b'',b'other',b'preset2',b'>>>>',b'alpha beta',b'\x80\xfe']:
    for mode in [0,1]:
        cases.append({'id':f'extra_{len(cases)}','mode':mode,'file':record(key,b'abcd')+valid,'key':key,'payload':b'\xff\0',
                      'exact':True,'capacity':4,'read_ok':True,'write_ok':True})
for mode in [0,1]:cases.append({'id':f'read_fail_{mode}','mode':mode,'file':valid,'key':b'preset','payload':b'abc','exact':False,'capacity':256,'read_ok':False,'write_ok':True})
rows=[]
for c in cases:
    rows.append(' '.join([c['id'],str(c['mode']),str(c['capacity']),str(int(c['exact'])),str(int(c['read_ok'])),str(int(c['write_ok'])),c['key'].hex() or '-',c['file'].hex() or '-',c['payload'].hex() or '-']))
(a.output/'cases.txt').write_text('\n'.join(rows)+'\n',encoding='utf-8')
run=subprocess.run([str(a.probe)],input='\n'.join(rows)+'\n',capture_output=True,text=True,encoding='utf-8',check=True,timeout=30)
(a.output/'cpp.jsonl').write_text(run.stdout,encoding='utf-8');cpp={r['id']:r for r in map(json.loads,run.stdout.splitlines())}
mismatches=[];reports=[]
for c in cases:
    u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
    for page in [0xb1000,0xb4000,0x108000,0x109000,0x10b000,0x28f000,0x5ea000]:
        u.mem_map(base+page,4096);u.mem_write(base+page,data[page:page+4096])
    u.mem_map(arg,0x200000);u.mem_map(stack,0x100000);u.mem_map(trap,4096);u.mem_write(trap,b'\xcc'*4096)
    u.mem_write(base+0x10b3f8,struct.pack('<Q',trap+0x100));u.mem_write(base+0x5ea9e8,struct.pack('<Q',0x7777))
    u.mem_write(base+0x28f010,struct.pack('<Q',arg+0x2000));u.mem_write(arg+0x2000,b'D:\\Test\0')
    u.mem_write(arg+0x1000,c['key']+b'\0');u.mem_write(arg+0x3000,b'\xa5'*512)
    u.mem_write(arg+0x5000,c['payload']+b'\0');u.mem_write(arg+0x10000,c['file']+b'\0')
    allocations={};freed=[];events=[];attempt=[None];returned=[False];unknown=[]
    def reg(n):return u.reg_read(getattr(X,'UC_X86_REG_'+n.upper()))
    def ret(value):
        sp=reg('rsp');dest=struct.unpack('<Q',u.mem_read(sp,8))[0]
        u.reg_write(X.UC_X86_REG_RAX,value&0xffffffffffffffff);u.reg_write(X.UC_X86_REG_RSP,sp+8);u.reg_write(X.UC_X86_REG_RIP,dest)
    def cstring(ptr):
        if base<=ptr<base+len(data):
            raw=data[ptr-base:ptr-base+4096]
            return raw[:raw.index(0)]
        raw=bytes(u.mem_read(ptr,4096));return raw[:raw.index(0)]
    def code(emu,pc,size,user):
        if pc==trap:returned[0]=True;emu.emu_stop();return
        if pc==trap+0x100:
            assert reg('rcx')==0x7777 and reg('rdx')==0
            ptr=reg('r8');assert ptr in allocations and ptr not in freed
            freed.append(ptr);ret(1);return
        rva=pc-base
        if rva==0xb46f0:
            n=reg('rcx');assert n<0x10000
            ptr=arg+0x40000+len(allocations)*0x10000
            allocations[ptr]=n;emu.mem_write(ptr,bytes([0xa5])*max(n,1));ret(ptr);return
        if rva in [0x109be0,0x109b40]:
            dst=reg('rcx');raw=cstring(reg('rdx'))
            if rva==0x109b40:dst+=len(cstring(dst))
            emu.mem_write(dst,raw+b'\0');ret(reg('rcx'));return
        if rva==0x109d30:ret(len(cstring(reg('rcx'))));return
        if rva==0x1099c0:
            n=reg('r8');left=bytes(emu.mem_read(reg('rcx'),n));right=bytes(emu.mem_read(reg('rdx'),n))
            ret((left>right)-(left<right));return
        if rva==0x108f80:
            n=reg('r8');assert n<0x10000
            emu.mem_write(reg('rcx'),bytes(emu.mem_read(reg('rdx'),n)));ret(reg('rcx'));return
        if rva==0xb4bd0:
            assert cstring(reg('rcx'))==b'D:\\Test\\Neptune.conf' and (reg('r9')&255)==0
            if c['read_ok']:
                allocations[arg+0x10000]=len(c['file'])
                emu.mem_write(reg('rdx'),struct.pack('<Q',arg+0x10000));emu.mem_write(reg('r8'),struct.pack('<I',len(c['file'])))
            ret(int(c['read_ok']));return
        if rva==0xb4d04:
            assert cstring(reg('rcx'))==b'D:\\Test\\Neptune.conf'
            attempt[0]=bytes(emu.mem_read(reg('rdx'),reg('r8'))).hex();ret(int(c['write_ok']));return
        if not (base+0xb153c<=pc<base+0xb16f6 or base+0xb16f8<=pc<base+0xb19a7):
            unknown.append(hex(pc));emu.emu_stop()
    u.hook_add(U.UC_HOOK_CODE,code)
    sp=stack+0x80008;u.reg_write(X.UC_X86_REG_RSP,sp);u.mem_write(sp,struct.pack('<Q',trap))
    u.reg_write(X.UC_X86_REG_RCX,arg+0x1000)
    u.reg_write(X.UC_X86_REG_RDX,arg+(0x3000 if c['mode']==0 else 0x5000))
    u.reg_write(X.UC_X86_REG_R8,c['capacity'] if c['mode']==0 else len(c['payload']))
    u.reg_write(X.UC_X86_REG_R9,int(c['exact']))
    error=None
    try:u.emu_start(base+(0xb153c if c['mode']==0 else 0xb16f8),0,timeout=2000000,count=200000)
    except Exception as ex:error=repr(ex)
    original={'id':c['id'],'result':bool(reg('rax')&255),'bytes':bytes(u.mem_read(arg+0x3000,512)).hex() if c['mode']==0 else attempt[0]}
    ok=error is None and not unknown and returned[0] and original==cpp[c['id']] and len(freed)==len(allocations)
    if not ok:mismatches.append({'id':c['id'],'error':error,'unknown':unknown,'returned':returned[0],'original':original,'cpp':cpp[c['id']],
                                 'allocated':len(allocations),'freed':len(freed)})
    reports.append({'id':c['id'],'match':ok,'allocations':len(allocations),'all_released':len(freed)==len(allocations)})
(a.output/'mismatches.json').write_text(json.dumps(mismatches,indent=2),encoding='utf-8')
(a.output/'runs.json').write_text(json.dumps(reports,indent=2),encoding='utf-8')
src=pathlib.Path(__file__).resolve().parent
report={'cases':len(cases),'mismatches':len(mismatches),'execution_vm':socket.gethostname(),'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),
        'scope':'B153C/B16F8 original parser/rewrite bodies; file, allocation, CRT boundaries modeled; full output bytes and read preservation compared',
        'source_identity':{f.name:hashlib.sha256(f.read_bytes()).hexdigest() for f in src.iterdir() if f.name in ['config_file.hpp','config_file.cpp','file_probe.cpp','verify_file.py']},
        'image_sha256':digest,'real_file_api_acceptance':False,'whole_program_acceptance':False}
(a.output/'verification.json').write_text(json.dumps(report,indent=2),encoding='utf-8');print(json.dumps(report),flush=True)
if mismatches:raise SystemExit(1)
