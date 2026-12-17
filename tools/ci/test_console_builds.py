"""Run without console SDKs via python -B tools/ci/test_console_builds.py."""
from pathlib import Path
import os
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import build_3ds
import build_wii
import build_wiiu


class ConsoleBuildTests(unittest.TestCase):
    def test_long_link(self):
        with tempfile.TemporaryDirectory(prefix="link test ") as folder:
            objs = [rf"C:\work tree\obj\game_states_viewer_{i}.o" for i in range(1000)]
            self.assertGreater(len(" ".join(objs)), 32767)
            arg, = build_3ds.link_objects(folder, objs)
            self.assertTrue(arg.startswith("@"))
            self.assertEqual(Path(arg[1:]).read_text().splitlines(),
                             ['"' + obj.replace("\\", "/") + '"' for obj in objs])

    def test_dependencies(self):
        with tempfile.TemporaryDirectory(prefix="source tree ") as folder:
            obj, dep, src, hdr = [Path(folder) / name for name in
                                  ("game.o", "game.d", "game.cpp", "new file.h")]
            src.touch()
            hdr.touch()
            obj.touch()
            def check(expected):
                for build in (build_wii, build_wiiu):
                    self.assertEqual(build.up_to_date(obj, dep), expected)
            dep.write_text("broken")
            check(False)
            self.assertIsNone(build_3ds.header_deps(dep))
            dep.write_text("C:/out/game.o: " + str(src).replace(" ", "\\ ") +
                           " \\\n " + str(hdr).replace(" ", "\\ ") + "\n", encoding="utf-8")
            check(True)
            self.assertEqual(build_3ds.header_deps(dep), [str(src), str(hdr)])
            os.utime(hdr, (obj.stat().st_mtime + 10,) * 2)
            check(False)
            hdr.unlink()
            check(False)


if __name__ == "__main__":
    unittest.main()
