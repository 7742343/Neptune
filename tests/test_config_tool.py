"""Exercise the offline tool against independent legacy and versioned fixtures."""
import concurrent.futures
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest
import zlib


def record(name, data):
    return name.encode('ascii') + b'>>>>' + struct.pack('<I', len(data)) + data + b'<<<<'


def legacy():
    fields = {'pubg_esp_preset': 2048, 'pubg_adv_preset': 2048, 'other': 7}
    for group, count in [('ar', 3), ('it', 4)]:
        prefix = f'pubg_{group}_preset_'
        fields.update({prefix + str(i): 2048 for i in range(count)})
        fields.update({prefix + 'key': 2, prefix + 'keys': count * 2,
                       prefix + 'keyscount': 2, prefix + 'index': 4})
    for size, names in [(1, 'share_enabled share_self share_teammates share_bigmap_team_icon '
                            'share_minimap_team_icon draw_name'),
                        (2, 'share_bigmap_icon_size share_minimap_icon_size share_dot_size '
                            'share_dot_color draw_distance draw_name_maxlen draw_font_size draw_info_color')]:
        fields.update({'pos_cfg_' + name: size for name in names.split()})
    return b''.join(record(name, bytes(size)) for name, size in fields.items())


def versioned(version=1, body=None):
    if body is None:
        body = legacy()
    return record('__neptune_format', struct.pack('<II', version, zlib.crc32(body))) + body


class ConfigurationTool(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory(prefix='配置 测试🌊 ')
        self.addCleanup(tmp.cleanup)
        self.directory = Path(tmp.name)
        self.primary = self.directory / 'Neptune.conf'
        self.backup = self.directory / 'Neptune.conf.bak'
        self.damaged = self.directory / 'Neptune.conf.damaged'
        self.lock = self.directory / 'Neptune.conf.lock'

    def invoke(self, mode):
        return subprocess.run([tool, mode, self.directory], stdout=subprocess.PIPE,
                              stderr=subprocess.STDOUT, encoding='utf-8', timeout=10)

    def expect(self, mode, code, message):
        result = self.invoke(mode)
        self.assertEqual(result.returncode, code, result.stdout)
        self.assertIn(message, result.stdout)

    def test_check_and_restore(self):
        self.expect('--bad-option', 2, '用法')
        self.expect('--check', 1, '文件不存在')
        self.assertEqual(list(self.directory.iterdir()), [])
        self.backup.write_bytes(legacy())
        self.expect('--check', 1, '--restore')
        self.assertFalse(self.primary.exists())
        self.expect('--restore', 0, '已恢复')
        self.assertEqual(self.primary.read_bytes(), legacy())
        self.assertEqual(self.backup.read_bytes(), legacy())
        self.backup.unlink()
        self.expect('--check', 0, '校验通过')
        self.expect('--restore', 1, '主文件正常')
        self.assertEqual(set(self.directory.iterdir()), {self.primary})

    def test_damaged_copy_preflight(self):
        self.primary.write_bytes(b'partial')
        self.backup.write_bytes(versioned())
        self.damaged.write_bytes(b'other data')
        before = {p: p.read_bytes() for p in self.directory.iterdir()}
        result = self.invoke('--check')
        self.assertEqual(result.returncode, 1, result.stdout)
        self.assertIn('Neptune.conf.damaged', result.stdout)
        self.assertNotIn('--restore', result.stdout)
        self.expect('--restore', 1, '已有不同的损坏副本')
        self.assertEqual({p: p.read_bytes() for p in self.directory.iterdir()}, before)
        self.damaged.write_bytes(b'partial')
        self.expect('--check', 1, '--restore')
        self.expect('--restore', 0, '已恢复')
        self.assertEqual(self.damaged.read_bytes(), b'partial')

    def test_conflicting_records(self):
        for encode in (lambda data: data, lambda data: versioned(body=data)):
            same = encode(legacy() + record('other', bytes(7)))
            ambiguous = encode(legacy() + record('other', b'changed'))
            self.primary.write_bytes(same)
            self.expect('--check', 0, '校验通过')
            self.primary.write_bytes(ambiguous)
            self.expect('--check', 1, '同名字段冲突')
            self.assertEqual(self.primary.read_bytes(), ambiguous)
            self.primary.unlink()
            self.backup.write_bytes(ambiguous)
            self.expect('--restore', 1, '同名字段冲突')
            self.assertFalse(self.primary.exists())
            self.assertEqual(self.backup.read_bytes(), ambiguous)
            self.backup.unlink()

    def test_concurrent_recovery(self):
        self.backup.write_bytes(versioned())
        self.primary.write_bytes(b'partial')
        self.lock.write_bytes(b'occupied')
        self.expect('--restore', 1, '写入锁')
        self.assertEqual(self.lock.read_bytes(), b'occupied')
        self.lock.unlink()
        with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:
            results = list(pool.map(self.invoke, ['--restore'] * 4))
        self.assertEqual(sorted(result.returncode for result in results), [0, 1, 1, 1])
        self.expect('--check', 0, '校验通过')
        self.assertEqual(self.primary.read_bytes(), versioned())
        self.assertEqual(self.backup.read_bytes(), versioned())
        self.assertEqual(self.damaged.read_bytes(), b'partial')
        self.assertEqual(set(self.directory.iterdir()), {self.primary, self.backup, self.damaged})

    def test_future_and_corrupt(self):
        self.primary.write_bytes(versioned(2))
        self.backup.write_bytes(versioned())
        self.expect('--restore', 1, '版本较新')
        self.assertEqual(self.primary.read_bytes(), versioned(2))
        self.primary.write_bytes(b'partial')
        bad = bytearray(versioned())
        bad[-5] ^= 1
        self.backup.write_bytes(bad)
        self.expect('--restore', 1, 'Neptune.conf.bak')
        self.assertEqual(self.primary.read_bytes(), b'partial')
        self.assertEqual(self.backup.read_bytes(), bad)
        self.assertEqual(set(self.directory.iterdir()), {self.primary, self.backup})


if __name__ == '__main__':
    tool = Path(sys.argv.pop(1)).resolve(strict=True)
    unittest.main(verbosity=2)
