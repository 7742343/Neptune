"""Contiguous65F9C..66BBF native differential; verified EB2 only."""
from pathlib import Path
import argparse,ctypes as C,hashlib,json,random,socket,struct,time
if socket.gethostname().upper()!='PC-20260922EB2':raise SystemExit('Verified EB2 only')
p=argparse.ArgumentParser()
for name in ['image','probe','output']:p.add_argument('--'+name,type=Path,required=True)
p.add_argument('--count',type=int,default=128);p.add_argument('--start',type=int,default=0)
a=p.parse_args();a.output.mkdir(exist_ok=False);raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
lib=C.CDLL(str(a.probe));probe=lib.output_status_probe;probe.argtypes=[C.c_void_p,C.c_void_p,C.c_uint];probe.restype=C.c_uint
schema=lib.output_status_schema;schema.argtypes=[C.c_void_p];schema.restype=C.c_uint
triples=(C.c_uint64*1024)();number=schema(triples);fields=[tuple(triples[i*3:i*3+3]) for i in range(number)]
packet_size=max(size+off for _,size,off in fields);B,P=0x140000000,0x7e000000000
def offset(address):
 for begin,size,off in fields:
  if begin<=address<begin+size:return off+address-begin
 raise KeyError(hex(address))
def write(v,address,fmt,*values):struct.pack_into(fmt,v,offset(address),*values)
def fill(v,address,data):i=offset(address);v[i:i+len(data)]=data
def fb(x):return struct.unpack('<I',struct.pack('<f',x))[0]
# Reuse the established actor/identity/font test-input layout, not any model
# of the functions under comparison. No original callee is intercepted.
fixture=(Path(__file__).parent/'verify_actor_draw.py').read_text(encoding='utf-8')
begin=fixture.index('def bucket(key):');end=fixture.index('rows=[];failures=[]',begin)
exec(compile(fixture[begin:end],'<actor-input-fixture>','exec'))
make_actor=make
def make(n):
 v=make_actor(0,n);rng=random.Random(0x65f9c000+n)
 def w(r,fmt,*args):write(v,B+r,fmt,*args)
 def q(r,fmt,*args):write(v,P+r,fmt,*args)
 w(0x2a70e8,'<Q',P+0x10000+(n%128)*0x1a0);w(0x2a676c,'<3I',rng.randrange(300),8,11)
 w(0x2a6778,'<Q',rng.choice([0,1,7,0xffffffff,0x100000002]));w(0x2a5486,'<B',n%3==0)
 w(0x20ad40,'<B',n%13==0);w(0x2a5448,'<I',rng.choice([0,1,20,60,0xffffffff]));w(0x2a5394,'<3B',n%2,0,0)
 w(0x2a6fe0,'<Q',P);w(0x2a6ff0,'<Q',0);w(0x2c3fb8,'<q',-123456)
 w(0x2a625c,'<h',[-1,0,1,2,3,4][n%6]);w(0x2a625e,'<B',n%3!=0);w(0x2a625f,'<B',n%4==0)
 w(0x2a6260,'<B',n%5!=0);w(0x2a6261,'<B',n%7!=0);w(0x2a5494,'<B',n%4!=0);w(0x2a5487,'<B',n%4)
 w(0x2a7100,'<2i',[-2,0,1,4,5,200][n%6],[-3,0,2,6,100][n%5]);w(0x2a5ca4,'<I',8)
 w(0x2c3e84,'<I',n%17);w(0x2c3e88,'<Q',P);w(0x2c3e90,'<i',n%201)
 q(0x64,'<I',[0,1,6,37,0xffffffff][n%5]);q(0x1b,'<B',n%11==0)
 line=rng.choice([12.,16.,21.,30.]);size=rng.choice([8.25,12.,19.75,36.])
 w(0x2e8e68,'<14f',1600,1200,800,600,.75,1.25,10,12,15,size,11,13,16,line)
 q(0x120000,'<6f',rng.choice([.75,1.5,2.]),rng.choice([.25,.5,.75]),rng.choice([1.5,2.5]),rng.choice([.5,1.,2.]),rng.choice([0.,4.,10.]),rng.choice([.1,.2,.3]))
 q(0x120040,'<3B',0,[0,1,2,255][n%4],[0,1,2,255][(n//4)%4])
 fill(v,P+0x120100,bytes(64));fill(v,P+0x120100,b'Zulu_Main\0' if n%17==0 else b'Local_World\0')
 q(0x120200,'<2I',[0,19,40,128,512,4096,65536][n%7],0)
 fill(v,P+0x130000,b'\xa5'*65536)
 fill(v,P+0x60000,bytes(512*96));fill(v,P+0x70000,bytes(4096*64))
 if n%3:
  group=0x60000+((fb(size)^(fb(size)>>16))&511)*96;q(group,'<fB',size,1);q(group+8,'<Q',P+0x70000);q(group+0x50,'<f',size+.25)
  used=set()
  for cp in list(range(32,127))+[ord(x) for x in '观战人']:
   if n%4==0 and cp%5==0:continue
   slot=cp&4095
   while slot in used:slot=(slot+1)&4095
   used.add(slot);q(0x70000+slot*64,'<HBB',cp,1,int(n%4!=0 or cp%7!=0));q(0x70000+slot*64+0xc,'<ff',float(cp%9+3),float(cp%3)-.5)
 return v
k=C.WinDLL('kernel32',use_last_error=True)
k.VirtualAlloc.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32,C.c_uint32];k.VirtualAlloc.restype=C.c_void_p
k.VirtualProtect.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32,C.POINTER(C.c_uint32)];k.VirtualProtect.restype=C.c_int
k.VirtualFree.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32];k.VirtualFree.restype=C.c_int
image=k.VirtualAlloc(B,len(raw),0x3000,4);assert image==B;C.memmove(image,raw,len(raw))
C.memmove(image+0x66bbf,b'\x48\x83\xc4\x60\xc3',5)
old=C.c_uint32();assert k.VirtualProtect(image+0x1000,0x10a000,0x20,C.byref(old))
rows=[];failures=[];started=time.monotonic()
for n in range(a.start,a.start+a.count):
 data=make(n);left=C.create_string_buffer(bytes(data));right=C.create_string_buffer(bytes(data));csr=[0x1f80,0x3f80,0x5f80,0x7f80,0x9fc0][n%5]
 lc=probe(left,image,csr);rc=probe(right,None,csr);expected,actual=left.raw[:packet_size],right.raw[:packet_size];ok=expected==actual and lc==rc
 rows.append({'id':n,'match':ok,'mxcsr':[lc,rc],'draw_bytes':struct.unpack_from('<I',expected,offset(P+0x120204))[0]})
 if not ok:
  failures.append({'id':n,'csr':[lc,rc],'fields':[{'address':hex(addr),'differences':[{'offset':hex(i),'original':expected[off+i:off+i+16].hex(),'recovered':actual[off+i:off+i+16].hex()} for i in range(0,length,4) if expected[off+i:off+i+4]!=actual[off+i:off+i+4]][:40]} for addr,length,off in fields if expected[off:off+length]!=actual[off:off+length]]})
  for label,value in [('input',data),('original',expected),('recovered',actual)]:(a.output/('failed-'+label+'.bin')).write_bytes(value)
  break
 if len(rows)%128==0:print(json.dumps({'cases':len(rows),'draw_bytes':sum(x['draw_bytes'] for x in rows)}),flush=True)
k.VirtualFree(image,0,0x8000)
result={'status':'PASS' if not failures and len(rows)==a.count else 'FAIL','cases':len(rows),'start':a.start,'mismatches':len(failures),'range':'65F9C..66BBF','native_original_body_and_callees':True,'test_private_exit':'66BBF','trial_flag':0,'full_packet_and_mxcsr':True,'draw_bytes':sum(x['draw_bytes'] for x in rows),'whole_application':False,'seconds':time.monotonic()-started,'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'source_identity':{name:hashlib.sha256((Path(__file__).parent/name).read_bytes()).hexdigest() for name in ['output_status.hpp','output_status.cpp','output_status_text.hpp','output_status_probe.cpp','verify_output_status.py','actor_draw_probe.cpp','verify_actor_draw.py']}}
for name,value in [('result.json',result),('rows.json',rows),('failures.json',failures),('schema.json',fields)]:(a.output/name).write_text(json.dumps(value,indent=2)+'\n',encoding='utf-8')
print(json.dumps(result),flush=True);print(json.dumps(failures),flush=True);raise SystemExit(result['status']!='PASS')
