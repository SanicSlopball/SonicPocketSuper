import importlib.util
import unittest
from pathlib import Path

SCRIPT = Path(__file__).resolve().parents[1] / "tools" / "analyze_scene_transition.py"
spec = importlib.util.spec_from_file_location("analyze_scene_transition", SCRIPT)
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)


class SceneTransitionAnalyzerTests(unittest.TestCase):
    def test_correlates_level_change_with_init_level_layout_writes(self):
        trace = "\n".join([
            "[level-state-write] frame=100 pc=39E1B2 addr=67D2 old=01 new=04 level=01 layout=002B472E cam=0 sonicX=100 sonicY=200",
            "[level-state-write] frame=102 pc=291837 addr=508E old=2E new=4C level=04 layout=002B472E cam=0 sonicX=100 sonicY=200",
            "[level-state-write] frame=102 pc=291837 addr=508F old=47 new=D0 level=04 layout=002B474C cam=0 sonicX=100 sonicY=200",
        ])
        result = module.parse_trace(trace)
        self.assertEqual(result["level_changes"], 1)
        self.assertEqual(result["transitions"][0]["classification"], "level-change-plus-InitLevel")
        self.assertEqual(result["transitions"][0]["layout_write_frames"], [102])

    def test_does_not_call_level_change_alone_a_full_transition(self):
        trace = "[level-state-write] frame=100 pc=39E1B2 addr=67D2 old=01 new=04 level=01 layout=002B472E cam=0 sonicX=100 sonicY=200"
        result = module.parse_trace(trace)
        self.assertEqual(result["transitions"][0]["classification"], "level-byte-change-only")

    def test_ignores_malformed_lines(self):
        self.assertEqual(module.parse_trace("[level-state-write] nonsense")['records'], 0)


if __name__ == "__main__":
    unittest.main()
