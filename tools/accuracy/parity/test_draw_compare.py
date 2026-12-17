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
