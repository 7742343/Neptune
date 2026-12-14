"""EB2: C++ structural inverse proof versus the supplied Python bytecode.

Synthetic arithmetic function inputs only, not a current game decoder or DMA.
Run with the supplied reference's Python 3.12, without importing its launcher.
"""
from pathlib import Path
import argparse,ctypes as C,json,random,socket,struct,sys
assert socket.gethostname().upper()=='PC-20260922EB2'
p=argparse.ArgumentParser()
for n in ('probe','reference','output'):p.add_argument('--'+n,type=Path,required=True)
a=p.parse_args();sys.path.insert(0,str(a.reference));sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
from decoder_inverse import prove_inverse
lib=C.CDLL(str(a.probe));fn=lib.pointer_inverse_probe
fn.argtypes=[C.c_void_p,C.c_size_t,C.c_uint64,C.c_void_p,C.c_size_t,C.c_uint64];fn.restype=C.c_int
MASK=(1<<64)-1;rng=random.Random(93)
def mov(value):return b'\x48\xb8'+struct.pack('<Q',value&MASK)
def code(body,va):return b'\x48\x8d\x05'+struct.pack('<i',0x33330000-va-7)+b'\x48\x8b\xca'+body+b'\x48\x8b\xc1\xc3'
ops=[]
for i in range(24):
 value=rng.getrandbits(64);count=rng.randrange(256);odd=rng.getrandbits(64)|1
 ops.extend([(mov(value)+b'\x48\x31\xc1',mov(value)+b'\x48\x31\xc1'),
  (mov(value)+b'\x48\x01\xc1',mov(value)+b'\x48\x29\xc1'),
  (b'\x48\xc1\xc1'+bytes([count]),b'\x48\xc1\xc9'+bytes([count])),
  (mov(odd)+b'\x48\x0f\xaf\xc8',mov(pow(odd,-1,1<<64))+b'\x48\x0f\xaf\xc8'),
  (b'\x80\xf5'+bytes([count]),b'\x80\xf5'+bytes([count])),
  (b'\x66\x81\xc1'+struct.pack('<H',value&65535),b'\x66\x81\xe9'+struct.pack('<H',value&65535))])
ops.extend([(b'\x48\xf7\xd1',b'\x48\xf7\xd1'),(b'\x48\xf7\xd9',b'\x48\xf7\xd9'),
 (b'\x48\x0f\xc9',b'\x48\x0f\xc9'),(b'\x48\xff\xc1',b'\x48\xff\xc9'),(b'',b'')])
pairs=list(ops)
for i in range(96):
 selected=[rng.choice(ops) for _ in range(rng.randrange(1,10))]
 pairs.append((b''.join(x[0] for x in selected),b''.join(x[1] for x in selected[::-1])))
for body in [b'\x31\xc9',b'\x48\xc1\xe1\x01',b'\x48\x89\xc1',b'\x48\x6b\xc9\x02',
 b'\x48\x83\xc0\x01\x48\x31\xc1',b'\x48\xd3\xc1',b'\x48\x8d\x49\x01']:
 pairs.append((body,body))
pairs += [(d,e+b'\x48\xff\xc1') for d,e in ops[:48]]
rows=[];bad=[];accepted=0
for i,(d,e) in enumerate(pairs):
 dv=0x100000+i*0x2000;ev=dv+0x1000;d=code(d,dv);e=code(e,ev)
 try:prove_inverse(d,e,dv,ev);expected=True;reason='ok'
 except Exception as ex:expected=False;reason=str(ex)
 got=fn(d,len(d),dv,e,len(e),ev);equal=(got==1)==expected;accepted+=expected
 row={'case':i,'expected':expected,'actual':got,'reason':reason,'pass':equal};rows.append(row)
 if not equal:bad.append(dict(row,decoder=d.hex(),encoder=e.hex()))
result={'status':'FAIL' if bad else 'PASS','cases':len(rows),'accepted':accepted,'rejected':len(rows)-accepted,'mismatches':bad,'scope':'supplied local reference inverse proof, synthetic arithmetic bytes, not live game','rows':rows}
a.output.parent.mkdir(parents=True,exist_ok=True);a.output.write_text(json.dumps(result,indent=2),encoding='utf-8')
print(json.dumps({k:v for k,v in result.items() if k!='rows'}));sys.exit(bool(bad))
