"""75270 original CPU draw command comparison, verified EB2 only."""
from pathlib import Path
import argparse,ctypes as C,hashlib,json,random,socket,struct,time
assert socket.gethostname().upper()=='PC-20260922EB2'
p=argparse.ArgumentParser()
for name in ['image','probe','output']:p.add_argument('--'+name,type=Path,required=True)
p.add_argument('--count',type=int,default=4096);p.add_argument('--start',type=int,default=0)
a=p.parse_args();a.output.mkdir(exist_ok=False);raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
lib=C.CDLL(str(a.probe));probe=lib.trajectory_draw_probe;probe.argtypes=[C.c_void_p,C.c_void_p,C.c_void_p,C.c_uint,C.c_uint];probe.restype=None
schema=lib.trajectory_draw_schema;schema.argtypes=[C.c_void_p];schema.restype=C.c_uint
fields=(C.c_uint32*64)();count=schema(fields)
names=['input_size','output_size','points','first','second','times','count','null_times','latest','color','start','end','thickness','radius','camera','projection','derived','metrics','size','csr','draw'];assert count==len(names);s=dict(zip(names,fields))
k=C.WinDLL('kernel32',use_last_error=True)
k.VirtualAlloc.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32,C.c_uint32];k.VirtualAlloc.restype=C.c_void_p
k.VirtualProtect.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32,C.POINTER(C.c_uint32)];k.VirtualProtect.restype=C.c_int
k.VirtualFree.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32];k.VirtualFree.restype=C.c_int
image=k.VirtualAlloc(0x140000000,len(raw),0x3000,4);assert image==0x140000000;C.memmove(image,raw,len(raw));old=C.c_uint32();assert k.VirtualProtect(image+0x1000,0x10a000,0x20,C.byref(old))
edges=[0,0x80000000,1,0x80000001,0x7fffff,0x800000,0x7f7fffff,0xff7fffff,0x7f800000,0xff800000,0x7fc12345,0x7f812345]
def make(n):
 rng=random.Random(0x75270000+n);v=bytearray(rng.randbytes(s['input_size']))
 def w(name,off,fmt,*values):struct.pack_into(fmt,v,s[name]+off,*values)
 w('count',0,'<i',[-2,0,1,2,4,8][n%6]);w('null_times',0,'<I',n%5==0);w('latest',0,'<I',n%3)
 w('start',0,'<f',rng.choice([-1,0,.1,.5,1,5]));w('end',0,'<f',rng.choice([-1,0,.1,.5,1,5]));w('thickness',0,'<f',rng.choice([-1,0,.1,1,2,100]));w('radius',0,'<f',rng.choice([-100,-1,0,.01,1,10,100]))
 w('camera',0,'<3f',0,0,0);w('projection',0,'<18f',800,600,1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1)
 if n%3==0:w('projection',8,'<16f',0,1,0,0,1,0,0,0,0,0,1,0,1,-1,2,1)
 w('metrics',0,'<14f',1600,1200,800,600,1,1,10,12,15,20,11,13,16,21)
 for i in range(8):
  w('points',12*i,'<3f',rng.uniform(-100,100),rng.uniform(-100,100),rng.choice([-1,0,.001,10,100,1000]))
  w('first',12*i,'<3f',1,0,0);w('second',12*i,'<3f',0,1,0);w('times',4*i,'<f',i*.1)
  if (n+i)%7==0:w('first',12*i,'<3f',0,0,0)
  if (n+i)%7==1:w('first',12*i,'<3f',*[rng.uniform(-2,2) for _ in range(3)]);w('second',12*i,'<3f',*[rng.uniform(-2,2) for _ in range(3)])
 if n>=128 and n%4==0:
  name,off=rng.choice([('points',4*rng.randrange(24)),('first',4*rng.randrange(24)),('second',4*rng.randrange(24)),('times',4*rng.randrange(8)),('start',0),('end',0),('radius',0),('thickness',0),('projection',0),('camera',4)])
  w(name,off,'<I',rng.choice(edges))
 return v
rows=[];failures=[];started=time.monotonic()
for n in range(a.start,a.start+a.count):
 data=make(n);inp=C.create_string_buffer(bytes(data));initial=b'\xa5'*s['output_size'];left=C.create_string_buffer(initial);right=C.create_string_buffer(initial)
 csr=[0x1f80,0x3f80,0x5f80,0x7f80,0x9fc0][n%5];capacity=[0,23,24,47,48,16384,16384,16384][n%8]
 probe(inp,left,image,csr,capacity);probe(inp,right,None,csr,capacity)
 expected=left.raw[:s['output_size']];actual=right.raw[:s['output_size']];ok=expected==actual
 rows.append({'id':n,'match':ok,'bytes':struct.unpack_from('<I',expected,s['size'])[0],'csr':struct.unpack_from('<I',expected,s['csr'])[0]})
 if not ok:
  failures.append({'id':n,'differences':[{'offset':hex(i),'original':expected[i:i+4].hex(),'recovered':actual[i:i+4].hex()} for i in range(0,len(expected),4) if expected[i:i+4]!=actual[i:i+4]][:64]})
  for name,value in [('input',data),('original',expected),('recovered',actual)]:(a.output/('failed-'+name+'.bin')).write_bytes(value)
  break
k.VirtualFree(image,0,0x8000)
result={'status':'PASS' if not failures and len(rows)==a.count else 'FAIL','cases':len(rows),'start':a.start,'mismatches':len(failures),'draw_bytes':sum(r['bytes'] for r in rows),'full_packet_and_mxcsr':True,'original_native_entry':'75270','whole_application':False,'seconds':time.monotonic()-started,'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'source_identity':{name:hashlib.sha256((Path(__file__).parent/name).read_bytes()).hexdigest() for name in ['trajectory_draw.hpp','trajectory_draw.cpp','trajectory_draw_probe.cpp','verify_trajectory_draw.py']}}
for name,value in [('result.json',result),('rows.json',rows),('failures.json',failures),('schema.json',s)]:(a.output/name).write_text(json.dumps(value,indent=2)+'\n',encoding='utf-8')
print(json.dumps(result),flush=True);print(json.dumps(failures),flush=True);raise SystemExit(result['status']!='PASS')
