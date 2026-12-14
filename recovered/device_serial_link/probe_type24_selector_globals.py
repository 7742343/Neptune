"""Private EB2 diagnostic: vary live scalar inputs of a validated segment.

These counterfactual states locate dependencies only. They do not establish
reachable device predicates and are never copied into recovered production code.
"""
from pathlib import Path
import hashlib,json,socket,sys,time
assert socket.gethostname().upper()=='PC-20260922EB2'
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
root=Path(sys.argv[1]);out=Path(sys.argv[2]);out.mkdir(exist_ok=False)
a=json.loads((root/'A/snapshot.json').read_text());b=json.loads((root/'B/snapshot.json').read_text())
assert (a['pid'],a['tid'])==(b['pid'],b['tid'])
datasets=[];intervals=[]
for m in a['memory']:
    ptr=int(m['base'],16);data=(root/'A'/m['file']).read_bytes();assert hashlib.sha256(data).hexdigest()==m['sha256']
    datasets.append((ptr,data));intervals.append((ptr&~4095,(ptr+len(data)+4095)&~4095))
merged=[]
for lo,hi in sorted(intervals):
    if merged and lo<=merged[-1][1]:merged[-1][1]=max(hi,merged[-1][1])
    else:merged.append([lo,hi])
regids={n:getattr(X,'UC_X86_REG_'+n.upper()) for n in a['registers']};rsp=int(a['registers']['rsp'],16)
mutations=[{'name':'baseline'}]
rows=[]
for mutation in mutations:
    u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
    for lo,hi in merged:u.mem_map(lo,hi-lo)
    for ptr,data in datasets:u.mem_write(ptr,data)
    for name,value in a['registers'].items():u.reg_write(regids[name],int(value,16))
    u.reg_write(X.UC_X86_REG_EFLAGS,int(a['eflags'],16));u.reg_write(X.UC_X86_REG_MXCSR,int(a['mxcsr'],16));u.reg_write(X.UC_X86_REG_GS_BASE,int(a['gs_base'],16))
    for i,value in enumerate(a['xmm']):u.reg_write(getattr(X,'UC_X86_REG_XMM'+str(i)),int.from_bytes(bytes.fromhex(value),'little'))
    if 'flags_xor' in mutation:u.reg_write(X.UC_X86_REG_EFLAGS,int(a['eflags'],16)^mutation['flags_xor'])
    if mutation.get('rsi_zero'):u.reg_write(regids['rsi'],int(a['registers']['rsi'],16)&~255)
    if 'reg' in mutation:u.reg_write(regids[mutation['reg']],mutation['value'])
    if 'address' in mutation:
        ptr=mutation['address'];old=bytes(u.mem_read(ptr,1));mutation.update(before=old.hex(),after=bytes([old[0]^1]).hex());u.mem_write(ptr,bytes([old[0]^1]))
    state={'stop':None,'missing':None,'native':[]}
    end=int(b['registers']['rip'],16)
    def boundary(emu,pc,size,_):
        if pc==end:state['stop']='classifier_status';emu.emu_stop();return
        if len(state['native'])<160:state['native'].append(hex(pc))
    def invalid(emu,access,address,size,value,_):
        state['stop']='missing_memory';state['missing']={'pc':hex(emu.reg_read(X.UC_X86_REG_RIP)),'address':hex(address),'size':size,'access':access};return False
    def hole(emu,access,address,size,value,_):
        state['stop']='uncaptured_partial_page';state['missing']={'pc':hex(emu.reg_read(X.UC_X86_REG_RIP)),'address':hex(address),'size':size};emu.emu_stop()
    state['global_reads']=[];seen_reads=set()
    def global_read(emu,access,address,size,value,_):
        key=(address,size)
        if key not in seen_reads:
            seen_reads.add(key)
            assert len(seen_reads)<5000
            state['global_reads'].append({'pc':hex(emu.reg_read(X.UC_X86_REG_RIP)),'address':hex(address),'size':size,'value':bytes(emu.mem_read(address,size)).hex()})
    u.hook_add(U.UC_HOOK_MEM_READ,global_read,begin=0x140200000,end=0x1405fffff)
    u.hook_add(U.UC_HOOK_CODE,boundary,begin=0x140000000,end=0x14010b000)
    u.hook_add(U.UC_HOOK_MEM_INVALID,invalid)
    for ptr,data in datasets:
        if ptr&4095:u.hook_add(U.UC_HOOK_MEM_READ|U.UC_HOOK_MEM_WRITE,hole,begin=ptr&~4095,end=ptr-1)
        if (ptr+len(data))&4095:u.hook_add(U.UC_HOOK_MEM_READ|U.UC_HOOK_MEM_WRITE,hole,begin=ptr+len(data),end=((ptr+len(data)+4095)&~4095)-1)
    error=None;t=time.monotonic()
    try:u.emu_start(int(a['registers']['rip'],16),0,count=300000000,timeout=10000000)
    except U.UcError as e:error=str(e)
    row={'input':mutation,'state':state,'error':error,'seconds':time.monotonic()-t,'type_argument':u.reg_read(X.UC_X86_REG_RCX)&0xffff,'registers':{n:hex(u.reg_read(r)) for n,r in regids.items()}}
    if mutation['name']=='baseline':
        row['register_diff']={n:[b['registers'][n],v] for n,v in row['registers'].items() if int(b['registers'][n],16)!=int(v,16)}
        row['memory_compared']=0;row['memory_diff']=[]
        for m in b['memory']:
            ptr=int(m['base'],16);expected=(root/'B'/m['file']).read_bytes()
            assert hashlib.sha256(expected).hexdigest()==m['sha256']
            if m['file'].startswith('stack_'):
                first=max(0,int(b['registers']['rsp'],16)-ptr);ptr+=first;expected=expected[first:]
            got=bytes(u.mem_read(ptr,len(expected)));row['memory_compared']+=len(got)
            if got!=expected:
                row['memory_diff'].append({'file':m['file'],'first':next({'address':hex(ptr+i),'expected':x,'actual':y} for i,(x,y) in enumerate(zip(expected,got)) if x!=y)})
        row['flags_xor']=u.reg_read(X.UC_X86_REG_EFLAGS)^int(b['eflags'],16)
        row['mxcsr_xor']=u.reg_read(X.UC_X86_REG_MXCSR)^int(b['mxcsr'],16)
        row['xmm_diff']=[i for i,v in enumerate(b['xmm']) if u.reg_read(getattr(X,'UC_X86_REG_XMM'+str(i)))!=int.from_bytes(bytes.fromhex(v),'little')]
        (out/'baseline.json').write_text(json.dumps(row,indent=2)+'\n')
        assert state['stop']=='classifier_status' and not any(row[k] for k in ['register_diff','memory_diff','flags_xor','mxcsr_xor','xmm_diff']),row
    rows.append(row);(out/'results.json').write_text(json.dumps({'scope':__doc__,'rows':rows},indent=2)+'\n')
    print(json.dumps({'name':mutation['name'],'stop':state['stop'],'type':row['type_argument'],'seconds':row['seconds'],'native':state['native'][:6]}),flush=True)


