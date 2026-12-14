"""Exact EB2 CPU comparisons for speed curves, gravity, prediction and scaling."""
from pathlib import Path
import argparse,ctypes as C,hashlib,json,random,socket,struct,time
if socket.gethostname().upper()!='PC-20260922EB2':raise SystemExit('Verified EB2 only')
p=argparse.ArgumentParser()
for name in ['image','probe','output']:p.add_argument('--'+name,type=Path,required=True)
p.add_argument('--count',type=int,default=4096);p.add_argument('--start',type=int,default=0);p.add_argument('--mode',type=int,choices=range(5))
a=p.parse_args();a.output.mkdir(exist_ok=False);raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
lib=C.CDLL(str(a.probe));probe=lib.aim_ballistics_probe;probe.argtypes=[C.c_uint,C.c_void_p,C.c_void_p,C.c_uint];probe.restype=C.c_uint
schema=lib.aim_ballistics_schema;schema.argtypes=[C.c_void_p];schema.restype=C.c_uint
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
image=k.VirtualAlloc(B,len(raw),0x3000,4);assert image==B;C.memmove(image,raw,len(raw));old=C.c_uint32();assert k.VirtualProtect(image+0x1000,0x10a000,0x20,C.byref(old))
special=[0,0x80000000,1,0x80000001,0x007fffff,0x807fffff,0x00800000,0x80800000,0x7f7fffff,0xff7fffff,0x7f800000,0xff800000,0x7fc12345,0xffc54321,0x7f812345,0xff812345]
def make(mode,n):
 rng=random.Random(0x4563c000+mode*100000+n);v=bytearray(rng.randbytes(packet_size))
 def w(r,fmt,*args):write(v,B+r,fmt,*args)
 def q(r,fmt,*args):write(v,P+r,fmt,*args)
 def fp(address,value):
  if n>=64 and n%13==0:write(v,address,'<I',rng.choice(special))
  elif n>=64 and n%13==1:write(v,address,'<I',rng.getrandbits(32))
  else:write(v,address,'<f',value)
 w(0x2a6616,'<B',n%3!=0);w(0x2a6618,'<i',n%21);w(0x2a655c,'<B',[0,1,2,5,12,255][n%6])
 fp(B+0x2a65ac,[0,1,2,-10,700,900][n%6]);fp(B+0x2a65ec,[0.,.001,.002,.016,.05,.1,-.1][n%7]);fp(B+0x2a65f0,rng.uniform(-2,3));fp(B+0x2a65f4,rng.uniform(-1,3))
 for i in range(20):fp(B+0x2a661c+i*8,float(i*100-100));fp(B+0x2a6620+i*8,rng.uniform(300,1000))
 for j in range(3):fp(P+0x40+j*4,0. if n%17==0 else rng.uniform(-10000,10000));fp(P+0x50+j*4,0. if n%17==0 else rng.uniform(-100,100));fp(B+0x2877a8+j*4,rng.uniform(-1000,1000))
 fp(B+0x2a6764,rng.uniform(-50,50));q(5,'<B',0x26 if n%2 else 0);q(8,'<I',0x0f5a4abd if n%3 else rng.getrandbits(32))
 q(0x6c,'<I',n%2);fp(P+0x60,rng.uniform(-200,2100))
 if mode==3:q(0x60,'<I',special[12+n%4] if n%11==0 else struct.unpack('<I',struct.pack('<f',[-1440.,-720.,-360.,-0.,0.,360.,720.,1440.,rng.uniform(-2000,2000)][n%9]))[0])
 for r in [0x2a6175,0x2a6176,0x2a6133,0x2a6761]:w(r,'<B',rng.choice([0,1,255]))
 fp(B+0x2a66dc,[0.,1.,.5,-1.,2.][n%5]);fp(B+0x2c3f98,rng.uniform(-100,100));fp(B+0x2a7594,rng.uniform(-100,100))
 now=rng.randrange(-100000,100000) if n%11 else rng.randrange(-(1<<63),1<<63);w(0x2876b0,'<q',now);w(0x2c3fb0,'<q',((now-[0,1,299,300,301,-1,-1000][n%7]+(1<<63))%(1<<64))-(1<<63))
 return v
rows=[];failures=[];started=time.monotonic();modes=range(5) if a.mode is None else [a.mode]
for mode in modes:
 for n in range(a.start,a.start+a.count):
  data=make(mode,n);left=C.create_string_buffer(bytes(data));right=C.create_string_buffer(bytes(data));csr=[0x1f80,0x3f80,0x5f80,0x7f80,0x9fc0][n%5]
  lc=probe(mode,left,image,csr);rc=probe(mode,right,None,csr);expected,actual=left.raw[:packet_size],right.raw[:packet_size];ok=expected==actual and lc==rc
  rows.append({'mode':mode,'id':n,'match':ok,'output_bits':hex(read(expected,P+0x64,'<I')),'mxcsr':lc})
  if not ok:
   differences=[{'address':hex(address),'original':expected[off:off+size].hex(),'recovered':actual[off:off+size].hex()} for address,size,off in fields if expected[off:off+size]!=actual[off:off+size]]
   failures.append({'mode':mode,'id':n,'original_csr':lc,'recovered_csr':rc,'fields':differences})
   for name,value in [('input',data),('original',expected),('recovered',actual)]:(a.output/('failed-'+name+'.bin')).write_bytes(value)
   break
 if failures:break
k.VirtualFree(image,0,0x8000)
result={'status':'PASS' if not failures else 'FAIL','cases':len(rows),'start':a.start,'per_mode_count':a.count,'modes':list(modes),'mismatches':len(failures),'original_functions':['43558','478A4','4563C','4542C','38D10'],'native_unmodified_original':True,'whole_application':False,'mxcsr_flags_compared':True,'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'seconds':time.monotonic()-started,'source_identity':{name:hashlib.sha256((Path(__file__).parent/name).read_bytes()).hexdigest() for name in ['aim_ballistics.hpp','aim_ballistics.cpp','aim_ballistics_probe.cpp','verify_aim_ballistics.py']}}
for name,value in [('result.json',result),('rows.json',rows),('failures.json',failures),('schema.json',fields)]:(a.output/name).write_text(json.dumps(value,indent=2)+'\n',encoding='utf-8')
print(json.dumps(result),flush=True);print(json.dumps(failures),flush=True);raise SystemExit(0 if result['status']=='PASS' else 1)
