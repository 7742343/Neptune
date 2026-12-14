"""EB2-only differential tests of original local validation and parser bodies."""
import argparse,ctypes as C,datetime,hashlib,json,pathlib,random,socket,struct,sys
assert socket.gethostname().upper()=='PC-20260922EB2'
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for n in ['image','probe','output']:p.add_argument('--'+n,type=pathlib.Path,required=True)
a=p.parse_args();a.output.mkdir();raw=a.image.read_bytes();sha=hashlib.sha256(raw).hexdigest()
assert sha=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
base,stack,trap=0x140000000,0x7f000000000,0x7d000000000
buf=C.create_string_buffer(0x5000);arena=(C.addressof(buf)+4095)&~4095
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
for addr,size in [(base,(len(raw)+4095)&~4095),(stack,0x100000),(trap,4096),(arena,0x4000)]:u.mem_map(addr,size)
u.mem_write(base,raw);u.mem_write(trap,b'\xc3')
starts=[0xb53f0,0xb5610,0xb56d8,0xb56a8,0xb4ea0,0xb579c,0xb57a8,0xb5888]
nt=struct.unpack_from('<I',raw,0x3c)[0];pd,sz=struct.unpack_from('<II',raw,nt+24+112+24)
ranges={s:e for s,e,_ in struct.iter_unpack('<III',raw[pd:pd+sz])};ranges.update({0xb579c:0xb57a6,0xb5888:0xb588b})
allowed=[(base+s,base+ranges[s]) for s in starts]
lib=C.CDLL(str(a.probe));probe=lib.validation_probe;probe.restype=C.c_uint8;probe.argtypes=[C.c_uint,C.c_void_p,C.c_void_p,C.c_size_t,C.c_void_p,C.c_size_t]
def reg(n):return u.reg_read(getattr(X,'UC_X86_REG_'+n.upper()))
def setreg(n,v):u.reg_write(getattr(X,'UC_X86_REG_'+n.upper()),v)
def ret():sp=reg('rsp');setreg('rip',struct.unpack('<Q',u.mem_read(sp,8))[0]);setreg('rsp',sp+8)
def code(emu,pc,size,_):
 global returned,last_pc
 last_pc=pc
 if pc==trap:returned=True;emu.emu_stop();return
 if pc==base+0xfee90:
  ptr=reg('rcx');n=0
  while u.mem_read(ptr+n*2,2)!=b'\0\0':n+=1;assert n<2000
  setreg('rax',n);ret();return
 if pc==base+0x108f80:
  u.mem_write(reg('rcx'),bytes(u.mem_read(reg('rdx'),reg('r8'))));setreg('rax',reg('rcx'));ret();return
 if not any(lo<=pc<hi for lo,hi in allowed):unknown.append(hex(pc));emu.emu_stop()
u.hook_add(U.UC_HOOK_CODE,code)
rng=random.Random(0xb4ea0);rows=[];log=(a.output/'cases.jsonl').open('w',encoding='utf-8')
def check(mode,text,cap1=31,cap2=6,out1=True,out2=True):
 global returned,last_pc,unknown
 data=bytearray(rng.randbytes(0x4000));address=arena+0x100 if text is not None else 0
 if text is not None:
  v=text.encode('utf-16-le')+b'\0\0';data[0x100:0x100+len(v)]=v
 C.memmove(arena,bytes(data),len(data));p1=arena+0x2000 if out1 else 0;p2=arena+0x2400 if out2 else 0
 native_result=probe(mode,address,p1,cap1,p2,cap2);native=C.string_at(arena,0x4000)
 u.mem_write(arena,bytes(data));sp=stack+0x80008;u.mem_write(sp,struct.pack('<Q',trap)+bytes(128))
 for r in ['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:setreg(r,rng.getrandbits(32))
 setreg('rsp',sp);setreg('rcx',address);setreg('eflags',2);setreg('mxcsr',0x1f80)
 if mode==4:
  setreg('rdx',p1);setreg('r8',cap1);setreg('r9',p2);u.mem_write(sp+0x28,struct.pack('<Q',cap2))
 elif mode==6:setreg('rdx',p1);setreg('r8',p2)
 returned=False;last_pc=0;unknown=[];error=None
 try:u.emu_start(base+starts[mode],0,count=100000)
 except Exception as ex:error=repr(ex)
 original_result=reg('rax')&255;original=bytes(u.mem_read(arena,0x4000))
 ok=returned and not unknown and not error and original==native and original_result==native_result
 row=dict(id=len(rows),mode=mode,input=text,cap1=cap1,cap2=cap2,out1=out1,out2=out2,result=native_result,match=ok);rows.append(row);log.write(json.dumps(row,ensure_ascii=False)+'\n')
 if not ok:
  bad=dict(row,original_result=original_result,error=error,unknown=unknown,last_pc=hex(last_pc),different_offsets=[i for i,(x,y) in enumerate(zip(native,original)) if x!=y])
  (a.output/'failure.json').write_text(json.dumps(bad,ensure_ascii=False,indent=2),encoding='utf-8');raise AssertionError(bad)
 if len(rows)%1000==0:print(json.dumps(dict(done=len(rows),mismatches=0)),flush=True)

basic=[None,'','0','1','65535','65536','0001','0.0.0.0','255.255.255.255','256.1.1.1','01.2.3.4','a','A.B','a-b','-a','a-','123','1.2.3.4.','a.','a..b','中文','a_b','a'*63,'a'*64,'a.'+'b'*63]
for mode in [0,1,2,3,4,7]:
 for value in basic:check(mode,value)
for number in list(range(0,66000,17))+[65534,65535,65536,99999,100000]:
 check(1,str(number))
for n in range(1000):
 parts=[str(rng.randrange(300)) for _ in range(4)];parts[n%4]=('0' if n%4==0 else '')+parts[n%4];check(0,'.'.join(parts))
for n in range(1200):
 value=''.join(rng.choice('abcABC012.-_ /中') for _ in range(rng.randrange(90)));check(2,value)
hosts=['a','localhost','127.0.0.1','a-b.test','a.','1.2.3','01.2.3.4','a..b','a'*25,'a'*30,'a'*31,'a:1:2','[::1]','a-','-a','中文']
for n in range(2000):
 value=rng.choice(['','http://','https://','HtTpS://'])+rng.choice(hosts)+rng.choice(['',':1',':80',':65535',':65536',':0',':01',':',':999999'])+rng.choice(['','/path','?x=1','#anchor'])
 value=rng.choice(['',' ','\t'])+value+rng.choice(['',' ','\t'])
 check(3,value);check(4,value,rng.choice([0,1,2,8,16,31,64]),rng.choice([0,1,2,5,6,8]),n%19!=0,n%7!=0)
for n in range(1800):
 x=rng.choice([0,99,100,1024,1920,3840,9999,10000,rng.randrange(12000)]);y=rng.choice([0,99,100,768,1080,2160,9999,10000,rng.randrange(12000)])
 value=rng.choice(['',' abc ','000'])+str(x)+rng.choice(['x',' X ','/',' ','abc',''])+str(y)+rng.choice(['',' end','+7'])
 check(5,value);check(6,value,out1=n%3!=0,out2=n%5!=0)
for value in ['', '1920x1080','100x100','100x150','100x151','400x100','401x100','9999x9999','10000x9999','100x10000']:
 check(5,value);check(6,value)
log.close();src=pathlib.Path(__file__).parent
report=dict(status='PASS',cases=len(rows),mismatches=0,by_mode={str(i):sum(r['mode']==i for r in rows) for i in range(8)},execution_vm=socket.gethostname(),utc=datetime.datetime.now(datetime.timezone.utc).isoformat(),image_sha256=sha,probe_sha256=hashlib.sha256(a.probe.read_bytes()).hexdigest(),source_identity={p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in src.iterdir() if p.is_file()},original_bodies_executed=True,output_side_effects_compared=True,boundaries=['wcslen','memcpy'],authorization_not_removed_here=True,whole_application=False)
(a.output/'verification-local-validation.json').write_text(json.dumps(report,indent=2),encoding='utf-8');print(json.dumps(report),flush=True)
