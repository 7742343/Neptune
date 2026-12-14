"""EB2 only. Pure-C++ IR versus the actual x86-64 instruction semantics.

These are synthetic ISA/ABI vectors, NOT a captured current game decoder and
NOT proof of original server material selection or real game operation.
"""
from pathlib import Path
import argparse,ctypes as C,datetime,hashlib,json,random,socket,struct,sys,time
assert socket.gethostname().upper()=='PC-20260922EB2'
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
from capstone import Cs,CS_ARCH_X86,CS_MODE_64
p=argparse.ArgumentParser();p.add_argument('--probe',type=Path,required=True);p.add_argument('--output',type=Path,required=True);a=p.parse_args();a.output.mkdir(exist_ok=False)
lib=C.CDLL(str(a.probe));fn=lib.pointer_transform_probe
fn.argtypes=[C.c_void_p,C.c_size_t,C.c_uint64,C.c_uint,C.c_void_p,C.c_uint,C.c_void_p,C.c_void_p];fn.restype=C.c_uint
B,S,T=0x140000000,0x70000000000,0x71000000000
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
u.mem_map(B,0x20000);u.mem_map(S,0x10000);u.mem_map(T,4096)
md=Cs(CS_ARCH_X86,CS_MODE_64);rng=random.Random(0x5f2000);rows=[];failures=[];negative=[];start=time.monotonic();MASK=(1<<64)-1
inputs=[0,1,7,31,32,63,64,127,128,255,256,0x2695ac40,0x7fffffff,0xffffffff,0x100000000,0x7fffffffffff,0x8000000000000000,MASK]+[rng.getrandbits(64) for _ in range(32)]
body={
 'identity':'', 'xor64':'4833c8', 'add64':'4803c8', 'sub64':'482bc8', 'and64':'4823c8','or64':'480bc8',
 'neg64':'48f7d9','not64':'48f7d1','inc64':'48ffc1','dec64':'48ffc9','bswap64':'480fc9',
 'movabs':'48b831323334353637384831c1','imul64':'4869c91dffff7f','imul8sign':'486bc9fd','imulreg':'480fafc8',
 'temp32zero':'4531c04183c0014c01c1','temp64zero':'4d29c049ffc04c31c1','mov8high':'b47f30e1',
 'movsx8':'480fbec9','movsx16':'480fbfc9','movzx8':'480fb6c9','movzx16':'480fb7c9','movsxd':'4863c9',
 'lea64':'488d4cc83f','lea32address':'67488d4c887f','lea16':'668d4c48f0','leaindexonly':'488d0cc5f0ffffff',
 'cmp_test':'4839c84885c94881f90100008048f7c1ffffffff',
 'nop':'9066900f1f840078563412','partial16':'66b9ab856681f1ffff','partial8':'b1fe80c1ff',
 'chain':'4889c248c1c1134831d1480fc94869c9fdffffff48c1e9094801c1',
}
for bits,prefix in [(8,''),(16,'66'),(32,''),(64,'48')]:
    for op,group in [('rol',0),('ror',1),('shl',4),('shr',5),('sar',7)]:
        for count in [0,1,7,8,15,16,31,32,63,64,127,255]:body[f'{op}{bits}-{count}']=prefix+('c0' if bits==8 else 'c1')+f'{0xc1+group*8:02x}{count:02x}'
        body[f'{op}{bits}-cl']=prefix+('d2' if bits==8 else 'd3')+f'{0xc1+group*8:02x}'
    for op,code in [('add',0),('or',8),('and',0x20),('sub',0x28),('xor',0x30)]:
        body[f'{op}{bits}-reg']=prefix+f'{code+(0 if bits==8 else 1):02x}c1'
        body[f'{op}{bits}-rev']=prefix+f'{code+(2 if bits==8 else 3):02x}c8'
    body[f'not{bits}']=prefix+('f6' if bits==8 else 'f7')+'d1'
    body[f'neg{bits}']=prefix+('f6' if bits==8 else 'f7')+'d9'
def finish():
    result={'status':'FAIL' if failures else 'PASS','programs':len(rows),'value_comparisons':sum(r['values'] for r in rows),'negative_cases':len(negative),'mismatches':len(failures),
      'execution_vm':socket.gethostname(),'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'seconds':time.monotonic()-start,
      'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest(),'source_identity':{p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in Path(__file__).parent.iterdir() if p.is_file()},
      'oracle':'Unicorn x86-64 executing the complete synthetic original ABI, LEA RIP prefix and MOV RCX,RDX included','input_machine_code_executed_by_recovered_source':False,
      'current_game_decoder_captured':False,'original_server_choice_recovered':False,'whole_application':False}
    for name,value in [('verification-pointer-transform.json',result),('runs.json',rows),('negative.json',negative),('failures.json',failures)]:
        (a.output/name).write_text(json.dumps(value,indent=2)+'\n',encoding='utf-8')
    print(json.dumps(result),flush=True)
def invoke(code,prefix=0):
    data=C.create_string_buffer(code);v=(C.c_uint64*len(inputs))(*inputs);out=(C.c_uint64*len(inputs))();meta=(C.c_uint64*4)()
    err=fn(data,len(code),B,prefix,v,len(inputs),out,meta)
    return err,list(out),list(meta)
for index,(name,h) in enumerate(body.items()):
    delta=[0,1,-1,0x7fffffff,-0x80000000][index%5];code=b'\x48\x8d\x05'+struct.pack('<i',delta)+b'\x48\x8b\xca'+bytes.fromhex(h)+b'\x48\x8b\xc1\xc3'
    err,actual,meta=invoke(code);expected=[];error=None
    # Rewriting an emulator code page also invalidates its translated blocks.
    u.mem_write(B,code);u.ctl_remove_cache(B,B+4096)
    try:
        for x in inputs:
            for r in ['RAX','RBX','RCX','RDX','RBP','RSI','RDI','R8','R9','R10','R11','R12','R13','R14','R15']:u.reg_write(getattr(X,'UC_X86_REG_'+r),0xabcdef1234567890)
            u.reg_write(X.UC_X86_REG_RDX,x);u.reg_write(X.UC_X86_REG_RSP,S+0x8000);u.reg_write(X.UC_X86_REG_EFLAGS,0x202);u.mem_write(S+0x8000,struct.pack('<Q',T))
            u.emu_start(B,T,count=4096);expected.append(u.reg_read(X.UC_X86_REG_RAX))
    except U.UcError as e:error=str(e)
    match=err==0 and error is None and actual==expected and meta[1]==len(code) and meta[3]==1
    rows.append({'name':name,'match':match,'values':len(expected),'instructions':[f'{i.mnemonic} {i.op_str}' for i in md.disasm(code,B)]})
    if not match:
        failures.append({'name':name,'code':code.hex(),'error':error,'parser_error':err,'meta':meta,'inputs':inputs,'original':expected,'recovered':actual});finish();raise SystemExit(1)
    err,actual2,meta2=invoke(code+b'\xcc'*64,1)
    if err or actual2!=actual or meta2!=meta:failures.append({'name':name,'prefix':True,'error':err,'meta':meta2});finish();raise SystemExit(1)
prefix=b'\x48\x8d\x05'+b'\0'*4+b'\x48\x8b\xca';tail=b'\x48\x8b\xc1\xc3'
bad=[('empty',b''),('short',prefix),('wrong-prefix',b'\0'+prefix[1:]+tail),('missing-ret',prefix+tail[:-1]),
     ('extra-ret',prefix+tail+b'\xc3'),('read-memory',prefix+b'\x48\x8b\x09'+tail),('write-memory',prefix+b'\x48\x89\x08'+tail),
     ('call',prefix+b'\xff\xd0'+tail),('jump',prefix+b'\xeb\0'+tail),('flags-input',prefix+b'\x48\x11\xc1'+tail),
     ('undefined-rdx',prefix+b'\x48\x31\xd1'+tail),('partial-undefined-r8',prefix+b'\x41\xb0\0'+tail),('nonvolatile-rbx',prefix+b'\x48\x31\xd9'+tail),
     ('rep-prefix',prefix+b'\xf3\x90'+tail),('segment-memory',prefix+b'\x65\x48\x8b\x09'+tail),('long',prefix+b'\x90'*4096+tail),
     ('body-rip-lea',prefix+b'\x48\x8d\x0d'+b'\0'*4+tail)]
for name,code in bad:
    err,out,meta=invoke(code);negative.append({'name':name,'error':err,'offset':meta[0],'ready':meta[3]})
    if not err or meta[3]:failures.append({'name':name,'accepted_invalid':True});finish();raise SystemExit(1)
finish()
