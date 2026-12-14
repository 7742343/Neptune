"""Original654A8..65999/659A0 simple route and draw command bytes versus source, EB2."""
from pathlib import Path
import argparse,ctypes as C,hashlib,json,random,socket,struct,time
assert socket.gethostname().upper()=='PC-20260922EB2'
p=argparse.ArgumentParser()
for name in ['image','probe','output']:p.add_argument('--'+name,type=Path,required=True)
p.add_argument('--count',type=int,default=128);p.add_argument('--start',type=int,default=0)
a=p.parse_args();a.output.mkdir(exist_ok=False);raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
lib=C.CDLL(str(a.probe));probe=lib.landing_simple_probe;probe.argtypes=[C.c_void_p,C.c_void_p,C.c_uint,C.c_uint];probe.restype=C.c_uint
schema=lib.landing_simple_schema;schema.argtypes=[C.c_void_p];schema.restype=C.c_uint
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
code=bytes.fromhex('48 83 c4 40 c3')
for end in [0x65999,0x659a0]:C.memmove(B+end,code,len(code))
old=C.c_uint32();assert k.VirtualProtect(B+0x1000,0x10a000,0x20,C.byref(old))
edges=[0,0x80000000,1,0x80000001,0x7fffff,0x800000,0x7f7fffff,0xff7fffff,0x7f800000,0xff800000,0x7fc12345,0x7f812345]
def make(n):
 rng=random.Random(0x654a8000+n);v=bytearray(rng.randbytes(packet_size))
 origin=[rng.uniform(-500,500),rng.uniform(-500,500),rng.choice([0,1000,10000])]
 target=[rng.uniform(100,85000),rng.uniform(-10000,10000),rng.choice([0,500,5000])]
 if n%17==0:target=origin[:]
 write(v,P,'<3f',*target)
 radians=struct.unpack('<f',struct.pack('<I',0x3c8efa35))[0]
 write(v,P+0x100,'<11f',*origin,1,.25,.5,2,radians,100,rng.choice([.5,.8,1]),8)
 write(v,P+0x300,'<I',0xff3f951d if n%2 else 0xff4513d7)
 width,height=rng.choice([(1280,720),(1600,1200),(1920,1080),(2560,1440)])
 write(v,B+0x2e8e68,'<14f',width,height,width*.5,height*.5,height/1080,1,10,12,15,20,11,13,16,21)
 write(v,B+0x2876e0,'<3f',0,0,0);write(v,B+0x2876ec,'<f',800);write(v,B+0x2876fc,'<f',600)
 write(v,B+0x287700,'<16f',1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1)
 write(v,B+0x2c8824,'<3f',rng.uniform(-180,180),0,rng.uniform(0,20))
 write(v,B+0x2a542e,'<2B',int(n%3!=0),int(n%5!=0));write(v,B+0x28eff4,'<I',n%2)
 if n>=128 and n%7==0:write(v,rng.choice([P,P+4,P+8,B+0x2876ec]),'<I',rng.choice(edges))
 return v
rows=[];failures=[];started=time.monotonic();draw_bytes=0;full_csr=0
for n in range(a.start,a.start+a.count):
 data=make(n);left=C.create_string_buffer(bytes(data));right=C.create_string_buffer(bytes(data));csr=[0x1f80,0x3f80,0x5f80,0x7f80,0x9fc0][n%5]
 capacity=[0,27,64,300,4096,8192][(n//7)%6]
 lc=probe(left,image,csr,capacity);rc=probe(right,None,csr,capacity);expected,actual=left.raw[:packet_size],right.raw[:packet_size];ok=expected==actual and (lc&0xffc0)==(rc&0xffc0);full_csr+=lc==rc
 size=read(expected,P+0x304,'<I');draw_bytes+=size
 rows.append({'id':n,'match':ok,'csr':[lc,rc],'draw_bytes':size,'capacity':capacity,'selected':read(expected,B+0x2c9b94,'<i')})
 if not ok:
  failures.append({'id':n,'csr':[lc,rc],'fields':[{'address':hex(addr),'size':size,'differences':[{'offset':i,'original':expected[off+i:off+min(size,i+4)].hex(),'recovered':actual[off+i:off+min(size,i+4)].hex()} for i in range(0,size,4) if expected[off+i:off+min(size,i+4)]!=actual[off+i:off+min(size,i+4)]][:12]} for addr,size,off in fields if expected[off:off+size]!=actual[off:off+size]]})
  for label,value in [('input',data),('original',expected),('recovered',actual)]:(a.output/('failed-'+label+'.bin')).write_bytes(value)
  break
k.VirtualFree(image,0,0x8000)
result={'status':'PASS' if not failures and len(rows)==a.count else 'FAIL','cases':len(rows),'start':a.start,'mismatches':len(failures),'full_packet':True,'full_packet_and_mxcsr':full_csr==len(rows),'full_mxcsr_cases':full_csr,'mxcsr_policy':'control bits; frozen2B6C scalar ABI; full actual values retained','draw_bytes':draw_bytes,'original_range':'654A8..65999/659A0','whole_application':False,'seconds':time.monotonic()-started,'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'source_identity':{name:hashlib.sha256((Path(__file__).parent/name).read_bytes()).hexdigest() for name in ['landing_simple.hpp','landing_simple.cpp','landing_simple_probe.cpp','verify_landing_simple.py']}}
for name,value in [('result.json',result),('rows.json',rows),('failures.json',failures),('schema.json',fields)]:(a.output/name).write_text(json.dumps(value,indent=2)+'\n',encoding='utf-8')
print(json.dumps(result),flush=True);print(json.dumps(failures),flush=True);raise SystemExit(result['status']!='PASS')
