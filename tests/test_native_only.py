import importlib.util
from pathlib import Path
import sys
import types
import tempfile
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
    def test_mangohud_config(self):
        self.assertTrue(module._mangohud_config_active("control=mangohud\npreset=2\n"))
        self.assertFalse(module._mangohud_config_active("control=mangohud\nno_display\n"))
        self.assertFalse(module._mangohud_config_active("preset=0"))
        self.assertFalse(module._mangohud_config_active("preset=2\nno_display=1"))
        self.assertTrue(module._mangohud_config_active("# no_display\npreset=4\nno_display=0"))
        self.assertIsNone(module._mangohud_config_active("control=mangohud"))
        self.assertIsNone(module._mangohud_config_active("preset=0,1,2"))

    def test_mangohud_live_config_not_stale(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp).resolve()
            proc = root / "proc"
            runtime = root / "runtime"
            current = runtime / "gamescope.current" / "mangohud.config"
            stale = runtime / "gamescope.stale" / "mangohud.config"
            for path in (current, stale):
                path.parent.mkdir(parents=True)
                path.write_text("preset=2\n")
            pid = proc / "123"
            pid.mkdir(parents=True)
            (pid / "comm").write_text("mangoapp\n")
            (pid / "environ").write_bytes(f"DISPLAY=:0\0MANGOHUD_CONFIGFILE={current}\0".encode())
            self.assertTrue(module._detect_steam_mangohud(proc, runtime))
            current.write_text("no_display\n")
            self.assertFalse(module._detect_steam_mangohud(proc, runtime))
            (pid / "environ").write_bytes(f"DISPLAY=:1\0MANGOHUD_CONFIGFILE={current}\0".encode())
            self.assertIsNone(module._detect_steam_mangohud(proc, runtime))
            (pid / "environ").write_bytes(b"DISPLAY=:0\0MANGOHUD_CONFIGFILE=/etc/passwd\0")
            self.assertIsNone(module._detect_steam_mangohud(proc, runtime))

if __name__ == "__main__":
    unittest.main()
