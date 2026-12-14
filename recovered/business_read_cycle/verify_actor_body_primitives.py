"""Native EB2 original eight body geometry/drawing functions against recovered C++."""
from pathlib import Path
import argparse,ctypes as C,hashlib,json,random,socket,struct
if socket.gethostname().upper()!='PC-20260922EB2':raise SystemExit('Verified EB2 only')
p=argparse.ArgumentParser()
for key in ['image','probe','output']:p.add_argument('--'+key,type=Path,required=True)
p.add_argument('--count',type=int,default=2048);p.add_argument('--start',type=int,default=0)
a=p.parse_args();a.output.mkdir(exist_ok=False);raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest();assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
lib=C.CDLL(str(a.probe));probe=lib.actor_body_primitives_probe;probe.argtypes=[C.c_uint,C.c_void_p,C.c_void_p,C.c_void_p,C.c_uint,C.c_uint];probe.restype=None
schema=lib.actor_body_primitives_schema;schema.argtypes=[C.c_void_p];schema.restype=C.c_uint;values=(C.c_uint32*64)();size=schema(values)
names=['input_size','output_size','actor','polygon','a','b','right','translation','major','minor','count','colors','camera','projection','metrics','vector','points','result','size','csr','draw'];assert size==len(names);s=dict(zip(names,values));(a.output/'schema.json').write_text(json.dumps(s,indent=2))
k=C.WinDLL('kernel32',use_last_error=True);k.VirtualAlloc.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32,C.c_uint32];k.VirtualAlloc.restype=C.c_void_p
k.VirtualProtect.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32,C.POINTER(C.c_uint32)];k.VirtualProtect.restype=C.c_int
k.VirtualFree.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32];k.VirtualFree.restype=C.c_int
image=k.VirtualAlloc(0x140000000,len(raw),0x3000,4);assert image==0x140000000;C.memmove(image,raw,len(raw));old=C.c_uint32();assert k.VirtualProtect(image+0x1000,0x10a000,0x20,C.byref(old))
special=[0,0x80000000,0x7f800000,0xff800000,0x7fc12345,0x7f812345,1,0x80000001,0x7f7fffff,0xff7fffff,0x3f800000,0xbf800000]
def make(mode,n):
 rng=random.Random(0x3e4b4000+mode*100000+n);v=bytearray(rng.randbytes(s['input_size']))
 def w(name,off,fmt,*values):struct.pack_into(fmt,v,s[name]+off,*values)
 for name in ['a','b','right','translation']:w(name,0,'<3f',*[rng.uniform(-20,20) for _ in range(3)])
 w('major',0,'<ff',rng.choice([0,.001,.1,1,-1,10,1e10]),rng.choice([0,1,5,-1,1e10]))
 for i in range(3):w('colors',i*4,'<I',0 if (n>>i)&1 else rng.getrandbits(32))
 w('count',0,'<i',[-2,-1,0,1,2,3,4,6,12,24][n%10]);w('polygon',0x180,'<4B',n%25,(n*7)%25,0,0)
 for i in range(48):w('polygon',i*8,'<ff',rng.uniform(-1000,1000),rng.uniform(-1000,1000))
 if mode==2:
  if n%9==0:w('b',0,'<2f',*struct.unpack_from('<2f',v,s['a']))
  elif n%9==1:w('a',0,'<2f',0,0);w('b',0,'<2f',.5,0)
  elif n%9==2:w('a',0,'<2f',0,0);w('b',0,'<2f',.4999999,0)
 for flag in [0x4fc,0x500,0x504,0x508]:w('actor',flag,'<B',0 if (n+flag)%7==0 else 1)
 for off in [0x3b8,0x408,0x458,0x4a8]:w('actor',off,'<3f',*[rng.uniform(-30,30) for _ in range(3)])
 if n%11==0:
  for off in [0x3b8,0x408,0x458,0x4a8]:w('actor',off,'<3f',0,0,0)
 if n%11==1:w('a',0,'<3f',1,0,0);w('b',0,'<3f',0,0,1);w('right',0,'<3f',1,1,0)
 if n%11==2:w('a',0,'<3f',1,0,0);w('b',0,'<3f',1,0,0)
 if n%11==3:w('a',0,'<3f',1,0,0);w('b',0,'<3f',0,0,0)
 if n%11==4:w('right',0,'<3f',0,0,0)
 if mode<7 and n%4==1:
  options=[('a',0),('a',4),('b',4),('right',8),('major',0),('actor',0x40c),('actor',0x4ac)]
  name,off=options[(n//4)%len(options)];w(name,off,'<I',special[(n//28)%len(special)])
 if mode<7 and n%13==0:
  name,off=[('a',4),('b',0),('right',0),('actor',0x3bc),('actor',0x45c)][(n//13)%5];w(name,off,'<I',rng.getrandbits(32))
 w('camera',0,'<3f',rng.uniform(-5,5),rng.uniform(-5,5),rng.uniform(-5,5))
 w('projection',0,'<18f',800,600,1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1)
 w('metrics',0,'<14f',1600,1200,800,600,1,1,10,12,15,20,11,13,16,21)
 if mode==7:
  base=[rng.uniform(-250,250),rng.uniform(-100,100),rng.choice([-100,0,1,30,100,1000])]
  for off,y in [(0x37c,40),(0x390,10),(0x3a4,-20)]:w('actor',off,'<3f',base[0],base[1]+y,base[2])
  for off,x,y in [(0x3b8,-15,35),(0x408,15,35),(0x458,-10,-25),(0x4a8,10,-25)]:w('actor',off,'<3f',base[0]+x,base[1]+y,base[2])
  if n%13==0:
   name,off=[('actor',0x37c),('actor',0x40c),('right',0),('translation',0),('projection',4)][n//13%5];w(name,off,'<I',special[n//65%len(special)])
 return v
rows=[];failures=[];totals=[0]*8;success=0;draw_total=0
for mode in range(8):
 for n in range(a.start,a.start+a.count):
  v=make(mode,n);incoming=C.create_string_buffer(bytes(v));initial=bytes([0xa5])*s['output_size'];left=C.create_string_buffer(initial);right=C.create_string_buffer(initial)
  csr=[0x1f80,0x3f80,0x5f80,0x7f80,0x9fc0][n%5];capacity=[0,23,24,27,28,31,32,39,40,100,8192,8192,8192,8192][n%14] if mode<3 else 8192
  error=None
  try:probe(mode,incoming,left,image,csr,capacity);probe(mode,incoming,right,None,csr,capacity)
  except Exception as e:error=repr(e)
  l=left.raw[:s['output_size']];r=right.raw[:s['output_size']];ok=error is None and l==r
  result,draw_bytes,lc=struct.unpack_from('<3I',l,s['result']);rc=struct.unpack_from('<I',r,s['csr'])[0]
  totals[mode]+=1;draw_total+=draw_bytes;success+=int(mode==7 and result==1);rows.append({'mode':mode,'id':n,'match':ok,'result':result,'draw_bytes':draw_bytes,'original_csr':lc,'recovered_csr':rc})
  if not ok:
   failures.append({'mode':mode,'id':n,'error':error,'csr':csr,'capacity':capacity,'differences':[{'offset':hex(i),'original':l[i:i+16].hex(),'recovered':r[i:i+16].hex()} for i in range(0,len(l),4) if l[i:i+4]!=r[i:i+4]][:100]})
   for name,b in [('input',v),('original',l),('recovered',r)]:(a.output/('failed-'+name+'.bin')).write_bytes(b)
   break
 if failures:break
k.VirtualFree(image,0,0x8000)
report={'status':'FAIL' if failures else 'PASS','cases':len(rows),'modes':totals,'draw_bytes':draw_total,'torso_projected':success,'mismatches':len(failures),'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'start':a.start,'failures':failures}
(a.output/'result.json').write_text(json.dumps(report,indent=2));(a.output/'rows.json').write_text(json.dumps(rows));print(json.dumps(report),flush=True)
raise SystemExit(bool(failures))
