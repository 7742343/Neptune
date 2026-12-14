"""EB2-only original DHZ packet/parser/handshake versus independently built C++."""
import argparse,collections,ctypes as C,datetime,hashlib,importlib.util,json,pathlib,random,re,socket,struct
assert socket.gethostname().upper()=='PC-20260922EB2'
ROOT=pathlib.Path(__file__).parents[1]
spec=importlib.util.spec_from_file_location('nb_link_verify',ROOT/'device_nbnet_link/verify.py');M=importlib.util.module_from_spec(spec);spec.loader.exec_module(M)
BASE,STACK,ARG,TRAP=M.BASE,M.STACK,M.ARG,M.TRAP
ENTRIES=[0xaca8,0xb090,0xaec0,0xaf24,0xaf88,0xafdc,0xb040,0xac2c,0x83cc]
class Original(M.Original):
    def __init__(self,raw,contract):
        super().__init__(raw,contract)
        self.allowed.extend([(0xac04,0xb0b8),(0x83cc,0x840a)])
        points=ENTRIES+[0xaeb4,0x1099c0,0xad944]
        pages={r&~4095 for lo,hi in self.allowed for r in range(lo&~4095,hi,4096)};pages.update(r&~4095 for r in points)
        for page in pages:self.u.mem_protect(BASE+page,4096,M.M.U.UC_PROT_ALL)
        for rva in points:self.u.hook_add(M.M.U.UC_HOOK_CODE,self.hook,begin=BASE+rva,end=BASE+rva)
    def hook(self,u,pc,size,unused):
        rva=pc-BASE;off=pc-TRAP;c=self.case
        if rva in ENTRIES+[0xaeb4]:self.entries[hex(rva)]+=1
        if off==0x140:
            match=re.match(r'\s*([+-]?\d+)',self.txt(self.reg('rcx')));self.ret(int(match[1]) if match else 0);return
        if off==0x160:
            index=self.sends-1;self.events.append(f'receive:{index}:'+self.state());failure=c['receive_failure']==index
            if failure and c['receive_kind'] in [0,4]:self.ret(-1);return
            n=self.get(0x28e194,'i');data=bytearray(u.mem_read(BASE+0x28e1a0,n))
            if failure:
                if c['receive_kind']==1:data[0]^=1
                elif c['receive_kind']==2:data=data[:-1]
                elif c['receive_kind']==3:data+=b'!'
            u.mem_write(self.reg('rdx'),bytes(data));self.ret(len(data));return
        if rva==0x1099c0:
            n=self.reg('r8');assert n<=1024
            a=bytes(u.mem_read(self.reg('rcx'),n));b=bytes(u.mem_read(self.reg('rdx'),n));self.helpers['memcmp']+=1;self.ret((a>b)-(a<b));return
        if rva==0xad944:
            fmt=self.txt(self.reg('rdx'));assert fmt in ['move(%d,%d)','wheel(%d)'],fmt
            args=(C.c_int32(self.reg('r8')).value,C.c_int32(self.reg('r9')).value) if fmt.startswith('move') else C.c_int32(self.reg('r8')).value
            data=(fmt%args).encode();u.mem_write(self.reg('rcx'),data+b'\0');self.helpers['sprintf_recovered_boundary']+=1;self.ret(len(data));return
        return super().hook(u,pc,size,unused)
    def run(self,c):
        self.setup(c);self.opens=self.sends=self.ticks=0;self.request=b'';u=self.u
        u.mem_write(ARG+512,c['ip']+c['port']+c['password']);u.mem_write(BASE+0x28dc70,c['ip']);u.mem_write(BASE+0x28dc80,c['port'][:6]);u.mem_write(BASE+0x28dc88,c['password'][:9])
        self.put(0x28dd08,'<i',c['received']);self.put(0x28dd00,'<q',c['interval']);self.put(0x209450,'<Q',2**64-1);self.put(0x28e1f8,'<Q',0);self.put(0x28dc87,'<B',0)
        self.put(0x28dc92,'<BBH',0,0,0x700);self.put(0x28e2d8,'<I',0);self.put(0x28eff4,'<I',c['language']);u.mem_write(BASE+0x28e2e0,b'\xa5'*(13*256));u.mem_write(BASE+0x28e270,bytes(104));self.put(0x28dcb8,'<7Q',BASE+0xb370,*([BASE+0xc3c4]*6))
        self.put(0x28e190,'<ii',c['shift'],c['length']);u.mem_write(BASE+0x28e1a0,c['plain']);u.mem_write(BASE+0x28dd10,c['bytes'])
        mode=c['mode']
        if mode<=1:args=[ARG+512,ARG+528,ARG+536]
        elif mode==7:args=[BASE+0x28e1a0,c['length']&0xffffffff,BASE+0x28dd10]
        elif mode==8:args=[BASE+0x28dd10,c['reply_length']&0xffffffff,0]
        else:args=[c['x']&0xffffffff,c['y']&0xffffffff,0]
        for register,value in zip(['rcx','rdx','r8'],args):self.setreg(register,value)
        u.emu_start(BASE+ENTRIES[mode],0,count=1000000);assert self.returned and not self.allocs,hex(self.reg('rip'))
        bound=list(struct.unpack('<7Q',u.mem_read(BASE+0x28dcb8,56)))==[BASE+x for x in [0xaeb4,0xaf88,0xaec0,0xaf24,0xafdc,0xb040,0xb090]]
        caches=bytes(u.mem_read(BASE+0x28dc70,16))+bytes(u.mem_read(BASE+0x28dc80,6))+bytes(u.mem_read(BASE+0x28dc88,9))
        return {'return':0 if mode==7 else C.c_int32(self.reg('rax')).value,'status':self.get(0x28dc94,'H'),'connected':self.get(0x28dc92,'B'),'buffer_index':self.get(0x28e2d8,'I'),'buffers':bytes(u.mem_read(BASE+0x28e2e0,13*256)).hex(),'bound':int(bound),'socket':self.get(0x209108,'Q'),'awaiting':self.get(0x28dc86,'B'),'received':self.get(0x28dd08,'i'),'sent_at':self.get(0x28dcf8,'q'),'interval':self.get(0x28dd00,'q'),'shift':self.get(0x28e190,'i'),'length':self.get(0x28e194,'i'),'plain':bytes(u.mem_read(BASE+0x28e1a0,64)).hex(),'bytes':bytes(u.mem_read(BASE+0x28dd10,1024)).hex(),'caches':caches.hex(),'events':self.events.copy()}
def main():
    p=argparse.ArgumentParser()
    for name in ['image','probe','output']:p.add_argument('--'+name,type=pathlib.Path,required=True)
    a=p.parse_args();a.output.mkdir(exist_ok=False);raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest();assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
    oracle=Original(raw,json.loads((ROOT/'crypto/contract.json').read_text()));rng=random.Random(0x44485a50)
    def default(mode,language=0):return dict(mode=mode,language=language,open_failure=0,send_failure=-1,receive_failure=-1,receive_kind=0,ip=b'192.168.2.66'.ljust(16,b'\0'),port=b'1234'.ljust(8,b'\0'),password=b'17'.ljust(16,b'\0'),key=bytes(16),command=bytes(7),iv=bytes(16),awaiting=255,received=37,interval=1337,socket=0x2eb7 if mode else 2**64-1,sent_at=0,divisor=10000,destination=bytes(16),reply=bytes(160),shift=13,length=21,reply_length=21,plain=rng.randbytes(64),bytes=rng.randbytes(1024),x=1,y=-1)
    cases=[]
    for language in range(13):
        for mode in [0,1]:
            for pattern in range(36):
                c=default(mode,language)
                if 1<=pattern<6:c['open_failure']=pattern
                if 6<=pattern<11:c['send_failure']=pattern-6
                if 11<=pattern<36:c['receive_failure']=(pattern-11)%5;c['receive_kind']=(pattern-11)//5
                cases.append(c)
            for password in [b'',b'0',b'-1',b'-99',b'999',b' 26',b'+12',b'a3',b'1234']:
                c=default(mode,language);c['password']=password.ljust(16,b'\0');cases.append(c)
    values=[-2147483648,-65537,-32769,-32768,-1,0,1,255,256,32767,32768,65535,65536,2147483647]
    for mode in range(2,7):
        for x in values:
            for fail in [-1,0]:
                c=default(mode);c.update(x=x,y=rng.choice(values),shift=rng.choice(values),send_failure=fail);cases.append(c)
    for shift in values+list(range(-27,28)):
        for start in range(0,256,64):
            c=default(7);c.update(shift=shift,plain=bytes(range(start,start+64)),length=64);cases.append(c)
    for length in [-2147483648,-1,0,1,31,63]:
        c=default(7);c['length']=length;cases.append(c)
    for length in [0,1,7,12,21,63,64]:
        for reply_length in [-2147483648,-1,0,1,7,12,21,63,64,65]:
            for equal in [False,True]:
                c=default(8);c.update(length=length,reply_length=reply_length)
                if equal:c['bytes']=c['plain']+c['bytes'][64:]
                cases.append(c)
    lib=C.CDLL(str(a.probe));probe=lib.dhz_probe;probe.argtypes=[C.c_void_p,C.c_size_t,C.c_void_p,C.c_size_t];probe.restype=C.c_int;out=C.create_string_buffer(65536);rows=[];failures=[];total_events=0
    for index,c in enumerate(cases):
        binary=struct.pack('<III9i',0x44485a50,c['mode'],c['language'],c['open_failure'],c['send_failure'],c['receive_failure'],c['receive_kind'],c['x'],c['y'],c['shift'],c['length'],c['reply_length'])+c['ip']+c['port']+c['password']+c['plain']+c['bytes']+struct.pack('<BiqQ',c['awaiting'],c['received'],c['interval'],c['socket'])
        data=C.create_string_buffer(binary);rc=probe(data,len(binary),out,len(out));assert rc==0,(index,rc);actual=json.loads(out.value)
        try:expected=oracle.run(c)
        except Exception as exc:
            (a.output/'execution-error.json').write_text(json.dumps({'index':index,'mode':c['mode'],'pc':hex(oracle.reg('rip')),'bytes':bytes(oracle.u.mem_read(oracle.reg('rip'),16)).hex(),'events':oracle.events,'error':str(exc)},indent=2),encoding='utf8');raise
        ok=actual==expected;rows.append({'id':index,'mode':c['mode'],'match':ok,'status':expected['status'],'result':expected['return']});total_events+=len(expected['events'])
        if not ok:
            failures.append({'id':index,'different_keys':[k for k in actual if actual[k]!=expected[k]],'actual':actual,'expected':expected});(a.output/f'{index}.bin').write_bytes(binary)
            if len(failures)>=3:break
        if index%100==0:print('cases',index+1,'mismatches',len(failures),flush=True)
    files=[f for module in ['device_dhz','device_kmnet','device_datagram','device_movement','text_format'] for f in (ROOT/module).iterdir() if f.is_file() and f.suffix in ['.cpp','.hpp','.py','.txt','.json']]
    report={'status':'FAIL' if failures else 'PASS','cases':len(rows),'planned_cases':len(cases),'mismatches':len(failures),'events':total_events,'modes':dict(collections.Counter(r['mode'] for r in rows)),'original_function_entries':dict(oracle.entries),'helper_calls':dict(oracle.helpers),'execution_vm':socket.gethostname(),'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'source_identity':{f.relative_to(ROOT).as_posix():hashlib.sha256(f.read_bytes()).hexdigest() for f in files},'boundaries':['Winsock/QPC inputs','CRT memory/string functions','already recovered sprintf for the two signed-decimal command formats','toast enqueue'],'original_transform_parser_handshake_and_status_executed':True,'whole_application':False,'physical_device':False}
    for name,obj in [('runs.json',rows),('failures.json',failures),('verification-dhz.json',report)]:
        (a.output/name).write_text(json.dumps(obj,indent=2)+'\n',encoding='utf8',newline='\n')
    print(json.dumps({k:v for k,v in report.items() if k!='source_identity'}),flush=True)
    if failures:raise SystemExit(1)
if __name__=='__main__':main()
