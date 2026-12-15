"""Exercise resource checks on small fixtures, including under python -O."""
import hashlib
import json
from pathlib import Path
import struct
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'scripts'))
import pack_local_png_resources as pack
sys.path.insert(0, str(Path(__file__).resolve().parent))
import test_decoded_pixels as pixels


def font_fixture():
    # Only the tables used by the metadata check are needed here.
    names = {1: 'Fixture', 2: 'Regular', 5: 'Version 1.0', 6: 'Fixture-Regular'}
    table = bytearray(struct.pack('>3H', 0, len(names), 6 + 12 * len(names)))
    values = bytearray()
    for key, text in names.items():
        raw = text.encode('utf-16-be')
        table += struct.pack('>6H', 3, 1, 0x409, key, len(raw), len(values))
        values += raw
    tables = {b'head': bytes(18) + struct.pack('>H', 1000),
              b'maxp': bytes(4) + struct.pack('>H', 42), b'name': table + values}
    directory = bytearray(struct.pack('>IH6x', 0x10000, len(tables)))
    body = bytearray()
    for tag, data in tables.items():
        directory += struct.pack('>4s4xII', tag, 12 + 16 * len(tables) + len(body), len(data))
        body += data
    return bytes(directory + body)


class ArchiveChecks(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        (self.root / 'textures').mkdir()
        (self.root / 'fonts').mkdir()
        self.output = self.root / 'Asserts.local.dat'
        self.png = pack.PNG_SIGNATURE + b'fixture'
        self.row = self.write_record('textures/test.png', self.png)
        self.row['name'] = 'test.png'
        self.font = self.write_record('fonts/nepfont.decoded.ttf', font_fixture())
        self.font['metadata'] = 'font_metadata.json'
        self.metadata = self.root / self.font['metadata']
        self.facts = {'family': 'Fixture', 'style': 'Regular', 'version': 'Version 1.0',
                      'postscript_name': 'Fixture-Regular', 'glyph_count': 42, 'units_per_em': 1000}
        self.metadata.write_text(json.dumps({**self.font, **self.facts}), encoding='utf-8')
        self.write_index()
        count = patch.object(pack, 'PNG_COUNT', 1)
        count.start()
        self.addCleanup(count.stop)

    def write_record(self, path, data):
        (self.root / path).write_bytes(data)
        return {'file': path, 'size': len(data), 'sha256': hashlib.sha256(data).hexdigest()}

    def write_index(self):
        data = {'textures': [self.row], 'font': self.font}
        (self.root / 'asset_index.json').write_text(json.dumps(data), encoding='utf-8-sig')

    def test_check_never_creates_or_replaces_archive(self):
        with self.assertRaises(FileNotFoundError):
            pack.run(self.root, check_only=True)
        self.assertFalse(self.output.exists())
        self.output.write_bytes(b'keep')
        for check_only in (True, False):
            with self.assertRaisesRegex(ValueError, 'differs'):
                pack.run(self.root, check_only=check_only)
            self.assertEqual(self.output.read_bytes(), b'keep')

    def test_complete_archive_and_font(self):
        result = pack.run(self.root, check_only=False)
        expected = (struct.pack('<II', 0x4e654173, 29) + b'>>>>test.png\0' +
                    struct.pack('<II', 29, len(self.png)) + self.png)
        self.assertEqual(self.output.read_bytes(), expected)
        self.assertEqual(pack.run(self.root, check_only=True), result)
        self.metadata.write_text(json.dumps({**self.font, 'size': 0}), encoding='utf-8')
        with self.assertRaisesRegex(ValueError, 'metadata mismatch'):
            pack.run(self.root, check_only=True)
        (self.root / self.font['file']).write_bytes(b'x' + font_fixture()[1:])
        with self.assertRaisesRegex(ValueError, 'SHA-256'):
            pack.run(self.root, check_only=True)
        self.assertEqual(self.output.read_bytes(), expected)

    def test_pixel_comparison_detects_wrong_output(self):
        rgba = bytes([12, 34, 56, 59, 78, 90, 12, 60])
        png = {'width': 2, 'height': 1, 'rgba_sha256': hashlib.sha256(rgba).hexdigest(),
               'pixels_alpha_below_60': 1}
        rows = [{**self.row, 'png': png}]
        results = self.root / 'results.tsv'
        results.write_text('0\t0.png\t1\t2\t1\t8\t\n', encoding='ascii')
        output = self.root / '0.rgba'
        output.write_bytes(rgba)
        self.assertEqual(pixels.compare_pixels(self.root, rows), 2)
        output.write_bytes(rgba[::-1])
        with self.assertRaisesRegex(ValueError, 'RGBA checksum'):
            pixels.compare_pixels(self.root, rows)
        output.write_bytes(rgba)
        png['pixels_alpha_below_60'] = 2
        with self.assertRaisesRegex(ValueError, 'Alpha count'):
            pixels.compare_pixels(self.root, rows)
        results.write_text('', encoding='ascii')
        with self.assertRaisesRegex(ValueError, 'Expected 1 results'):
            pixels.compare_pixels(self.root, rows)

    def test_metadata_matches_font_tables(self):
        for key in self.facts:
            with self.subTest(key=key):
                changed = {**self.font, **self.facts, key: 'different'}
                self.metadata.write_text(json.dumps(changed), encoding='utf-8')
                with self.assertRaisesRegex(ValueError, 'metadata mismatch for ' + key):
                    pack.verify_font(self.root, self.font)
        self.assertFalse(self.output.exists())

    def test_damaged_table(self):
        data = font_fixture()
        for raw in [data[:9], data[:-1], data.replace(b'maxp', b'head'), data.replace(b'name', b'gone')]:
            font = self.write_record(self.font['file'], raw)
            font['metadata'] = self.font['metadata']
            self.metadata.write_text(json.dumps({**font, **self.facts}), encoding='utf-8')
            with self.assertRaisesRegex(ValueError, 'font table'):
                pack.verify_font(self.root, font)

    def test_invalid_entries(self):
        for changes, reason in (({'file': '../outside.png'}, 'Invalid PNG entry'),
                                ({'size': 0}, 'size'), ({'sha256': 'wrong'}, 'SHA-256')):
            with self.subTest(changes=changes), self.assertRaisesRegex(ValueError, reason):
                pack.build_archive(self.root, [{**self.row, **changes}])
        with self.assertRaisesRegex(ValueError, 'Expected'):
            pack.build_archive(self.root, [])
        with patch.object(pack, 'PNG_COUNT', 2), self.assertRaisesRegex(ValueError, 'Duplicate'):
            pack.build_archive(self.root, [self.row, self.row])
        self.row.update(self.write_record('textures/test.png', b'unrecognized data'))
        self.write_index()
        with self.assertRaisesRegex(ValueError, 'signature'):
            pack.run(self.root, check_only=False)
        self.assertFalse(self.output.exists())

    def test_interrupted_or_concurrent_publication(self):
        before = set(self.root.iterdir())
        with patch.object(pack.os, 'fsync', side_effect=OSError('flush failed')):
            with self.assertRaisesRegex(OSError, 'flush failed'):
                pack.run(self.root, check_only=False)
        self.assertEqual(set(self.root.iterdir()), before)
        self.output.write_bytes(b'other writer')
        with self.assertRaises(FileExistsError):
            pack.publish_new(self.output, b'new')
        self.assertEqual(self.output.read_bytes(), b'other writer')
        self.assertEqual(set(self.root.iterdir()), before | {self.output})


if __name__ == '__main__':
    unittest.main()
