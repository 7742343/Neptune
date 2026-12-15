"""Check the native decoder against the indexed RGBA for each packed image."""
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'scripts'))
import pack_local_png_resources as pack


def extract_inputs(work, rows, archive):
    # Use numeric file names under the test directory so the narrow-string probe
    # works from Unicode checkouts and never treats an archive entry as a path.
    magic, end = struct.unpack_from('<II', archive)
    if magic != 0x4e654173 or not 8 <= end <= len(archive) or len(rows) != pack.PNG_COUNT:
        raise ValueError('Invalid local archive header or image count')
    cursor, offset = 8, end
    names = []
    for number, row in enumerate(rows):
        name = row['name']
        key = b'>>>>' + name.encode('ascii') + b'\0'
        if not archive.startswith(key, cursor) or cursor + len(key) + 8 > end:
            raise ValueError(f'Unexpected archive entry for {name}')
        start, size = struct.unpack_from('<II', archive, cursor + len(key))
        cursor += len(key) + 8
        if start != offset or size != row['size'] or start + size > len(archive):
            raise ValueError(f'Incorrect payload range for {name}')
        offset += size
        payload = archive[start:offset]
        if hashlib.sha256(payload).hexdigest() != row['sha256']:
            raise ValueError(f'Packed PNG checksum mismatch for {name}')
        names.append(f'{number}.png')
        (work / names[-1]).write_bytes(payload)
    if cursor != end or offset != len(archive):
        raise ValueError('Unaccounted archive bytes')
    (work / 'list.txt').write_text('\n'.join(names), encoding='ascii')


def compare_pixels(output, rows):
    lines = (output / 'results.tsv').read_text(encoding='utf-8').splitlines()
    if len(lines) != len(rows):
        raise ValueError(f'Expected {len(rows)} results, got {len(lines)}')
    total = 0
    for number, (line, row) in enumerate(zip(lines, rows)):
        name, png = row['name'], row['png']
        width, height = png['width'], png['height']
        size = width * height * 4
        fields = line.split('\t')
        expected = [str(number), f'{number}.png', '1', str(width), str(height), str(size), '']
        if fields != expected:
            raise ValueError(f'Unexpected decoder result for {name} ({width}x{height}): {line!r}')
        rgba = (output / f'{number}.rgba').read_bytes()
        if len(rgba) != size or hashlib.sha256(rgba).hexdigest() != png['rgba_sha256']:
            raise ValueError(f'RGBA checksum mismatch for {name}')
        if sum(a < 60 for a in rgba[3::4]) != png['pixels_alpha_below_60']:
            raise ValueError(f'Alpha count mismatch for {name}')
        total += width * height
    return total


def main(probe):
    index = json.loads((pack.ASSETS / 'asset_index.json').read_text(encoding='utf-8-sig'))
    rows = index['textures']
    with tempfile.TemporaryDirectory(prefix='png-check-') as directory:
        work = Path(directory)
        extract_inputs(work, rows, (pack.ASSETS / 'Asserts.local.dat').read_bytes())
        subprocess.run([probe, '.', 'list.txt', 'out'], cwd=work, check=True, timeout=90)
        total = compare_pixels(work / 'out', rows)
    print(f'{len(rows)} decoded images and {total} pixels match the asset index')


if __name__ == '__main__':
    main(Path(sys.argv[1]).resolve(strict=True))
