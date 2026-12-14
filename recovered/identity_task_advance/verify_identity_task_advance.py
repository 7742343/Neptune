"""EB2 only: task6 advance/finalize and real identity/account/table helpers.

Only CRT memory/string operations, deterministic allocation and local diagnostic/
appearance output ports are intercepted. All six recovered business functions,
6A6A8 lookup and the actual 50408/6A6F8 reset chain run original instructions.
"""
import argparse,ctypes as C,datetime,hashlib,json,pathlib,random,socket,struct,sys,time
assert socket.gethostname().upper()=='PC-20260922EB2', 'target/probe execution is EB2-only'
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for n in ['image','probe','output']:p.add_argument('--'+n,type=pathlib.Path,required=True)
a=p.parse_args();a.output.mkdir(exist_ok=False)
raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
B,S,P,T=0x140000000,0x7f000000000,0x7e000000000,0x7d000000000;M=(1<<64)-1
META=P+0x3f0000;FLAGS=P;TRACKED=P+0x190000;LARGE=P+0x1a0000
FIRST=P+0x1b0000;SECOND=P+0x1b1000;TEXT=P+0x1b4000;ACTOR=P+0x1b5000
lib=C.CDLL(str(a.probe))
lib.identity_task_advance_probe.argtypes=[C.c_uint32,C.c_void_p,C.c_void_p];lib.identity_task_advance_probe.restype=C.c_uint32
lib.identity_task_advance_schema.argtypes=[C.c_void_p];lib.identity_task_advance_schema.restype=C.c_uint32
triples=(C.c_uint64*1024)();num=lib.identity_task_advance_schema(triples)
fields=[tuple(triples[i*3:i*3+3]) for i in range(num)]
packet_size=max(off+size for address,size,off in fields)
arena_offset=next(off for address,size,off in fields if address==P)
index={}
for address,size,off in fields:
    if address!=P:
        for byte in range(size):
            assert address+byte not in index, f'overlapping schema at {address+byte:x}'
            index[address+byte]=off+byte
def offset(address):
    if P<=address<P+0x300000:return arena_offset+address-P
    return index[address]
def write(packet,address,fmt,*values):struct.pack_into(fmt,packet,offset(address),*values)
def get(packet,address,fmt):return struct.unpack_from(fmt,packet,offset(address))[0]
def wtext(packet,address,text):
    value=(text+'\0').encode('utf-16-le');off=offset(address);packet[off:off+len(value)]=value
def ident(text):
    h=0
    for c in text:h=(h*131+ord(c))&0xffffffff
    return h
def bucket(key):return ((((key>>3)*0x397f4a7c15)&M)>>32)&127
rvas=[0x1a324,0x6a61c,0x54068,0x730c0,0x50fb0,0x4f394]
names=['lookup_account_flags','insert_player_id','insert_identity_name','update_tracked_identity','finalize_task6','advance_task6']
ranges=[(0x1a324,0x1a366),(0x6a61c,0x6a6a6),(0x54068,0x540e6),(0x730c0,0x7329a),
        (0x50fb0,0x51091),(0x4f394,0x50408),(0x6a6a8,0x6a6f8),(0x50408,0x50474),
        (0x6a6f8,0x6a868),(0x6a580,0x6a61c),(0x53fc0,0x54068)]
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
for address,size in [(B,(len(raw)+4095)&~4095),(S,0x100000),(P,0x400000),(T,4096)]:u.mem_map(address,size)
u.mem_write(B,raw)
def reg(r):return u.reg_read(getattr(X,'UC_X86_REG_'+r.upper()))
def setreg(r,v):u.reg_write(getattr(X,'UC_X86_REG_'+r.upper()),v&M)
def put(address,fmt,*values):u.mem_write(address,struct.pack(fmt,*values))
def readval(address,fmt):return struct.unpack(fmt,u.mem_read(address,struct.calcsize(fmt)))[0]
def ret(value=0):
    sp=reg('rsp');pc=readval(sp,'<Q');setreg('rax',value);setreg('rsp',sp+8);setreg('rip',pc)
def utf16(address):
    units=[]
    while True:
        c=readval(address+len(units)*2,'<H')
        if not c:return units
        units.append(c);assert len(units)<512
def cstring(address):
    result=[]
    while True:
        c=readval(address+len(result),'<B')
        if not c:return result
        result.append(c);assert len(result)<1024
diagnostics={0x173838:(0,0),0x173860:(1,2),0x1738b0:(2,0),0x1738e0:(3,0),
             0x173930:(4,0),0x173a70:(5,4),0x173ae0:(6,200)}
rows=[];failures=[];read_set=set();write_set=set();covered=set();state={};events=[]
counts={'allocations':0,'releases':0,'diagnostics':0,'appeared':0,'disappeared':0}
started=time.monotonic();heap=P+0x200000
def finish():
    result={'status':'FAIL' if failures else 'PASS','cases':len(rows),'mismatches':len(failures),
      'execution_vm':socket.gethostname(),'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),
      'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),
      'source_identity':{f.name:hashlib.sha256(f.read_bytes()).hexdigest() for f in pathlib.Path(__file__).parent.iterdir() if f.is_file()},
      'functions':dict(zip(names,[hex(v) for v in rvas])),'actual_helper_entries':[hex(v) for v in sorted(covered)],
      'seconds':time.monotonic()-started,'events':counts,'read_set':sorted(read_set),'write_set':sorted(write_set),
      'boundaries':['CRT memory, UTF16 length/copy and exact [%s] %s formatting',
        'allocator/free order, sizes and deterministic allocation bytes',
        'local diagnostic port: enum, original text pointer, complete UTF16 text and range parameters',
        'local appearance port: exact key, all 15 integer fields, damage IEEE bits and complete filtered strings',
        'local disappearance port: exact key'],
      'full_arena_bytes':0x300000,'actual_50408_reset':True,'actual_6a6a8_lookup':True,
      'all_14_tasks':False,'whole_application':False}
    for name,value in [('verification-identity-task-advance.json',result),('runs.json',rows),('failures.json',failures),('schema.json',fields)]:
        (a.output/name).write_text(json.dumps(value,indent=2)+'\n',encoding='utf-8')
    print(json.dumps(result),flush=True)
def boundary(emu,pc,size,user):
    global heap
    if pc==T:state['done']=True;emu.emu_stop();return
    if pc==B+0xb46f0:
        size=reg('rcx');assert size<=0x100000 and heap+size<=P+0x300000
        dst=heap;heap+=(size+15)&~15;events.extend([1,dst,size]);counts['allocations']+=1
        u.mem_write(dst,b'\xcd'*size);ret(dst);return
    if pc==B+0xb4dd4:events.extend([2,reg('rcx'),0]);counts['releases']+=1;ret();return
    if pc==B+0x109620:u.mem_write(reg('rcx'),bytes([reg('rdx')&255])*reg('r8'));ret(reg('rcx'));return
    if pc==B+0x108f80:u.mem_write(reg('rcx'),bytes(u.mem_read(reg('rdx'),reg('r8'))));ret(reg('rcx'));return
    if pc==B+0x1099c0:
        x,y=bytes(u.mem_read(reg('rcx'),reg('r8'))),bytes(u.mem_read(reg('rdx'),reg('r8')))
        ret(0 if x==y else (1 if x>y else -1));return
    if pc==B+0xfee90:ret(len(utf16(reg('rcx'))));return
    if pc==B+0xff2f0:
        value=utf16(reg('rdx'))+[0];u.mem_write(reg('rcx'),struct.pack('<'+'H'*len(value),*value));ret(reg('rcx'));return
    if pc==B+0xad968:
        assert reg('rdx')==B+0x173b30
        value=[ord('[')]+utf16(reg('r8'))+[ord(']'),ord(' ')]+utf16(reg('r9'))+[0]
        u.mem_write(reg('rcx'),struct.pack('<'+'H'*len(value),*value));ret(len(value)-1);return
    if pc==B+0xa77a0:
        kind,upper=diagnostics[reg('rcx')-B];ptr=reg('rdx') if kind in [0,2,3,4] else 0
        number=0 if ptr else reg('edx');text=utf16(ptr) if ptr else []
        if upper:assert reg('r8d')==0 and reg('r9d')==upper
        events.extend([3,kind,ptr,number,0,upper,len(text),*text]);counts['diagnostics']+=1;ret();return
    if pc==B+0x1c660:
        if reg('rcx')==B+0x1736c8:
            events.extend([5,reg('edx')]);counts['disappeared']+=1
        else:
            assert reg('rcx')==B+0x173990
            sp=reg('rsp');slots=[0x30,0x38,0x40,0x48]+list(range(0x58,0xb0,8))
            values=[readval(sp+off,'<I') for off in slots];assert len(values)==15
            events.extend([4,reg('edx'),*values,readval(sp+0x50,'<Q')])
            for ptr in [reg('r8'),reg('r9'),readval(sp+0x28,'<Q')]:
                text=cstring(ptr);events.extend([len(text),*text])
            counts['appeared']+=1
        ret();return
    for lo,hi in ranges:
        if B+lo<=pc<B+hi:
            if pc==B+lo:covered.add(lo)
            return
    state['unknown']=hex(pc);emu.emu_stop()
def onread(emu,access,address,size,value,user):read_set.add(f'{address-B:x}:{size}')
def onwrite(emu,access,address,size,value,user):write_set.add(f'{address-B:x}:{size}')
def fault(emu,access,address,size,value,user):
    state['fault']={'pc':hex(reg('rip')),'address':hex(address),'access':access,'size':size};return False
u.hook_add(U.UC_HOOK_BLOCK,boundary)
u.hook_add(U.UC_HOOK_MEM_READ,onread,begin=B+0x10b000,end=B+0x614fff)
u.hook_add(U.UC_HOOK_MEM_WRITE,onwrite,begin=B+0x10b000,end=B+0x614fff)
u.hook_add(U.UC_HOOK_MEM_INVALID,fault)
def test(op,packet,label):
    global heap
    heap=P+get(packet,META+0x24,'<I');events.clear();state.clear();state.update(done=False,unknown=None,fault=None)
    for address,size,off in fields:u.mem_write(address,bytes(packet[off:off+size]))
    for i,r in enumerate(['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']):setreg(r,P+0x1b6000+i*0x100)
    setreg('rsp',S+0x80008);setreg('eflags',0x202);setreg('mxcsr',get(packet,META+0x20,'<I'));put(reg('rsp'),'<Q',T)
    if op<3:setreg('rcx',get(packet,META,'<I'));setreg('rdx',get(packet,META+8,'<Q'))
    if op==3:setreg('rcx',get(packet,META+8,'<Q'))
    if op==5:setreg('rcx',META+0x18)
    error=None
    try:u.emu_start(B+rvas[op],0,timeout=3000000,count=300000)
    except (U.UcError,AssertionError,KeyError) as exc:error=repr(exc)
    if op==0:put(META+0x10,'<Q',reg('rax'))
    if op==5:put(META+0x10,'<Q',reg('al'))
    put(META+0x24,'<I',heap-P)
    expected=bytearray(packet)
    for address,size,off in fields:expected[off:off+size]=u.mem_read(address,size)
    actual=C.create_string_buffer(bytes(packet));ev=(C.c_uint64*32768)()
    if state['done'] and not error:
        count=lib.identity_task_advance_probe(op,actual,ev);observed=list(ev[:count])
    else:observed=[]
    actual=actual.raw[:packet_size];ok=state['done'] and not error and expected==actual and events==observed
    rows.append({'id':label,'match':ok,'state':dict(state)})
    if not ok:
        diffs=[]
        for address,size,off in fields:
            left,right=expected[off:off+size],actual[off:off+size]
            if left!=right:
                changed=[i for i,(x,y) in enumerate(zip(left,right)) if x!=y]
                diffs.append({'address':hex(address),'size':size,'different_bytes':len(changed),
                  'first_differences':[{'address':hex(address+i),'original':left[i],'recovered':right[i]} for i in changed[:128]]})
        (a.output/'failure-input.bin').write_bytes(packet);(a.output/'failure-original.bin').write_bytes(expected);(a.output/'failure-recovered.bin').write_bytes(actual)
        failures.append({'id':label,'op':op,'state':dict(state),'error':error,'fields':diffs,
                         'original_events':events[:],'recovered_events':observed});finish();raise SystemExit(1)
    if len(rows)%64==0:print(json.dumps({'completed':len(rows),'mismatches':0,'seconds':time.monotonic()-started}),flush=True)
    return bytearray(actual)

rng=random.Random(0x4f394)
keys=[]
for i in range(128):
    key=0x10000
    while bucket(key)!=i:key+=8
    keys.append(key)
float_bits=[0,0x80000000,0x3f000000,0x3fc00000,0x40200000,0x4479a000,0x4479c000,
    0x4479e000,0x447a0000,0xbf800000,0x4e6e6b28,0xce6e6b28,0x7f800000,0xff800000,
    0x7fc12345,0x7f812345,1,0x461c3c00,0x461c3e00,0x461c4000]
accounts=['account.'+'0123456789abcdef'*2,'account.'+'0'*32,'account.'+'f'*32,
          'account.'+'0'*31,'account.'+'A'*32,'Account.'+'0'*32,'','bad']
names_text=['Player','', 'A\u4e2d\u6587B',' \x1f\x7f~','X'*32,'[TEST] Bob','Zero']
clans=['','Clan','\u4e2dA','T'*11]
template=bytearray(b'\xa5'*packet_size)
template[arena_offset:arena_offset+0x180000]=b'\0'*0x180000
for base,count,stride in [(TRACKED,260,0xb0),(LARGE,132,0x1a0),(FIRST,132,0x18),(SECOND,260,0x18)]:
    for i in range(count):
        node=base+i*stride
        if base==TRACKED:write(template,node+0x20,'<B',0);write(template,node+0xa8,'<Q',0)
        elif base==LARGE:write(template,node,'<Q',0);write(template,node+0x198,'<Q',0)
        else:write(template,node,'<I',0);write(template,node+0x10,'<Q',0)
def new(n):
    data=bytearray(template)
    def w(r,fmt,*values):write(data,B+r,fmt,*values)
    now=[0,1,9999,10000,10001,0x7fffffffffffffff,0x8000000000000000,M][n%8]
    generation=[0,1,2,0xffffffff][n//3%4];key=keys[n%128];cached=LARGE+bucket(key)*0x1a0
    account_text=accounts[n//3%len(accounts)];account_hash=ident(account_text) if account_text else 0
    w(0x2876b0,'<Q',now);w(0x2a5338,'<Q',key);w(0x20ad40,'<B',n%3)
    w(0x2a5444,'<I',[0,1,5,7,0xffffffff][n//4%5]);w(0x2a5494,'<B',[0,1,255][n//5%3]);w(0x2a5487,'<B',[0,1,2][n//7%3])
    w(0x2a7100,'<Q',[0,1,2,200,0xffffffff,0x1234567800000001][n//2%6]);w(0x2a5394,'<BBB',19,n&255,(n*3)&255)
    w(0x2a5438,'<Q',0x12345678);w(0x2a5440,'<I',121)
    for i in range(4):w(0x2a5d40+i*8,'<Q',keys[(n+i)%128] if (n>>i)&1 else 0)
    w(0x2a5d60,'<Q',[0,key,key+8][n//3%3]);w(0x2a5d3c,'<I',[0,1,3,4,0xffffffff][n%5])
    w(0x2a5d68,'<I',[0,1,2,200,0x80000000,0xffffffff][n//4%6]);w(0x291b97,'<B',n&1)
    w(0x2a6fe0,'<Q',0 if n%7==0 else ACTOR);write(data,ACTOR+0x40,'<Q',[0,key,key+8][n//2%3])
    w(0x2a5d80,'<Q',LARGE);w(0x2a5d78,'<Q',FIRST);w(0x2a5d70,'<Q',SECOND);w(0x2a5416,'<BB',n&31,(n//4)&1)
    w(0x2a5415,'<B',n&1);w(0x2a5486,'<B',(n//3)&1);w(0x2a70f0,'<Q',[0,key,key+0x10000000][n%3])
    w(0x2a5cd8,'<Q',TEXT);w(0x2a5ce4,'<I',[0,116][n%2]);w(0x2a5ce0,'<I',7);w(0x2a5cd4,'<I',123);wtext(data,TEXT,'match')
    w(0x2a5d08,'<I',generation);w(0x2a542c,'<B',3);w(0x2a75f8,'<Q',(now-[0,1999,2000,2001,10001][n%5])&M)
    w(0x20ad44,'<H',0x1234);w(0x20ad48,'<H',0x5678)
    w(0x2a5cc8,'<Q',0x12345000);w(0x2a5cd0,'<i',[0,1,2,-1][n%4]);w(0x2a5ce8,'<Q',0x12346000);w(0x2a5cf0,'<i',[0,1,2,-1][n//2%4])
    w(0x2a5cf8,'<Q',P+0x1b7000);w(0x2a5d00,'<i',[0,1,2,3,-1][n//3%5]);w(0x2a5d04,'<i',8);w(0x2a5d6c,'<i',[0,1,2,-1,0x7fffffff][n//5%5])
    name=names_text[n%len(names_text)];clan=clans[n//2%len(clans)]
    for r,text_value in [(0x2a5d10,name),(0x2a5d20,clan),(0x2a5d30,account_text)]:
        w(r,'<Q',0);w(r+8,'<i',len(text_value)+1)
    for i,node in enumerate([cached,B+0x2a5d90]):
        write(data,node,'<QIB',key,(generation-[0,1,2][(n+i)%3])&0xffffffff,[0,1,255][(n+i)%3])
        write(data,node+0xd,'<B',[0,1,15,16,255][(n+i)%5])
        write(data,node+0x10,'<I',[0,1,2,3,4,20,21,0xffffffff][(n+i)%8]);write(data,node+0x18,'<Q',0x1234567890+i)
        write(data,node+0x20,'<BBB',n&1,[0,1,2,255][(n+i)//2%4],[0,1,2,3,4,5,255][(n+i)%7])
        write(data,node+0x24,'<I',[0,1,129,0xffffffff][(n+i)//3%4]);write(data,node+0x28,'<B',[0,1,2,3,255][(n+i)%5])
        for off,values in [(0x29,[0,99,100,0xffffffff]),(0x2d,[0,1,5,6,0xffffffff]),(0x31,[0,500,501,0xffffffff]),(0x35,[0,5,6,0xffffffff])]:
            write(data,node+off,'<I',values[(n+i)%len(values)])
        write(data,node+0x39,'<B',(n*7+i)&255);write(data,node+0x3c,'<I',float_bits[(n+i)%len(float_bits)])
        write(data,node+0x40,'<I',float_bits[(n*7+i)%len(float_bits)]);write(data,node+0x44,'<B',[0,1,2,4,0x10,0xff][(n//2+i)%6])
        write(data,node+0x48,'<I',[0,1,2,200,201,99999,100000,100199,100200,0xffffffff,0x80000000][(n+i)%11])
        wtext(data,node+0x4c,name);wtext(data,node+0xb8,clan);wtext(data,node+0xd0,account_text)
        write(data,node+0xb4,'<I',ident(name));write(data,node+0x124,'<I',account_hash)
        write(data,node+0x188,'<Q',(now-[0,9999,10000,10001,1<<63][(n+i)%5])&M)
        write(data,node+0x190,'<BB',[0,8,9,10,254,255][(n+i)%6],[0,1,2,255][(n+i)%4]);write(data,node+0x198,'<Q',0)
    w(0x2a60d0,'<Q',cached);w(0x2a60d8,'<Q',cached if n%2==0 else B+0x2a5d90);w(0x28eff1,'<B',[0,1,255][n%3])
    w(0x28f0d8,'<Q',FLAGS);w(0x28f108,'<I',generation);w(0x2a70f8,'<Q',TRACKED)
    w(0x2a5d1c,'<H',[0,1,0xfffe,0xffff][n//4%4]);w(0x2a5d2c,'<H',[0,1,0xfffe,0xffff][n//5%4]);w(0x2a5485,'<B',[0,3,16,32,33,255][n//3%6])
    w(0x2a5cc4,'<I',[0,account_hash,(account_hash+1)&0xffffffff][n%3])
    query=[0,account_hash,0x12345678,0xffff,0xffffffff][n//2%5]
    for i,h in enumerate(dict.fromkeys([account_hash,query])):
        flag=FLAGS+(h&65535)*0x18
        write(data,flag,'<BBHIIIQ',1,[0,4,8,12,255][(n+i)%5],0,h,(generation-i)&0xffffffff,0,0)
    write(data,META,'<I',query);write(data,META+8,'<Q',cached);write(data,META+0x10,'<Q',0xabcde);write(data,META+0x18,'<B',0xd3)
    write(data,META+0x20,'<I',[0x1f80,0x3f80,0x5f80,0x7f80][n//4%4]);write(data,META+0x24,'<I',0x200000)
    return data

# Direct helper cases include existing entries, collisions, invalid heads and
# matching/non-matching generations. They are not replaced by callback stubs.
for op in range(5):
    for n in range(64):
        data=new(n);query=get(data,META,'<I');cached=get(data,META+8,'<Q')
        if op==0:
            head=FLAGS+(query&65535)*0x18;extra=P+0x180000
            if n%4==0:write(data,head,'<B',0)
            elif n%4==1:write(data,head+4,'<I',query^0x10000)
            elif n%4==2:
                write(data,extra,'<BBHIIIQ',1,12,0,query,0x55,0,0)
                write(data,head+4,'<I',query^0x10000);write(data,head+0x10,'<Q',extra)
        if op in [1,2]:
            table=FIRST if op==1 else SECOND;mask=127 if op==1 else 255
            head=table+(query&mask)*0x18;extra=table+(128 if op==1 else 256)*0x18
            if n%4:
                write(data,head,'<I',query if n%4==1 else (query^(mask+1)) or mask+1)
                if n%4==3:write(data,head+0x10,'<Q',extra);write(data,extra,'<I',query);write(data,extra+0x10,'<Q',0)
            if op==2 and n%11==0:write(data,B+0x2a5d70,'<Q',0)
            if n%13==0:write(data,META+8,'<Q',0)
        if op==3:
            h=get(data,cached+0x124,'<I');head=TRACKED+(h&255)*0xb0;extra=TRACKED+256*0xb0
            if n%4:
                write(data,head+0x20,'<B',1);write(data,head,'<I',h if n%4==1 else h^256)
                if n%4==3:write(data,head+0xa8,'<Q',extra);write(data,extra+0x20,'<B',1);write(data,extra,'<I',h)
        test(op,data,f'{names[op]}-{n}')
for n in range(256):test(5,new(n),f'advance-full-{n}')
for phase in [0,1,2,4,255]:
    for n in range(16):
        data=new(n);write(data,B+0x2a542c,'<B',phase)
        if phase==2 and n%2:write(data,B+0x2a5d10+(n%3)*16,'<Q',0x10000)
        if phase not in [1,2] and n%4==0:
            # Actual reset allocates absent tables; text remains valid for the
            # expiration preamble before reset decides whether to replace it.
            for r in [0x2a5d80,0x2a5d78,0x2a5d70]:write(data,B+r,'<Q',0)
            write(data,B+0x2876b0,'<Q',3000);write(data,B+0x2a75f8,'<Q',0)
        test(5,data,f'phase-{phase}-{n}')

# Directed observer cases exercise appearance at exactly ten observations and
# 10000 ms, saturation at 255, state 0/1/2 notifications, and every local field.
for count in [0,8,9,10,254,255]:
    for delta in [9999,10000,10001]:
        for notified in [0,1,2]:
            data=new(31);node=get(data,B+0x2a60d0,'<Q');temporary=B+0x2a5d90
            write(data,B+0x2a60d8,'<Q',temporary);write(data,B+0x2a5d00,'<i',100)
            write(data,B+0x2a5486,'<B',0);write(data,B+0x2a70f0,'<Q',0);write(data,B+0x2876b0,'<Q',50000)
            write(data,node+0x188,'<Q',50000-delta);write(data,node+0x190,'<BB',count,notified)
            write(data,temporary+0x22,'<B',4);write(data,temporary+0x44,'<B',3);write(data,temporary+0x3c,'<f',2.5)
            wtext(data,node+0x4c,'A\u4e2d\x1fB');wtext(data,temporary+0x4c,'A\u4e2d\x1fB');write(data,B+0x2a5d18,'<i',5)
            test(5,data,f'observer-{count}-{delta}-{notified}')

# Ordered multi-step calls keep allocation cursor and mutated tables, covering
# finalization/lookup after a real advance rather than isolated callback claims.
for n in range(12):
    data=new(n*7+1);write(data,B+0x2a542c,'<B',0);write(data,B+0x2a5cd0,'<i',2)
    data=test(5,data,f'sequence-{n}-phase0');write(data,B+0x2a5d00,'<i',2)
    data=test(5,data,f'sequence-{n}-phase1')
    for i in range(2):
        write(data,B+0x2a5d10,'<Q',0x12345000);data=test(5,data,f'sequence-{n}-phase2-{i}')
        data=test(5,data,f'sequence-{n}-phase3-{i}')
    test(4,data,f'sequence-{n}-finalize-again')
finish()
