"""Original66BBF..66DD4 versus recovered crosshair and FOV drawing, EB2 only."""
from pathlib import Path
import argparse,ctypes as C,hashlib,json,random,socket,struct,time
assert socket.gethostname().upper()=='PC-20260922EB2'
p=argparse.ArgumentParser()
for name in ['image','probe','output']:p.add_argument('--'+name,type=Path,required=True)
p.add_argument('--count',type=int,default=128);p.add_argument('--start',type=int,default=0)
a=p.parse_args();a.output.mkdir(exist_ok=False);raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
lib=C.CDLL(str(a.probe));probe=lib.output_marks_probe;probe.argtypes=[C.c_void_p,C.c_void_p,C.c_uint];probe.restype=C.c_uint
schema=lib.output_marks_schema;schema.argtypes=[C.c_void_p];schema.restype=C.c_uint
triples=(C.c_uint64*128)();number=schema(triples);fields=[tuple(triples[i*3:i*3+3]) for i in range(number)]
size=max(off+n for _,n,off in fields);B,P=0x140000000,0x7e000000000
def offset(address):
 for addr,n,off in fields:
  if addr<=address<addr+n:return off+address-addr
 raise KeyError(hex(address))
def write(data,address,fmt,*values):struct.pack_into(fmt,data,offset(address),*values)
k=C.WinDLL('kernel32',use_last_error=True)
k.VirtualAlloc.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32,C.c_uint32];k.VirtualAlloc.restype=C.c_void_p
k.VirtualProtect.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32,C.POINTER(C.c_uint32)];k.VirtualProtect.restype=C.c_int
k.VirtualFree.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32];k.VirtualFree.restype=C.c_int
image=k.VirtualAlloc(B,len(raw),0x3000,4);assert image==B;C.memmove(image,raw,len(raw))
C.memmove(image+0x66dd4,b'\x48\x83\xc4\x40\xc3',5)
old=C.c_uint32();assert k.VirtualProtect(image+0x1000,0x10a000,0x20,C.byref(old))
edges=[0,0x80000000,1,0x80000001,0x7fffff,0x800000,0x7f7fffff,0xff7fffff,0x7f800000,0xff800000,0x7fc12345,0x7f812345]
def make(n):
 rng=random.Random(0x66bbf000+n);v=bytearray(rng.randbytes(size))
 def w(r,fmt,*args):write(v,B+r,fmt,*args)
 def q(r,fmt,*args):write(v,P+r,fmt,*args)
 for r in [0x2a60e4,0x2a60ea,0x2a66c0,0x2a6558,0x2a6559]:w(r,'<B',rng.choice([0,1,1,255]))
 for r in [0x28769d,0x287687]:w(r,'<B',rng.choice([0,0,0,1,255]))
 w(0x2a66dc,'<f',rng.choice([0,0,1,-1]));w(0x2a6fe0,'<Q',P+0x1000)
 w(0x2a60ec,'<H',rng.randrange(65536));w(0x2a60ee,'<h',rng.choice([-32768,-1,0,1,100,32767]))
 w(0x2e8e68,'<14f',1600,1200,800,600,rng.choice([.5,1,1.5]),rng.choice([.5,1,1.5]),10,12,15,20,11,13,16,21)
 w(0x2876a0,'<2f',rng.uniform(-1000,1000),rng.uniform(-1000,1000));w(0x2a7b50,'<f',rng.choice([-1,0,1,10,100,300]))
 q(0,'<2I',rng.choice([0,19,20,21,40,63,64,100,1024]),0);q(0x1160,'<Q',rng.randrange(2));q(0x1168,'<i',rng.choice([-1,-1,0,1]))
 if n>=128 and n%3==0:w(rng.choice([0x2a66dc,0x2e8e7c,0x2a7b50,0x2876a0,0x2e8e70]),'<I',rng.choice(edges))
 return v
rows=[];failures=[];started=time.monotonic()
for n in range(a.start,a.start+a.count):
 data=make(n);left=C.create_string_buffer(bytes(data));right=C.create_string_buffer(bytes(data));csr=[0x1f80,0x3f80,0x5f80,0x7f80,0x9fc0][n%5]
 lc=probe(left,image,csr);rc=probe(right,None,csr);expected,actual=left.raw[:size],right.raw[:size];ok=expected==actual and lc==rc
 rows.append({'id':n,'match':ok,'mxcsr':[lc,rc],'draw_bytes':struct.unpack_from('<I',expected,offset(P+4))[0]})
 if not ok:
  failures.append({'id':n,'csr':[lc,rc],'fields':[{'address':hex(addr),'original':expected[off:off+length].hex(),'recovered':actual[off:off+length].hex()} for addr,length,off in fields if expected[off:off+length]!=actual[off:off+length]]})
  for label,value in [('input',data),('original',expected),('recovered',actual)]:(a.output/('failed-'+label+'.bin')).write_bytes(value)
  break
k.VirtualFree(image,0,0x8000)
result={'status':'PASS' if not failures and len(rows)==a.count else 'FAIL','cases':len(rows),'start':a.start,'mismatches':len(failures),'range':'66BBF..66DD4','full_packet_and_mxcsr':True,'draw_bytes':sum(x['draw_bytes'] for x in rows),'whole_application':False,'seconds':time.monotonic()-started,'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'source_identity':{name:hashlib.sha256((Path(__file__).parent/name).read_bytes()).hexdigest() for name in ['output_marks.hpp','output_marks.cpp','output_marks_probe.cpp','verify_output_marks.py']}}
for name,value in [('result.json',result),('rows.json',rows),('failures.json',failures),('schema.json',fields)]:(a.output/name).write_text(json.dumps(value,indent=2)+'\n',encoding='utf-8')
print(json.dumps(result),flush=True);print(json.dumps(failures),flush=True);raise SystemExit(result['status']!='PASS')
