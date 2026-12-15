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


def verify_font(assets, font):
    if font['file'] != 'fonts/nepfont.decoded.ttf' or font['metadata'] != 'font_metadata.json':
        raise ValueError('Unexpected font or metadata path')
    checked_bytes(assets / font['file'], font)
    metadata = json.loads((assets / font['metadata']).read_text(encoding='utf-8-sig'))
    for field in ('file', 'size', 'sha256'):
        if metadata[field] != font[field]:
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
