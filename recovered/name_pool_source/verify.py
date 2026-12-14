"""EB2 only: current-profile name-root logic against supplied local bytecode.

All target bytes are isolated function inputs. Code-window hashes are explicit
test inputs in BOTH implementations, never enabled in the production entry.
This does not establish a current game's code-window/decoder positive path.
"""
from pathlib import Path
from types import SimpleNamespace
import argparse,collections,ctypes as C,hashlib,json,random,socket,struct,sys
assert socket.gethostname().upper()=='PC-20260922EB2'
p=argparse.ArgumentParser()
for n in ('probe','reference','output'):p.add_argument('--'+n,type=Path,required=True)
p.add_argument('--world',action='store_true',help='Compare the fresh world/map-id producer with current_business_material')
p.add_argument('--compat',action='store_true',help='Exercise the reference same-version header-only mismatch branch')
p.add_argument('--revalidation',action='store_true',help='Compare meaningful-field revalidation while adjacent live bytes change')
a=p.parse_args();sys.path.insert(0,str(a.reference));sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import name_root_recovery as ref
import current_business_material as material
import current_build_fingerprint as fingerprint
from raw_decoder_material import recover_exact
lib=C.CDLL(str(a.probe));fn=lib.name_pool_world_probe if a.world else lib.name_pool_source_probe
READ=C.CFUNCTYPE(C.c_bool,C.c_void_p,C.c_uint64,C.c_void_p,C.c_size_t)
fn.argtypes=[READ,C.c_void_p,C.POINTER(C.c_uint64),C.c_void_p,C.c_void_p,C.c_size_t,C.c_void_p,C.POINTER(C.c_uint64),C.c_void_p];fn.restype=C.c_uint
MASK=(1<<64)-1;SIZE,STAMP,HASH=ref.IDENTITY;original_windows=ref.CODE_WINDOWS
original_anchors=fingerprint.ANCHORS
rng=random.Random(93);rows=[];bad=[]

# Reuse the existing cluster-stage test's exact linear inverse for map ids.
basis={}
for bit in range(32):
 value=1<<bit;source=value;value=(((value>>15)|(value<<17))^((value&0xffff8000)<<1))&0xffffffff
 while value:
  top=value.bit_length()-1
  if top not in basis:basis[top]=(value,source);break
  row,preimage=basis[top];value^=row;source^=preimage
assert len(basis)==32
def encode_map(value):
 value^=0xa7c3c78b;source=0
 while value:
  row,preimage=basis[value.bit_length()-1];value^=row;source^=preimage
 return source^0xf6a4e94c
def rotate(x,n):return ((x<<n)|(x>>(64-n)))&MASK
def function(body,va):return b'\x48\x8d\x05'+struct.pack('<i',0x33330000-va-7)+b'\x48\x8b\xca'+body+b'\x48\x8b\xc1\xc3'
class Memory:
 def __init__(self):self.regions=[];self.seen=collections.Counter();self.exact_seen=collections.Counter();self.fail=None;self.change=None;self.trace=[];self.mutations=[]
 def add(self,address,data):self.regions.append((address,bytes(data)))
 def read(self,address,size):
  self.trace.append((address,size));self.seen[address]+=1;self.exact_seen[address,size]+=1
  if address==self.fail:raise ValueError('explicit failed read')
  for start,data in reversed(self.regions):
   if start<=address and address+size<=start+len(data):
    out=data[address-start:address-start+size]
    if address==self.change and self.seen[address]>=2:out=bytes([out[0]^1])+out[1:]
    for at,length,offset,value in self.mutations:
     if (address,size)==(at,length) and self.exact_seen[address,size]>=2:
      out=out[:offset]+value+out[offset+len(value):]
    return out
  raise ValueError('explicit missing bytes')
 def reset(self):self.seen.clear();self.exact_seen.clear();self.trace.clear()
cases=['valid']*32+['long_encoder_'+str(i) for i in range(1,9)]+[
 'identity','anchor','gate','decoder_slot','decoder_bytes','inverse','first','second','container','root',
 'count_zero','count_small','count_high','chunk','entry','name_empty','name_nonascii','name_unterminated',
 'map_bound','production_anchor_reject']
cases += ['fail_'+str(i) for i in range(16)]+['change_'+str(i) for i in range(16)]
if a.world:cases += ['world_raw_zero','world_null','world_unaligned','world_range','map_zero',
 'world_fail','map_read_fail','world_changed','map_changed']
if a.revalidation:
 cases=['stable']+[f'gate_unused_{gate}_{offset}' for gate in range(4) for offset in (8,16,24,32) if (gate,offset)!=(2,32)]
 cases += [f'gate_status_{gate}' for gate in range(4)]+[f'gate_decoder_{gate}' for gate in range(4)]
 cases += ['gate_encoder','container_unused','container_root','count_growth','count_shrink_valid',
  'count_too_small','count_too_large','name_suffix','name_suffix_cross_page','name_value','name_terminator',
  'name_nonascii_recheck','name_empty_recheck']
for case,mode in enumerate(cases):
 base=0x60000000+case*0x20000000;dv=0x22000000;ev=0x23000000
 key=rng.getrandbits(64);rotation=rng.randrange(1,64)
 encode=lambda value:((value>>rotation)|(value<<(64-rotation)))&MASK^key
 decode_body=b'\x48\xb8'+struct.pack('<Q',key)+b'\x48\x31\xc1\x48\xc1\xc1'+bytes([rotation])
 encode_body=b'\x48\xc1\xc9'+bytes([rotation])+b'\x48\xb8'+struct.pack('<Q',key)+b'\x48\x31\xc1'
 if mode.startswith('long_encoder_'):encode_body=b'\x90'*int(mode.rsplit('_',1)[1])+encode_body
 if mode=='inverse':encode_body+=b'\x48\xff\xc1'
 d=function(decode_body,dv);e=function(encode_body,ev);memory=Memory()
 image=SimpleNamespace(module_base=base,size=SIZE,timestamp=STAMP-(mode=='identity'),headers_sha256=HASH,
  sections=[SimpleNamespace(rva=0,virtual_size=SIZE,readable_executable=True,characteristics=0x60000000)])
 if a.compat:image.headers_sha256='0'*64
 windows=[];hashes=b''
 for index,(rva,length,_) in enumerate(original_windows):
  data=bytes((x+index*37)&255 for x in range(length));digest=hashlib.sha256(data).hexdigest();windows.append((rva,length,digest));hashes+=bytes.fromhex(digest)
  if mode=='anchor' and index==0:data=bytes([data[0]^1])+data[1:]
  memory.add(base+rva,data)
 ref.CODE_WINDOWS=tuple(windows)
 fingerprint.ANCHORS=original_anchors[:2]+tuple(windows)
 for rva,length,expected in original_anchors[:2]:
  value=bytes.fromhex(expected);assert len(value)==length
  memory.add(base+rva,value)
 for index,gate in enumerate(ref.GATES):
  data=bytearray(48);struct.pack_into('<Q',data,32,ev);struct.pack_into('<Q',data,40,dv+(8 if mode=='decoder_slot' and index==1 else 0))
  if mode=='gate' and index==1:struct.pack_into('<Q',data,0,1)
  memory.add(base+gate,data)
 memory.add(dv,(d if mode!='decoder_bytes' else d[:-1]+b'\x90')+bytes(4096-len(d)))
 memory.add(ev,e+bytes(4096-len(e)))
 first,second,container,root,chunk,entry=[0x41000000+i*0x10000 for i in range(6)]
 map_id=[0,1,16771,16772,2000000][case%5];count=2000001
 if a.revalidation:map_id=16772
 if mode=='map_bound':map_id=2000001
 if mode=='count_zero':count=0
 if mode=='count_small':count=map_id
 if mode=='count_high':count=0x80000000
 if case%3==0:entry=(entry&~4095)+0xfe8 # name begins8 bytes before the next page
 if a.revalidation:entry=0x41050000+(0xfe8 if mode=='name_suffix_cross_page' else 0)
 first_value=0 if mode=='first' else first;second_value=0 if mode=='second' else second
 container_value=0 if mode=='container' else container;root_value=0 if mode=='root' else root
 chunk_value=0 if mode=='chunk' else chunk;entry_value=0 if mode=='entry' else entry
 memory.add(base+ref.GLOBAL,struct.pack('<Q',encode(first_value)))
 memory.add(first,struct.pack('<Q',encode(second_value)));memory.add(second,struct.pack('<Q',encode(container_value)))
 memory.add(container,struct.pack('<QQQ',encode(root_value),0xdeadbeef,encode(count)))
 memory.add(root+map_id//16772*8,struct.pack('<Q',chunk_value));memory.add(chunk+map_id%16772*8,struct.pack('<Q',entry_value))
 text=('FixtureMap'+str(case)).encode()
 if mode=='name_empty':text=b''
 if mode=='name_nonascii':text=b'X\x7fY'
 name_bytes=(text+b'\0').ljust(64,b'Q')
 if mode=='name_unterminated':name_bytes=b'A'*64
 memory.add(entry+16,name_bytes)
 count_after=count
 if mode.startswith('gate_unused_'):
  _,_,gate,offset=mode.split('_');memory.mutations.append((base+ref.GATES[int(gate)],48,int(offset),struct.pack('<Q',0x1122334455667788)))
 if mode.startswith('gate_status_'):memory.mutations.append((base+ref.GATES[int(mode.rsplit('_',1)[1])],48,0,struct.pack('<Q',1)))
 if mode.startswith('gate_decoder_'):memory.mutations.append((base+ref.GATES[int(mode.rsplit('_',1)[1])],48,40,struct.pack('<Q',dv+8)))
 if mode=='gate_encoder':memory.mutations.append((base+ref.GATES[2],48,32,struct.pack('<Q',ev+8)))
 if mode=='container_unused':memory.mutations.append((container,24,8,struct.pack('<Q',0x123456789)))
 if mode=='container_root':memory.mutations.append((container,24,0,struct.pack('<Q',encode(root+8))))
 if mode in ('count_growth','count_shrink_valid','count_too_small','count_too_large'):
  count_after={'count_growth':count+1,'count_shrink_valid':map_id+1,'count_too_small':map_id,'count_too_large':0x80000000}[mode]
  memory.mutations.append((container,24,16,struct.pack('<Q',encode(count_after))))
 if mode=='name_suffix':memory.mutations.append((entry+16,64,63,b'Z'))
 if mode=='name_suffix_cross_page':memory.mutations.append((entry+24,56,55,b'Z'))
 if mode=='name_value':memory.mutations.append((entry+16,64,0,b'X'))
 if mode=='name_terminator':memory.mutations.append((entry+16,64,len(text),b'X'))
 if mode=='name_nonascii_recheck':memory.mutations.append((entry+16,64,0,b'\x7f'))
 if mode=='name_empty_recheck':memory.mutations.append((entry+16,64,0,b'\0'))
 world=0x42000000;world_value=world
 if mode=='world_null':world_value=0
 if mode=='world_unaligned':world_value+=1
 if mode=='world_range':world_value=0x800000000000
 world_cipher=0 if mode=='world_raw_zero' else encode(world_value)
 raw_map=0 if mode=='map_zero' else encode_map(map_id)
 assert mode=='map_zero' or material.map_id(raw_map)==map_id
 if a.world:
  memory.add(base+material.WORLD_RVA,struct.pack('<Q',world_cipher))
  memory.add(world+12,struct.pack('<I',raw_map))
 addresses=[base+r[0] for r in windows]+[base+g for g in ref.GATES]+[base+ref.GLOBAL,dv,ev,first,second,container,root+map_id//16772*8,chunk+map_id%16772*8,entry+16,entry+24]
 if mode.startswith('fail_'):memory.fail=addresses[int(mode[5:])]
 if mode.startswith('change_'):memory.change=addresses[int(mode[7:])]
 if mode=='world_fail':memory.fail=base+material.WORLD_RVA
 if mode=='map_read_fail':memory.fail=world+12
 if mode=='world_changed':memory.change=base+material.WORLD_RVA
 if mode=='map_changed':memory.change=world+12
 recovered=recover_exact(d,dv,source='explicit function input')
 try:
  scope={'case':case,'explicit_test':True}
  if a.world:
   expected=material.resolve_current_business_material(memory.read,memory.read,image,
    decoder_va=dv,decoder_length=len(d),decoder_sha256=hashlib.sha256(d).hexdigest(),
    scope_callback=lambda:scope,expected_scope=scope)
  else:expected=ref.locate_name_root(memory.read,memory.read,image,recovered,map_id,lambda:scope)
  expected_ok=True;reason='ok'
 except Exception as exc:expected=None;expected_ok=False;reason=getattr(exc,'code',str(exc))
 oracle_trace=list(memory.trace);memory.reset()
 @READ
 def read(_user,address,out,size):
  try:C.memmove(out,memory.read(address,size),size);return True
  except Exception:return False
 fields=(C.c_uint64*5)(base,SIZE,image.timestamp,dv,map_id);output=(C.c_uint64*10)();name=C.create_string_buffer(64)
 got=fn(read,None,fields,bytes.fromhex(image.headers_sha256),d,len(d),None if mode=='production_anchor_reject' else hashes,output,name)
 if mode=='production_anchor_reject':expected_ok=False;reason='explicit fixture cannot satisfy production anchors'
 equal=(got==0)==expected_ok
 if got==0 and expected_ok:
  if a.world:
   equal=equal and expected.four_tail==(output[8],output[7],output[1],output[0]) and output[5]==count_after and output[6]==map_id and output[9]==raw_map and name.value==text
  else:equal=equal and output[0]==expected['decoded'] and output[1]==expected['ciphertext'] and output[2]==expected['cipher_address'] and output[5]==expected['count'] and output[6]==expected['map_id'] and name.value.decode()==expected['map_name']
 if got:equal=equal and all(output[i]==0 for i in range(10 if a.world else 7))
 row={'case':case,'mode':mode,'expected':expected_ok,'actual':got,'reason':reason,'pass':equal,'oracle_reads':len(oracle_trace),'native_reads':len(memory.trace)};rows.append(row)
 if not equal:bad.append(dict(row,output=list(output),expected_values=vars(expected) if a.world and expected is not None else expected,oracle_trace=oracle_trace,native_trace=memory.trace))
ref.CODE_WINDOWS=original_windows
fingerprint.ANCHORS=original_anchors
result={'status':'FAIL' if bad else 'PASS','world_producer':a.world,'header_compatibility':a.compat,'meaningful_field_revalidation':a.revalidation,'cases':len(rows),'mismatches':bad,'accepted':sum(r['actual']==0 for r in rows),'input':'explicit function bytes and explicitly replaced test anchor digests in both oracles','production_current_game_accepted':False,'real_DMA':False,'whole_application':False,'rows':rows}
a.output.parent.mkdir(parents=True,exist_ok=True);a.output.write_text(json.dumps(result,indent=2),encoding='utf-8')
print(json.dumps({k:v for k,v in result.items() if k not in ('rows','mismatches')},ensure_ascii=False));print('mismatches',len(bad));sys.exit(bool(bad))
