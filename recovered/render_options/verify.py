"""EB2-only differential test of the original display-option commit segment.

Executes A57A5..A59AA and A64E1..A6544, including original B57A8 parsing.
Only UTF-16 CRT calls and registry writes are explicit external boundaries.
This is not whole-application or physical-display acceptance.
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
base,stack=0x140000000,0x7f000000000
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
u.mem_map(base,(len(raw)+4095)&~4095);u.mem_write(base,raw);u.mem_map(stack,0x100000)
allowed=[(0xa57a5,0xa59aa),(0xa64e1,0xa6544),(0xb57a8,0xb5888)]
regions=[(0x2e8680,104),(0x2e8788,32),(0x5e8ee0,16)]
events=[];returned=False;rebuild=False;unknown=[]
def reg(name):return u.reg_read(getattr(X,'UC_X86_REG_'+name.upper()))
def setreg(name,value):u.reg_write(getattr(X,'UC_X86_REG_'+name.upper()),value)
def ret(value=0):
 sp=reg('rsp');dest=struct.unpack('<Q',u.mem_read(sp,8))[0]
 setreg('rax',value&0xffffffffffffffff);setreg('rsp',sp+8);setreg('rip',dest)
def wide(address):
 values=[]
 for i in range(128):
  value=struct.unpack('<H',u.mem_read(address+2*i,2))[0]
  if not value:return values
  values.append(value)
 raise AssertionError('Unterminated UTF-16 input')
def code(uc,pc,size,_):
 global returned,rebuild
 rva=pc-base
 if rva in [0xa59aa,0xa46e3]:returned=True;rebuild=rva==0xa46e3;uc.emu_stop();return
 if rva==0xb2654:
  name=bytes(uc.mem_read(reg('rcx'),96)).split(b'\0')[0].decode('ascii')
  events.append('registry:'+name+':'+bytes(uc.mem_read(reg('rdx'),reg('r8')&0xffffffff)).hex());ret(1);return
 if rva==0xff2b0:
  left,right=wide(reg('rcx')),wide(reg('rdx'));ret((left>right)-(left<right));return
 if rva==0xff2f0:
  dest=reg('rcx');data=wide(reg('rdx'))+[0];uc.mem_write(dest,struct.pack('<'+'H'*len(data),*data));ret(dest);return
 if rva==0xfee90:ret(len(wide(reg('rcx'))));return
 if not any(lo<=rva<hi for lo,hi in allowed):unknown.append(hex(rva));uc.emu_stop()
u.hook_add(U.UC_HOOK_CODE,code)
def original(binary):
 global events,returned,rebuild,unknown
 at=0
 for rva,size in regions:u.mem_write(base+rva,binary[at:at+size]);at+=size
 events=[];returned=False;rebuild=False;unknown=[]
 for r in ['rax','rbx','rcx','rdx','r8','r9','r10','r11','r14','r15','rbp']:setreg(r,0)
 width,height=struct.unpack_from('<ii',binary,152)
 setreg('esi',width&0xffffffff);setreg('edi',height&0xffffffff);setreg('r12',1);setreg('r13',0)
 setreg('rsp',stack+0x90000);setreg('eflags',0x202);setreg('mxcsr',0x1f80)
 u.emu_start(base+0xa57a5,0,count=10000)
 assert returned and not unknown,(returned,unknown,hex(reg('rip')))
 return {'bytes':b''.join(bytes(u.mem_read(base+rva,n)) for rva,n in regions).hex(),'rebuild':rebuild,'events':events.copy()}
lib=C.CDLL(str(a.probe));probe=lib.render_options_probe
probe.argtypes=[C.c_void_p,C.c_size_t,C.c_void_p,C.c_size_t];probe.restype=C.c_int
out=C.create_string_buffer(32768);rng=random.Random(0x524f5054);rows=[];failures=[]
def setvalue(binary,offset,fmt,value):struct.pack_into('<'+fmt,binary,offset,value)
def text(binary,offset,value):
 data=value.encode('utf-16-le')+b'\0\0';assert len(data)<=22
 binary[offset:offset+len(data)]=data
def initial():
 b=bytearray(rng.randbytes(160));text(b,8,'1920x1080');text(b,30,'1920x1080')
 for off in [6,7,60,61,62,63,64,65,70,71,144]:b[off]=0
 for off,value in [(52,1920),(54,1080),(66,60),(68,60),(112,0),(114,0)]:setvalue(b,off,'H',value)
 setvalue(b,56,'I',0x3f800000);setvalue(b,132,'I',60);setvalue(b,136,'I',0)
 setvalue(b,152,'i',1920);setvalue(b,156,'i',1080)
 return b
def check(b,case_id):
 binary=bytes(b);buf=C.create_string_buffer(binary);status=probe(buf,len(binary),out,len(out));assert status==0,(case_id,status)
 actual=json.loads(out.value);expected=original(binary);ok=actual==expected
 rows.append({'id':case_id,'match':ok,'rebuild':expected['rebuild'],'events':len(expected['events'])})
 if not ok:
  failures.append({'id':case_id,'expected':expected,'actual':actual});(a.output/(case_id+'.bin')).write_bytes(binary)
  if len(failures)>=12:finish();raise AssertionError('Twelve differential mismatches')
def finish():
 report={'status':'FAIL' if failures else 'PASS','cases':len(rows),'mismatches':len(failures),'events':sum(r['events'] for r in rows),'rebuild_cases':sum(r['rebuild'] for r in rows),'bytes_compared':152*len(rows),'execution_vm':socket.gethostname(),'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'source_identity':{p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in pathlib.Path(__file__).parent.iterdir() if p.is_file()},'original_inline_regions':['A57A5..A59AA','A64E1..A6544'],'original_resolution_parser_executed':True,'boundaries':['UTF-16 strcmp/strcpy/strlen','registry write'],'whole_application':False}
 for name,value in [('runs.json',rows),('failures.json',failures),('verification-render-options.json',report)]:
  (a.output/name).write_text(json.dumps(value,indent=2)+'\n',encoding='utf-8',newline='\n')
 print(json.dumps(report),flush=True)
for s in ['', '1920x1080','1280x720','100x100','9999x9999','99x100','100x99','10000x100','100x10000','400x100','401x100','100x150','100x151','800 600','0800x0600','800xx600','800x600!','1080x1920','1234567890','-800x600','8\uff110x600']:
 for enabled in [0,1,2,255]:
  b=initial();text(b,8,s);b[6]=enabled;check(b,'resolution-'+str(len(rows)))
for mask in range(256):
 b=initial()
 for bit,off in enumerate([60,61,62,63,64,65,70,71]):b[off]=(mask>>bit)&1
 b[6]=1;setvalue(b,112,'H',mask&3);setvalue(b,114,'H',(mask>>2)&3)
 setvalue(b,68,'H',120);b[144]=1;check(b,'priority-'+str(mask))
for current in [0,1,59,60,61,32767,32768,65535]:
 for edit in [0,1,59,60,61,32767,32768,65535]:
  for minimum in [0,60,32767,32768,65535,0x1234003c]:
   b=initial();setvalue(b,66,'H',current);setvalue(b,68,'H',edit);setvalue(b,132,'I',minimum);check(b,'fps-'+str(len(rows)))
for seed in range(512):
 b=initial();b[6]=rng.choice([0,1,2,127,128,255]);b[7]=rng.randrange(256)
 for off in [60,61,62,63,64,65,70,71,144]:b[off]=rng.choice([0,1,2,127,128,255])
 for off in [112,114]:setvalue(b,off,'H',rng.randrange(65536))
 setvalue(b,136,'I',rng.choice([0,1,2,0x80000000,0xffffffff]));check(b,'raw-bytes-'+str(seed))
for super_current in [0,1,2,0x80000000,0xffffffff]:
 for super_edit in [0,1,2,127,128,255]:
  b=initial();setvalue(b,136,'I',super_current);b[144]=super_edit;check(b,'optimization-'+str(len(rows)))
for width,height in [(1920,1080),(1480,850),(1,1),(0,1080),(1920,0),(0,0),(-1,1080),(1920,-1),(2147483647,-2147483648)]:
 for cw,ch in [(0,0),(1,1),(1920,1080),(32767,32768),(65535,65535)]:
  b=initial();text(b,8,'invalid');b[6]=b[7]=1
  for off,fmt,val in [(52,'H',cw),(54,'H',ch),(152,'i',width),(156,'i',height)]:setvalue(b,off,fmt,val)
  check(b,'ratio-'+str(len(rows)))
finish()
if failures:raise SystemExit(1)
