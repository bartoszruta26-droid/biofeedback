"""Run with python3 -m unittest discover -s tools -p test_compare_game_gl.py."""
import unittest
from unittest.mock import patch

import compare_game_gl as bench


def sample(mode, **changes):
    result = dict(canonical="sin", width=960, height=540, dpr=1, qt="5.15.2",
                  platform="xcb", renderer="V3D 4.2" if mode == "gl" else "unknown",
                  cpu_us_per_paint=90 if mode == "gl" else 100,
                  paint_hz=60, swap_hz=57 if mode == "gl" else 0, draw_us=50)
    result.update(changes)
    return {"sin_game": result}


class ProfileTest(unittest.TestCase):
    def decision(self, **changes):
        def run(_, mode, sky):
            return sample(mode, **changes) if mode == "gl" else sample(mode)
        with patch.object(bench, "run", run):
            return bench.compare("unused", 3, False)["profile"]["games"]["sin"]

    def test_exact_threshold(self):
        self.assertEqual(self.decision()["backend"], "gl")

    def test_fallbacks(self):
        for change in (dict(renderer="llvmpipe"), dict(renderer="unknown"),
                       dict(cpu_us_per_paint=91), dict(cpu_us_per_paint=0),
                       dict(paint_hz=56), dict(swap_hz=56), dict(width=1280),
                       dict(dpr=2), dict(platform="wayland"), dict(qt="5.15.3")):
            with self.subTest(change=change):
                self.assertEqual(self.decision(**change)["backend"], "raster")

    def test_short_run_and_sky(self):
        with patch.object(bench, "run", lambda _, mode, sky: sample(mode)):
            report = bench.compare("unused", 2, False)
            self.assertEqual(report["profile"]["games"]["sin"]["backend"], "raster")
            self.assertNotIn("profile", bench.compare("unused", 3, True))

    def test_incomplete(self):
        with patch.object(bench.subprocess, "check_output", return_value=""):
            with self.assertRaises(ValueError):
                bench.run("unused", "gl", False)

    def test_feature_runs_do_not_overwrite_renderer_profile(self):
        def simulate(_, mode, sky):
            return sample("gl", hud_hits=45 if mode == "hud" else 0)
        with patch.object(bench, "run", simulate):
            hud = bench.compare("unused", 3, False, "hud")
            self.assertEqual(hud["summary"]["sin_game"]["hud_hits"], 45)
            self.assertNotIn("profile", hud)
            neon = bench.compare("unused", 3, False, "neon")
            self.assertIn("sin_game", neon["summary"])
            self.assertNotIn("profile", neon)

    def test_non_arm_build_rejected(self):
        row = dict(sample("gl")["sin_game"], game="sin_game", mode="gl", neon_build=False)
        with patch.object(bench.subprocess, "check_output", return_value="BENCH " + bench.json.dumps(row)):
            with self.assertRaisesRegex(ValueError, "AArch64"):
                bench.run("unused", "neon", False)

    def test_incomplete_live_scene(self):
        def simulate(_, mode, sky):
            return sample("gl", step_us=5, steps=350, clamped_ms=0, finished_early=mode == "live")
        with patch.object(bench, "run", simulate):
            report = bench.compare("unused", 2, False, "live")
            self.assertIsNone(report["summary"]["sin_game"]["cpu_saving_percent"])
            self.assertNotIn("profile", report)

    def test_all_vector_modes(self):
        rows = [dict(sample("gl")["sin_game"], game=str(i), mode="gl", neon_build=True)
                for i in range(20)]
        output = "\n".join("BENCH " + bench.json.dumps(row) for row in rows)
        with patch.object(bench.subprocess, "check_output", return_value=output):
            self.assertEqual(len(bench.run("unused", "neon", False)), 20)

    def test_sprites_select_only_two_scenes(self):
        rows = [dict(sample("gl")["sin_game"], game=name, mode="gl")
                for name in ("mario", "car_race")]
        output = "\n".join("BENCH " + bench.json.dumps(row) for row in rows)
        with patch.object(bench.subprocess, "check_output", return_value=output) as mock:
            report = bench.compare("unused", 1, False, "sprites")
            self.assertEqual(set(report["summary"]), {"mario", "car_race"})
            self.assertNotIn("profile", report)
            self.assertEqual([call.kwargs["env"]["BIOFEEDBACK_CACHE_SPRITES"]
                              for call in mock.call_args_list], ["0", "1"])
