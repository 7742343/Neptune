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
        self.font = self.write_record('fonts/nepfont.decoded.ttf', b'font fixture')
        self.font['metadata'] = 'font_metadata.json'
        self.metadata = self.root / self.font['metadata']
        self.metadata.write_text(json.dumps(self.font), encoding='utf-8')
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
        (self.root / self.font['file']).write_bytes(b'Font fixture')
        with self.assertRaisesRegex(ValueError, 'SHA-256'):
            pack.run(self.root, check_only=True)
        self.assertEqual(self.output.read_bytes(), expected)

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
