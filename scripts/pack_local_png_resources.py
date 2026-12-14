"""Create a credential-free local Asserts container from recovered original PNGs."""
from pathlib import Path
import hashlib
import json
import struct

case = Path(__file__).resolve().parents[1]
assets = case / 'recovered/assets'
index = json.loads((assets / 'asset_index.json').read_text(encoding='utf-8-sig'))
images = index['textures']
table_size = 8 + sum(4 + len(row['name'].encode('ascii')) + 1 + 8 for row in images)
header = bytearray(struct.pack('<II', 0x4e654173, table_size))
payload = bytearray()
for row in images:
    path = (assets / row['file']).resolve()
    assert path.is_relative_to((assets / 'textures').resolve())
    data = path.read_bytes()
    assert len(data) == row['size'] and hashlib.sha256(data).hexdigest() == row['sha256']
    header += b'>>>>' + row['name'].encode('ascii') + b'\0'
    header += struct.pack('<II', table_size + len(payload), len(data))
    payload += data
assert len(images) == 534 and len(header) == table_size
result = bytes(header + payload)
output = assets / 'Asserts.local.dat'
if output.exists():
    assert output.read_bytes() == result, 'Existing local resource differs; not overwritten'
else:
    output.write_bytes(result)
print(json.dumps({'path': str(output), 'pngs': len(images), 'non_png': 0, 'size': len(result)}))
