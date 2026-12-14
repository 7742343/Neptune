"""EB2-only differential: complete four original default initializers.

Palette reads return explicit per-call values. All original stores, FP rounding
and control flow execute as captured. Original registry/server/UI are not run.
"""
import argparse
import datetime
import hashlib
import json
import pathlib
import random
import socket
import struct
import subprocess
import sys

if socket.gethostname().upper()!='PC-20260922EB2':
    raise SystemExit('Verified EB2 only')
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for name in ['image','probe','output']:
    p.add_argument('--'+name,type=pathlib.Path,required=True)
a=p.parse_args()
a.output.mkdir(exist_ok=False)
src=pathlib.Path(__file__).resolve().parent
contract=json.loads((src/'contract.json').read_text(encoding='utf-8'))
data=a.image.read_bytes()
assert hashlib.sha256(data).hexdigest()==contract['image_sha256']
funcs={f['name']:f for f in contract['functions']}
for f in funcs.values():
    assert hashlib.sha256(data[int(f['start'],16):int(f['end'],16)]).hexdigest()==f['sha256']
base,stack,trap=0x140000000,0x7f000000000,0x7d000000000
def bits(v):return struct.unpack('<I',struct.pack('<f',v))[0]
fp=[bits(v) for v in [0.,-0.,0.5,1.,1.25,8.,9.5,12.,13.5,16.5,24.,72.,-0.5,-1.,-12.75,32767.,65535.,65536.,1e9,3e9]]
fp += [0x7f800000,0xff800000,0x7fc12345,0x00000001,0x80000001]
rng=random.Random(2026111302)
triples=[(v,fp[(i+7)%len(fp)],fp[(i+13)%len(fp)]) for i,v in enumerate(fp)]
triples += [(bits(rng.uniform(0.25,40)),bits(rng.uniform(6,100)),bits(rng.uniform(6,100))) for _ in range(35)]
cases=[]
for mode in list(funcs)+['all']:
    for n,(v0,v1,v2) in enumerate(triples):
        calls=len(funcs[mode]['palette_call_indices']) if mode!='all' else 24
        colors=[rng.getrandbits(32) for _ in range(calls)]
        if n%10==0:colors=[0xffffffff if i%2 else 0 for i in range(calls)]
        cases.append({'id':f'{mode}_{n:03d}','mode':mode,'fp_bits':[v0,v1,v2],
                      'pattern':(n*19)%256,'preserve_sharing':[0,1,255][n%3],'colors':colors})
(a.output/'cases.json').write_text(json.dumps(cases,indent=2),encoding='utf-8')
lines=[]
for c in cases:
    lines.append(' '.join([c['id'],c['mode'],*[f'{v:08x}' for v in c['fp_bits']],str(c['pattern']),str(c['preserve_sharing']),*[str(v) for v in c['colors']]]))
run=subprocess.run([str(a.probe)],input='\n'.join(lines)+'\n',capture_output=True,text=True,encoding='utf-8',check=True,timeout=60)
(a.output/'cpp.jsonl').write_text(run.stdout,encoding='utf-8')
cpp={r['id']:r for r in map(json.loads,run.stdout.splitlines())}
results=[]
mismatches=[]
for c in cases:
    u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
    pages=set()
    for begin,end in [(0x9f000,0xa1000),(0xb1000,0xb2000),(0x177000,0x178000),
                      (0x1e7000,0x1e8000),(0x29f000,0x2a0000),(0x2a6000,0x2a7000),(0x2e8000,0x2e9000)]:
        for page in range(begin,end,4096):pages.add(page)
    for page in sorted(pages):u.mem_map(base+page,4096);u.mem_write(base+page,data[page:page+4096])
    u.mem_map(stack,0x100000);u.mem_map(trap,4096);u.mem_write(trap,b'\xcc'*4096)
    val=bytes((c['pattern']+k*37)%256 for k in range(0x2a1))
    sharing=bytearray((c['pattern']+k*17)%256 for k in range(0x1c));sharing[6]=c['preserve_sharing']
    u.mem_write(base+0x2a60e0,val);u.mem_write(base+0x29f860,bytes(sharing))
    for address,b in zip([0x2e8e78,0x2e8e84,0x2e8e8c],c['fp_bits']):u.mem_write(base+address,struct.pack('<I',b))
    def state():return (bytes(u.mem_read(base+0x2a60e0,0x2a1))+bytes(u.mem_read(base+0x29f860,0x1c))).hex()
    calls=[];writes=[];stopped=[False];fault=[]
    mode_list=['reset_esp','reset_ar','reset_items','reset_advanced'] if c['mode']=='all' else [c['mode']]
    active=[None]
    def code(emu,pc,size,user):
        if pc==trap:
            stopped[0]=True;emu.emu_stop();return
        if pc==base+0xb1a60:
            idx=emu.reg_read(X.UC_X86_REG_ECX)
            value=c['colors'][len(calls)]
            calls.append({'index':idx,'value':value,'state':state()})
            sp=emu.reg_read(X.UC_X86_REG_RSP);ret=struct.unpack('<Q',emu.mem_read(sp,8))[0]
            emu.reg_write(X.UC_X86_REG_RAX,value);emu.reg_write(X.UC_X86_REG_RSP,sp+8);emu.reg_write(X.UC_X86_REG_RIP,ret)
            return
        f=funcs[active[0]]
        assert base+int(f['start'],16)<=pc<base+int(f['end'],16),hex(pc)
    def write(emu,access,address,size,value,user):
        if base<=address<base+0x400000:
            writes.append([hex(address-base),size])
            assert 0x2a60e0<=address-base<address-base+size<=0x2a6381 or 0x29f860<=address-base<address-base+size<=0x29f87c
    def invalid(emu,access,address,size,value,user):
        fault.append({'access':access,'address':hex(address),'size':size,'rip':hex(emu.reg_read(X.UC_X86_REG_RIP))})
        return False
    u.hook_add(U.UC_HOOK_CODE,code);u.hook_add(U.UC_HOOK_MEM_WRITE,write);u.hook_add(U.UC_HOOK_MEM_INVALID,invalid)
    result=0;error=None
    try:
        for mode in mode_list:
            active[0]=mode;stopped[0]=False
            sp=stack+0x80008;u.reg_write(X.UC_X86_REG_RSP,sp);u.mem_write(sp,struct.pack('<Q',trap))
            u.reg_write(X.UC_X86_REG_MXCSR,0x1f80)
            u.emu_start(base+int(funcs[mode]['start'],16),0,timeout=2000000,count=100000)
            assert stopped[0], 'function did not return'
            result=u.reg_read(X.UC_X86_REG_EAX) if funcs[mode]['palette_call_indices'] else 0
    except Exception as ex:error=repr(ex)
    expected={'id':c['id'],'result':result,'state':state(),'calls':calls}
    match=error is None and expected==cpp.get(c['id'])
    if not match:mismatches.append({'id':c['id'],'error':error,'fault':fault,'original':expected,'cpp':cpp.get(c['id'])})
    results.append({'id':c['id'],'match':match,'original_returned':stopped[0],'native_writes':writes,'palette_calls':len(calls)})
(a.output/'mismatches.json').write_text(json.dumps(mismatches,indent=2),encoding='utf-8')
(a.output/'runs.json').write_text(json.dumps(results,indent=2),encoding='utf-8')
identity={p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in src.iterdir() if p.is_file() and p.suffix in ['.hpp','.cpp','.json','.py','.ps1','.txt']}
report={'execution_vm':socket.gethostname(),'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),
        'cases':len(cases),'mismatches':len(mismatches),'original_runs':sum(4 if c['mode']=='all' else 1 for c in cases),
        'scope':'4 complete default functions and caller-observed reset order; original native arithmetic/stores versus C++; explicit palette per-call inputs',
        'includes_unmodified_bytes_and_callback_time_state':True,'original_palette_function_executed':False,
        'whole_program_acceptance':False,'source_identity':identity,'image_sha256':contract['image_sha256']}
(a.output/'verification.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
print(json.dumps(report),flush=True)
if mismatches:raise SystemExit(1)
