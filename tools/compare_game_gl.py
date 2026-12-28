"""Run on the Pi desktop: python3 tools/compare_game_gl.py ./game_factory_regression
Use --sky to compare Mario OpenGL with/without the cached sky.
Results are paused-scene throughput and process CPU time, not display latency.
"""
import argparse
import json
import math
import os
from pathlib import Path
from statistics import median
import subprocess
import sys


def run(binary, mode, sky):
    backend = "gl" if mode == "cached" else mode
    env = dict(os.environ, BIOFEEDBACK_TEST_SCENES=backend, BIOFEEDBACK_BENCH="1",
               BIOFEEDBACK_BENCH_MARIO=str(int(sky)), BIOFEEDBACK_CACHE_SKY=str(int(mode == "cached")))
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
        results[game] = row
    if len(results) != (1 if sky else 20) or (sky and "mario" not in results):
        raise ValueError("Incomplete game benchmark")
    return results


def compare(binary, repeats, sky):
    modes = ("gl", "cached") if sky else ("raster", "gl")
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
        pair["renderers"] = sorted({r[game]["renderer"] for r in data["gl"]})
        pair["software_gl_detected"] = any(token in name.lower() for name in pair["renderers"]
                                           for token in ("llvmpipe", "softpipe", "swrast", "software rasterizer", "swiftshader"))
        summary[game] = pair
    return {"summary": summary, "runs": data}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    parser.add_argument("--repeats", type=int, default=3)
    parser.add_argument("--sky", action="store_true")
    args = parser.parse_args()
    if args.repeats < 1:
        parser.error("--repeats must be positive")
    print(json.dumps(compare(str(args.binary.resolve(strict=True)), args.repeats, args.sky), indent=2))
