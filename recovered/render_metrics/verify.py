"""EB2 differential test: original A461C metric blocks and A873C lookup.
Only already-existing font groups are supplied in this bounded differential;
the real-font rebuild consumer separately covers creating missing groups.
"""
import argparse,ctypes as C,datetime,hashlib,json,pathlib,random,socket,struct,sys
assert socket.gethostname().upper()=='PC-20260922EB2'
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for name in ['image','probe','output']:p.add_argument('--'+name,type=pathlib.Path,required=True)
a=p.parse_args();a.output.mkdir(exist_ok=False)
raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
base,arena,stack=0x140000000,0x7e000000000,0x7f000000000
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
for address,size in [(base,(len(raw)+4095)&~4095),(arena,0x10000),(stack,0x100000)]:u.mem_map(address,size)
u.mem_write(base,raw)
allowed=[(0xa4b64,0xa4c5a),(0xa4c72,0xa4cfc),(0xa873c,0xa87d9),(0xa66f4,0xa6702)]
def reg(n):return u.reg_read(getattr(X,'UC_X86_REG_'+n.upper()))
def setreg(n,v):u.reg_write(getattr(X,'UC_X86_REG_'+n.upper()),v)
done=False;calls=[];unknown=[];stop=0
def hook(uc,pc,size,_):
 global done
 rva=pc-base
 if rva==stop:done=True;uc.emu_stop();return
 if rva==0xa873c:
  assert reg('edx')==0
  calls.append(reg('xmm0')&0xffffffff)
 if not any(lo<=rva<hi for lo,hi in allowed):unknown.append(hex(rva));uc.emu_stop()
u.hook_add(U.UC_HOOK_CODE,hook)
def run(start,end):
 global done,stop
 done=False;stop=end;u.emu_start(base+start,0,count=10000)
 assert done and not unknown,(hex(reg('rip')),unknown)
def original(mode,rect,initial,groups,csr):
 global calls,unknown
 calls=[];unknown=[]
 for n in ['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:setreg(n,0)
 for i in range(16):setreg('xmm'+str(i),0)
 setreg('rsp',stack+0x80000);setreg('mxcsr',csr);setreg('eflags',0x202)
 setreg('xmm10',struct.unpack('<I',struct.pack('<f',1440.0))[0])
 u.mem_write(base+0x2e8794,rect);u.mem_write(base+0x2e8e68,initial)
 u.mem_write(base+0x2e7f30,struct.pack('<Q',arena));u.mem_write(arena,groups)
 u.mem_write(base+0x2e81f0,b'\0')
 if mode!=1:run(0xa4b64,0xa4c5a)
 if mode!=0:run(0xa4c72,0xa4cfc)
 return bytes(u.mem_read(base+0x2e8e68,56)),bytes(u.mem_read(arena,len(groups))),list(calls)
lib=C.CDLL(str(a.probe));probe=lib.metrics_probe;probe.argtypes=[C.c_uint,C.c_void_p,C.c_void_p,C.c_void_p,C.c_uint];probe.restype=C.c_int
def native(mode,rect,initial,groups,csr):
 r=C.create_string_buffer(rect);s=C.create_string_buffer(initial);g=C.create_string_buffer(groups)
 assert probe(mode,r,s,g,csr)==0
 return s.raw[:56],g.raw[:len(groups)]
rng=random.Random(0x4b644c72);rows=[];failures=[];compared=0
def bits(f):return struct.unpack('<I',struct.pack('<f',f))[0]
def table(sizes,ascenders):
 b=bytearray(512*96)
 for size,ascender in zip(sizes,ascenders):
  index=(size^(size>>16))&511
  while b[index*96+4] and struct.unpack_from('<I',b,index*96)[0]!=size:index=(index+1)&511
  off=index*96
  if not b[off+4]:
   b[off:off+96]=rng.randbytes(96);struct.pack_into('<I',b,off,size);b[off+4]=1;struct.pack_into('<I',b,off+80,ascender)
 return bytes(b)
def finish():
 report={'status':'FAIL' if failures else 'PASS','cases':len(rows),'mismatches':len(failures),'modes':{str(i):sum(r['mode']==i for r in rows) for i in range(3)},'original_font_lookups':sum(r['lookups'] for r in rows),'compared_bytes':compared,'execution_vm':socket.gethostname(),'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'source_identity':{p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in pathlib.Path(__file__).parent.iterdir() if p.is_file()},'original_inline_regions':['A4B64..A4C5A','A4C72..A4CFC'],'original_font_lookup_and_ceiling_executed':True,'font_group_inputs':'Prepopulated real 512-entry layout, no mocked lookup','boundaries':[],'floating_exception_status_compared':False,'whole_application':False}
 for name,value in [('runs.json',rows),('failures.json',failures),('verification-render-metrics.json',report)]:
  (a.output/name).write_text(json.dumps(value,indent=2)+'\n',encoding='utf-8',newline='\n')
 print(json.dumps(report),flush=True)
def check(mode,rect,initial,ascenders,csr,label):
 global compared
 packed=struct.pack('<4i',*rect)
 if mode==2:pre=native(0,packed,initial,bytes(512*96),csr)[0]
 else:pre=initial
 sizes=struct.unpack_from('<4I',pre,24)
 groups=table(sizes,ascenders) if mode else bytes(512*96)
 expected,expected_groups,calls=original(mode,packed,initial,groups,csr)
 actual,actual_groups=native(mode,packed,initial,groups,csr)
 ok=actual==expected and actual_groups==expected_groups and calls==([] if not mode else list(sizes))
 rows.append({'id':label,'mode':mode,'mxcsr':csr,'match':ok,'lookups':len(calls)});compared+=56+len(groups)
 if not ok:
  failures.append({'id':label,'mode':mode,'rectangle':rect,'mxcsr':csr,'initial':initial.hex(),'expected':expected.hex(),'actual':actual.hex(),'groups_equal':actual_groups==expected_groups,'calls':calls,'expected_calls':list(sizes)})
  if len(failures)>=4:finish();raise SystemExit(1)
edges=[-2147483648,-16777217,-1441,-1,0,1,1079,1080,1439,1440,1441,2160,2880,4320,16777215,16777216,16777217,2147483647]
for modebits in [0,0x2000,0x4000,0x6000]:
 csr=0x9fc0|modebits
 for i in range(420):
  if i<324:
   h=edges[i//18];w=edges[i%18];rect=[0,0,w,h]
  else:rect=[C.c_int32(rng.getrandbits(32)).value for _ in range(4)]
  check(0,rect,rng.randbytes(56),[],csr,f'dimensions-{modebits}-{i}')
ascender_bits=[bits(x) for x in [-32.75,-1.5,-1.0,-0.1,-0.0,0,0.1,1.0,1.5,9.1,12.1,20.0,27.5,1440.25,16777216.0]]+[1,0x80000001,0x007fffff,0x7f800000,0xff800000,0x7fc01234,0xffc01234]
for i in range(512):
 state=bytearray(rng.randbytes(56));sizes=[10.0,12.0,15.0,20.0] if i%2 else [float(rng.randrange(1,512)) for _ in range(4)]
 struct.pack_into('<4f',state,24,*sizes);asc=[ascender_bits[(i+k)%len(ascender_bits)] for k in range(4)]
 check(1,[0,0,0,0],bytes(state),asc,0x1f80|(i%4)*0x2000|((i//4)%2)*0x8040,'font-heights-'+str(i))
for i in range(256):
 rect=[rng.randrange(-3840,3840),rng.randrange(-2160,2160),rng.randrange(-3840,7680),rng.randrange(-2160,8640)]
 check(2,rect,rng.randbytes(56),[bits(rng.uniform(0,512)) for _ in range(4)],0x9fc0,'combined-'+str(i))
finish()
if failures:raise SystemExit(1)
