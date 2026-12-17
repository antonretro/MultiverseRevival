"""Regression checks for embedded level art, using only synthetic pixels."""
import base64
import json
from pathlib import Path
import sys
import tempfile
import unittest
import zlib

from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parent))
import draw_compare as dc


class EmbeddedPictures(unittest.TestCase):
    def test_missing_draw_outside_view_is_still_a_failure(self):
        with tempfile.TemporaryDirectory() as temp:
            png = Path(temp) / "tile.png"
            Image.new("RGBA", (16, 16), (20, 40, 60, 255)).save(png)
            tile = dict(pri=33, sprite="s", frame=0, x=32, flip=0,
                        color=0xffffffff, src=[0, 0, 16, 16], anchor=[0, 0], scale=[1, 1])
            orig = dict(cam=[0.5, 256, 416.5, 496], sprites={"s": {"png": str(png)}},
                        draws=[dict(tile, y=48), dict(tile, y=47)])
            diffs = dc.compare(orig, {"cam": [0.5, 64], "draws": []})
            self.assertEqual([d["cat"] for d in diffs], ["camera", "missing", "missing"])
            self.assertTrue(diffs[1]["outside_revival_view"])
            self.assertNotIn("outside_revival_view", diffs[2])  # one pixel still visible

    def test_flip_anchors_and_vertical_mismatch(self):
        with tempfile.TemporaryDirectory() as temp:
            png = Path(temp) / "test.png"
            Image.new("RGBA", (8, 16), (10, 20, 30, 255)).save(png)
            draw = dict(pri=36, sprite="s", frame=77, x=100, y=208, flip=3,
                        color=0xffffffff, src=[0, 0, 8, 16], anchor=[3, 16], scale=[2, 1])
            orig = dict(sprites={"s": {"png": str(png)}}, draws=[draw])
            item = dc.orig_items(orig)[0]
            self.assertEqual(item["rect"], (90, 192, 16, 16))
            other = dict(i=0, dst=item["rect"], src=draw["src"], hash=item["hash"], flip=3)
            self.assertEqual(dc.compare(orig, {"draws": [other]}), [])
            other["flip"] = 1
            self.assertEqual([d["cat"] for d in dc.compare(orig, {"draws": [other]})], ["flip"])

    def test_bottom_up_rows_and_level_specific_hash(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            name = str(root / "CT_LO_1_Test")
            rows = [bytes([i, 2, 3, 255, 4, i, 6, 255]) for i in (10, 20, 30)]
            for index, order in enumerate((rows, rows[::-1])):
                level = root / f"{index}.map"
                encoded = base64.b64encode(zlib.compress(b"".join(order[::-1]))).decode()
                level.write_text(json.dumps({"Texture": [{"ID": "Test", "Width": 2, "Height": 3,
                                                          "Data": encoded}]}), encoding="utf-8")
                png = root / f"{index}.png"
                Image.frombytes("RGBA", (2, 3), b"".join(order)).save(png)
                for rect in [(0, 0, 2, 3), (1, 0, 1, 1), (0, 1, 2, 2)]:
                    expected = dc.fnv_rect(str(png), rect)
                    self.assertIsNotNone(expected)
                    self.assertEqual(dc.fnv_rect(name, rect, str(level)), expected)


if __name__ == "__main__":
    unittest.main()
