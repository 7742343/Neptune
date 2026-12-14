"""EB2 complete original preset consumers versus reconstructed C++.

Real original bodies run under Unicorn; registry/file/allocator/notification
boundaries are explicit models. This is not complete application acceptance.
"""
import argparse,datetime,hashlib,json,pathlib,random,socket,struct,subprocess,sys
if socket.gethostname().upper()!='PC-20260922EB2':raise SystemExit('Verified EB2 only')
sys.path.insert(0,r'D:\ReverseTools\20261015\MCP\python-tools\site-packages')
import unicorn as U
from unicorn import x86_const as X
p=argparse.ArgumentParser()
for name in ['image','probe','output']:p.add_argument('--'+name,type=pathlib.Path,required=True)
a=p.parse_args();a.output.mkdir(exist_ok=False)
data=a.image.read_bytes();digest=hashlib.sha256(data).hexdigest()
assert digest=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
base,arg,stack,trap=0x140000000,0x7e000000000,0x7f000000000,0x7d000000000
globals_=[0x2a6388,0x2a63c0,0x2a63c8,0x2a63d0,0x2a6438,0x2a6440,0x2a6448,0x2a6450,0x2a6478]
names=['pubg_esp_preset']+['pubg_ar_preset_'+str(i) for i in range(3)]+['pubg_it_preset_'+str(i) for i in range(4)]+['pubg_adv_preset']
fields=[('pos_cfg_share_enabled',0,1,0x5ea96b),('pos_cfg_share_self',1,1,0x5ea96c),('pos_cfg_share_teammates',2,1,0x5ea96d),('pos_cfg_share_bigmap_team_icon',7,1,0x5ea96e),('pos_cfg_share_bigmap_icon_size',8,2,0x5ea974),('pos_cfg_share_minimap_team_icon',10,1,0x5ea96f),('pos_cfg_share_minimap_icon_size',12,2,0x5ea978),('pos_cfg_share_dot_size',14,2,0x5ea97c),('pos_cfg_share_dot_color',16,2,0x5ea980),('pos_cfg_draw_distance',18,2,0x5ea984),('pos_cfg_draw_name',20,1,0x5ea970),('pos_cfg_draw_name_maxlen',22,2,0x5ea988),('pos_cfg_draw_font_size',24,2,0x5ea98c),('pos_cfg_draw_info_color',26,2,0x5ea990)]
ranges=[(0x9e5f4,0x9fcb9),(0xa66b4,0xa677a),(0xa80ac,0xa8256)]
starts=[0x9f0b0,0x9e5f4,0x9edbc,0x9f940,0x9f940]
rng=random.Random(2026111305)
cases=[]
def words(values):return struct.pack('<'+'H'*len(values),*[x&65535 for x in values])
for mode in range(5):
 for number in range(52):
    vals=bytearray(rng.randbytes(0x2a1));sharing=bytearray(rng.randbytes(28));sharing[6]=number%2
    ar=words([3,number%3,rng.randrange(65536),0x21,0x77])+rng.randbytes(12)+words([3,0x7777])
    it=words([4,number%4,rng.randrange(65536),0x22,0x88])+rng.randbytes(16)+words([4])
    snap=bytearray(sharing if number%2 else rng.randbytes(28));valid=[0,1,255][number%3]
    meta=[];bindings=[];incoming=[];records={}
    for g in range(9):
        m=bytearray(rng.randbytes(2048));b=[rng.randrange(0x2a0) for _ in range(256)];inc=bytearray(2048)
        for i in range(256):m[i*8+4]=0
        for k in range([0,1,7,70][number%4]):
            h=0x11000000+g*65536+k*256+253;slot=h&255
            while m[slot*8+4]:slot=(slot+1)&255
            width=[1,2,0,3][k%4]
            v=rng.randrange(65536)
            if mode in [3,4] and number%4!=0 and width in [1,2]:
                v=int.from_bytes(vals[b[slot]:b[slot]+width],'little')|(v&0xff00 if width==1 else 0)
            struct.pack_into('<IBBH',m,slot*8,h,255 if k%2 else 1,width,v)
            struct.pack_into('<IBBH',inc,k*8,h,1,width if number%5 else (width+1)%4,rng.randrange(65536))
        meta.append(bytes(m));bindings.append(b);incoming.append(bytes(inc))
        if number%7!=0:records[names[g]]=bytes(inc) if number%7!=1 else bytes(inc[:-1])
    if number%8!=0:
        options=[-32768,-1,0,1,2,3,4,32767]
        for prefix,n in [('ar',3),('it',4)]:
            records['pubg_'+prefix+'_preset_key']=words([rng.randrange(65536)])
            records['pubg_'+prefix+'_preset_keys']=rng.randbytes(2*n)
            records['pubg_'+prefix+'_preset_keyscount']=words([options[number%8]])
            records['pubg_'+prefix+'_preset_index']=words([options[(number//2)%8]])
            if number%6==0:records['pubg_'+prefix+'_preset_index']+=b'\x34\x12'
    for name,offset,width,_ in fields:
        if number%3:records[name]=rng.randbytes(width if number%9!=0 else width+1)
    # Native load/import inputs are already initialized by 4D68. Flush/export
    # therefore receive valid indices while loaded values also cover negatives.
    c={'id':f'm{mode}_{number:02d}','mode':mode,'language':number%13,'write_ok':number%4!=0,'values':bytes(vals),'sharing':bytes(sharing),'ar':ar,'it':it,'snapshot':bytes(snap),'valid':valid,'meta':meta,'bindings':bindings,'records':records}
    raw=struct.pack('<4I',0x4343504e,mode,c['language'],int(c['write_ok']))+c['values']+c['sharing']+ar+it+bytes([valid])+c['snapshot']
    for m,b in zip(meta,bindings):raw+=m+words(b)
    raw+=struct.pack('<I',len(records))
    for key,value in records.items():raw+=struct.pack('<I',len(key))+key.encode()+struct.pack('<I',len(value))+value
    c['raw']=raw;cases.append(c)
mismatches=[];runs=[]
for c in cases:
    path=a.output/(c['id']+'.bin');path.write_bytes(c['raw'])
    run=subprocess.run([str(a.probe),str(path)],capture_output=True,text=True,encoding='utf-8',check=True,timeout=15)
    cpp=json.loads(run.stdout)
    u=U.Uc(U.UC_ARCH_X86,U.UC_MODE_64);pages=set()
    for lo,hi in ranges:
        pages.update(range(lo&~4095,(hi+4095)&~4095,4096))
    pages.update([0x178000,0x179000,0x17a000,0x28e000,0x29f000,0x2a6000,0x5ea000,0xa7000,0xb1000,0xb2000,0xb4000,0x108000,0x10e000])
    for page in pages:u.mem_map(base+page,4096);u.mem_write(base+page,data[page:page+4096])
    u.mem_map(arg,0x200000);u.mem_map(stack,0x100000);u.mem_map(trap,4096);u.mem_write(trap,b'\xcc'*4096)
    u.mem_write(base+0x2a60e0,c['values']);u.mem_write(base+0x29f860,c['sharing'])
    u.mem_write(base+0x2a63d8,c['ar']);u.mem_write(base+0x2a6458,c['it'])
    u.mem_write(base+0x28eff4,struct.pack('<I',c['language']))
    u.mem_write(base+0x2a6390,bytes(24));u.mem_write(base+0x2a63f8,bytes(32))
    u.mem_write(base+0x5ea96a,bytes([c['valid']]))
    for _,off,n,rv in fields:u.mem_write(base+rv,c['snapshot'][off:off+n])
    ptrs=[arg+i*0x2000 for i in range(9)]
    for g,ptr in enumerate(ptrs):
        u.mem_write(base+globals_[g],struct.pack('<Q',ptr));u.mem_write(ptr,c['meta'][g])
        u.mem_write(ptr+0x800,struct.pack('<256Q',*[base+0x2a60e0+x for x in c['bindings'][g]]))
    events=[];allocations=[];freed=[];unknown=[];returned=[False];error=None
    def reg(n):return u.reg_read(getattr(X,'UC_X86_REG_'+n.upper()))
    def ret(v):
        sp=reg('rsp');dest=struct.unpack('<Q',u.mem_read(sp,8))[0]
        u.reg_write(X.UC_X86_REG_RAX,v);u.reg_write(X.UC_X86_REG_RSP,sp+8);u.reg_write(X.UC_X86_REG_RIP,dest)
    def ascii(ptr):return bytes(u.mem_read(ptr,128)).split(b'\0')[0].decode('ascii')
    def wide(ptr):
        if not ptr:return ''
        raw=bytes(u.mem_read(ptr,128));end=next(i for i in range(0,len(raw),2) if raw[i:i+2]==b'\0\0');return raw[:end].hex()
    def code(emu,pc,size,user):
        if pc==trap:returned[0]=True;emu.emu_stop();return
        rva=pc-base
        if rva==0xb46f0:
            n=reg('rcx');assert n==2048;ptr=arg+0x40000+len(allocations)*0x4000
            allocations.append(ptr);emu.mem_write(ptr,b'\x5a'*n);events.append('alloc:'+str(n));ret(ptr);return
        if rva==0xb4dd4:
            ptr=reg('rcx');assert ptr in allocations and ptr not in freed;freed.append(ptr);events.append('release');ret(0);return
        if rva in [0xb153c,0xb2580]:
            name=ascii(reg('rcx'));cap=reg('r8')&0xffffffff;exact=bool(reg('r9')&255)
            events.append(('file' if rva==0xb153c else 'registry')+':'+name+':'+str(cap)+':'+str(int(exact)))
            content=c['records'].get(name);ok=content is not None and (len(content)==cap if exact else len(content)<=cap)
            if ok and content:emu.mem_write(reg('rdx'),content)
            ret(int(ok));return
        if rva in [0xb16f8,0xb2654]:
            name=ascii(reg('rcx'));n=reg('r8')&0xffffffff
            events.append(('write-file' if rva==0xb16f8 else 'write-registry')+':'+name+':'+bytes(emu.mem_read(reg('rdx'),n)).hex());ret(int(c['write_ok']));return
        if rva==0xb2468:events.append('delete:'+ascii(reg('rcx')));ret(0);return
        if rva==0xa77a0:events.append('notify:'+wide(reg('rcx')));ret(0);return
        if rva==0x108f80:
            n=reg('r8');assert n in [6,8];emu.mem_write(reg('rcx'),bytes(emu.mem_read(reg('rdx'),n)));ret(reg('rcx'));return
        if not any(base+lo<=pc<base+hi for lo,hi in ranges):unknown.append(hex(pc));emu.emu_stop()
    u.hook_add(U.UC_HOOK_CODE,code)
    for iteration in range(2 if c['mode']==4 else 1):
        returned[0]=False;sp=stack+0x80008;u.reg_write(X.UC_X86_REG_RSP,sp);u.mem_write(sp,struct.pack('<Q',trap))
        try:u.emu_start(base+starts[c['mode']],0,timeout=5000000,count=3000000)
        except Exception as ex:error=repr(ex)
        if error or unknown or not returned[0]:break
    snap=bytearray(c['snapshot'])
    for _,off,n,rv in fields:snap[off:off+n]=u.mem_read(base+rv,n)
    original={'values':bytes(u.mem_read(base+0x2a60e0,0x2a1)).hex(),'sharing':bytes(u.mem_read(base+0x29f860,28)).hex(),
              'ar':bytes(u.mem_read(base+0x2a63d8,26)).hex(),'items':bytes(u.mem_read(base+0x2a6458,28)).hex(),
              'snapshot_valid':u.mem_read(base+0x5ea96a,1)[0],'snapshot':snap.hex(),'tables':[bytes(u.mem_read(ptr,2048)).hex() for ptr in ptrs],
              'ar_labels':[wide(ptr) for ptr in struct.unpack('<3Q',u.mem_read(base+0x2a6390,24))],
              'item_labels':[wide(ptr) for ptr in struct.unpack('<4Q',u.mem_read(base+0x2a63f8,32))],'events':events}
    ok=error is None and not unknown and returned[0] and len(allocations)==len(freed) and original==cpp
    if not ok:mismatches.append({'id':c['id'],'error':error,'unknown':unknown,'returned':returned[0],'fields':[k for k in original if original[k]!=cpp.get(k)],'original':original,'cpp':cpp})
    runs.append({'id':c['id'],'match':ok,'events':len(events),'original_returned':returned[0]})
    print(c['id'],ok,flush=True)
(a.output/'mismatches.json').write_text(json.dumps(mismatches,indent=2),encoding='utf-8')
(a.output/'runs.json').write_text(json.dumps(runs,indent=2),encoding='utf-8')
src=pathlib.Path(__file__).resolve().parent
report={'cases':len(cases),'mismatches':len(mismatches),'execution_vm':socket.gethostname(),'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),
        'scope':'Complete 9F0B0/9E5F4/9EDBC/9F940 original consumers, including table bodies, selected indices, cached snapshots, output data, labels and call order; explicit external boundary models',
        'source_identity':{f.name:hashlib.sha256(f.read_bytes()).hexdigest() for f in src.iterdir() if f.name in ['config_controller.hpp','config_controller.cpp','config_labels.hpp','config_tables.hpp','config_tables.cpp','config_defaults.hpp','config_defaults.cpp','controller_probe.cpp','verify_controller.py']},
        'image_sha256':digest,'real_file_api_acceptance':False,'whole_program_acceptance':False}
(a.output/'verification.json').write_text(json.dumps(report,indent=2),encoding='utf-8');print(json.dumps(report),flush=True)
if mismatches:raise SystemExit(1)
