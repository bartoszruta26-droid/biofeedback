"""Run on the Pi desktop: python3 tools/compare_game_gl.py ./game_factory_regression
Use --sky to compare Mario OpenGL with/without the cached sky.
Use --hud for repeated label textures, --neon for all 20 modes.
Use --sprites to compare moving clouds and trees in Mario and Car Race.
Use --backdrops for texture reuse or --live for an active synthetic force ramp.
Other runs use paused scenes. CPU timings are not display latency.
"""
import argparse
import json
import math
import os
from pathlib import Path
from statistics import median
import subprocess
import sys
import re
import socket
import time


def run(binary, mode, sky):
    backend = "gl" if mode in ("cached", "hud", "neon", "scalar", "backdrops", "live", "plain", "sprites") else mode
    env = dict(os.environ, BIOFEEDBACK_TEST_SCENES=backend, BIOFEEDBACK_BENCH="1",
               BIOFEEDBACK_BENCH_MARIO=str(int(sky)), BIOFEEDBACK_CACHE_SKY=str(int(mode == "cached")))
    env.update(BIOFEEDBACK_ADAPTIVE_GRAPHICS="0", BIOFEEDBACK_CACHE_STARS="0",
               BIOFEEDBACK_CACHE_HUD=str(int(mode == "hud")),
               BIOFEEDBACK_NEON=str(int(mode == "neon")))
    env["BIOFEEDBACK_CACHE_SPRITES"] = str(int(mode == "sprites"))
    env["BIOFEEDBACK_BENCH_SPRITES"] = str(int(mode in ("plain", "sprites")))
    env["BIOFEEDBACK_CACHE_BACKDROPS"] = str(int(mode == "backdrops"))
    env["BIOFEEDBACK_BENCH_LIVE"] = str(int(mode in ("live", "live_raster")))
    if mode == "live_raster":
        backend = env["BIOFEEDBACK_TEST_SCENES"] = "raster"
    if mode in ("live", "live_raster"):
        env["BIOFEEDBACK_GAME_FPS"] = "60"
    output = subprocess.check_output([binary], env=env, text=True, timeout=180)
    results = {}
    for line in output.splitlines():
        if not line.startswith("BENCH "):
            continue
        row = json.loads(line[6:])
        game = row["game"]
        if game in results or row["mode"] != backend:
            raise ValueError("Duplicate or unexpected result: " + game)
        for key in ("paint_hz", "swap_hz", "cpu_us_per_paint", "draw_us"):
            if not math.isfinite(row[key]) or row[key] < 0:
                raise ValueError(key)
        if not row["paint_hz"] or (backend == "gl" and not row["swap_hz"]):
            raise ValueError("No frames: " + game)
        if mode == "neon" and not row.get("neon_build"):
            raise ValueError("NEON comparison requires an AArch64 SIMD build")
        if mode == "hud" and "hud_hits" not in row:
            raise ValueError("Rebuild game_factory_regression for HUD counters")
        if mode in ("live", "live_raster") and not row.get("live"):
            raise ValueError("Rebuild game_factory_regression for active profiling")
        results[game] = row
    if mode in ("plain", "sprites"):
        if set(results) != {"mario", "car_race"}:
            raise ValueError("Incomplete sprite benchmark")
        return results
    if len(results) != (1 if sky else 20) or (sky and "mario" not in results):
        raise ValueError("Incomplete game benchmark")
    return results


def select_backend(data, game, pair):
    rows = [run[game] for mode in ("gl", "raster") for run in data[mode]]
    keys = ("canonical", "width", "height", "dpr", "qt", "platform")
    metadata = {k: rows[0][k] for k in keys}
    decision = dict(metadata, backend="raster")
    base, gl = pair["raster"], pair["gl"]
    names = pair["renderers"]
    if len(data["gl"]) < 3:
        reason = "insufficient_repeats"
    elif any(row[k] != metadata[k] for row in rows for k in keys):
        reason = "different_scene_settings"
    elif len(names) != 1 or pair["software_gl_detected"] or not names[0].upper().startswith("V3D"):
        reason = "unverified_renderer"
    elif any(row["cpu_us_per_paint"] <= 0 for row in rows):
        reason = "invalid_cpu_sample"
    elif gl["cpu_us_per_paint"] > 0.90 * base["cpu_us_per_paint"]:
        reason = "small_cpu_gain"
    elif min(gl["paint_hz"], gl["swap_hz"]) < 0.95 * base["paint_hz"]:
        reason = "slower_presentation"
    else:
        reason = "measured_cpu_gain"
        decision.update(backend="gl", renderer=names[0])
    decision["reason"] = reason
    return decision


def compare(binary, repeats, sky, feature=None):
    modes = ("gl", "cached") if sky else ("raster", "gl")
    if feature:
        modes = ("scalar" if feature == "neon" else "gl", feature)
    if feature == "sprites":
        modes = ("plain", "sprites")
    if feature == "live":
        modes = ("live_raster", "live")
    data = {mode: [] for mode in modes}
    for i in range(repeats):
        for mode in (modes if i % 2 == 0 else modes[::-1]):
            print(i + 1, mode, file=sys.stderr, flush=True)
            data[mode].append(run(binary, mode, sky))
    summary = {}
    for game in sorted(data[modes[0]][0]):
        pair = {}
        for mode, runs in data.items():
            pair[mode] = {k: median(r[game][k] for r in runs)
                          for k in ("paint_hz", "swap_hz", "cpu_us_per_paint", "draw_us")}
        baseline, candidate = [pair[m] for m in modes]
        cost = baseline["cpu_us_per_paint"]
        pair["cpu_saving_percent"] = round(100 * (1 - candidate["cpu_us_per_paint"] / cost), 2) if cost else None
        pair["renderers"] = sorted({r[game]["renderer"] for r in data["live" if feature == "live" else modes[0] if feature else "gl"]})
        pair["software_gl_detected"] = any(token in name.lower() for name in pair["renderers"]
                                           for token in ("llvmpipe", "softpipe", "swrast", "software rasterizer", "swiftshader"))
        if feature == "hud":
            pair["hud_hits"] = median(run[game]["hud_hits"] for run in data["hud"])
        if feature == "backdrops":
            pair["backdrop_hits"] = median(run[game]["backdrop_hits"] for run in data["backdrops"])
        if feature == "live":
            for mode in modes:
                for key in ("step_us", "steps", "clamped_ms"):
                    pair[mode][key] = median(run[game][key] for run in data[mode])
            if any(run[game]["finished_early"] or not run[game]["steps"]
                   for runs in data.values() for run in runs):
                pair["cpu_saving_percent"] = None
                pair["warning"] = "incomplete_simulation"
        summary[game] = pair
    report = {"summary": summary, "runs": data}
    if not sky and not feature:
        games = {}
        for game, pair in summary.items():
            decision = select_backend(data, game, pair)
            key = decision.pop("canonical")
            if not key or key in games:
                raise ValueError("Invalid canonical game id: " + key)
            games[key] = decision
        report["profile"] = dict(schema=1, created=int(time.time()), host=socket.gethostname(), games=games)
    return report


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    parser.add_argument("--repeats", type=int, default=3)
    variants = parser.add_mutually_exclusive_group()
    variants.add_argument("--sky", action="store_true")
    variants.add_argument("--hud", dest="feature", action="store_const", const="hud")
    variants.add_argument("--neon", dest="feature", action="store_const", const="neon")
    variants.add_argument("--sprites", dest="feature", action="store_const", const="sprites")
    variants.add_argument("--backdrops", dest="feature", action="store_const", const="backdrops")
    variants.add_argument("--live", dest="feature", action="store_const", const="live")
    parser.add_argument("--size", metavar="WIDTHxHEIGHT", default="960x540")
    args = parser.parse_args()
    if not re.fullmatch(r"[1-9][0-9]{0,3}x[1-9][0-9]{0,3}", args.size) or max(map(int, args.size.split("x"))) > 4096:
        parser.error("--size requires WIDTHxHEIGHT up to 4096 pixels per side")
    os.environ["BIOFEEDBACK_BENCH_WIDTH"], os.environ["BIOFEEDBACK_BENCH_HEIGHT"] = args.size.split("x")
    if args.repeats < 1:
        parser.error("--repeats must be positive")
    print(json.dumps(compare(str(args.binary.resolve(strict=True)), args.repeats, args.sky, args.feature), indent=2))
