"""EB2-only NB packets and AES reply parser versus original native instructions."""
import argparse, collections, ctypes as C, datetime, hashlib, json, pathlib, random, socket, struct, sys
assert socket.gethostname().upper() == 'PC-20260922EB2'
sys.path.insert(0, r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X

BASE, STACK, ARG, TRAP, HEAP = 0x140000000, 0x7f000000000, 0x7e000000000, 0x7d000000000, 0x7c000000000
STARTS = [0x92c8, 0x9310, 0x933c, 0x935c, 0x9380, 0x93ac, 0x93fc, 0x8344]

class Original:
    def __init__(self, raw, contract):
        self.u = U.Uc(U.UC_ARCH_X86, U.UC_MODE_64)
        for address, size in [(BASE, (len(raw)+4095)&~4095), (STACK, 0x100000), (ARG, 0x10000), (TRAP, 4096), (HEAP, 0x10000)]:
            self.u.mem_map(address, size)
        self.u.mem_write(BASE, raw)
        self.u.mem_write(TRAP, b'\xcc'*4096)
        self.allowed = [(0x92c8, 0x93d4), (0x93fc, 0x9449), (0x8344, 0x837f), (0xab9c, 0xac01), (0xb270c, 0xb2732)]
        self.allowed += [(s['rva'], s['end_rva']) for s in contract['segments'] if s['kind']=='original_native_instructions']
        for rva, offset in [(0x10b7d0,16), (0x10b220,32)]: self.put(rva, '<Q', TRAP+offset)
        self.entries, self.helpers = collections.Counter(), collections.Counter()
        self.case, self.events, self.allocs = {}, [], {}
        self.returned = False
        # Restrict execution to known code pages and observe entry/API boundaries.
        # No per-instruction Python callback inside AES loops: original instructions
        # still execute, but the harness does not consume minutes counting them.
        self.u.mem_protect(BASE, (len(raw)+4095)&~4095, U.UC_PROT_READ|U.UC_PROT_WRITE)
        points=STARTS+[0xab9c,0xac520,0xac72c,0xacfd8,0xb270c,0x108f80,0x109620,0x109be0,0xb46f0,0xb4dd4]
        pages={r&~4095 for lo,hi in self.allowed for r in range(lo&~4095,hi,4096)}
        pages.update(r&~4095 for r in points)
        for page in pages:self.u.mem_protect(BASE+page,4096,U.UC_PROT_ALL)
        for address in [BASE+r for r in points]+[TRAP,TRAP+16,TRAP+32]:
            self.u.hook_add(U.UC_HOOK_CODE,self.hook,begin=address,end=address)

    def reg(self, name): return self.u.reg_read(getattr(X, 'UC_X86_REG_'+name.upper()))
    def setreg(self, name, value): self.u.reg_write(getattr(X, 'UC_X86_REG_'+name.upper()), value)
    def put(self, rva, fmt, *values): self.u.mem_write(BASE+rva, struct.pack(fmt, *values))
    def get(self, rva, fmt): return struct.unpack(fmt, self.u.mem_read(BASE+rva, struct.calcsize(fmt)))[0]
    def ret(self, value):
        sp=self.reg('rsp'); pc=struct.unpack('<Q',self.u.mem_read(sp,8))[0]
        self.setreg('rax',value&((1<<64)-1));self.setreg('rsp',sp+8);self.setreg('rip',pc)

    def hook(self, uc, pc, size, _):
        rva=pc-BASE
        if pc==TRAP: self.returned=True;uc.emu_stop();return
        if rva in STARTS+[0xab9c,0xac520,0xac72c,0xacfd8,0xb270c]: self.entries[hex(rva)]+=1
        if pc==TRAP+16:
            to,n_to=struct.unpack('<QI',uc.mem_read(self.reg('rsp')+0x28,12));n=self.reg('r8')&0xffffffff
            self.events.append(f"send:{self.reg('rcx')}:{n}:{self.reg('r9')}:{n_to}:{bytes(uc.mem_read(self.reg('rdx'),n)).hex()}:{bytes(uc.mem_read(to,n_to)).hex()}:{self.get(0x28dcf8,'q')}:{self.get(0x28dc86,'B')}")
            self.ret(self.case['send_result']);return
        if pc==TRAP+32:
            self.events.append(f"counter:{self.case['ticks']}");uc.mem_write(self.reg('rcx'),struct.pack('<q',self.case['ticks']));self.ret(1);return
        if rva==0x108f80:
            n=self.reg('r8');assert n<=4096
            if n:uc.mem_write(self.reg('rcx'),bytes(uc.mem_read(self.reg('rdx'),n)))
            self.helpers['memcpy']+=1;self.ret(self.reg('rcx'));return
        if rva==0x109620:
            n=self.reg('r8');assert n<=4096
            if n:uc.mem_write(self.reg('rcx'),bytes([self.reg('rdx')&255])*n)
            self.helpers['memset']+=1;self.ret(self.reg('rcx'));return
        if rva==0x109be0:
            src=self.reg('rdx');data=bytearray()
            for i in range(16):
                b=uc.mem_read(src+i,1);data.extend(b)
                if b==b'\0':break
            else:raise AssertionError('unterminated password')
            uc.mem_write(self.reg('rcx'),bytes(data));self.helpers['strcpy']+=1;self.ret(self.reg('rcx'));return
        if rva==0xb46f0:
            n=self.reg('rcx');assert 0<n<=4096 and not self.allocs
            uc.mem_write(HEAP,bytes([0xa5])*n);self.allocs[HEAP]=n;self.helpers['allocate']+=1;self.ret(HEAP);return
        if rva==0xb4dd4:
            pointer=self.reg('rcx')
            if pointer:del self.allocs[pointer]
            self.helpers['free']+=1;self.ret(0);return
        assert any(lo<=rva<hi for lo,hi in self.allowed),hex(pc)

    def setup(self, case):
        self.case=case;self.events=[];self.returned=False;assert not self.allocs
        self.u.mem_write(BASE+0x28e178,case['key']);self.u.mem_write(BASE+0x28e188,case['command']);self.u.mem_write(BASE+0x28efe0,case['iv'])
        self.put(0x28dc86,'<B',case['awaiting']);self.put(0x28dcf8,'<q',case['sent_at']);self.put(0x209108,'<Q',case['socket']);self.u.mem_write(BASE+0x28e110,case['destination']);self.put(0x28f020,'<q',case['divisor'])
        self.u.mem_write(ARG,case['password']);self.u.mem_write(ARG+128,case['reply'])
        for n in ['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:self.setreg(n,0)
        self.sp=STACK+0x80008;self.setreg('rsp',self.sp);self.setreg('eflags',0x202);self.u.mem_write(self.sp,struct.pack('<Q',TRAP)+bytes(128))

    def run(self, case):
        self.setup(case);mode=case['mode'];x,y=case['x'],case['y']
        if mode==0:x=ARG
        if mode==7:
            x,y=ARG+128,case['length']&0xffffffff
            self.u.mem_write(self.sp-0x88,case['scratch'])
        self.setreg('rcx',x);self.setreg('rdx',y)
        self.u.emu_start(BASE+STARTS[mode],0,count=2000000)
        assert self.returned and not self.allocs,hex(self.reg('rip'))
        result={'return':C.c_int32(self.reg('rax')).value,'key':bytes(self.u.mem_read(BASE+0x28e178,16)).hex(),'command':bytes(self.u.mem_read(BASE+0x28e188,7)).hex(),'awaiting':self.get(0x28dc86,'B'),'sent_at':self.get(0x28dcf8,'q'),'events':self.events.copy()}
        if mode==7:result['scratch']=bytes(self.u.mem_read(self.sp-0x88,136)).hex()
        return result

    def encrypt(self, case, plain):
        self.setup(case);self.u.mem_write(ARG+320,plain);self.u.mem_write(ARG+512,bytes(160))
        for name,value in [('rcx',ARG+320),('rdx',len(plain)),('r8',BASE+0x28e178),('r9',BASE+0x28efe0)]:self.setreg(name,value)
        self.u.mem_write(self.sp+0x28,struct.pack('<Q',ARG+512))
        self.u.emu_start(BASE+0xac72c,0,count=2000000)
        assert self.returned and not self.allocs
        n=self.reg('rax');assert 32<=n<=144
        return bytes(self.u.mem_read(ARG+512,n))

def run():
    p=argparse.ArgumentParser()
    for name in ['image','probe','output']:p.add_argument('--'+name,type=pathlib.Path,required=True)
    a=p.parse_args();a.output.mkdir(exist_ok=False);raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest()
    assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
    root=pathlib.Path(__file__).parents[1];original=Original(raw,json.loads((root/'crypto/contract.json').read_text()))
    rng=random.Random(0x4e42504e)
    def default(mode):
        return dict(mode=mode,x=rng.choice([0,1,255,256,32767,32768,65535,65536,0xffffffff]),y=rng.choice([0,1,32767,32768,65535,0xffffffff]),key=rng.randbytes(16),command=rng.randbytes(7),iv=rng.randbytes(16),awaiting=rng.choice([0,1,2,255]),sent_at=rng.randrange(-2**63,2**63),socket=rng.getrandbits(64),destination=rng.randbytes(16),divisor=rng.choice([1,3,10000,1000000,-10000]),ticks=rng.randrange(-2**63,2**63),send_result=rng.choice([-1,-2,0,1,16,32]),password=rng.randbytes(rng.randrange(9)).replace(b'\0',b'Q').ljust(16,b'\0'),reply=bytes(160),length=32,scratch=rng.randbytes(136))
    cases=[default(mode) for mode in range(7) for _ in range(64)]
    for n in [0,1,6,7,8,15,16,17,31,32,63,64,111,112,127]:
        for match in [False,True]:
            c=default(7);plain=bytearray(rng.randbytes(n))
            if n:plain[0]=c['command'][0] if match else c['command'][0]^1
            reply=original.encrypt(c,bytes(plain));c.update(reply=reply.ljust(160,b'\0'),length=len(reply));cases.append(c)
    for pad in range(256):
        for match in [False,True]:
            c=default(7);plain=bytes([c['command'][0] if match else c['command'][0]^1])+rng.randbytes(6)
            reply=bytearray(original.encrypt(c,plain));reply[15]^=9^pad
            c.update(reply=bytes(reply).ljust(160,b'\0'),length=32);cases.append(c)
    for length in [-2**31,-1,0,1,7,15,16,17,31,33,47,49,63,65,127,129,143]:
        for match in [False,True]:
            c=default(7);scratch=bytearray(c['scratch']);scratch[0]=c['command'][0] if match else c['command'][0]^1
            c.update(length=length,scratch=bytes(scratch));cases.append(c)
    lib=C.CDLL(str(a.probe));probe=lib.nbnet_probe;probe.argtypes=[C.c_void_p,C.c_size_t,C.c_void_p,C.c_size_t];probe.restype=C.c_int;out=C.create_string_buffer(65536)
    rows=[];failures=[];total_events=0
    for index,c in enumerate(cases):
        binary=struct.pack('<III',c['mode'],c['x'],c['y'])+c['key']+c['command']+c['iv']+struct.pack('<BqQ',c['awaiting'],c['sent_at'],c['socket'])+c['destination']+struct.pack('<qqi',c['divisor'],c['ticks'],c['send_result'])+c['password']+c['reply']+struct.pack('<i',c['length'])+c['scratch']
        inp=C.create_string_buffer(binary);rc=probe(inp,len(binary),out,len(out));assert rc==0,(index,rc);actual=json.loads(out.value)
        try:expected=original.run(c)
        except Exception as exc:
            (a.output/'execution-error.json').write_text(json.dumps({'index':index,'pc':hex(original.reg('rip')),'error':str(exc),'events':original.events},indent=2),encoding='utf8');raise
        ok=actual==expected;rows.append({'id':index,'mode':c['mode'],'match':ok,'result':expected['return']});total_events+=len(expected['events'])
        if not ok:
            failures.append({'id':index,'different_keys':[k for k in actual if actual[k]!=expected[k]],'actual':actual,'expected':expected});(a.output/f'{index}.bin').write_bytes(binary)
            if len(failures)>=3:break
        if index%100==0:print('cases',index+1,'mismatches',len(failures),flush=True)
    names=['device_nbnet','device_kmnet','device_datagram','crypto','native_primitives']
    files=[f for name in names for f in (root/name).iterdir() if f.is_file() and f.suffix in ['.cpp','.hpp','.py','.txt','.json']]+[root/'device_movement/device_movement.hpp']
    report={'status':'FAIL' if failures else 'PASS','cases':len(rows),'planned_cases':len(cases),'mismatches':len(failures),'events':total_events,'modes':dict(collections.Counter(r['mode'] for r in rows)),'original_function_entries':dict(original.entries),'helper_calls':dict(original.helpers),'execution_vm':socket.gethostname(),'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'source_identity':{f.relative_to(root).as_posix():hashlib.sha256(f.read_bytes()).hexdigest() for f in files},'boundaries':['Winsock sendto and QPC inputs','CRT memcpy/memset/strcpy','successful allocation/free','explicit incoming parser stack scratch'],'original_aes_executed':True,'invalid_size_reply_domain':'incoming scratch is explicit, not a claim of deterministic uninitialized production stack','whole_application':False,'physical_device':False}
    for name,obj in [('runs.json',rows),('failures.json',failures),('verification-nbnet.json',report)]:
        (a.output/name).write_text(json.dumps(obj,indent=2)+'\n',encoding='utf8',newline='\n')
    print(json.dumps({k:v for k,v in report.items() if k!='source_identity'}),flush=True)
    if failures:raise SystemExit(1)

if __name__=='__main__':run()
