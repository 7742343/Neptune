"""Both original instance-preparation ranges, original math/PRNG/table helpers.
Explicit caller-owned tables only. EB2; not DMA, complete worker or application.
"""
from pathlib import Path
import argparse,ctypes as C,hashlib,json,socket,struct,sys,time
assert socket.gethostname().upper()=='PC-20260922EB2'
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for n in ['image','probe','output']:p.add_argument('--'+n,type=Path,required=True)
a=p.parse_args();a.output.mkdir(exist_ok=False);raw=a.image.read_bytes()
assert hashlib.sha256(raw).hexdigest()=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
B,H,S=0x140000000,0x7c000000000,0x7f000000000;MASK=(1<<64)-1
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
for base,size in [(B,(len(raw)+4095)&~4095),(H,0x200000),(S,0x100000)]:u.mem_map(base,size)
u.mem_write(B,raw)
fn=C.CDLL(str(a.probe)).geometry_mesh_validation_probe;fn.argtypes=[C.c_void_p,C.c_uint32,C.c_void_p,C.c_uint32,C.c_void_p,C.c_void_p];fn.restype=C.c_uint32
def bits(f):return struct.unpack('<I',struct.pack('<f',f))[0]
def h64(v):
 h=0xcbf29ce484222325
 for _ in range(8):h=((h^(v&255))*0x100000001b3)&MASK;v>>=8
 return h
def h32(v):
 h=0xcbf29ce484222325
 for _ in range(4):h=((h^(v&255))*0x100000001b3)&MASK;v>>=8
 return h
def hpair(k):return ((h64(k[1])<<16)^h64(k[0]))&MASK
class Seed:
 def __init__(self):self.b=bytearray(bytes([0xa5])*0x200000);self.used=0x4000;self.live={};self.nodes={}
 def put(self,p,f,*v):struct.pack_into(f,self.b,p-H,*v)
 def get(self,p,f='<Q'):return struct.unpack_from(f,self.b,p-H)[0]
 def alloc(self,n):
  off=(self.used+15)&~15;self.used=off+n;self.live[off]=n;return H+off
 def table(self,p,n):
  head=self.alloc(n);buckets=self.alloc(128);self.put(head,'<QQ',head,head);self.put(buckets,'<16Q',*[head]*16);self.put(p,'<fIQQQQQQQ',1.,0xa5a5a5a5,head,0,buckets,buckets+128,buckets+128,7,8)
 def node(self,table,key,n,pair=False,key32=False):
  if (table,key) in self.nodes:return self.nodes[table,key],False
  q=self.alloc(n);self.put(q+16,'<QQ' if pair else '<I' if key32 else '<Q',*(key if pair else (key,)))
  if n>32:self.b[q-H+32:q-H+n]=bytes(n-32)
  head=self.get(table+8);bucket=(hpair(key) if pair else h32(key) if key32 else h64(key))&7;buckets=self.get(table+24);first=self.get(buckets+bucket*16);last=self.get(buckets+bucket*16+8)
  before=first;prev=self.get(before+8);self.put(q,'<QQ',before,prev);self.put(prev,'<Q',q);self.put(before+8,'<Q',q);self.put(table+16,'<Q',self.get(table+16)+1)
  self.put(buckets+bucket*16,'<Q',q)
  if last==head:self.put(buckets+bucket*16+8,'<Q',q)
  self.nodes[table,key]=q;return q,True
state={}
def reg(n,v=None):
 r=getattr(X,'UC_X86_REG_'+n.upper())
 if v is None:return u.reg_read(r)
 u.reg_write(r,v if n.lower().startswith('xmm') else v&MASK)
def get(p,f='<Q'):return struct.unpack(f,u.mem_read(p,struct.calcsize(f)))[0]
def put(p,f,*v):u.mem_write(p,struct.pack(f,*v))
def ret(v=0):sp=reg('rsp');reg('rip',get(sp));reg('rsp',sp+8);reg('rax',v)
def hook(emu,pc,size,user):
 if pc in [B+0x2bd63,B+0x2f882]:state['done']=True;emu.emu_stop();return
 r=pc-B
 if r==0xb4e5c:
  old=reg('rcx');n=reg('rdx');size=state['live'].pop(old-H);off=(state['used']+15)&~15;state['used']=off+n;assert state['used']<=0x200000
  u.mem_write(H+off,bytes(u.mem_read(old,min(size,n))));state['live'][off]=n;state['events'] += [4,old-H,n];ret(H+off);return
 if r==0xf514c:
  n=reg('rcx');off=(state['used']+15)&~15;state['used']=off+n;assert state['used']<=0x200000;state['live'][off]=n;state['events'] += [1,off,n];ret(H+off);return
 if r in [0xf5188,0x1027d0,0xf4f40,0xb4dd4]:
  off=reg('rcx')-H;assert off in state['live'],(hex(pc),hex(reg('rcx')));n=state['live'].pop(off);state['events'] += [2,off,n];ret();return
 if r==0x1099c0:
  x=bytes(u.mem_read(reg('rcx'),reg('r8')));y=bytes(u.mem_read(reg('rdx'),reg('r8')));ret((x>y)-(x<y));return
 if r==0x109620:
  if reg('r8'):u.mem_write(reg('rcx'),bytes([reg('rdx')&255])*reg('r8'))
  ret(reg('rcx'));return
 if r==0x108f80:
  if reg('r8'):u.mem_write(reg('rcx'),bytes(u.mem_read(reg('rdx'),reg('r8'))))
  ret(reg('rcx'));return
 assert B<=pc<B+len(raw),hex(pc)
u.hook_add(U.UC_HOOK_BLOCK,hook)
for stop in [0x2bd63,0x2f882]:u.hook_add(U.UC_HOOK_CODE,hook,begin=B+stop,end=B+stop)
def fault(emu,access,address,size,value,user):state['fault']={'pc':hex(reg('rip')),'address':hex(address),'access':access};return False
u.hook_add(U.UC_HOOK_MEM_INVALID,fault)
def signature(values):
 out=0
 for i in range(0,len(values),max(len(values)>>4,1)):out=(out*131+values[i])&0xffffffff
 return out

def make(dynamic,scenario,n,csr):
 s=Seed();now=100000
 for i,sz in enumerate([480,24,32,480,312,88]):s.table(H+i*64,sz)
 for i in range(n):
  key=0x500000+i*4096;q,_=s.node(H,key,480);s.table(q+216,24);s.put(q+32,'<B',i%2)
  shape_type=6 if scenario>=12 else 5;s.put(q+152,'<I',shape_type)
  if shape_type==5:
   verts=4+i;indices=6+3*i;narrow=scenario in [1,5,7,8,9,10,11];allocation=s.alloc(12*verts+4+indices*4);index_data=allocation+12*verts+4
   s.put(q+288,'<II',indices*(2 if narrow else 4),12*verts);s.put(q+296,'<QQI',allocation,allocation,verts);s.put(q+416,'<QIB',index_data,indices,narrow)
   values=[j%verts for j in range(indices)]
   for j in range(verts*3):s.put(allocation+j*4,'<f',j/4)
   s.put(index_data,'<'+('H' if narrow else 'I')*indices,*values)
   if scenario==2:s.put(q+288+(i%2)*4,'<I',0)
   if scenario==3:s.put(allocation+(i%(verts*3))*4,'<I',[0x7fc12345,0x7f800000,bits(1e9),bits(-1e9)][i%4])
   if scenario==4:s.put(index_data+(i%indices)*4,'<I',verts)
   if scenario==5:s.put(index_data+(i%indices)*2,'<H',verts)
   if scenario==6:s.put(q+280,'<B',1)
   if scenario in [7,8,9,10]:
    group_key=verts|(indices<<16);group,new=s.node(H+320,group_key,88,key32=True)
    if new:s.table(group+24,40)
    code=signature(values)+(1 if scenario==8 else 0);chunk,_=s.node(group+24,code,40,key32=True)
    data=s.alloc(32) if scenario!=9 else 0
    if data:s.put(data,'<8I',*[j%verts for j in range(8)])
    s.put(chunk+24,'<QII',data,8,0xabcdef12)
   if scenario==10:s.put(q+32,'<B',1)
   if scenario==11:s.put(allocation+(verts*3-1)*4,'<I',1 if i%2 else 0x80000001)
  else:
   rows,cols=4+i,4;count=rows*cols;allocation=s.alloc(count*16+16);data=allocation+12*count+4;dimensions=data+count*4
   s.put(q+292,'<I',count*4);s.put(q+296,'<QQI',allocation,allocation,count);s.put(q+376,'<II',rows,cols);s.put(q+428,'<I',count);s.put(q+456,'<QQ',data,dimensions)
   for j in range(count):s.put(data+j*4,'<hH',((j*511+32768)%65536)-32768,j&65535)
   s.put(dimensions,'<IIHH',0,cols,cols,rows)
   if scenario==13:s.put(q+292,'<I',count*4-1)
   if scenario==14:s.put(q+280,'<B',1)
   if scenario in [15,16,17,18]:
    s.put(q+32,'<B',1);old,_=s.node(H+192,key,480);s.table(old+216,24);mesh_key=0x900000+i*4096;s.put(old+208,'<Q',mesh_key)
    if scenario!=18:
     mesh,_=s.node(H+256,mesh_key,312);s.table(mesh+232,24);copied=s.alloc(count*4);s.b[copied-H:copied-H+count*4]=s.b[data-H:data-H+count*4];s.put(mesh+208,'<Q',copied);s.put(mesh+224,'<I',count)
     if scenario==16:s.put(copied,'<H',1)
     if scenario==17:s.put(mesh+224,'<I',count+1)
   if scenario==19:s.put(q+152,'<I',4)
 return s,[dynamic,now,csr]
def original(seed,cfg):
 dynamic,now,csr=cfg;state.clear();state.update(used=seed.used,live=dict(seed.live),events=[],done=False)
 u.mem_write(H,bytes(seed.b));u.mem_write(S,bytes([0xa5])*0x100000);sp=S+0x70000;bp=sp+0x100
 locations=([bp+0xd0,bp+0x3b0,bp+0x370,B+0x2a4ae0,B+0x2a4ca0,B+0x2a4ba0] if dynamic else [bp+0xe0,bp+0x390,bp+0x2a0,B+0x2a4b20,B+0x2a4aa0,B+0x2a4c60])
 for i,address in enumerate(locations):u.mem_write(address,bytes(seed.b[i*64:(i+1)*64]))
 for name in ['rax','rbx','rcx','rdx','rsi','rdi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:reg(name,0)
 reg('rsp',sp);reg('rbp',bp);reg('xmm12',int.from_bytes(struct.pack('<4I',*[0x7fffffff]*4),'little'));reg('xmm13',int.from_bytes(struct.pack('<4f',*[1e9]*4),'little'));reg('mxcsr',csr);reg('eflags',0x202);put(sp+(0x50 if dynamic else 0x58),'<Q',now)
 try:u.emu_start(B+(0x2b9d4 if dynamic else 0x2f4f3),0,count=20000000)
 except (U.UcError,AssertionError):
  (a.output/'oracle-fault.json').write_text(json.dumps({'cfg':cfg,'state':state},indent=2));raise
 assert state['done'],hex(reg('rip'))
 for i,address in enumerate(locations):u.mem_write(H+i*64,bytes(u.mem_read(address,64)))
 out=bytearray(struct.pack('<4I',len(state['events'])//3,len(state['live']),6,0));out+=struct.pack('<'+'Q'*len(state['events']),*state['events']);out+=u.mem_read(H,384)
 for off,nbytes in sorted(state['live'].items()):out+=struct.pack('<QQ',off,nbytes)+u.mem_read(H+off,nbytes)
 return bytes(out)
cases=[(d,s,n,csr) for d in [0,1] for s in range(20) for n in [0,1,9,33] for csr in [0x1f80,0x9fc0]]
rows=[];failures=[];compared=0;start=time.monotonic()
for dynamic,scenario,n,csr in cases:
 seed,cfg=make(dynamic,scenario,n,csr);expected=original(seed,cfg);packed=C.create_string_buffer(bytes(seed.b[:seed.used]));live=[x for item in sorted(seed.live.items()) for x in item]
 live_arg=(C.c_uint64*len(live))(*live);cfg_arg=(C.c_uint64*len(cfg))(*cfg);out=C.create_string_buffer(0x240000)
 length=fn(packed,seed.used,live_arg,len(live)//2,cfg_arg,out);observed=out.raw[:length];ok=expected==observed;compared+=len(expected);row={'dynamic':dynamic,'scenario':scenario,'shapes':n,'mxcsr':csr,'match':ok};rows.append(row)
 if not ok:
  diffs=[{'offset':i,'expected':expected[i:i+16].hex(),'observed':observed[i:i+16].hex()} for i in range(min(len(expected),len(observed))) if expected[i]!=observed[i]]
  failures.append({**row,'expected_size':len(expected),'observed_size':len(observed),'differences':diffs[:16]});(a.output/'expected.bin').write_bytes(expected);(a.output/'observed.bin').write_bytes(observed);break
 if len(rows)%128==0:print(json.dumps({'cases':len(rows),'mismatches':0}),flush=True)
result={'status':'FAIL' if failures else 'PASS','cases':len(rows),'planned':len(cases),'mismatches':len(failures),'bytes_compared':compared,'seconds':time.monotonic()-start,'scope':'both original mesh-validation ranges; original signature,transfer lookup,index validators,table helpers; full heap/alloc/free/realloc order; not complete worker/DMA/application'}
for name,value in [('result',result),('rows',rows),('failures',failures)]: (a.output/(name+'.json')).write_text(json.dumps(value,indent=2))
print(json.dumps(result));raise SystemExit(bool(failures))
