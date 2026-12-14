"""Native EB2 comparison of target-point helpers, including MXCSR status."""
from pathlib import Path
import argparse,ctypes as C,hashlib,json,math,random,socket,struct,time
if socket.gethostname().upper()!='PC-20260922EB2':raise SystemExit('Verified EB2 only')
p=argparse.ArgumentParser()
for name in ['image','probe','output']:p.add_argument('--'+name,type=Path,required=True)
p.add_argument('--count',type=int,default=2048);p.add_argument('--start',type=int,default=0)
p.add_argument('--mode',type=int,choices=range(4))
a=p.parse_args();a.output.mkdir(exist_ok=False);raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
lib=C.CDLL(str(a.probe));probe=lib.aim_target_points_probe;probe.argtypes=[C.c_uint,C.c_void_p,C.c_void_p,C.c_uint];probe.restype=C.c_uint
schema=lib.aim_target_points_schema;schema.argtypes=[C.c_void_p];schema.restype=C.c_uint
triples=(C.c_uint64*128)();number=schema(triples);fields=[tuple(triples[i*3:i*3+3]) for i in range(number)]
packet_size=max(size+off for _,size,off in fields);B,P=0x140000000,0x7e000000000
def offset(address):
 for begin,size,off in fields:
  if begin<=address<begin+size:return off+address-begin
 raise KeyError(hex(address))
def write(v,address,fmt,*args):struct.pack_into(fmt,v,offset(P+address),*args)
def read(v,address,fmt):return struct.unpack_from(fmt,v,offset(P+address))[0]
k=C.WinDLL('kernel32',use_last_error=True)
k.VirtualAlloc.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32,C.c_uint32];k.VirtualAlloc.restype=C.c_void_p
k.VirtualProtect.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32,C.POINTER(C.c_uint32)];k.VirtualProtect.restype=C.c_int
k.VirtualFree.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32];k.VirtualFree.restype=C.c_int
image=k.VirtualAlloc(B,len(raw),0x3000,4);assert image==B;C.memmove(image,raw,len(raw))
old=C.c_uint32();assert k.VirtualProtect(image+0x1000,0x10a000,0x20,C.byref(old))
bones=[5,4,1,88,89,90,101,115,116,117,128,172,173,174,175,178,179,180,181]
special=[0,0x80000000,1,0x80000001,0x007fffff,0x807fffff,0x00800000,0x80800000,0x7f7fffff,0xff7fffff,0x7f800000,0xff800000,0x7fc12345,0xffc54321,0x7f812345,0xff812345]
def make(mode,n):
 rng=random.Random(0x4272c000+mode*100000+n);v=bytearray(rng.randbytes(packet_size))
 def vec(address,values=None):
  if values is not None:write(v,address,'<3f',*values)
  elif n>=64 and n%8==0:write(v,address,'<3I',*[rng.choice(special) for _ in range(3)])
  elif n>=64 and n%8==1:write(v,address,'<3I',*[rng.getrandbits(32) for _ in range(3)])
  elif n%13==0:write(v,address,'<3f',0.,0.,0.)
  elif n%13==1:write(v,address,'<3f',1.,1.,1.)
  else:write(v,address,'<3f',*[rng.uniform(-100,100) for _ in range(3)])
 for i in range(19):vec(0x37c+i*20)
 for address in range(0x520,0x5f8,12):vec(address)
 flagmode=n%24
 for i in range(19):write(v,0x50c+i,'<B',0 if flagmode==0 else 255 if flagmode==1 else int(i==flagmode-2) if flagmode<21 else rng.choice([0,1,255]))
 count=[-1,0,1,2,3,4,8,16,20][n%9];write(v,0x894,'<i',count);write(v,0x115c,'<i',count)
 center=[rng.uniform(-30,30) for _ in range(3)];vec(0x688,center);vec(0x1040,center)
 for i in range(20):
  theta=2*math.pi*i/max(count,1);radius=[0.,1.,5.,30.,100.][n//9%5]
  if n%4==0:
   point=[center[0]+radius*math.cos(theta),center[1]+radius*math.sin(theta),center[2]+radius*math.sin(theta)*.25]
   vec(0x6a0+i*12,point);vec(0x1050+i*12,point)
   edge=[center[0]+radius*math.cos(theta+.15),center[1]+radius*math.sin(theta+.15),center[2]+radius*math.sin(theta+.15)*.25]
   vec(0x7a4+i*12,edge)
  else:vec(0x6a0+i*12);vec(0x1050+i*12);vec(0x7a4+i*12)
  flag=[0,1,i%2,int(i==n%20),int(i!=n%20),rng.choice([0,1,255])][n//9%6]
  write(v,0x790+i,'<B',flag)
 write(v,0x1150,'<I',(bones+[0,3,87,182,0xffffffff])[n%24] if n%5 else rng.getrandbits(32))
 return v
rows=[];failures=[];started=time.monotonic();modes=range(4) if a.mode is None else [a.mode]
for mode in modes:
 for n in range(a.start,a.start+a.count):
  data=make(mode,n);left=C.create_string_buffer(bytes(data));right=C.create_string_buffer(bytes(data));csr=[0x1f80,0x3f80,0x5f80,0x7f80,0x9fc0][n%5]
  lc=probe(mode,left,image,csr);rc=probe(mode,right,None,csr);expected,actual=left.raw[:packet_size],right.raw[:packet_size];ok=expected==actual and lc==rc
  rows.append({'mode':mode,'id':n,'match':ok,'result':read(expected,0x1158,'<I'),'mxcsr':lc})
  if not ok:
   differences=[{'address':hex(address),'original':expected[off:off+size].hex(),'recovered':actual[off:off+size].hex()} for address,size,off in fields if expected[off:off+size]!=actual[off:off+size]]
   failures.append({'mode':mode,'id':n,'original_csr':lc,'recovered_csr':rc,'fields':differences})
   for name,value in [('input',data),('original',expected),('recovered',actual)]:(a.output/('failed-'+name+'.bin')).write_bytes(value)
   break
 if failures:break
k.VirtualFree(image,0,0x8000)
result={'status':'PASS' if not failures else 'FAIL','cases':len(rows),'start':a.start,'per_mode_count':a.count,'modes':list(modes),'mismatches':len(failures),'original_functions':['366C8','3DFB8','4272C','430A0'],'native_unmodified_original':True,'whole_application':False,'mxcsr_flags_compared':True,'image_sha256':digest,'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'seconds':time.monotonic()-started,'source_identity':{name:hashlib.sha256((Path(__file__).parent/name).read_bytes()).hexdigest() for name in ['aim_target_points.hpp','aim_target_points.cpp','aim_target_points_probe.cpp','verify_aim_target_points.py']}}
for name,value in [('result.json',result),('rows.json',rows),('failures.json',failures),('schema.json',fields)]:(a.output/name).write_text(json.dumps(value,indent=2)+'\n',encoding='utf-8')
print(json.dumps(result),flush=True);print(json.dumps(failures),flush=True);raise SystemExit(0 if result['status']=='PASS' else 1)
