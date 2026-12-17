"""Small synthetic archives. Run with python -I tools/ci/test_release_audit.py."""
import io
import sys
import unittest
import zipfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import check_base_release as audit


def archive(entries):
    buf = io.BytesIO()
    with zipfile.ZipFile(buf, 'w') as z:
        for path, data in entries.items():
            z.writestr(path, data)
    return buf.getvalue()


class ReleaseAudit(unittest.TestCase):
    def check_entries(self, entries):
        orig = audit.Originals()
        orig.finish()
        check = audit.Check(orig, [])
        check.blob('release.zip', archive(entries))
        return check.problems

    def test_wrappers(self):
        self.assertEqual([], self.check_entries({
            'Game.app/Contents/MacOS/Game': b'exe',
            'res/layout/main.xml': b'xml',
            'assets/Base/GameThemes/Stickman/info.json': b'{}',
            'Base/Map/CandyNights/a.map': b'map',
        }))

    def test_loose_entries(self):
        for path in ('assets/Data/Demo 2.1/example.txt', 'Game/Base/GameThemes/Other/a.txt',
                     'Ours/WorldMap/Art/test.txt', r'assets\Ours\AbilityCard1.png',
                     'nested/example.sfc', 'assets/Map/Other/a.map'):
            with self.subTest(path=path):
                problems = self.check_entries({'game.apk': archive({path: b'fake'})})
                self.assertEqual(1, len(problems))
                self.assertIn(path.replace('\\', '/'), problems[0].replace('\\', '/'))

    def test_unreadable(self):
        self.assertTrue(self.check_entries({'game.apk': b'PK\x03\x04truncated'}))


if __name__ == '__main__':
    unittest.main()
