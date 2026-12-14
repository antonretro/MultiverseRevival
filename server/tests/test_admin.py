"""admin.py set-creator / reserve-owner on a throwaway database file."""
import os
import subprocess
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
ADMIN = os.path.join(os.path.dirname(HERE), "admin.py")
sys.path.insert(0, os.path.dirname(HERE))
from mvr_server import db as dbm  # noqa: E402


class AdminCli(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.mkdtemp()
        self.db = os.path.join(self.tmp, "levels.db")
        s = dbm.Store(self.db)
        s.db.execute("INSERT INTO levels(id, title, creator, status) VALUES(2, 'One one', 'Nintendo', 'approved')")
        s.db.commit()
        s.db.close()

    def run_admin(self, *args):
        r = subprocess.run([sys.executable, "-I", ADMIN, "--db", self.db, *args], capture_output=True, text=True)
        return r.returncode, r.stdout + r.stderr

    def test_set_creator_allows_antonretro_not_bad_words(self):
        self.assertEqual(self.run_admin("set-creator", "2", "AntonRetro")[0], 0)
        self.assertIn("by 'AntonRetro'", self.run_admin("show", "2")[1])
        code, out = self.run_admin("set-creator", "2", "Sh1t Head")
        self.assertEqual(code, 2, out)

    def test_reserve_owner(self):
        self.assertEqual(self.run_admin("reserve-owner", "AntonRetro", "0123456789abcdef")[0], 0)
        self.assertIn("'AntonRetro' -> uploader 0123456789abcdef", self.run_admin("reserved")[1])
        self.assertEqual(self.run_admin("reserve-owner", "AntonRetro", "nothex")[0], 2)
        self.assertEqual(self.run_admin("unreserve-owner", "AntonRetro")[1].strip(), "done")

    def test_import_official(self):
        # Beta 7: the game's own stages go to the server tagged with their stage pack and source version.
        import json
        sys.path.insert(0, HERE)
        from test_server import make_code
        rows = [{"collection": "Classic", "order": 1, "file": "1-1.sfmb_map", "sources": ["Demo 2.1", "v7.8"], "code": make_code()},
                {"collection": "Classic", "order": 2, "file": "1-2.sfmb_map", "sources": ["Demo 2.1"], "code": make_code()},
                {"collection": "Classic", "order": 3, "file": "bad.map", "sources": ["2019"], "code": "MVR2-AAAA"}]
        path = os.path.join(self.tmp, "levels.jsonl")
        with open(path, "w", encoding="utf-8") as fh:
            fh.writelines(json.dumps(r) + "\n" for r in rows)
        self.assertIn("would add 1, already here 1, unreadable 1", self.run_admin("import-official", path, "--dry-run")[1])
        code, out = self.run_admin("import-official", path)
        self.assertEqual(code, 0, out)
        self.assertIn("added 1, already here 1, unreadable 1", out)  # the second row is the same level: skipped
        self.assertIn("added 0, already here 2", self.run_admin("import-official", path)[1])  # safe to repeat
        self.assertIn("added 0, already here 0, unreadable 0", self.run_admin("import-official", path, "--skip", "Classic")[1])
        s = dbm.Store(self.db)
        self.assertEqual(s.collections(), [{"collection": "Classic", "count": 1, "source": "Demo 2.1,v7.8"}])
        packs = s.stagepacks()
        self.assertEqual([(p["name"], p["levels"], p["official"]) for p in packs], [("Classic", 1, True)])
        listed = s.list(collection="Classic")
        self.assertEqual(len(listed), 1)
        self.assertEqual((listed[0]["collection"], listed[0]["collection_order"]), ("Classic", 1))
        s.db.close()


if __name__ == "__main__":
    unittest.main()
