#!/usr/bin/env python3
import sys
import tempfile
import unittest
from datetime import datetime
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import apply_soviet_exif as exif


LOG = """DateTime,LensModel,FocalLength,FocalLength35mm,FNumber,Adapter,RingFNumber
2026:11:12 01:02:03,Helios-44-2 58/2,58.0,89,2.0,1,2.0
2026:11:12 01:02:10,"Helios-44-2 58/2 + Focal Reducer 0.71x",41.2,63,1.4,0.71,2.0
"""


class MatchTests(unittest.TestCase):
    def setUp(self):
        self.shots = exif.parse_log(LOG)

    def test_parse_quotes_and_header(self):
        self.assertEqual(len(self.shots), 2)
        self.assertEqual(self.shots[1]["model"], "Helios-44-2 58/2 + Focal Reducer 0.71x")
        self.assertEqual(self.shots[1]["fnumber"], "1.4")

    def test_exact_and_later_log(self):
        moment = datetime(2026, 11, 12, 1, 2, 2)
        self.assertEqual(exif.match_shot(self.shots, moment)["focal"], "58.0")

    def test_image_slightly_before_log(self):
        moment = datetime(2026, 11, 12, 1, 2, 9)
        self.assertEqual(exif.match_shot(self.shots, moment)["focal"], "41.2")

    def test_keeps_previous_lens_inside_slack(self):
        moment = datetime(2026, 11, 12, 1, 2, 7)
        self.assertEqual(exif.match_shot(self.shots, moment)["focal"], "58.0")

    def test_rejects_distant_frame(self):
        moment = datetime(2026, 11, 12, 1, 3, 30)
        self.assertIsNone(exif.match_shot(self.shots, moment))

    def test_apex_is_not_the_fnumber(self):
        self.assertEqual(exif.apex_aperture("2.0"), "2.0000")
        self.assertNotEqual(exif.apex_aperture("2.8"), "2.8")

    def test_archive_renames_live_log(self):
        with tempfile.TemporaryDirectory() as tmp:
            log = Path(tmp) / "SOVIET_LENS.csv"
            log.write_text("x", encoding="utf-8")
            moment = datetime(2026, 11, 12, 9, 30, 1)
            archived = exif.archive_log(log, moment)
            self.assertFalse(log.exists())
            self.assertEqual(archived.name, "SOVIET_LENS_20261112_093001.bak")
            self.assertEqual(archived.read_text(encoding="utf-8"), "x")

    def test_write_args_are_one_token_each(self):
        args = exif.exiftool_write_args(Path("a.ARW"), self.shots[1])
        self.assertTrue(all(not item.startswith("-LensModel") or item.startswith("-LensModel=") for item in args))
        self.assertIn("-FNumber=1.4", args)
        self.assertNotIn("-ApexApertureValue=1.4", args)


if __name__ == "__main__":
    unittest.main()
