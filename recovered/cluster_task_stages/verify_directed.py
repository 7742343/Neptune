"""EB2-only directed regression, reusing the exact original-instruction oracle."""
from pathlib import Path

source=Path(__file__).with_name('verify.py').read_text(encoding='utf-8')
exec(compile(source[:source.rindex('for op in range(2):')],str(Path(__file__).with_name('verify.py')),'exec'))

def single(phase):
    data=new(phase)
    for rva,value in [(0x2a71a8,phase),(0x2a7114,1),(0x2a7118,0),(0x2a711c,1),(0x2a7120,1),
                      (0x2a7150,1),(0x2a7158,0),(0x2a715c,1),(0x2a7160,1),
                      (0x2a7168,1),(0x2a7190,0),(0x2a7194,1),(0x2a7198,1)]:write(data,B+rva,'<I',value)
    write(data,B+0x287688,'<QII',0x12345,0,0)
    write(data,P+0x30000+0xe,'<BBB',1,0,1)
    return data

def node_layout(data,cap):
    base=P+0x60000;node=P+0x30000;n=max(1,cap);h,d,_=layout(n)
    for off,value in [(0x50,base),(0x58,base+n*8),(0x60,base+n*12),(0x68,base+d),(0x70,base+d+(n-1)*8),
                      (0x78,base+d+(n-1)*16),(0x98,base+h),(0xa0,base+h+n*8),(0xa8,base+h+n*12),(0xb0,base+h+n*13)]:write(data,node+off,'<Q',value)
    write(data,node+0xbc,'<i',cap)

for cap in [0,1,2,7,16,31,32]:
    for number in [max(2,cap),cap+2,1000]:
        data=single(0);node_layout(data,cap)
        write(data,P+0x30028,'<Qii',0x12340000,number,number)
        test(1,data,f'grow-cap{cap}-count{number}')

for old_count,number in [(4,4),(6,4),(4,6),(1,4),(0,4)]:
    for variant in range(4):
        data=single(1);node=P+0x30000;base=P+0x60000;h,d,_=layout(32)
        write(data,node+0x30,'<ii',number,32);write(data,node+0x40,'<i',old_count)
        write(data,base,'<Q',0x34560000);write(data,node+0x88,'<Q',0x34560000);write(data,node+0x80,'<B',variant%2)
        write(data,node+0x10,'<B',int(variant!=3))
        for j in range(1,32):
            prior=0x34560000+j*16;value=prior
            if variant==1:value=0x34560000+max(1,j-(old_count-number))*16
            elif variant==2:value=0x34560000+(old_count-j)*16
            write(data,base+j*8,'<Q',value);write(data,base+h+j*8,'<Q',prior)
            write(data,base+h+32*8+j*4,'<I',100+j);write(data,base+h+32*12+j,'<B',j%40);write(data,base+h+32*13+j,'<B',1)
        test(1,data,f'history-{old_count}-{number}-{variant}')

for identifier in [0,2,42,82,1,3,40,1023]:
    for same in [False,True]:
        data=single(2);node=P+0x30000;write(data,P+0x60000,'<Q',0x34560000)
        write(data,P+0x60100,'<I',encode(identifier));write(data,node+0x88,'<Q',0x34560000 if same else 0x34560008)
        write(data,node+0x90,'<I',identifier)
        test(1,data,f'first-identity-{identifier}-{same}')

for mxcsr in [0x1f80,0x9fc0,0x3f80,0x5f80,0x7f80]:
    for xyz in [(0,0,0x80000000),(0x3f800000,0,0x80000000),(1,0,0),(0x80000001,0,0),
                (0x7f800001,0,0),(0x7fc00000,0,0),(0x4e6e6b28,0,0),(0x4e6e6b27,0,0),
                (0xce6e6b27,0,0),(0x3f800000,0xbf800000,1)]:
        data=single(4);write(data,P+0x5b000,'<Q',0x10000);write(data,P+0x5c000,'<III',*xyz)
        write(data,B+0x2a64b0,'<II',16777217,0xffffffff);write(data,P+0x1f0030,'<I',mxcsr)
        test(1,data,f'coordinates-{mxcsr:x}-{xyz}')
finish()
