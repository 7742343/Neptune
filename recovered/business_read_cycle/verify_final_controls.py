"""Native EB2 CPU comparison of original final-control gates and input order."""
from pathlib import Path
import argparse,ctypes as C,hashlib,json,random,socket,struct,time
if socket.gethostname().upper()!='PC-20260922EB2':raise SystemExit('Verified EB2 only')
p=argparse.ArgumentParser()
for name in ['image','probe','output']:p.add_argument('--'+name,type=Path,required=True)
p.add_argument('--count',type=int,default=4096);p.add_argument('--start',type=int,default=0)
a=p.parse_args();a.output.mkdir(exist_ok=False);raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
lib=C.CDLL(str(a.probe));probe=lib.final_controls_probe;probe.argtypes=[C.c_void_p,C.c_void_p,C.c_void_p,C.c_uint];probe.restype=C.c_uint
schema=lib.final_controls_schema;schema.argtypes=[C.c_void_p];schema.restype=C.c_uint
triples=(C.c_uint64*128)();number=schema(triples);fields=[tuple(triples[i*3:i*3+3]) for i in range(number)]
packet_size=max(size+off for _,size,off in fields);B,P=0x140000000,0x7e000000000
def offset(address):
 for begin,size,off in fields:
  if begin<=address<begin+size:return off+address-begin
 raise KeyError(hex(address))
def write(v,address,fmt,*args):struct.pack_into(fmt,v,offset(address),*args)
def read(v,address,fmt):return struct.unpack_from(fmt,v,offset(address))[0]
k=C.WinDLL('kernel32',use_last_error=True)
k.VirtualAlloc.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32,C.c_uint32];k.VirtualAlloc.restype=C.c_void_p
k.VirtualProtect.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32,C.POINTER(C.c_uint32)];k.VirtualProtect.restype=C.c_int
k.VirtualFree.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32];k.VirtualFree.restype=C.c_int
image=k.VirtualAlloc(B,len(raw),0x3000,4);assert image==B;C.memmove(image,raw,len(raw))
for endpoint in [0x5e02a,0x62d9f]:
 code=b'\xb8'+struct.pack('<I',endpoint)+b'\x48\x83\xc4\x20\xc3';C.memmove(image+endpoint,code,len(code))
old=C.c_uint32();assert k.VirtualProtect(image+0x1000,0x10a000,0x20,C.byref(old))
def make(n):
 rng=random.Random(0x5dcc3000+n);v=bytearray(rng.randbytes(packet_size))
 def w(r,fmt,*values):write(v,B+r,fmt,*values)
 w(0x291b97,'<B',n%31==0);w(0x2a66c0,'<B',n%29!=0)
 for i in range(3):w(0x2a6559+i,'<B',(n>>i)&1)
 w(0x2a655c,'<B',[0,1,2,10,13,255][n//8%6]);w(0x2a66c3,'<B',n//48%4)
 w(0x2a66ec,'<I',0 if n%11==0 else rng.getrandbits(32));w(0x2a6761,'<B',(n>>4)&1);w(0x2a6762,'<B',(n>>5)&1)
 for r in [0x2a6120,0x2a6121,0x2a6122,0x2a6123,0x2a612e,0x2a612f,0x2a6130,0x2a6131,0x2a6132,0x2a6136,0x2a6137,0x2a6186,0x2a6187,0x2a6188,0x2a6189]:w(r,'<B',rng.choice([0,1,255]))
 keys=[0x2a60fc,0x2a60fe,0x2a6100,0x2a6102,0x2a6104,0x2a6106,0x2a6108,0x2a610a,0x2a610c,0x2a611a,0x2a611c,0x2a611e]
 for i,r in enumerate(keys):w(r,'<h',[-32768,-1,0,1,2,65,127,253,254,255,256,32767][(n+i)%12] if n%3==0 else rng.randrange(1,255))
 for r in [0x2a6114,0x2a6118,0x2a6138,0x2a613a,0x2a613c,0x2a613e]:w(r,'<h',[-32768,-1,0,1,25,100,32767][(n+r)%7] if n%2 else rng.randrange(-32768,32768))
 write(v,P,'<256h',*([0]*256 if n%3==0 else [rng.choice([-32768,-1,0,1,32767]) for _ in range(256)]))
 return v
rows=[];failures=[];started=time.monotonic();routes={};key_count=0;held_count=0
for n in range(a.start,a.start+a.count):
 data=make(n);left=C.create_string_buffer(bytes(data));right=C.create_string_buffer(bytes(data));le=(C.c_int32*32)();re=(C.c_int32*32)()
 csr=[0x1f80,0x3f80,0x5f80,0x7f80,0x9fc0][n%5]
 lc=probe(left,le,image,csr);rc=probe(right,re,None,csr);expected,actual=left.raw[:packet_size],right.raw[:packet_size]
 ls,rs=list(le[1:1+le[0]]),list(re[1:1+re[0]]);ok=expected==actual and lc==rc and ls==rs
 route=read(expected,P+0x1000,'<I');held=read(expected,P+0x1004,'<I');routes[hex(route)]=routes.get(hex(route),0)+1;key_count+=len(ls);held_count+=held
 rows.append({'id':n,'match':ok,'route':hex(route),'held':held,'keys':ls,'mxcsr':lc})
 if not ok:
  differences=[{'address':hex(address),'original':expected[off:off+size].hex(),'recovered':actual[off:off+size].hex()} for address,size,off in fields if expected[off:off+size]!=actual[off:off+size]]
  failures.append({'id':n,'original_csr':lc,'recovered_csr':rc,'keys_original':ls,'keys_recovered':rs,'fields':differences})
  for name,value in [('input',data),('original',expected),('recovered',actual)]:(a.output/('failed-'+name+'.bin')).write_bytes(value)
  break
k.VirtualFree(image,0,0x8000)
result={'status':'PASS' if not failures and len(rows)==a.count else 'FAIL','cases':len(rows),'start':a.start,'mismatches':len(failures),'routes':routes,'key_calls':key_count,'held':held_count,'original_range':'[5DCC3,5E02A)','native_original_EAFEC':True,'api_boundary':'deterministic GetAsyncKeyState values/order','whole_application':False,'mxcsr_flags_compared':True,'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'seconds':time.monotonic()-started,'source_identity':{name:hashlib.sha256((Path(__file__).parent/name).read_bytes()).hexdigest() for name in ['final_controls.hpp','final_controls.cpp','final_controls_probe.cpp','verify_final_controls.py']}}
for name,value in [('result.json',result),('rows.json',rows),('failures.json',failures),('schema.json',fields)]:(a.output/name).write_text(json.dumps(value,indent=2)+'\n',encoding='utf-8')
print(json.dumps(result),flush=True);raise SystemExit(0 if result['status']=='PASS' else 1)
