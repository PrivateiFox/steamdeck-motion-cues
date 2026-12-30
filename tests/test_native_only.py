import importlib.util
from pathlib import Path
import sys
import types
import unittest

sys.modules["decky"] = types.ModuleType("decky")
spec = importlib.util.spec_from_file_location("motion_cues", Path(__file__).resolve().parents[1]/"main.py")
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)

class NativeOnlyTests(unittest.TestCase):
    def test_versions(self):
        for version in ("gamescope 3.17.2-1", "gamescope 1:3.17.2-2", "gamescope 3.18.0-1"):
            self.assertTrue(module._gamescope_supports_multiple_overlays(version), version)
        for version in ("gamescope 3.17.1-1", "gamescope 3.16.30.2-2", "gamescope 3.17.2rc1-1", "", "other 3.19.0-1"):
            self.assertFalse(module._gamescope_supports_multiple_overlays(version), version)

    def test_legacy_settings(self):
        for style in ("inverted", "transparent", "native"):
            settings = module.sanitize_settings({"dotStyle":style,"dotColor":"#ff4f81","idlePower":True})
            self.assertNotIn("dotStyle",settings)
            self.assertEqual(settings["dotColor"],"#ff4f81")
            self.assertTrue(settings["idlePower"])
            self.assertEqual(settings["renderHz"],30)
    def test_renderer_args(self):
        for rate in (15,30,60):
            settings = module.sanitize_settings({"renderHz": rate})
            args = module._renderer_args(settings)
            self.assertEqual(args[args.index("--render-hz")+1],str(rate))
            self.assertNotIn("--invert",args)
        for value in (True, "60", 99, 30.1):
            self.assertEqual(module.sanitize_settings({"renderHz":value})["renderHz"],30)
if __name__ == "__main__":
    unittest.main()
