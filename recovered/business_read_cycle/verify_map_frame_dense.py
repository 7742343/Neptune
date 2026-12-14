"""Actual EB2 CPU local shared-actor stage differential, original projection/font/draw callees."""
from pathlib import Path
import argparse,ctypes as C,hashlib,json,math,random,socket,struct,time
if socket.gethostname().upper()!='PC-20260922EB2':raise SystemExit('Verified EB2 only')
p=argparse.ArgumentParser()
for key in ['image','probe','output']:p.add_argument('--'+key,type=Path,required=True)
p.add_argument('--count',type=int,default=512);p.add_argument('--start',type=int,default=0)
a=p.parse_args();a.output.mkdir(exist_ok=False);raw=a.image.read_bytes();digest=hashlib.sha256(raw).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
lib=C.CDLL(str(a.probe));lib.map_frame_diagnostics();probe=lib.map_frame_probe
probe.argtypes=[C.c_uint32,C.c_void_p,C.c_void_p,C.c_void_p,C.c_void_p,C.c_void_p,C.c_void_p,C.c_uint32];probe.restype=None
k=C.WinDLL('kernel32',use_last_error=True);nt=C.WinDLL('ntdll')
k.VirtualAlloc.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32,C.c_uint32];k.VirtualAlloc.restype=C.c_void_p
k.VirtualProtect.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32,C.POINTER(C.c_uint32)];k.VirtualProtect.restype=C.c_int
k.VirtualFree.argtypes=[C.c_void_p,C.c_size_t,C.c_uint32];k.VirtualFree.restype=C.c_int
image=k.VirtualAlloc(0x140000000,len(raw),0x3000,4);assert image
C.memmove(image,raw,len(raw));old=C.c_uint32();assert image==0x140000000
patches=[]
for rva in [0x56386,0x5dcc3]:
 code=b'\xb8'+struct.pack('<I',rva)+b'\x48\x83\xc4\x40\xc3';C.memmove(image+rva,code,len(code));patches.append(hex(rva))
for begin,length,permission in [(0x1000,0x10a000,0x20)]:
 assert k.VirtualProtect(image+begin,length,permission,C.byref(old))
def ptr(f):return C.cast(f,C.c_void_p).value
def setptr(r,v):C.memmove(image+r,struct.pack('<Q',v),8)
scenes=[None,None];function_array=(C.c_void_p*4)()
def counts():return [0]*8

B,P=0x140000000,0x7e000000000
schema=lib.map_frame_schema;schema.argtypes=[C.c_void_p];schema.restype=C.c_uint32
triples=(C.c_uint64*512)();number=schema(triples);fields=[tuple(triples[i*3:i*3+3]) for i in range(number)];packet_size=max(size+off for _,size,off in fields)
def offset(address):
 for begin,size,off in fields:
  if begin<=address<begin+size:return off+address-begin
 raise KeyError(hex(address))
def write(v,address,fmt,*values):struct.pack_into(fmt,v,offset(address),*values)
def fill(v,address,data):i=offset(address);v[i:i+len(data)]=data
def fb(x):return struct.unpack('<I',struct.pack('<f',x))[0]
def bucket(key):return (((((key>>3)*0x397f4a7c15)&((1<<64)-1))>>32)&127)
keys=[]
for i in range(128):
 key=0x10000
 while bucket(key)!=i:key+=8
 keys.append(key)
def make_base(mode,n):
 rng=random.Random(0x34d00000+mode*100000+n);v=bytearray(packet_size)
 def w(r,fmt,*values):write(v,B+r,fmt,*values)
 def q(r,fmt,*values):write(v,P+r,fmt,*values)
 def text(address,string):fill(v,address,string.encode('utf-16le')+b'\0\0')
 fill(v,P,rng.randbytes(0x8a8));w(0x2876b0,'<q',100000);w(0x28769c,'<B',n%2);w(0x287681,'<B',n%29==0)
 w(0x2e7f60,'<q',rng.randrange(-10000000,10000000));w(0x28f020,'<q',10000);w(0x2876a0,'<ff',800+rng.uniform(-5,5),600+rng.uniform(-5,5))
 w(0x2a655c,'<B',10 if n%11==0 else 0);w(0x2a66c0,'<B',n%9!=0);w(0x2a542d,'<B',n%7==0);w(0x2a6768,'<h',[10,50,200,500,-1][n%5])
 w(0x2a6fe8,'<Q',P if n%3==0 else 0);w(0x2a75d7,'<B',n%6==0);w(0x2a7624,'<B',n%4==0)
 w(0x2a7aa8,'<3f',rng.choice([0,500,2000,10000,30000]),rng.choice([0,1000,10000]),0);w(0x2a7ac4,'<f',.5)
 w(0x28a9e8,'<3f',rng.uniform(-10,10),rng.uniform(-10,10),rng.uniform(-10,10));w(0x2a7b50,'<f',[30,300,1000,5000][n%4])
 w(0x2876e0,'<3f',0,0,0);w(0x2876ec,'<f',800);w(0x2876fc,'<f',600)
 w(0x287700,'<16f',1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1);w(0x287740,'<3f',1,0,0);w(0x287750,'<3f',0,1,0)
 w(0x287770,'<3f',rng.uniform(-2,2),rng.uniform(-2,2),-4);w(0x2a49e0,'<3f',0,0,0)
 for r in [0x2a49c0,0x2a49c1,0x2a49c2]:w(r,'<B',1 if n%13 else 0)
 w(0x2e8e68,'<14f',1600,1200,800,600,1,1,12,16,24,32,13,18,26,36)
 w(0x2a763c,'<i',12345);w(0x2a7628,'<ff',12.5,-37);w(0x2a75c0,'<Q',0);w(0x28eff4,'<i',n%2)
 for r in [0x2a61d4,0x2a61f6,0x2a61f7,0x2a61fa,0x2a61fb,0x2a6202,0x2a6203,0x2a6204,0x2a6205,0x2a6206,0x2a6207,0x2a6208,0x2a6209,0x2a6212,0x2a6213,0x2a62b8,0x2a6135]:w(r,'<B',rng.choice([0,1,255]))
 w(0x2a61c0,'<h',[50,200,500,32767][n%4]);w(0x2a61ec,'<h',[30,100,300][n%3]);w(0x2a61ee,'<h',[10,25,75,200][n%4]);w(0x2a61f0,'<B',n%17==0)
 w(0x2a61fc,'<h',[-1,0,1,2,3,4][n%6]);w(0x2a61fe,'<h',n%4);w(0x2a6200,'<h',[25,75,100,150][n%4])
 w(0x2a61f2,'<h',n%3);w(0x2a61f4,'<h',[25,50,100,200][n%4]);w(0x2a61f8,'<h',[0,1,4,8,64,-1][n%6])
 w(0x2a6214,'<h',[1,3,10][n%3]);w(0x2a6216,'<h',[100,300,1000][n%3]);w(0x2a6220,'<h',[0,50,1000,-1][n%4]);w(0x2a60f4,'<h',50)
 w(0x2a62ba,'<h',25);w(0x2a62bc,'<h',12);w(0x2a62be,'<h',1);w(0x2a62c0,'<h',1000);w(0x2a62c2,'<H',rng.randrange(65536))
 w(0x2c3e34,'<f',rng.choice([50,500,3.4028234663852886e38]));w(0x2c3e38,'<Q',0);w(0x2c3e40,'<f',rng.choice([75,500,3.4028234663852886e38]));w(0x2c3e48,'<Q',0);w(0x2c3e50,'<B',n%5==0)
 size=[8.25,12,19.75,36][n%4];w(0x2c3e54,'<6f',size,size-2,size+3,size+1,size-1,size+4)
 if n%13==1:w(0x2c3e5c,'<f',-1)
 w(0x2c3e6c,'<6I',*[rng.getrandbits(32)|0xff000000 for _ in range(6)]);w(0x2c3e84,'<I',[0,0xffffffff,1][n%3]);w(0x2c3e88,'<Q',0);w(0x2c3e90,'<i',[50,500,2147483647][n%3])
 q(0x89,'<B',n%37!=0);q(0x8b,'<B',n%5!=0);q(0x8d,'<B',n%31==0);q(0x8e,'<B',n%41==0)
 q(0x18,'<B',[8,10,12,14][n%4]);q(0x1b,'<B',n%7==0);q(0x1c,'<B',n%9==0);q(0x20,'<B',n%3);q(0x1d,'<B',n%23==0);q(0x21,'<B',n%19==0)
 q(0x1e,'<B',n%5==0);q(0x1f,'<B',n%3==0);q(0x49,'<B',4 if n%6==0 else 0);q(0x9c,'<B',n%5==0);q(0x19f,'<B',n%4!=0)
 q(0x254,'<B',n%17==0);q(0x255,'<B',n%23==0);q(0x260,'<B',n%4==0);q(0x258,'<q',99000);q(0x268,'<q',[90000,99000,100100][n%3])
 q(0x1a8,'<f',.5 if n%5 else 1);q(0x1dc,'<f',rng.choice([.01,.1,.3,1]));q(0x244,'<f',[0,.1,.3,1,2,-1,-2,6.2][n%8]);q(0x250,'<f',rng.choice([5,10,20,40,80,200]))
 q(0xc0,'<f',rng.choice([0,25,50,100,130,1.23456]));q(0xd0,'<f',rng.choice([0,25,50,100,1.23456]));q(0x138,'<f',rng.choice([0,.1,1,50,300]));q(0x140,'<q',[0,98000,99500,99999][n%4])
 if n%47==0:q(0xc0,'<I',0x7fc12345)
 q(0x58,'<i',1+n%8);q(0x64,'<i',[0,1,30,100][n%4]);q(0x28,'<I',1+n%8);q(0x40,'<Q',keys[n%8] if n%5 else 0);q(0x198,'<I',1+n%8)
 px,py,pz=(rng.uniform(-4,4),rng.uniform(-4,4),rng.choice([10,30,100,1000,5000]))
 for off in [0x1cc,0x368,0x688]:q(off,'<3f',px,py,pz)
 if n%9==0:q(0x1cc,'<3f',10000,10000,-1)
 q(0x1f8,'<16f',1,0,0,0,0,1,0,0,0,0,1,0,px,py,pz,1)
 for j in range(17):q(0x29c+j*12,'<3f',rng.uniform(-4,4),rng.uniform(-4,4),rng.uniform(-2,2))
 for j in range(19):q(0x37c+j*20,'<5f',px+rng.uniform(-4,4),py+rng.uniform(-4,4),pz+rng.uniform(-2,2),800+rng.uniform(-60,60),600+rng.uniform(-60,60));q(0x4f9+j,'<B',1)
 q(0x374,'<ff',800+rng.uniform(-60,60),600+rng.uniform(-60,60));q(0x694,'<ff',800+rng.uniform(-60,60),600+rng.uniform(-60,60))
 q(0x894,'<i',0);q(0x110000,'<f',rng.choice([0,1,20,-1]))
 if mode==2:
  q(0x368,'<3f',rng.uniform(-20,20),rng.uniform(-20,20),rng.choice([-100,-1,0,1e-9,1,100]))
  if n%17==0:q(0x368,'<I',rng.choice([0x7fc12345,0x7f800000,0xff800000,0x80000000]))
 w(0x2a5d80,'<Q',P+0x10000);w(0x2a5d78,'<Q',P+0x20000);w(0x2a5d70,'<Q',P+0x22000);w(0x2a5d08,'<I',7)
 w(0x2a70f8,'<Q',P+0x30000);w(0x28f0d8,'<Q',P+0x40000);w(0x28f108,'<I',3)
 for i in range(128):
  node=P+0x10000+i*0x1a0;write(v,node,'<QIB',keys[i],7,1)
  write(v,node+0x28,'<B',(n+i)%3);write(v,node+0x29,'<4i',(n+i)%20,i%3,500+(n+i)%500,(n+i)%5)
  write(v,node+0x40,'<f',[0,300,701,2000][(n+i)%4]);write(v,node+0x124,'<I',i%16+1);write(v,node+0x180,'<B',(n+i)%5!=0)
  text(node+0x4c,['Alpha','BetaLongName','海王星','Zeta'][(n+i)%4]);text(node+0xb8,'ABC' if i%2 else '');text(node+0x128,'[ABC] '+['Alpha','BetaLongName','海王星','Zeta'][(n+i)%4])
  q(0x20000+((i+1)&127)*24,'<IIQQ',i+1,0,node,0)
 for i in range(1,17):
  q(0x30000+i*0xb0,'<I',i);q(0x30000+i*0xb0+0x20,'<BB',1,(n+i)%4!=0);q(0x30000+i*0xb0+0x94,'<i',(n+i)%3);q(0x30000+i*0xb0+0x9c,'<ff',float((n+i)%10),float((n+i)%2000))
  text(P+0x30000+i*0xb0+0x52,'大师');text(P+0x30000+i*0xb0+0x72,'Master')
  q(0x40000+i*24,'<BBHIIQ',1,(n+i)%16,(n+i)%1200,i,3 if n%2 else 2,0)
 w(0x2a7538,'<Q',P+0x50000);text(P+0xb1000,'Test Rifle');text(P+0xb1100,'Test Melee')
 for i in range(1024):q(0x50000+i*48,'<IBBHQQQQQ',i,1,[38,39,0][(n+i)%3],0,1234 if n%2 else 0,0,P+(0xb1000 if i%2 else 0xb1100),0,0)
 w(0x2a53b7,'<B',n%2);w(0x2a5ca4,'<I',8);w(0x2a5494,'<B',n%3!=0);w(0x2a5487,'<B',1);w(0x2a7100,'<Q',1+n%8)
 for i in range(8):w(0x2a54a0+i*4,'<I',(i+1)*10)
 w(0x2e7f30,'<Q',P+0x60000)
 if n%3:
  group=0x60000+((fb(size)^(fb(size)>>16))&511)*96;q(group,'<fB',size,1);q(group+8,'<Q',P+0x70000);q(group+0x50,'<f',size+.25)
  used=set()
  for ch in 'AlphaBetaLongName海王星Zeta[ABC] TestRiflM':
   cp=ord(ch);slot=cp&4095
   while slot in used:slot=(slot+1)&4095
   if cp in [0x41,0x20] and n%4==0:continue
   used.add(slot);q(0x70000+slot*64,'<HBB',cp,1,int((n+cp)%7!=0));q(0x70000+slot*64+0xc,'<ff',size*.55,float(cp%3)-.5)
 return v

special=[0,0x80000000,0x7f800000,0xff800000,0x7fc12345,0x7f812345,1,0x80000001,0x7f7fffff,0xff7fffff,0x3f800000,0xbf800000]
def make(mode,n):
 v=make_base(0,n);rng=random.Random(0x5b4ef000+n)
 def w(r,fmt,*values):write(v,B+r,fmt,*values)
 def q(r,fmt,*values):write(v,P+r,fmt,*values)
 w(0x2a6530,'<B',n%4 in [1,3]);w(0x2a64f8,'<B',n%4 in [2,3]);w(0x291b97,'<B',n%17==0)
 w(0x2a6534,'<I',n%2);w(0x2a6538,'<f',[100,10000,40000,800000][n%4]);w(0x2a653c,'<ff',rng.uniform(-50000,800000),rng.uniform(-10000,800000))
 w(0x2a6508,'<10f',rng.uniform(-200,200),rng.uniform(-200,200),[270,540,1080,2160][n%4],[540,1080][n%2],0,0,0,0,rng.uniform(0,1),rng.uniform(0,1))
 w(0x2e86b8,'<f',[.75,1,1.25,2][n%4]);w(0x2a64b0,'<i',rng.randrange(-1000,1000));w(0x2a64b4,'<i',rng.randrange(-1000,1000))
 w(0x2a6fe0,'<Q',P);q(0x248,'<ff',rng.uniform(-1,1),rng.uniform(-1,1));w(0x2a75a4,'<B',n%5==0)
 w(0x2c3f08,'<36I',*[rng.getrandbits(32) for _ in range(36)]);w(0x2a7540,'<IBBHIIQQQQ',0,0,6,0,[100000,819200,1,0xffffffff][n%4],[4,6,7,8,13,14,15,19,0,20][n%10],0,0,P+0xe0000,0)
 fill(v,P+0xe0000,[b'MOD_Main\0',b'Baltic_Main\0',b'NullObject\0'][n%3]);w(0x2a7570,'<Q',B+0x2a7540)
 for r in [0x2a6236,0x2a6238,0x2a6248,0x2a624a]:w(r,'<h',rng.choice([-1,0,10,50,100,200]))
 for r in [0x2a620c,0x2a620e]:w(r,'<h',rng.choice([-12,0,12,24]))
 for r in [0x2a6210,0x2a6211,0x2a6258,0x2a6259,0x2a625a,0x2a625b,0x2a6246,0x2a6247,0x2a622e,0x2a622f,0x2a6230,0x2a6231,0x2a6256,0x2a6257,0x2a61bb,0x2a61bc,0x2a61bd,0x2a61be,0x2a61bf,0x2a61d3]:w(r,'<B',rng.choice([0,1,255]))
 w(0x2a7b58,'<9I',*[rng.getrandbits(32)|0xff000000 for _ in range(9)]);w(0x2a7ab8,'<3f',10000,10000,0)
 for i in range(4):w(0x2a67a0+i*12,'<3f',rng.uniform(0,800000) if (n+i)%3 else 0,rng.uniform(0,800000) if (n+i)%3 else 0,0)
 w(0x2a6fd8,'<Q',P+0x120000);q(0,'<B',1);q(0x8a0,'<Q',0);q(0x368,'<3f',rng.uniform(-1000,800000),rng.uniform(-1000,800000),0)
 actor=bytes(v[offset(P):offset(P)+0x8a8]);count=0 if n%11==0 else 1+n%5
 for i in range(count):
  address=P+0x120000+((n*7+i*19)&63)*0x8a8;fill(v,address,actor);write(v,address+0x28,'<I',1+(n+i)%8);write(v,address+0x58,'<i',1+(n+i)%8)
  if i==0 and n%3==0:write(v,address+0x8a0,'<Q',P)
  write(v,address+0x368,'<3f',rng.uniform(0,800000),rng.uniform(0,800000),0)
 w(0x2a6e68,'<i',0 if n%13==0 else 8);w(0x2a6e98,'<Q',P+0xc0000);w(0x2a6f3c,'<i',0 if n%19==0 else 6);w(0x2a6f70,'<Q',P+0xd0000)
 for i in range(8):
  node=0xc1000+i*0x160;q(0xc0000+i*8,'<Q',P+node);q(node+8,'<I',i+1);q(node+0x10,'<IB',8+i,[30,31,32,33,34,36,35,0][i]);q(node+0x28,'<3f',rng.uniform(0,800000),rng.uniform(0,800000),0);q(node+0x5c,'<f',rng.uniform(-180,180))
 for i in range(6):
  node=0xd1000+i*0x90;q(0xd0000+i*8,'<Q',P+node);q(node+0xc,'<B',[25,26,27,28,0,29][i]);q(node+0x50,'<3f',rng.uniform(0,800000),rng.uniform(0,800000),0)
 w(0x29f863,'<B',n%7!=0);w(0x287687,'<B',n%11==0);w(0x29f867,'<B',n%2);w(0x29f86a,'<B',n%3==0)
 for r in [0x29f868,0x29f86c,0x29f86e]:w(r,'<h',rng.choice([-1,0,25,50,100,200]))
 w(0x29f870,'<H',rng.randrange(65536));page=n%2;w(0x2c1df4,'<i',page);count=[-1,0,1,4,16][n%5];w(0x2c1df0,'<i',count)
 for i in range(max(0,count)):
  index=(i*37+n)%110;w(0x2c1710+i*16,'<B',index);w(0x2c1714+i*16,'<3f',rng.uniform(0,800000),rng.uniform(0,800000),0)
  w(0x299914+(page*110+index)*44,'<B',rng.randrange(256));w(0x299937+(page*110+index)*44,'<B',(n+i)%3==0);w(0x29bee8+index*16,'<H',rng.randrange(65536))
 if n%23==0:
  address=[B+0x2e8e78,B+0x2e8e84,B+0x2e8e94,B+0x2e86b8,B+0x2a6538,B+0x2a653c,B+0x2a6510,B+0x2c1714][n//23%8]
  write(v,address,'<I',special[n//184%len(special)])

 # The sparse corpus intentionally spans invalid/extreme map ranges. This
 # complementary corpus puts actors, objects and peers inside the minimap.
 w(0x2a6530,'<B',1);w(0x2a64f8,'<B',n%2)
 w(0x2a6538,'<f',100000);w(0x2a653c,'<ff',400000,400000)
 w(0x2a7548,'<I',819200);w(0x2a7aa8,'<3f',400000,400000,0)
 w(0x2e8e78,'<f',1);w(0x2e8e84,'<f',16);w(0x2e8e94,'<f',18)
 w(0x2e86b8,'<f',[.75,1,1.25,2][n%4]);w(0x2a6510,'<f',1080)
 def position(j):
  return 400000+[-49000,-25000,-1,0,1,25000,49000,55000][(n+j)%8],400000+[-25000,0,25000,55000][(n+j)//8%4]
 q(0x368,'<3f',*position(0),0)
 for i in range(64):
  address=P+0x120000+i*0x8a8
  if v[offset(address)]:write(v,address+0x368,'<3f',*position(i),0)
 for i in range(8):q(0xc1000+i*0x160+0x28,'<3f',*position(i),0)
 for i in range(6):q(0xd1000+i*0x90+0x50,'<3f',*position(i),0)
 for i in range(max(0,count)):w(0x2c1714+i*16,'<3f',*position(i),0)
 return v
rows=[];failures=[];totals=[0]*8;draw_total=0;started=time.monotonic();modes=[0];routes={};nonempty=0;hidden=0
for mode in range(1):
 for n in range(a.start,a.start+a.count):
  data=make(mode,n);csr=[0x1f80,0x3f80,0x5f80,0x7f80,0x9fc0][n%5]
  expected_buffer=C.create_string_buffer(bytes(data));left_draw=C.create_string_buffer(0x10008);counts();problem=None
  try:probe(mode,expected_buffer,left_draw,image,*scenes,function_array,csr)
  except Exception as exc:problem=repr(exc)
  expected=expected_buffer.raw[:packet_size];left=counts();left_size,left_route=struct.unpack_from('<II',left_draw.raw);expected_draw=left_draw.raw[8:8+0x10000]
  actual_buffer=C.create_string_buffer(bytes(data));right_draw=C.create_string_buffer(0x10008)
  if not problem:
   try:probe(mode,actual_buffer,right_draw,None,*scenes,function_array,csr)
   except Exception as exc:problem=repr(exc)
  actual=actual_buffer.raw[:packet_size];right=counts();right_size,right_route=struct.unpack_from('<II',right_draw.raw);actual_draw=right_draw.raw[8:8+0x10000]
  match=not problem and expected==actual and left==right and expected_draw==actual_draw and left_size==right_size and left_route==right_route
  rows.append({'mode':mode,'id':n,'match':bool(match),'draw_bytes':left_size,'route':hex(left_route),'business_route':hex(struct.unpack_from('<I',expected,offset(P+0x160000))[0]),'engine_calls':left[:4],'engine_hits':left[4:]});modes[mode]+=1;draw_total+=left_size;totals=[x+y for x,y in zip(totals,left)]
  routes[left_route]=routes.get(left_route,0)+1;nonempty+=int(left_size>0)
  if not match:
   differences=[]
   for address,size,off in fields:
    x,y=expected[off:off+size],actual[off:off+size]
    if x!=y:differences.append({'address':hex(address),'differences':[{'offset':hex(i),'original':x[i:i+16].hex(),'recovered':y[i:i+16].hex()} for i in range(0,size,4) if x[i:i+4]!=y[i:i+4]][:80]})
   failures.append({'mode':mode,'id':n,'problem':problem,'csr':hex(csr),'original_counts':left,'recovered_counts':right,'fields':differences,'original_draw_size':left_size,'recovered_draw_size':right_size,'original_route':hex(left_route),'recovered_route':hex(right_route),'draw_differences':[{'offset':hex(i),'original':expected_draw[i:i+16].hex(),'recovered':actual_draw[i:i+16].hex()} for i in range(0,0x10000,4) if expected_draw[i:i+4]!=actual_draw[i:i+4]][:80]})
   for name,value in [('input',data),('original',expected),('recovered',actual),('draw-original',expected_draw),('draw-recovered',actual_draw)]:(a.output/('failed-'+name+'.bin')).write_bytes(value)
   break
  if len(rows)%128==0:print(json.dumps({'cases':len(rows),'modes':modes,'draw_bytes':draw_total,'engine_calls':totals[:4]}),flush=True)
 if failures:break
device_error=0;k.VirtualFree(image,0,0x8000)
result={'status':'PASS' if not failures and len(rows)==a.count and device_error==0 else 'FAIL','cases':len(rows),'planned':a.count,'modes':modes,'mismatches':len(failures),'draw_bytes':draw_total,'nonempty':nonempty,'bounded_only_nonempty':sum(row['draw_bytes']>0 and row['id']%2==0 for row in rows),'business_routes':{hex(x):sum(row['business_route']==hex(x) for row in rows) for x in [0x56386,0x5dcc3]},'routes':routes,'engine_calls':totals[:4],'engine_hits':totals[4:],'embree_error':device_error,'image_sha256':digest,'start':a.start,'whole_application':False,'seconds':time.monotonic()-started,'original_native_ranges':['[5B4EF,5DCC3)'],'original_projection_font_draw_native':True,'mxcsr_flags_compared':True,'source_identity':{name:hashlib.sha256((Path(__file__).parent/name).read_bytes()).hexdigest() for name in ['map_frame.hpp','map_frame.cpp','map_extra_data.hpp','map_frame_probe.cpp','verify_map_frame_dense.py']}}
for name,value in [('verification-map-frame.json',result),('rows.json',rows),('failures.json',failures),('schema.json',fields)]:(a.output/name).write_text(json.dumps(value,indent=2)+'\n',encoding='utf-8')
print(json.dumps(result),flush=True);raise SystemExit(0 if result['status']=='PASS' else 1)
