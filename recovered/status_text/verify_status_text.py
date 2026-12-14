"""EB2-only original native instructions / rebuilt C++ differential."""
import argparse,datetime,hashlib,json,pathlib,random,socket,struct,subprocess,sys
if socket.gethostname().upper()!='PC-20260922EB2':raise SystemExit('Verified EB2 only')
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for n in ['image','probe','output']:p.add_argument('--'+n,type=pathlib.Path,required=True)
a=p.parse_args();a.output.mkdir(exist_ok=False)
source=pathlib.Path(__file__).resolve().parent
contract=json.loads((source/'contract.json').read_text(encoding='utf-8'))
image=a.image.read_bytes();assert hashlib.sha256(image).hexdigest()==contract['image_sha256']
for item in contract['functions']:
    start,end=int(item['start'],16),int(item['end'],16)
    assert hashlib.sha256(image[start:end]).hexdigest()==item['sha256']
base=0x140000000;arg=0x7e000000000;stack=0x7f000000000;trap=0x7d000000000
table=arg+0x2000;src=arg+0x4000
initial_length=0x123456789abcdef0;previous_table=0x1122334455667788
def encode(v):return struct.pack('<'+'H'*len(v),*v) if v else b''
rng=random.Random(20261113)
texts=[[],[65],[10],[13,10],[65,10,66],[65,13,10,66],[13],[0,10,66],
       [0xD83D,0xDE80,10,0xD800,0xDC00],[0x4e2d,0x6587,10,0x6587],
       [65]*254+[13,10,66],[65]*254+[10,66],[65]*255+[10],
       [rng.randrange(1,65536) for _ in range(520)]]
cases=[]
def add(mode,text,length,lang=1,null_index=-1):
    i=len(cases);cases.append({'id':f'{mode}_{i:03d}','mode':mode,'text':text,'length':length,
        'lang':lang,'tag':(0xfedcba98-i*7919)&0xffffffff,'null_index':null_index,'pattern':[0,0xa5,255][i%3]})
for text in texts:
    for length in sorted(set([0,len(text),255,256])):add('direct',text,length)
add('direct',[65]*512,(1<<64)-1)
for text in texts:
    for lang in [0,1,2]:add('select',text,0,lang)
for lang in [0,1,2]:
    for null_index in [0,1,2]:add('select',[65,13,10,66],0,lang,null_index)
(a.output/'cases.json').write_text(json.dumps(cases,indent=2),encoding='utf-8')
lines=[]
for c in cases:
    lines.append(f"{c['id']} {c['mode']} {c['length']} {c['lang']} {c['tag']} {c['null_index']} {c['pattern']} {encode(c['text']).hex() or '-'}")
run=subprocess.run([str(a.probe)],input='\n'.join(lines)+'\n',capture_output=True,text=True,encoding='utf-8',timeout=30,check=True)
(a.output/'cpp.jsonl').write_text(run.stdout,encoding='utf-8')
cpp={v['id']:v for v in map(json.loads,run.stdout.splitlines())}
rows=[];errors=[]
for c in cases:
    u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64);u.mem_map(base,(len(image)+4095)&~4095);u.mem_write(base,image)
    u.mem_map(arg,0x20000);u.mem_map(stack,0x100000);u.mem_map(trap,4096);u.mem_write(trap,b'\xcc'*4096)
    for name,slot in contract['lock_slots'].items():u.mem_write(base+int(slot,16),struct.pack('<Q',trap+(0x100 if name=='enter' else 0x200)))
    pattern=bytes([c['pattern']]);u.mem_write(base+0x2e87a8,pattern*0x28c)
    u.mem_write(base+0x2e89e8,struct.pack('<QI',previous_table,0x89abcdef))
    u.mem_write(base+0x2e8e00,struct.pack('<Q',initial_length));u.mem_write(base+0x2e8201,b'\xa5')
    u.mem_write(base+0x28eff4,struct.pack('<i',(c['lang']+1)%3));u.mem_write(base+0x28f018,struct.pack('<I',0xdeadbeef))
    u.mem_write(src,encode(c['text'])+bytes(1024))
    u.mem_write(arg+0x8000,encode([0x4e2d,13,10,0x6587,0]));u.mem_write(arg+0x9000,encode([0xd83d,0xde80,10,0xd800,0]))
    pointers=[arg+0x8000,src,arg+0x9000]
    if c['null_index']>=0:pointers[c['null_index']]=0
    u.mem_write(table,struct.pack('<3Q',*pointers))
    rsp=stack+0x80008;u.reg_write(X.UC_X86_REG_RSP,rsp);u.mem_write(rsp,struct.pack('<Q',trap))
    u.reg_write(X.UC_X86_REG_RCX,src if c['mode']=='direct' else table);u.reg_write(X.UC_X86_REG_RDX,c['length'])
    count={'enters':0,'leaves':0,'entered_length':0,'left_length':0};writes=[];stop=[False]
    def reg(r):return u.reg_read(getattr(X,'UC_X86_REG_'+r.upper()))
    def ret(value):
        sp=reg('rsp');dest=struct.unpack('<Q',u.mem_read(sp,8))[0]
        u.reg_write(X.UC_X86_REG_RAX,value);u.reg_write(X.UC_X86_REG_RSP,sp+8);u.reg_write(X.UC_X86_REG_RIP,dest)
    def code(emu,pc,size,user):
        if pc==trap:stop[0]=True;emu.emu_stop();return
        if pc in [trap+0x100,trap+0x200]:
            assert reg('rcx')==base+0x2e8e08
            current=struct.unpack('<Q',emu.mem_read(base+0x2e8e00,8))[0]
            if pc==trap+0x100:
                count['enters']+=1;count['entered_length']=current
                emu.mem_write(base+0x28eff4,struct.pack('<i',c['lang']));emu.mem_write(base+0x28f018,struct.pack('<I',c['tag']))
            else:count['leaves']+=1;count['left_length']=current
            ret(0);return
        if pc==base+0xfee90:
            for k in range(4096):
                if bytes(emu.mem_read(reg('rcx')+2*k,2))==b'\0\0':ret(k);return
            raise RuntimeError('unterminated test wcslen')
        if pc==base+0x108f80:
            assert reg('rcx')==base+0x2e87e8 and reg('r8')<=510
            emu.mem_write(reg('rcx'),bytes(emu.mem_read(reg('rdx'),reg('r8'))));ret(reg('rcx'));return
        if pc==base+0xfaeec:
            assert reg('rcx')==base+0x2e87e8 and reg('rdx')==10
            for k in range(256):
                value=struct.unpack('<H',emu.mem_read(reg('rcx')+2*k,2))[0]
                if value==10:ret(reg('rcx')+2*k);return
                if value==0:ret(0);return
            raise RuntimeError('unterminated test wcschr')
        assert any(base+int(f['start'],16)<=pc<base+int(f['end'],16) for f in contract['functions']),hex(pc)
    def write(emu,access,addr,size,value,user):
        if base<=addr<base+len(image):writes.append((addr-base,size))
    u.hook_add(U.UC_HOOK_CODE,code);u.hook_add(U.UC_HOOK_MEM_WRITE,write)
    error=None
    try:u.emu_start(base+(0xab010 if c['mode']=='direct' else 0xaaf2c),0,timeout=1000000,count=20000)
    except Exception as exc:error=str(exc)
    original={'id':c['id'],'buffer':bytes(u.mem_read(base+0x2e87e8,512)).hex(),
        'table_changed':struct.unpack('<Q',u.mem_read(base+0x2e89e8,8))[0]==table,
        'source_tag':struct.unpack('<I',u.mem_read(base+0x2e89f0,4))[0],
        'first_line_bytes':format(struct.unpack('<Q',u.mem_read(base+0x2e8e00,8))[0],'x'),
        'pending':bytes(u.mem_read(base+0x2e8201,1))[0],
        **{k:format(v,'x') if 'length' in k else v for k,v in count.items()}}
    guards=(bytes(u.mem_read(base+0x2e87a8,64))==pattern*64 and bytes(u.mem_read(base+0x2e89f4,64))==pattern*64)
    allowed=[(0x2e87e8,0x2e89f4),(0x2e8e00,0x2e8e08),(0x2e8201,0x2e8202)]
    writes_ok=all(any(lo<=addr and addr+size<=hi for lo,hi in allowed) for addr,size in writes)
    match=original==cpp[c['id']] and guards and writes_ok and stop[0] and error is None
    row={'id':c['id'],'match':match,'guards':guards,'write_scope':writes_ok,'returned':stop[0],'error':error,'original':original,'cpp':cpp[c['id']]}
    rows.append(row)
    if not match:errors.append(row)
report={'status':'PASS' if not errors else 'FAIL','cases':len(rows),'mismatches':len(errors),
    'scope':'two complete native status-text functions; CRT and lock boundaries explicitly modeled; no actual rendering',
    'execution_vm':socket.gethostname(),'image_sha256':contract['image_sha256'],
    'source_sha256':{p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in source.iterdir() if p.is_file() and p.suffix in ['.cpp','.hpp','.py','.ps1','.json']},
    'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'results':rows}
(a.output/'verification.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
print(json.dumps({k:report[k] for k in ['status','cases','mismatches','scope','execution_vm']}),flush=True)
if errors:print(json.dumps(errors[:2]),flush=True);raise SystemExit(1)
