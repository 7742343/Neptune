"""Original66DD4..6715C output controls versus source, EB2."""
from pathlib import Path
import argparse,ctypes as C,hashlib,json,random,socket,struct,time
assert socket.gethostname().upper()=='PC-20260922EB2'
p=argparse.ArgumentParser()
for name in ['image','probe','output']:p.add_argument('--'+name,type=Path,required=True)
p.add_argument('--count',type=int,default=128);p.add_argument('--start',type=int,default=0)
a=p.parse_args();a.output.mkdir(exist_ok=False);raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
lib=C.CDLL(str(a.probe));probe=lib.output_controls_probe;probe.argtypes=[C.c_void_p,C.c_void_p,C.c_uint];probe.restype=C.c_uint
schema=lib.output_controls_schema;schema.argtypes=[C.c_void_p];schema.restype=C.c_uint
values=(C.c_uint64*256)();number=schema(values);fields=[tuple(values[i*3:i*3+3]) for i in range(number)]
packet_size=max(off+size for _,size,off in fields);B,P=0x140000000,0x7e000000000
def offset(address):
 for begin,size,off in fields:
  if begin<=address<begin+size:return off+address-begin
 raise KeyError(hex(address))
def write(v,address,fmt,*values):struct.pack_into(fmt,v,offset(address),*values)
def read(v,address,fmt):return struct.unpack_from(fmt,v,offset(address))[0]
k=C.WinDLL('kernel32',use_last_error=True)
k.VirtualAlloc.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32,C.c_uint32];k.VirtualAlloc.restype=C.c_void_p
k.VirtualProtect.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32,C.POINTER(C.c_uint32)];k.VirtualProtect.restype=C.c_int
k.VirtualFree.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32];k.VirtualFree.restype=C.c_int
image=k.VirtualAlloc(B,len(raw),0x3000,4);assert image==B;C.memmove(image,raw,len(raw))
for endpoint in [0x56386,0x6715c]:
 code=b'\xb8'+struct.pack('<I',endpoint)+bytes.fromhex('48 83 c4 40 c3');C.memmove(B+endpoint,code,len(code))
old=C.c_uint32();assert k.VirtualProtect(B+0x1000,0x10a000,0x20,C.byref(old))
edges=[0,0x80000000,1,0x80000001,0x7fffff,0x800000,0x7f7fffff,0xff7fffff,0x7f800000,0xff800000,0x7fc12345,0x7f812345]
def make(n):
 rng=random.Random(0x66dd4000+n);v=bytearray(rng.randbytes(packet_size))
 def w(r,fmt,*args):write(v,B+r,fmt,*args)
 def q(r,fmt,*args):write(v,P+r,fmt,*args)
 now=10000+n
 w(0x2876b0,'<q',now);w(0x2ca4f0,'<q',now-rng.choice([-10,0,1,20,30,300,1000]));w(0x2ca4f8,'<q',rng.choice([-1,0,20,30,300]))
 w(0x2a7648,'<q',now-rng.choice([0,299,300,301,400]));w(0x5ea9e0,'<I',rng.getrandbits(32))
 for r in [0x2a66c0,0x2a655b,0x2a7581,0x2a7626,0x2a7627,0x2a7644,0x2a7645,0x2a7646,0x2a7647,0x2ca4e9,0x2ca4ea,0x2ca4eb,0x2ca4ec,0x2ca4ed]:w(r,'<B',rng.choice([0,0,1,255]))
 for r in [0x2a60f6,0x2a6104,0x2a6106]:w(r,'<h',rng.choice([0,1,2,3,32,70,255]))
 w(0x2a66dc,'<f',rng.choice([0,1,.7,1.1]));w(0x2a75b4,'<2i',rng.choice([0,0,-65537,1,65536]),rng.choice([0,0,1,-1,65537]))
 q(0x7c,'<3I',rng.choice([0,1,1,2]),0,0xffffffff)
 q(0x100,'<2B',n%2,0);q(0x104,'<3I',0,n%3,0);q(0x200,'<I',0)
 w(0x5eafd0,'<192s',bytes(192));w(0x5eb0d0,'<64s',bytes(64));q(0x300,'<256h',*[rng.choice([-32768,0,1]) for _ in range(256)])
 mode=n%16
 if 3<=mode<=11:
  for r in [0x2a7626,0x2a7627,0x2a7644,0x2a7645,0x2a7646,0x2a7647,0x2ca4e9,0x2ca4ea,0x2ca4eb,0x2ca4ec,0x2ca4ed]:w(r,'<B',0)
  q(0x7c,'<I',1);w(0x2ca4f0,'<q',now-100);w(0x2ca4f8,'<q',20);w(0x2a75b4,'<2i',0,0)
  if mode==3:w(0x2a75b4,'<2i',-65537,65537)
  if mode in [4,5]:w(0x2a7645,'<B',1);w(0x2ca4e9,'<B',int(mode==5))
  if 6<=mode<=10:
   w(0x2a7647,'<B',1)
   for step,r in enumerate([0x2ca4ea,0x2ca4eb,0x2ca4ec,0x2ca4ed]):w(r,'<B',int(mode>6+step))
  if mode==11:
   q(0x100,'<B',0);w(0x2a7644,'<B',1);w(0x2a7648,'<q',now-301);w(0x2a66c0,'<B',1);w(0x2a66dc,'<f',1)
 if n>=128 and n%5==0:w(0x2a66dc,'<I',rng.choice(edges))
 if n>=128 and n%17==0:w(rng.choice([0x2876b0,0x2ca4f0,0x2ca4f8,0x2a7648]),'<Q',rng.choice([0,1,0x7fffffffffffffff,0x8000000000000000,0xffffffffffffffff]))
 return v
rows=[];failures=[];started=time.monotonic();operations=0;key_calls=0;driver_calls=0;pending_updates=0;full_csr=0;routes={};event_types={}
for n in range(a.start,a.start+a.count):
 data=make(n);left=C.create_string_buffer(bytes(data));right=C.create_string_buffer(bytes(data));csr=[0x1f80,0x3f80,0x5f80,0x7f80,0x9fc0][n%5]
 lc=probe(left,image,csr);rc=probe(right,None,csr);expected,actual=left.raw[:packet_size],right.raw[:packet_size];ok=expected==actual and lc==rc;full_csr+=lc==rc
 event_count=read(expected,P+0x10c,'<I');operations+=max(0,event_count-1);key_calls+=read(expected,P+0x200,'<I');driver_calls+=read(expected,P+0x80,'<I')
 for i in range(event_count):
  event=struct.unpack_from('<3I',expected,offset(P+0x110)+i*12);event_types[event[0]]=event_types.get(event[0],0)+1
 route=read(expected,P+0x104,'<I');routes[route]=routes.get(route,0)+1
 pending_updates+=read(data,B+0x2a75b4,'<i')!=read(expected,B+0x2a75b4,'<i')
 rows.append({'id':n,'match':ok,'csr':[lc,rc],'events':event_count,'keys':read(expected,P+0x200,'<I'),'route':hex(route)})
 if not ok:
  failures.append({'id':n,'csr':[lc,rc],'fields':[{'address':hex(addr),'size':size,'differences':[{'offset':i,'original':expected[off+i:off+min(size,i+4)].hex(),'recovered':actual[off+i:off+min(size,i+4)].hex()} for i in range(0,size,4) if expected[off+i:off+min(size,i+4)]!=actual[off+i:off+min(size,i+4)]][:12]} for addr,size,off in fields if expected[off:off+size]!=actual[off:off+size]]})
  for label,value in [('input',data),('original',expected),('recovered',actual)]:(a.output/('failed-'+label+'.bin')).write_bytes(value)
  break
k.VirtualFree(image,0,0x8000)
result={'status':'PASS' if not failures and len(rows)==a.count else 'FAIL','cases':len(rows),'start':a.start,'mismatches':len(failures),'full_packet':True,'full_packet_and_mxcsr':full_csr==len(rows),'full_mxcsr_cases':full_csr,'mxcsr_policy':'full MXCSR','operations':operations,'keys':key_calls,'driver_calls':driver_calls,'pending_updates':pending_updates,'routes':routes,'event_types':event_types,'original_range':'66DD4..6715C with56386 exit','whole_application':False,'seconds':time.monotonic()-started,'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'source_identity':{name:hashlib.sha256((Path(__file__).parent/name).read_bytes()).hexdigest() for name in ['output_controls.hpp','output_controls.cpp','output_controls_probe.cpp','verify_output_controls.py']}}
for name,value in [('result.json',result),('rows.json',rows),('failures.json',failures),('schema.json',fields)]:(a.output/name).write_text(json.dumps(value,indent=2)+'\n',encoding='utf-8')
print(json.dumps(result),flush=True);print(json.dumps(failures),flush=True);raise SystemExit(result['status']!='PASS')
