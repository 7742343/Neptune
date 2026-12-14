from pathlib import Path
import argparse,hashlib,json,socket,struct,subprocess,sys
assert socket.gethostname().upper()=='PC-20260922EB2'
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for n in ['image','probe','output']:p.add_argument('--'+n,type=Path,required=True)
a=p.parse_args();a.output.mkdir(exist_ok=False);raw=a.image.read_bytes()
assert hashlib.sha256(raw).hexdigest()=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
B,P,S,T=0x140000000,0x7e000000000,0x7f000000000,0x7d000000000
u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
for address,size in [(B,(len(raw)+4095)&~4095),(P,0x100000),(S,0x100000),(T,4096)]:u.mem_map(address,size)
def reg(n):return u.reg_read(getattr(X,'UC_X86_REG_'+n.upper()))
def setreg(n,v):u.reg_write(getattr(X,'UC_X86_REG_'+n.upper()),v)
def put(address,fmt,*v):u.mem_write(address,struct.pack(fmt,*v))
def hook(emu,pc,size,user):
    if pc==T:emu.emu_stop();return
    if pc==B+0xb4e5c:
        sp=reg('rsp');setreg('rax',P+0x40000);setreg('rip',struct.unpack('<Q',u.mem_read(sp,8))[0]);setreg('rsp',sp+8)
u.hook_add(U.UC_HOOK_BLOCK,hook);rows=[]
for interval in [0,-1000001,-1999999,-2000000,-2000001,-1000000,-1,1,1000000,2000000,(1<<63)-1,-(1<<63)]:
    # A faulted Unicorn CPU must not be reused for the next independent case.
    u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64)
    for address,size in [(B,(len(raw)+4095)&~4095),(P,0x100000),(S,0x100000),(T,4096)]:u.mem_map(address,size)
    u.hook_add(U.UC_HOOK_BLOCK,hook)
    u.mem_write(B,raw);u.mem_write(P,b'\0'*0x100000)
    for r in ['rax','rbx','rcx','rdx','rdi','rsi','rbp','r8','r9','r10','r11','r12','r13','r14','r15']:setreg(r,0)
    setreg('rsp',S+0x80008);setreg('eflags',0x202);put(reg('rsp'),'<Q',T)
    for r,fmt,value in [(0x209010,'<q',interval),(0x2876c8,'<I',2),(0x2a7954,'<I',0),(0x2a7000,'<Q',P),(0x2a7108,'<Q',0),(0x2a7110,'<I',0)]:put(B+r,fmt,value)
    put(P,'<QI',0x10000,2);error=None
    try:u.emu_start(B+0x4c05c,0,count=100000)
    except U.UcError as e:error=str(e)
    pc=reg('rip');failed=pc in [B+0x4c09d,B+0x4c0b9] and error is not None
    child=subprocess.run([str(a.probe),str(interval)],capture_output=True,text=True,timeout=10)
    expected_error=interval in [0,-1000001,-1999999,-2000000]
    match=(failed and child.returncode&0xffffffff==0xc0000094) if expected_error else (error is None and pc==T and child.returncode==0 and child.stdout.strip()=='1 2')
    rows.append({'interval':interval,'original_pc':hex(pc),'original_error':error,'native_exit_code':hex(child.returncode&0xffffffff),'native_stdout':child.stdout.strip(),'match':match})
result={'status':'PASS' if all(r['match'] for r in rows) else 'FAIL','cases':len(rows),'divide_errors':4,'mismatches':sum(not r['match'] for r in rows),'rows':rows,'execution_vm':socket.gethostname(),'probe_sha256':hashlib.sha256(a.probe.read_bytes()).hexdigest()}
(a.output/'verification-division.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result));raise SystemExit(result['mismatches']!=0)
