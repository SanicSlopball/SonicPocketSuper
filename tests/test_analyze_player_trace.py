import importlib.util
import unittest
from pathlib import Path

SCRIPT = Path(__file__).resolve().parents[1] / "tools" / "analyze_player_trace.py"
spec = importlib.util.spec_from_file_location("analyze_player_trace", SCRIPT)
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)


class TraceAnalyzerTests(unittest.TestCase):
    def test_stationary_run_and_position_write_pc(self):
        trace = "\n".join([
            "[player-state-write] frame=10 pc=39B72C addr=671A old=D9 new=D8 X=472 Y=565 GS=288 XV=288 YV=0 angle=00 flags=11",
            "[player-state-write] frame=11 pc=399E24 addr=6720 old=20 new=00 X=472 Y=565 GS=256 XV=288 YV=0 angle=00 flags=01",
            "[player-state-write] frame=12 pc=39B72C addr=671B old=01 new=01 X=472 Y=565 GS=256 XV=288 YV=0 angle=00 flags=11",
            "[player-state-write] frame=13 pc=399E24 addr=6720 old=00 new=00 X=480 Y=565 GS=256 XV=288 YV=0 angle=00 flags=01",
        ])
        result = module.analyze(trace)
        self.assertEqual(result["frames"], 4)
        self.assertEqual(result["stationary_runs"], [{"start": 10, "end": 12, "x": 472, "y": 565, "samples": 3}])
        self.assertIn("39B72C", result["frame_summary"][0]["position_write_pcs"])

    def test_empty_trace_is_safe(self):
        self.assertEqual(module.analyze("unrelated output")["frames"], 0)


if __name__ == "__main__":
    unittest.main()
