import tempfile
import unittest
from pathlib import Path
from PIL import Image
from tools.compare_widescreen_runs import compare

class CompareRunsTests(unittest.TestCase):
    def make(self, root, mode, frame, color, size=(160, 152)):
        p = Path(root) / mode / f"f{frame:05}.png"
        p.parent.mkdir(parents=True, exist_ok=True)
        Image.new("RGB", size, color).save(p)
        return p

    def test_shared_black_frames_not_attributed_to_wide(self):
        with tempfile.TemporaryDirectory() as d:
            self.make(d, "n", 10, (0,0,0)); self.make(d, "w", 10, (0,0,0))
            out = compare(Path(d)/"n", Path(d)/"w")
            self.assertIn("SHARED SCENE FAILURE", out)
            self.assertNotIn("WIDESCREEN-ONLY", out)

    def test_wide_only_black_frame_is_flagged(self):
        with tempfile.TemporaryDirectory() as d:
            self.make(d, "n", 10, (1,1,1)); self.make(d, "w", 10, (0,0,0))
            self.assertIn("WIDESCREEN-ONLY BLANK FRAMES", compare(Path(d)/"n", Path(d)/"w"))

    def test_dominant_color_ratio_is_reported_without_false_blank_classification(self):
        with tempfile.TemporaryDirectory() as d:
            self.make(d, "n", 12, (0,0,0))
            self.make(d, "w", 12, (1,1,1))
            out = compare(Path(d)/"n", Path(d)/"w")
            self.assertIn("blank mismatch frame=12", out)
            self.assertIn("near-solid dominant ratios >= 0.995 (frame normal wide): [(12, 1.0, 1.0)]", out)
            self.assertIn("NO MATCHING ALL-BLACK FAILURE DETECTED", out)

    def test_near_solid_nonblack_frame_is_reported(self):
        with tempfile.TemporaryDirectory() as d:
            # One pixel differs, so this is not an all-black frame; it is still
            # near-solid and should be visible in the heuristic report.
            a = Image.new("RGB", (100, 100), (1, 1, 1))
            a.putpixel((0, 0), (20, 20, 20))
            for mode in ("n", "w"):
                p = Path(d) / mode / "f00013.png"
                p.parent.mkdir(parents=True, exist_ok=True)
                a.save(p)
            out = compare(Path(d)/"n", Path(d)/"w")
            self.assertIn("near-solid dominant ratios >= 0.995", out)
            self.assertIn("NO MATCHING ALL-BLACK FAILURE DETECTED", out)

    def test_no_shared_frames_is_inconclusive(self):
        with tempfile.TemporaryDirectory() as d:
            self.make(d, "n", 10, (1,1,1)); self.make(d, "w", 11, (1,1,1))
            self.assertIn("INCONCLUSIVE", compare(Path(d)/"n", Path(d)/"w"))

if __name__ == "__main__": unittest.main()
