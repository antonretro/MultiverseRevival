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


if __name__ == "__main__":
    unittest.main()
