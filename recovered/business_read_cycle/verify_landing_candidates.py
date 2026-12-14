"""Native original versus source sampling/ranking/selection callbacks, EB2."""
from pathlib import Path
import argparse,ctypes as C,hashlib,json,random,socket,struct,time
assert socket.gethostname().upper()=='PC-20260922EB2'
p=argparse.ArgumentParser()
for name in ['image','probe','output']:p.add_argument('--'+name,type=Path,required=True)
p.add_argument('--count',type=int,default=4096);p.add_argument('--start',type=int,default=0);p.add_argument('--mode',type=int,required=True)
a=p.parse_args();a.output.mkdir(exist_ok=False);raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
lib=C.CDLL(str(a.probe));probe=lib.landing_candidates_probe;probe.argtypes=[C.c_uint,C.c_void_p,C.c_void_p,C.c_uint];probe.restype=C.c_uint
schema=lib.landing_candidates_schema;schema.argtypes=[C.c_void_p];schema.restype=C.c_uint
values=(C.c_uint64*128)();number=schema(values);fields=[tuple(values[i*3:i*3+3]) for i in range(number)]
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
for endpoint in [0x63fcf,0x64a34]:
 code=b'\x48\x83\xc4\x20\xc3';C.memmove(B+endpoint,code,len(code))
old=C.c_uint32();assert k.VirtualProtect(B+0x1000,0x10a000,0x20,C.byref(old))
edges=[0,0x80000000,1,0x80000001,0x7fffff,0x800000,0x7f7fffff,0xff7fffff,0x7f800000,0xff800000,0x7fc12345,0x7f812345]
def make(n):
 rng=random.Random(0x63e6a000+a.mode*100000+n);v=bytearray(rng.randbytes(packet_size))
 def w(r,fmt,*vals):write(v,B+r,fmt,*vals)
 write(v,P,'<3f',*[rng.uniform(-1e5,1e5) for _ in range(3)]);write(v,P+0x10,'<2f',rng.choice([0,100,500,2000]),6.2831855)
 write(v,P+0x20,'<4f',1,.8,.25,rng.choice([0,1,100,10000]));write(v,P+0x30,'<f',rng.choice([-1e6,0,1,10000]))
 write(v,P+0x34,'<2f',rng.choice([44.99,45,50,65,85,85.01,-1,0,100]),rng.uniform(0,20))
 for i in range(101):
  for r in [0x2c8830,0x2c9450]:w(r+i*12,'<3f',*[rng.uniform(-1000,1000) for _ in range(3)])
  for r in [0x2c8cf0,0x2c8d60,0x2c9ab0,0x2c9b20]:w(r+i,'<B',rng.choice([0,1,255]) if n%7 else 0)
  w(0x2c9910+i*4,'<f',rng.uniform(0,1500));w(0x2c92b0+i*4,'<f',rng.uniform(0,1))
 if n>=128 and n%3==0:
  #57009/57011 writes immutable177A88 to rbp+A0. FLT_MAX there is not a
  #reachable application input; retain the earlier adversarial failure.
  if a.mode==0:address=rng.choice([P,P+4,P+8,P+0x10])
  elif a.mode==1:address=rng.choice([B+0x2c8830+12*(n%101),B+0x2c9450+12*(n%101),B+0x2c9910+4*(n%101),P+0x20,P+0x24,P+0x28,P+0x2c,P+0x30])
  else:address=P+0x34
  write(v,address,'<I',rng.choice(edges))
 if a.mode==1 and n%17==0:
  for i in range(101):w(0x2c8830+i*12,'<3f',i*50,0,0);w(0x2c9450+i*12,'<3f',0,0,0);w(0x2c9b20+i,'<B',1);w(0x2c8cf0+i,'<B',1)
 return v
rows=[];failures=[];started=time.monotonic()
for n in range(a.start,a.start+a.count):
 data=make(n);left=C.create_string_buffer(bytes(data));right=C.create_string_buffer(bytes(data));csr=[0x1f80,0x3f80,0x5f80,0x7f80,0x9fc0][n%5]
 lc=probe(a.mode,left,image,csr);rc=probe(a.mode,right,None,csr);expected,actual=left.raw[:packet_size],right.raw[:packet_size];ok=expected==actual and lc==rc
 rows.append({'id':n,'match':ok,'csr':lc,'selected':read(expected,B+0x2c9b94,'<i')})
 if not ok:
  failures.append({'id':n,'csr':[lc,rc],'fields':[{'address':hex(addr),'size':size,'differences':[{'offset':i,'original':expected[off+i:off+i+4].hex(),'recovered':actual[off+i:off+i+4].hex()} for i in range(0,size,4) if expected[off+i:off+i+4]!=actual[off+i:off+i+4]][:10]} for addr,size,off in fields if expected[off:off+size]!=actual[off:off+size]]})
  for name,value in [('input',data),('original',expected),('recovered',actual)]:(a.output/('failed-'+name+'.bin')).write_bytes(value)
  break
k.VirtualFree(image,0,0x8000)
result={'status':'PASS' if not failures and len(rows)==a.count else 'FAIL','mode':a.mode,'cases':len(rows),'start':a.start,'mismatches':len(failures),'full_packet_and_mxcsr':True,'original_ranges':['63E6A..63FCF','64707..64A34','3363C','33664'],'whole_application':False,'seconds':time.monotonic()-started,'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'source_identity':{name:hashlib.sha256((Path(__file__).parent/name).read_bytes()).hexdigest() for name in ['landing_candidates.hpp','landing_candidates.cpp','landing_candidates_probe.cpp','verify_landing_candidates.py']}}
for name,value in [('result.json',result),('rows.json',rows),('failures.json',failures),('schema.json',fields)]:(a.output/name).write_text(json.dumps(value,indent=2)+'\n',encoding='utf-8')
print(json.dumps(result),flush=True);print(json.dumps(failures),flush=True);raise SystemExit(result['status']!='PASS')
