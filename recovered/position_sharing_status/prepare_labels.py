"""Static extraction of the original 1EC14 UTF-16 tables; executes no sample."""
from pathlib import Path
import hashlib,json,struct

here=Path(__file__).resolve().parent
image=(here.parent.parent/'exports/mapped_image-01.bin').read_bytes()
assert hashlib.sha256(image).hexdigest()=='0085cdfedf4dd781ce457dca5336f133422bb04c31a15e99c15f0148580ef824'
def table(rva):
    values=[]
    for offset in range(13):
        address=struct.unpack_from('<Q',image,rva+offset*8)[0]-0x140000000
        assert 0<=address<len(image)
        end=address
        while image[end:end+2]!=b'\0\0':end+=2
        values.append(image[address:end].decode('utf-16le'))
    return values
tables={
    'states':[table(0x13a2b0+i*13*8) for i in range(4)],
    'protocol':table(0x13a4d0),'traffic_empty':table(0x13a1d0),
    'speed_empty':table(0x13a240),'traffic':table(0x13a540),'speed':table(0x13a5b0),
}
def literal(value):return 'u'+json.dumps(value,ensure_ascii=True)
lines=['#pragma once','// Exact captured UTF-16 resources, not replacement UI copy.','namespace neptune::position_sharing::status_labels {']
lines+=['inline constexpr const char16_t* states[4][13]={']
for row in tables['states']:lines.append('    {'+','.join(map(literal,row))+'},')
lines+=['};']
for name,values in tables.items():
    if name=='states':continue
    lines.append('inline constexpr const char16_t* '+name+'[13]={'+','.join(map(literal,values))+'};')
lines.append('}')
(here/'status_labels.hpp').write_text('\n'.join(lines)+'\n',encoding='utf-8')
(here/'original_0001ec14.bin').write_bytes(image[0x1ec14:0x1ef88])
print(json.dumps({'status_english':[row[1] for row in tables['states']],
                  **{k:v[1] for k,v in tables.items() if k!='states'}},ensure_ascii=False))
