"""Native EB2 CPU comparison: retained target gates, key order, full owner."""
from pathlib import Path
import argparse,ctypes as C,hashlib,json,random,socket,struct,time
assert socket.gethostname().upper()=='PC-20260922EB2'
p=argparse.ArgumentParser()
for name in ['image','probe','output']:p.add_argument('--'+name,type=Path,required=True)
p.add_argument('--count',type=int,default=4096);p.add_argument('--start',type=int,default=0)
a=p.parse_args();a.output.mkdir(exist_ok=False);raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
lib=C.CDLL(str(a.probe));probe=lib.retained_target_probe
probe.argtypes=[C.c_void_p,C.c_void_p,C.c_void_p,C.c_uint];probe.restype=C.c_uint
schema=lib.retained_target_schema;schema.argtypes=[C.c_void_p];schema.restype=C.c_uint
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
for endpoint in [0x63186,0x65f7a]:
 code=b'\xb8'+struct.pack('<I',endpoint)+b'\x48\x83\xc4\x20\xc3';C.memmove(B+endpoint,code,len(code))
old=C.c_uint32();assert k.VirtualProtect(B+0x1000,0x10a000,0x20,C.byref(old))
special=[0,0x80000000,1,0x80000001,0x7fffff,0x800000,0x7f7fffff,0xff7fffff,0x7f800000,0xff800000,0x7fc12345,0x7f812345]
def make(n):
 rng=random.Random(0x62ed1000+n);v=bytearray(rng.randbytes(packet_size))
 def w(r,fmt,*values):write(v,B+r,fmt,*values)
 w(0x291b97,'<B',n%37==0);w(0x2a542d,'<B',n%41!=0);w(0x28769d,'<B',n%43==0);w(0x2e8204,'<B',n%47==0)
 w(0x20adb0,'<b',[-128,-2,-1,0,1,2,3,4,127][n%9])
 for r,ptr in [(0x2c77f8,P),(0x2c7800,P+0x1000),(0x2a6fe8,P)]:w(r,'<Q',ptr if rng.randrange(3) else 0)
 write(v,P+0x2000,'<Q',P+0x1000 if rng.randrange(3) else 0)
 write(v,P+0x89,'<B',rng.choice([0,1,255]));write(v,P+0x1015,'<B',rng.choice([0,1,255]))
 for r in [0x2c7815,0x2c7816,0x2c3e19,0x2c3e30]:w(r,'<B',rng.choice([0,1,255]))
 w(0x296840,'<Q',rng.choice([0,1,0xffffffffffffffff]));count=rng.choice([-1,0,1,2,5,110]);w(0x2c1df0,'<i',count)
 selected=rng.choice([0,1,2,4,109,255]);w(0x2c7814,'<B',selected)
 for i in range(110):
  w(0x2c1710+i*16,'<B',i)
  if (n//9)%3==0:w(0x2c1714+i*16,'<3I',*[rng.choice(special) for _ in range(3)])
  else:w(0x2c1714+i*16,'<3f',*[rng.uniform(-1e8,1e8) for _ in range(3)])
 for r in [0x2a64b0,0x2a64b4]:w(r,'<I',rng.choice([0,1,0x7fffffff,0x80000000,0xffffffff,rng.getrandbits(32)]))
 for i,r in enumerate([0x2a6198,0x2a619c,0x2a619e]):w(r,'<h',[-32768,-1,0,1,65,253,254,255,256,32767][(n//9+i)%10] if n%7==0 else i+1)
 if n%2==0:
  write(v,B+0x5eafd0,'<192s',bytes(192));write(v,B+0x5eb0d0,'<64s',bytes(64))
  asyncs=[0]*256
  for i in [1,2,3,0x51,0x45]:asyncs[i]=-32768 if rng.randrange(2) else 0
 else:asyncs=[rng.choice([-32768,-1,0,1,32767]) for _ in range(256)]
 write(v,P+0x2100,'<256h',*asyncs)
 return v
rows=[];failures=[];routes={};kinds={};key_count=0;started=time.monotonic()
for n in range(a.start,a.start+a.count):
 data=make(n);left=C.create_string_buffer(bytes(data));right=C.create_string_buffer(bytes(data));le=(C.c_int32*32)();re=(C.c_int32*32)()
 csr=[0x1f80,0x3f80,0x5f80,0x7f80,0x9fc0][n%5]
 lc=probe(left,le,image,csr);rc=probe(right,re,None,csr);expected,actual=left.raw[:packet_size],right.raw[:packet_size]
 ls,rs=list(le[1:1+le[0]]),list(re[1:1+re[0]]);ok=expected==actual and lc==rc and ls==rs
 route=read(expected,P+0x2400,'<I');kind=read(expected,B+0x20adb0,'<b');routes[hex(route)]=routes.get(hex(route),0)+1;kinds[kind]=kinds.get(kind,0)+1;key_count+=len(ls)
 rows.append({'id':n,'match':ok,'route':hex(route),'kind':kind,'keys':ls,'mxcsr':lc})
 if not ok:
  differences=[{'address':hex(address),'original':expected[off:off+size].hex(),'recovered':actual[off:off+size].hex()} for address,size,off in fields if expected[off:off+size]!=actual[off:off+size]]
  failures.append({'id':n,'original_csr':lc,'recovered_csr':rc,'keys_original':ls,'keys_recovered':rs,'fields':differences})
  for name,value in [('input',data),('original',expected),('recovered',actual)]:(a.output/('failed-'+name+'.bin')).write_bytes(value)
  break
k.VirtualFree(image,0,0x8000)
result={'status':'PASS' if not failures and len(rows)==a.count else 'FAIL','cases':len(rows),'start':a.start,'mismatches':len(failures),'routes':routes,'kinds':kinds,'key_calls':key_count,
        'original_ranges':['62ED1..63186','65F37..65F7A'],'native_original_EAFEC':True,'api_boundary':'deterministic GetAsyncKeyState values/order','whole_application':False,
        'mxcsr_flags_compared':True,'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'seconds':time.monotonic()-started,
        'source_identity':{name:hashlib.sha256((Path(__file__).parent/name).read_bytes()).hexdigest() for name in ['retained_target.hpp','retained_target.cpp','retained_target_probe.cpp','verify_retained_target.py']}}
for name,value in [('result.json',result),('rows.json',rows),('failures.json',failures),('schema.json',fields)]:(a.output/name).write_text(json.dumps(value,indent=2)+'\n',encoding='utf-8')
print(json.dumps(result));print(json.dumps(failures));raise SystemExit(bool(failures))
