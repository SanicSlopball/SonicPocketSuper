import importlib.util
import tempfile
import unittest
from pathlib import Path

SCRIPT = Path(__file__).resolve().parents[1] / "tools" / "check_gameplay_frames.py"
spec = importlib.util.spec_from_file_location("check_gameplay_frames", SCRIPT)
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)

try:
    from PIL import Image
except ImportError:
    Image = None


@unittest.skipIf(Image is None, "Pillow unavailable")
class GameplayFrameChecks(unittest.TestCase):
    def test_flags_solid_black_capture(self):
        with tempfile.TemporaryDirectory() as td:
            path = Path(td) / "black.png"
            Image.new("RGB", (32, 32), (0, 0, 0)).save(path)
            flagged, message = module.inspect(path)
            self.assertTrue(flagged)
            self.assertIn("black", message)

    def test_reports_consecutive_blank_frame_run(self):
        with tempfile.TemporaryDirectory() as td:
            paths = []
            for frame in (4633, 4634, 4635):
                path = Path(td) / f"f{frame:05d}.png"
                Image.new("RGB", (8, 8), (0, 0, 0)).save(path)
                paths.append(path)
            import subprocess, sys
            result = subprocess.run([sys.executable, str(SCRIPT), *map(str, paths)],
                                    text=True, capture_output=True)
            self.assertEqual(result.returncode, 1)
            self.assertIn("frames=4633-4635 count=3", result.stdout)

    def test_accepts_nonblank_capture(self):
        with tempfile.TemporaryDirectory() as td:
            path = Path(td) / "scene.png"
            image = Image.new("RGB", (32, 32), (0, 0, 0))
            for x in range(16):
                for y in range(32):
                    image.putpixel((x, y), (255, 0, 0))
            image.save(path)
            flagged, _ = module.inspect(path)
            self.assertFalse(flagged)

if __name__ == "__main__":
    unittest.main()
