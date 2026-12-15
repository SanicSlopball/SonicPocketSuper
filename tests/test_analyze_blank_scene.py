import importlib.util
import tempfile
import unittest
from pathlib import Path

SCRIPT = Path(__file__).resolve().parents[1] / "tools" / "analyze_blank_scene.py"
spec = importlib.util.spec_from_file_location("analyze_blank_scene", SCRIPT)
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)

class BlankSceneAnalysisTests(unittest.TestCase):
    def test_correlates_camera_reset_and_layout_change(self):
        states = {4631: {"x": "2833", "y": "238", "ground_speed": "0", "xvel": "0", "yvel": "0", "active": "0", "hang": "0"}}
        trace = "TRANSITION camera-reset frame=4629 oldCam=2785\nTRANSITION layout frame=4633 old=002a3590 new=0031d04c"
        report = module.analyze(4632, 4637, states, trace)
        self.assertIn("state frame=4631", report)
        self.assertIn("camera-reset frame=4629", report)
        self.assertIn("layout frame=4633", report)
        self.assertIn("temporal correlation only", report)

    def test_reports_missing_telemetry_without_crashing(self):
        report = module.analyze(20, 22, {}, "no events")
        self.assertIn("no samples", report)
        self.assertIn("no camera-reset/layout/gate event", report)

    def test_csv_state_loader(self):
        with tempfile.TemporaryDirectory() as td:
            path = Path(td) / "state.csv"
            path.write_text("frame,x,y\n4,10,20\n", encoding="utf-8")
            self.assertEqual(module.load_state(path)[4]["x"], "10")

if __name__ == "__main__":
    unittest.main()
