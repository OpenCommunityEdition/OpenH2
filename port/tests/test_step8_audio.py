import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import check_step8_audio as audio


class Step8AudioTests(unittest.TestCase):
    def test_wrong_archive_rejected_before_reading_members(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "unreviewed.zip"
            path.write_bytes(b"test")
            with patch.object(audio, "ARCHIVE_BYTES", 4), patch.object(audio.zipfile, "ZipFile") as opened:
                with self.assertRaisesRegex(ValueError, "reviewed Step 8"):
                    audio.probe(path)
                opened.assert_not_called()

    def test_repeatability_and_stereo_format(self):
        silence = "0 0\n" * 4095
        data = silence + "0.25 0.5\n"
        with patch.object(audio.subprocess, "check_output") as capture:
            capture.return_value = data
            self.assertEqual(audio.measure(Path("probe"), "right")[-1], (0.25, 0.5))
            for last in ("", "0\n", "0 nan\n", "inf 0\n"):
                capture.return_value = silence + last
                with self.assertRaisesRegex(ValueError, "invalid stereo"):
                    audio.measure(Path("probe"), "right")
            capture.side_effect = [data, silence + "0.5 0.25\n"]
            with self.assertRaisesRegex(ValueError, "repeatable"):
                audio.measure(Path("probe"), "right")

    def test_whole_response_and_lateral_control(self):
        front = [(0, 0), (1, 1), (0, 0)]
        captures = dict(front=front, back=front, above=[*front[:2], (0, 1)], right=front)
        with self.assertRaisesRegex(ValueError, "lateral"):
            audio.summarize(captures)
        captures["right"] = [(0, 0)] * 3
        with self.assertRaisesRegex(ValueError, "silent"):
            audio.summarize(captures)
        captures["right"] = [(0, 0), (0, 1), (0, 0)]
        report = audio.summarize(captures)
        self.assertTrue(report["back"]["identical_to_front"])
        self.assertFalse(report["above"]["identical_to_front"])
        self.assertEqual(report["above"]["first_frame"], 1)
        self.assertEqual(report["above"]["nonzero_frames"], 2)
