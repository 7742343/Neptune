"""Build or verify the local PNG archive using the checked-in resource index."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import struct
import tempfile

ASSETS = Path(__file__).resolve().parents[1] / 'recovered/assets'
PNG_COUNT = 534
PNG_SIGNATURE = b'\x89PNG\r\n\x1a\n'


def checked_bytes(path, record):
    if path.stat().st_size != record['size']:
        raise ValueError(f'Unexpected size for {path.name}')
    data = path.read_bytes()
    if hashlib.sha256(data).hexdigest() != record['sha256']:
        raise ValueError(f'SHA-256 mismatch for {path.name}')
    return data


def build_archive(assets, images):
    if not isinstance(images, list) or len(images) != PNG_COUNT:
        raise ValueError(f'Expected {PNG_COUNT} PNG entries')
    directory = (assets / 'textures').resolve(strict=True)
    if directory.parent != assets.resolve():
        raise ValueError('Unexpected texture directory')
    names = set()
    entries = []
    table_size = 8
    for row in images:
        name = row['name']
        if not re.fullmatch(r'[A-Za-z0-9_.-]+\.png', name) or row['file'] != 'textures/' + name:
            raise ValueError(f'Invalid PNG entry {name!r}')
        if name.casefold() in names:
            raise ValueError(f'Duplicate PNG entry {name!r}')
        names.add(name.casefold())
        path = (directory / name).resolve(strict=True)
        if path.parent != directory:
            raise ValueError(f'Unexpected PNG path for {name}')
        data = checked_bytes(path, row)
        if not data.startswith(PNG_SIGNATURE):
            raise ValueError(f'Invalid PNG signature for {name}')
        key = b'>>>>' + name.encode('ascii') + b'\0'
        entries.append((key, data))
        table_size += len(key) + 8

    header = bytearray(struct.pack('<II', 0x4e654173, table_size))
    payload = bytearray()
    for key, data in entries:
        header += key + struct.pack('<II', table_size + len(payload), len(data))
        payload += data
    return header + payload


def font_details(data):
    """Read the specific TrueType tables used by the bundled font's metadata."""
    if len(data) < 12 or data[:4] != b'\0\1\0\0':
        raise ValueError('Invalid font table header')
    count, = struct.unpack_from('>H', data, 4)
    directory_end = 12 + count * 16
    if directory_end > len(data):
        raise ValueError('Incomplete font table directory')
    tables = {}
    for tag, start, size in struct.iter_unpack('>4s4xII', data[12:directory_end]):
        if tag in tables or start < directory_end or start + size > len(data):
            raise ValueError(f'Invalid font table {tag!r}')
        tables[tag] = memoryview(data)[start:start+size]
    for tag, minimum in ((b'head', 20), (b'maxp', 6), (b'name', 6)):
        if tag not in tables or len(tables[tag]) < minimum:
            raise ValueError(f'Missing or incomplete font table {tag!r}')
    details = {'units_per_em': struct.unpack_from('>H', tables[b'head'], 18)[0],
               'glyph_count': struct.unpack_from('>H', tables[b'maxp'], 4)[0]}
    names = tables[b'name']
    fmt, count, storage = struct.unpack_from('>3H', names)
    if fmt != 0 or not 6 + 12 * count <= storage <= len(names):
        raise ValueError('Invalid name font table')
    fields = {1: 'family', 2: 'style', 5: 'version', 6: 'postscript_name'}
    records = struct.iter_unpack('>6H', names[6:6 + 12 * count])
    for platform, encoding, language, key, size, offset in records:
        # The index uses the Windows English names, even on localized systems.
        if (platform, encoding, language) != (3, 1, 0x409) or key not in fields:
            continue
        start = storage + offset
        if not size or size % 2 or start + size > len(names) or fields[key] in details:
            raise ValueError(f'Invalid font table name record {key}')
        details[fields[key]] = bytes(names[start:start+size]).decode('utf-16-be')
    if not all(field in details for field in fields.values()):
        raise ValueError('Incomplete font table names')
    return details


def verify_font(assets, font):
    if font['file'] != 'fonts/nepfont.decoded.ttf' or font['metadata'] != 'font_metadata.json':
        raise ValueError('Unexpected font or metadata path')
    data = checked_bytes(assets / font['file'], font)
    metadata = json.loads((assets / font['metadata']).read_text(encoding='utf-8-sig'))
    expected = {key: font[key] for key in ('file', 'size', 'sha256')}
    expected.update(font_details(data))
    for field, value in expected.items():
        if not isinstance(metadata, dict) or metadata.get(field) != value:
            raise ValueError(f'Font metadata mismatch for {field}')


def publish_new(output, data):
    # Publish only complete bytes, without replacing another writer's output.
    stream = tempfile.NamedTemporaryFile(dir=output.parent, delete=False)
    temp = Path(stream.name)
    try:
        with stream:
            stream.write(data)
            stream.flush()
            os.fsync(stream.fileno())
        if os.name == 'nt':
            temp.rename(output)  # Windows refuses to rename over an existing file.
        else:
            os.link(temp, output)
    finally:
        temp.unlink(missing_ok=True)


def run(assets, check_only):
    index = json.loads((assets / 'asset_index.json').read_text(encoding='utf-8-sig'))
    result = build_archive(assets, index['textures'])
    output = assets / 'Asserts.local.dat'
    if check_only:
        verify_font(assets, index['font'])
    if check_only or output.exists():
        if output.read_bytes() != result:
            raise ValueError('Existing local archive differs from the indexed PNGs')
    else:
        publish_new(output, result)
    return {'path': str(output), 'pngs': len(index['textures']), 'non_png': 0, 'size': len(result)}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--check', action='store_true', help='Verify the existing archive and font without writing files')
    args = parser.parse_args()
    try:
        print(json.dumps(run(ASSETS, args.check)))
    except (OSError, ValueError, KeyError, TypeError, struct.error) as error:
        parser.exit(1, f'Resource check failed: {error}\n')


if __name__ == '__main__':
    main()
