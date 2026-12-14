"""Original EB2 CPU final-target stage vs recovered canonical-owner consumer."""
from pathlib import Path
import argparse,ctypes as C,hashlib,json,math,random,socket,struct,time
if socket.gethostname().upper()!='PC-20260922EB2':raise SystemExit('Verified EB2 only')
p=argparse.ArgumentParser()
for name in ['image','probe','output']:p.add_argument('--'+name,type=Path,required=True)
p.add_argument('--count',type=int,default=4096);p.add_argument('--start',type=int,default=0)
a=p.parse_args();a.output.mkdir(exist_ok=False);raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
lib=C.CDLL(str(a.probe));probe=lib.final_target_probe;probe.argtypes=[C.c_void_p,C.c_void_p,C.c_uint];probe.restype=C.c_uint
schema=lib.final_target_schema;schema.argtypes=[C.c_void_p];schema.restype=C.c_uint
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
C.memmove(image+0x5e3e6,b'\x48\x83\xc4\x20\xc3',5)
old=C.c_uint32();assert k.VirtualProtect(image+0x1000,0x10a000,0x20,C.byref(old))
special=[0,0x80000000,1,0x80000001,0x007fffff,0x807fffff,0x00800000,0x80800000,0x7f7fffff,0xff7fffff,0x7f800000,0xff800000,0x7fc12345,0xffc54321,0x7f812345,0xff812345]
def make(n):
 rng=random.Random(0x5e02a000+n);v=bytearray(rng.randbytes(packet_size))
 def w(r,fmt,*args):write(v,B+r,fmt,*args)
 def q(r,fmt,*args):write(v,P+r,fmt,*args)
 def vec(address,values=None):
  if values is not None:write(v,address,'<3f',*values)
  elif n>=64 and n%8==0:write(v,address,'<3I',*[rng.choice(special) for _ in range(3)])
  elif n>=64 and n%8==1:write(v,address,'<3I',*[rng.getrandbits(32) for _ in range(3)])
  elif n%13==0:write(v,address,'<3f',0.,0.,0.)
  else:write(v,address,'<3f',*[rng.uniform(-100,100) for _ in range(3)])
 w(0x2a6fe8,'<Q',P if n%4 else 0);q(0x2018,'<Q',P+0x1000 if n%5 else 0);q(0x2000,'<Q',0x33001100 if n%3 else 0)
 q(8,'<Q',0x22001100);q(0x1000,'<Q',0x44001100)
 w(0x2c3e50,'<B',(n>>2)&1);w(0x2c3e94,'<B',(n>>3)&1);w(0x20ad50,'<I',[4,16,0,255][n//16%4]);q(0x2024,'<I',n%2)
 for at in [B+0x2c3e34,P+0x2014,P+0x2020]:write(v,at,'<I',rng.choice(special) if n%7==0 else struct.unpack('<I',struct.pack('<f',rng.uniform(-100,100)))[0])
 for r in [0x2a7580,0x2a7581,0x2a7582]:w(r,'<B',rng.choice([0,1,255]))
 for at in [P+0x2008,P+0x1028,P+0x368,B+0x2a7aa8]:vec(at)
 w(0x2a64b0,'<I',rng.getrandbits(32));w(0x2a64b4,'<I',rng.getrandbits(32))
 ticks=rng.randrange(-10000,10000);clock=ticks/1000
 w(0x28774c,'<f',clock);clock=read(v,B+0x28774c,'<f');stamp=int(struct.unpack('<f',struct.pack('<f',clock*1000))[0])
 identity=[0,0x22001100,0x33001100,0x44001100,0x55001100][n%5]
 w(0x287780,'<Q',identity);w(0x287788,'<q',stamp-[0,19,20,144,145,200][n%6]);w(0x287790,'<q',stamp if n%11==0 else stamp-1)
 for i in range(512):
  t=stamp-i;idx=t&511;w(0x287780+0x34+idx,'<B',rng.choice([0,1,255]));w(0x287780+0x238+idx*24,'<q',t if i%3 else t-1)
  vec(B+0x287780+0x240+idx*24)
 if n%61==0:w(0x28774c,'<I',rng.choice(special));w(0x287780,'<Q',0x55001100)
 for i in range(19):vec(P+0x37c+i*20);q(0x50c+i,'<B',0 if n%7==0 else 1 if n%7==1 else rng.choice([0,1,255]))
 for r in range(0x520,0x5f8,12):vec(P+r)
 q(0x69d,'<B',(n>>4)&1);q(0x898,'<B',(n>>5)&1)
 count=[-1,0,1,2,3,4,8,16,20][n%9];q(0x894,'<i',count);center=[rng.uniform(-30,30) for _ in range(3)];vec(P+0x688,center)
 for i in range(20):
  theta=2*math.pi*i/max(count,1);radius=[0.,1.,5.,30.,100.][n//9%5]
  if n%4==0:
   point=[center[0]+radius*math.cos(theta),center[1]+radius*math.sin(theta),center[2]+radius*math.sin(theta)*.25]
   vec(P+0x6a0+i*12,point);vec(P+0x7a4+i*12,[(x+y)*.5 for x,y in zip(point,center)])
  else:vec(P+0x6a0+i*12);vec(P+0x7a4+i*12)
  q(0x790+i,'<B',[0,1,i%2,int(i==n%20),int(i!=n%20),rng.choice([0,1,255])][n//9%6])
 return v
rows=[];failures=[];started=time.monotonic();identities={}
for n in range(a.start,a.start+a.count):
 data=make(n);left=C.create_string_buffer(bytes(data));right=C.create_string_buffer(bytes(data));csr=[0x1f80,0x3f80,0x5f80,0x7f80,0x9fc0][n%5]
 lc=probe(left,image,csr);rc=probe(right,None,csr);expected,actual=left.raw[:packet_size],right.raw[:packet_size];ok=expected==actual and lc==rc
 identity=hex(read(expected,B+0x287780,'<Q'));identities[identity]=identities.get(identity,0)+1
 rows.append({'id':n,'match':ok,'motion_identity':identity,'held':read(expected,P+0x2024,'<I'),'mxcsr':lc})
 if not ok:
  differences=[{'address':hex(address),'original':expected[off:off+size].hex(),'recovered':actual[off:off+size].hex()} for address,size,off in fields if expected[off:off+size]!=actual[off:off+size]]
  failures.append({'id':n,'original_csr':lc,'recovered_csr':rc,'fields':differences})
  for name,value in [('input',data),('original',expected),('recovered',actual)]:(a.output/('failed-'+name+'.bin')).write_bytes(value)
  break
k.VirtualFree(image,0,0x8000)
result={'status':'PASS' if not failures else 'FAIL','cases':len(rows),'start':a.start,'mismatches':len(failures),'identities':identities,'original_range':'[5E02A,5E3E6)','native_original_callees':True,'whole_application':False,'mxcsr_flags_compared':True,'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'seconds':time.monotonic()-started,'source_identity':{name:hashlib.sha256((Path(__file__).parent/name).read_bytes()).hexdigest() for name in ['final_target.hpp','final_target.cpp','final_target_probe.cpp','aim_target_points.cpp','motion_history.cpp','verify_final_target.py']}}
for name,value in [('result.json',result),('rows.json',rows),('failures.json',failures),('schema.json',fields)]:(a.output/name).write_text(json.dumps(value,indent=2)+'\n',encoding='utf-8')
print(json.dumps(result),flush=True);print(json.dumps(failures),flush=True);raise SystemExit(0 if result['status']=='PASS' else 1)
