"""Native EB2 CPU comparison of635B2..63BE0, owner writes and frame result."""
from pathlib import Path
import argparse,ctypes as C,hashlib,json,random,socket,struct,time
assert socket.gethostname().upper()=='PC-20260922EB2'
p=argparse.ArgumentParser()
for name in ['image','probe','output']:p.add_argument('--'+name,type=Path,required=True)
p.add_argument('--count',type=int,default=4096);p.add_argument('--start',type=int,default=0)
a=p.parse_args();a.output.mkdir(exist_ok=False);raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
lib=C.CDLL(str(a.probe));probe=lib.retained_cycle_probe;probe.argtypes=[C.c_void_p,C.c_void_p,C.c_uint];probe.restype=C.c_uint
schema=lib.retained_cycle_schema;schema.argtypes=[C.c_void_p];schema.restype=C.c_uint
values=(C.c_uint64*192)();number=schema(values);fields=[tuple(values[i*3:i*3+3]) for i in range(number)]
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
image=k.VirtualAlloc(B,len(raw),0x3000,4);assert image==B;C.memmove(image,raw,len(raw));code=b'\x48\x83\xc4\x20\xc3';C.memmove(B+0x63be0,code,len(code))
old=C.c_uint32();assert k.VirtualProtect(B+0x1000,0x10a000,0x20,C.byref(old))
edges=[0,0x80000000,1,0x80000001,0x7fffff,0x800000,0x7f7fffff,0xff7fffff,0x7f800000,0xff800000,0x7fc12345,0x7f812345]
def make(n):
 rng=random.Random(0x635b2000+n);v=bytearray(rng.randbytes(packet_size))
 def w(r,fmt,*vals):write(v,B+r,fmt,*vals)
 kind=[-1,0,1,2,3,4][n%6];w(0x20adb0,'<b',kind)
 w(0x2c77f8,'<Q',P+(n%16)*0x1000);w(0x2c7800,'<Q',P+0x10000+(n%8)*0x1000);w(0x2c7814,'<B',n%110)
 flags=[rng.randrange(2) for _ in range(3)] if n%3 else [1,1,1]
 q,e=[(0,0),(0,1),(1,0),(1,1)][n%4]
 write(v,P+0x20000,'<I6B',0x63186,*flags,int(any(flags)),q,e)
 write(v,P+0x20010,'<f',rng.choice([0,5000]));write(v,P+0x20014,'<f',rng.choice([.15,.5,1.]))
 write(v,P+0x2002c,'<b',kind)
 w(0x2a64b0,'<I',0);w(0x2a64b4,'<I',0);w(0x2a7aa8,'<3f',0,0,0)
 w(0x2876e0,'<3f',0,0,0);w(0x2876ec,'<f',800);w(0x2876fc,'<f',600)
 w(0x287700,'<16f',1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1)
 w(0x2e8e68,'<14f',1600,1200,800,600,1,1,10,12,15,20,11,13,16,21)
 for i in range(16):
  a=P+i*0x1000;write(v,a,'<B',1 if n%7 else i%2);write(v,a+0x8a0,'<Q',0)
  write(v,a+0x89,'<B',0 if n%13==0 else 1);write(v,a+0x255,'<B',int(n%17==0))
  write(v,a+0x368,'<3f',(-15000+i*2000) if n%5 else rng.uniform(-20000,20000),10000,100000 if n%11 else -1)
 count=[0,1,8][n%3];w(0x2a6e68,'<i',count)
 for i in range(8):
  a=P+0x10000+i*0x1000;write(v,a+0x14,'<B',rng.choice([0x20,0x21,0x22,0x20,0x21,0x22,0,255]));write(v,a+0x28,'<3f',-12000+i*3000,10000,100000)
 count=[0,1,2,5,110][n%5];w(0x2c1df0,'<i',count)
 for i in range(110):w(0x2c1710+i*16,'<B',i);w(0x2c1714+i*16,'<3f',-14000+i*260,10000,100000)
 w(0x2c3e30,'<B',int(n%7!=0));w(0x2c3e20,'<3f',rng.uniform(-20000,20000),10000,100000)
 w(0x2c8820,'<i',rng.choice([0,1,128]))
 if n>=128 and n%4==0:
  addr=rng.choice([P+0x368+(n%16)*0x1000,P+0x10028+(n%8)*0x1000,B+0x2c1714+(n%110)*16,B+0x2c3e20,B+0x2a7aa8,B+0x2876ec,P+0x20010,P+0x20014]);write(v,addr,'<I',rng.choice(edges))
 return v
rows=[];failures=[];kinds={};previews={};started=time.monotonic()
for n in range(a.start,a.start+a.count):
 data=make(n);left=C.create_string_buffer(bytes(data));right=C.create_string_buffer(bytes(data));csr=[0x1f80,0x3f80,0x5f80,0x7f80,0x9fc0][n%5]
 lc=probe(left,image,csr);rc=probe(right,None,csr);expected,actual=left.raw[:packet_size],right.raw[:packet_size];ok=expected==actual and lc==rc
 kind=read(expected,B+0x20adb0,'<b');preview=read(expected,P+0x2002c,'<b');kinds[kind]=kinds.get(kind,0)+1;previews[preview]=previews.get(preview,0)+1
 rows.append({'id':n,'match':ok,'kind':kind,'preview':preview,'csr':lc,'count':read(expected,B+0x2c8820,'<i')})
 if not ok:
  failures.append({'id':n,'csr':[lc,rc],'fields':[{'address':hex(addr),'original':expected[off:off+size].hex(),'recovered':actual[off:off+size].hex()} for addr,size,off in fields if expected[off:off+size]!=actual[off:off+size]]})
  for name,value in [('input',data),('original',expected),('recovered',actual)]:(a.output/('failed-'+name+'.bin')).write_bytes(value)
  break
k.VirtualFree(image,0,0x8000)
result={'status':'PASS' if not failures and len(rows)==a.count else 'FAIL','cases':len(rows),'start':a.start,'mismatches':len(failures),'kinds':kinds,'previews':previews,'max_candidates':max((r['count'] for r in rows),default=0),'changed_targets':sum(r['kind']!=[-1,0,1,2,3,4][r['id']%6] for r in rows),'full_packet_and_mxcsr':True,'original_range':'635B2..63BE0','whole_application':False,'seconds':time.monotonic()-started,'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'source_identity':{name:hashlib.sha256((Path(__file__).parent/name).read_bytes()).hexdigest() for name in ['retained_cycle.hpp','retained_cycle.cpp','retained_cycle_probe.cpp','verify_retained_cycle.py']}}
for name,value in [('result.json',result),('rows.json',rows),('failures.json',failures),('schema.json',fields)]:(a.output/name).write_text(json.dumps(value,indent=2)+'\n',encoding='utf-8')
print(json.dumps(result),flush=True);print(json.dumps(failures),flush=True);raise SystemExit(result['status']!='PASS')
