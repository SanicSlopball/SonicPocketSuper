import importlib.util
import unittest
from pathlib import Path

SCRIPT = Path(__file__).resolve().parents[1] / "tools" / "analyze_collision_trace.py"
spec = importlib.util.spec_from_file_location("analyze_collision_trace", SCRIPT)
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)

class CollisionTraceAnalyzerTests(unittest.TestCase):
    def test_pairs_signed_helper_return_and_position_correction(self):
        trace = "\n".join([
            "[collision-instr] frame=2249 pc=39C072 SR=8893 HL=0039FFFC IX=0000FFFC X=476 Y=565 GS=2084 XV=2084",
            "[collision-instr] frame=2249 pc=39B72C SR=8811 HL=0039FFFC IX=0000FFFC X=472 Y=565 GS=2084 XV=2084",
            "[collision-instr] frame=2251 pc=39C072 SR=8842 HL=0039FFFF IX=0000FFFF X=473 Y=565 GS=288 XV=288",
        ])
        result = module.analyze(trace)
        self.assertEqual(result["records"], 3)
        self.assertEqual(result["frames"][0]["helper_return_samples"][0]["hl_signed"], -4)
        self.assertEqual(result["frames"][0]["position_correction_samples"][0]["correction_signed"], -4)
        self.assertEqual(result["frames"][1]["helper_return_samples"][0]["hl_signed"], -1)
        self.assertIn("does not prove", result["interpretation_limit"])

    def test_empty_trace(self):
        self.assertEqual(module.analyze("nothing") ["records"], 0)

if __name__ == "__main__":
    unittest.main()
