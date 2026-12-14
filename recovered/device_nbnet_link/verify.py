"""EB2 original 8FB4/93D4 plus full AES, packet, poll and status code."""
import argparse,collections,ctypes as C,datetime,hashlib,importlib.util,json,pathlib,random,socket,struct,sys
assert socket.gethostname().upper()=='PC-20260922EB2'
ROOT=pathlib.Path(__file__).parents[1]
spec=importlib.util.spec_from_file_location('nbnet_verify',ROOT/'device_nbnet/verify.py');M=importlib.util.module_from_spec(spec);spec.loader.exec_module(M)
BASE,STACK,ARG,TRAP=M.BASE,M.STACK,M.ARG,M.TRAP
class Original(M.Original):
    def __init__(self,raw,contract):
        super().__init__(raw,contract)
        self.allowed.extend([(0x8fb4,0x92c8),(0x93d4,0x93fc),(0xb0b8,0xb1d6),(0xb248,0xb36f),(0xab9c,0xac2b),(0xb5a8,0xb69c),(0xab798,0xb1510)])
        api={0x10b7e0:0x100,0x10b7d8:0x110,0x10b7b8:0x120,0x10b7f0:0x130,0x5eab20:0x140,0x10b7c0:0x150,0x10b7c8:0x160,0x10b7a8:0x170,0x10b7b0:0x180}
        for rva,offset in api.items():self.put(rva,'<Q',TRAP+offset)
        points=[0x8fb4,0x93d4,0x92bc,0xb0b8,0xb248,0xb5a8,0xb1ab0,0xa77a0,0xa918c,0x109d30,0x109df0]
        pages={r&~4095 for lo,hi in self.allowed for r in range(lo&~4095,hi,4096)};pages.update(r&~4095 for r in points)
        for page in pages:self.u.mem_protect(BASE+page,4096,M.U.UC_PROT_ALL)
        for address in [BASE+r for r in points]+[TRAP+o for o in api.values()]:self.u.hook_add(M.U.UC_HOOK_CODE,self.hook,begin=address,end=address)

    def txt(self,ptr):return bytes(self.u.mem_read(ptr,128)).split(b'\0')[0].decode('ascii')
    def wide(self,ptr):
        data=bytearray()
        for i in range(4096):
            unit=bytes(self.u.mem_read(ptr+2*i,2))
            if unit==b'\0\0':return data.hex()
            data.extend(unit)
        raise AssertionError('text unterminated')
    def state(self):return f"{self.get(0x28dc94,'H')}:{self.get(0x28dc86,'B')}:{self.get(0x28dd08,'i')}:{self.get(0x28dd00,'q')}"

    def hook(self,u,pc,size,_):
        rva=pc-BASE;off=pc-TRAP;c=self.case
        if rva in [0x8fb4,0x93d4,0x92bc,0xb0b8,0xb248,0xb5a8]:self.entries[hex(rva)]+=1
        if off==16:
            index=self.sends;self.sends+=1;self.request=bytes(u.mem_read(self.reg('rdx'),self.reg('r8')));self.events.append(f'send:{index}:'+self.request.hex()+':'+self.state());self.ret(-1 if c['send_failure']==index else len(self.request));return
        if off==32:
            self.ticks+=100000;self.events.append('counter:'+str(self.ticks));u.mem_write(self.reg('rcx'),struct.pack('<q',self.ticks));self.ret(1);return
        if off==0x100:
            assert self.reg('rcx')==0x202;self.opens+=1;self.events.append(f'open:{self.opens}:'+self.state());u.mem_write(self.reg('rdx'),struct.pack('<H',0x201 if c['open_failure']==2 else 0x202));self.ret(1 if c['open_failure']==1 else 0);return
        if off==0x110:
            assert (self.reg('rcx'),self.reg('rdx'),self.reg('r8'))==(2,2,17);self.events.append(f'socket:{self.opens}');self.ret(-1 if c['open_failure']==3 else 0x2eb0+self.opens);return
        if off==0x120:self.events.append('ioctl');self.ret(-1 if c['open_failure']==4 else 0);return
        if off==0x130:
            text=self.txt(self.reg('rdx'));self.events.append('pton:'+text)
            if c['open_failure']==5:self.ret(0);return
            u.mem_write(self.reg('r8'),socket.inet_aton(text));self.ret(1);return
        if off==0x140:self.ret(int(self.txt(self.reg('rcx'))));return
        if off==0x150:self.ret(socket.htons(self.reg('rcx')&65535));return
        if off==0x160:
            index=self.sends-1;self.events.append(f'receive:{index}:'+self.state());failure=c['receive_failure']==index
            if failure and c['receive_kind'] in [0,4]:self.ret(-1);return
            data=bytearray(self.request)
            if failure:
                if c['receive_kind']==1:data[0]^=1
                if c['receive_kind']==2:data[15]^=9
                if c['receive_kind']==3:data[15]^=9^16
            u.mem_write(self.reg('rdx'),bytes(data));self.ret(len(data));return
        if off==0x170:
            result=10035 if c['receive_kind']==4 else 10061;self.events.append(f'error:{result}');self.ret(result);return
        if off==0x180:self.events.append(f"close:{self.reg('rcx')}:"+self.state());self.ret(0);return
        if rva==0xb1ab0:
            self.events.append('adapter:'+self.txt(self.reg('rcx'))+':'+str(self.reg('r8')));u.mem_write(self.reg('rdx'),c['description']);u.mem_write(self.reg('r9'),struct.pack('<Q',c['speed']));self.ret(c['adapter_found']);return
        if rva==0xa77a0:self.events.append('toast:'+self.wide(self.reg('rcx'))+':'+self.state());self.ret(0);return
        if rva==0xa918c:self.events.append(f"message:{self.reg('rcx')&255}:"+self.wide(self.reg('rdx'))+':'+self.state());self.ret(0);return
        if rva==0x109d30:self.helpers['strlen']+=1;self.ret(len(self.txt(self.reg('rcx'))));return
        if rva==0x109df0:
            n=self.reg('r8');lhs=bytes(u.mem_read(self.reg('rcx'),n)).split(b'\0')[0];rhs=bytes(u.mem_read(self.reg('rdx'),n)).split(b'\0')[0];self.helpers['strncmp']+=1;self.ret((lhs>rhs)-(lhs<rhs));return
        return super().hook(u,pc,size,_)

    def run(self,case):
        self.setup(case);self.opens=self.sends=self.ticks=0;self.request=b'';u=self.u;c=case
        u.mem_write(ARG+512,c['ip']+c['port']+c['password']);u.mem_write(BASE+0x28dc70,c['ip']);u.mem_write(BASE+0x28dc80,c['port'][:6]);u.mem_write(BASE+0x28dc88,c['password'][:9])
        self.put(0x28dd08,'<i',c['received']);self.put(0x28dd00,'<q',c['interval']);self.put(0x209450,'<Q',2**64-1);self.put(0x28e1f8,'<Q',0);self.put(0x28dc87,'<B',0)
        self.put(0x28dc92,'<BBH',0,0,0x700);self.put(0x28e2d8,'<I',0);self.put(0x28eff4,'<I',c['language']);self.put(0x2e81f0,'<B',c['pending']);u.mem_write(BASE+0x28e2e0,b'\xa5'*(13*256));u.mem_write(BASE+0x28e270,bytes(104));self.put(0x28dcb8,'<7Q',BASE+0xb370,*([BASE+0xc3c4]*6))
        self.setreg('rcx',ARG+512);self.setreg('rdx',ARG+528);self.setreg('r8',ARG+536)
        u.emu_start(BASE+(0x93d4 if c['mode'] else 0x8fb4),0,count=4000000);assert self.returned and not self.allocs,hex(self.reg('rip'))
        bound=list(struct.unpack('<7Q',u.mem_read(BASE+0x28dcb8,56)))==[BASE+x for x in [0x92bc,0x935c,0x9310,0x933c,0x9380,0x93ac,0x93d4]]
        caches=bytes(u.mem_read(BASE+0x28dc70,16))+bytes(u.mem_read(BASE+0x28dc80,6))+bytes(u.mem_read(BASE+0x28dc88,9))
        return {'return':C.c_int32(self.reg('rax')).value,'status':self.get(0x28dc94,'H'),'connected':self.get(0x28dc92,'B'),'buffer_index':self.get(0x28e2d8,'I'),'buffers':bytes(u.mem_read(BASE+0x28e2e0,13*256)).hex(),'bound':int(bound),'socket':self.get(0x209108,'Q'),'awaiting':self.get(0x28dc86,'B'),'received':self.get(0x28dd08,'i'),'sent_at':self.get(0x28dcf8,'q'),'interval':self.get(0x28dd00,'q'),'key':bytes(u.mem_read(BASE+0x28e178,16)).hex(),'command':bytes(u.mem_read(BASE+0x28e188,7)).hex(),'caches':caches.hex(),'events':self.events.copy()}

def main():
    p=argparse.ArgumentParser()
    for name in ['image','probe','output']:p.add_argument('--'+name,type=pathlib.Path,required=True)
    a=p.parse_args();a.output.mkdir(exist_ok=False);raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest();assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
    oracle=Original(raw,json.loads((ROOT/'crypto/contract.json').read_text()));rng=random.Random(0x4e424c50)
    def default(mode,language):return dict(mode=mode,language=language,open_failure=0,send_failure=-1,receive_failure=-1,receive_kind=0,adapter_found=0,pending=0,speed=100000000,ip=b'192.168.2.66'.ljust(16,b'\0'),port=b'1234'.ljust(8,b'\0'),password=b'AB12CD34'.ljust(16,b'\0'),description=b'Generic ethernet'.ljust(64,b'\0'),key=rng.randbytes(16),command=rng.randbytes(7),iv=rng.randbytes(16),awaiting=255,received=37,interval=1337,socket=0x2eb7 if mode else 2**64-1,sent_at=0,divisor=10000,destination=bytes(16),reply=bytes(160))
    cases=[]
    for language in range(13):
        for mode in [0,1]:
            for pattern in range(43):
                c=default(mode,language)
                if pattern==1:c['password']=b'123'.ljust(16,b'\0')
                if 2<=pattern<7:c['open_failure']=pattern-1
                if 7<=pattern<13:c['send_failure']=pattern-7
                if 13<=pattern<43:c['receive_failure']=(pattern-13)%6;c['receive_kind']=(pattern-13)//6
                cases.append(c)
            for description in ['Generic ethernet','UsbNcm Host Device','UsbNcm Host Device extra','usbNcm Host Device']:
                for pending in [0,1]:
                    c=default(mode,language);c.update(adapter_found=1,pending=pending,description=description.encode().ljust(64,b'\0'));cases.append(c)
            for password in [b'',b'1234',b'1234567']:
                c=default(mode,language);c['password']=password.ljust(16,b'\0');cases.append(c)
    lib=C.CDLL(str(a.probe));probe=lib.nbnet_link_probe;probe.argtypes=[C.c_void_p,C.c_size_t,C.c_void_p,C.c_size_t];probe.restype=C.c_int;out=C.create_string_buffer(65536);rows=[];failures=[];total_events=0
    for index,c in enumerate(cases):
        binary=struct.pack('<III4i2BQ',0x4e424c50,c['mode'],c['language'],c['open_failure'],c['send_failure'],c['receive_failure'],c['receive_kind'],c['adapter_found'],c['pending'],c['speed'])+c['ip']+c['port']+c['password']+c['description']+c['key']+c['command']+c['iv']+struct.pack('<BiqQ',c['awaiting'],c['received'],c['interval'],c['socket'])
        data=C.create_string_buffer(binary);rc=probe(data,len(binary),out,len(out));assert rc==0,(index,rc);actual=json.loads(out.value)
        try:expected=oracle.run(c)
        except Exception as exc:
            (a.output/'execution-error.json').write_text(json.dumps({'index':index,'pc':hex(oracle.reg('rip')),'bytes':bytes(oracle.u.mem_read(oracle.reg('rip'),16)).hex(),'events':oracle.events,'error':str(exc)},indent=2),encoding='utf8');raise
        ok=actual==expected;rows.append({'id':index,'mode':c['mode'],'match':ok,'status':expected['status'],'result':expected['return']});total_events+=len(expected['events'])
        if not ok:
            failures.append({'id':index,'different_keys':[k for k in actual if actual[k]!=expected[k]],'actual':actual,'expected':expected});(a.output/f'{index}.bin').write_bytes(binary)
            if len(failures)>=3:break
        if index%100==0:print('cases',index+1,'mismatches',len(failures),flush=True)
    modules=['device_nbnet_link','device_nbnet','device_kmnet','device_datagram','device_host_info','device_movement','crypto','native_primitives','text_format']
    files=[f for module in modules for f in (ROOT/module).iterdir() if f.is_file() and f.suffix in ['.cpp','.hpp','.py','.txt','.json']]
    report={'status':'FAIL' if failures else 'PASS','cases':len(rows),'planned_cases':len(cases),'mismatches':len(failures),'events':total_events,'status_values':dict(collections.Counter(r['status'] for r in rows)),'return_values':dict(collections.Counter(r['result'] for r in rows)),'original_function_entries':dict(oracle.entries),'helper_calls':dict(oracle.helpers),'execution_vm':socket.gethostname(),'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'source_identity':{f.relative_to(ROOT).as_posix():hashlib.sha256(f.read_bytes()).hexdigest() for f in files},'boundaries':['Winsock/QPC inputs','CRT memcpy/memset/strcpy/strlen/strncmp','successful allocator/free','already recovered adapter information','toast/persistent-message enqueue'],'original_handshake_aes_parser_and_status_executed':True,'whole_application':False,'physical_device':False}
    for name,obj in [('runs.json',rows),('failures.json',failures),('verification-nbnet-link.json',report)]:
        (a.output/name).write_text(json.dumps(obj,indent=2)+'\n',encoding='utf8',newline='\n')
    print(json.dumps({k:v for k,v in report.items() if k!='source_identity'}),flush=True)
    if failures:raise SystemExit(1)
if __name__=='__main__':main()
