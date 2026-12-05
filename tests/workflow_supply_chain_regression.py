#!/usr/bin/env python3
"""Reject mutable CI dependency references in the Biofeedback workflows."""
from pathlib import Path
import re

root = Path(__file__).resolve().parents[1]
workflows = root / ".github" / "workflows"
paths = sorted([*workflows.glob("*.yml"), *workflows.glob("*.yaml")])
assert paths, "No workflow files found"
uses = 0
for path in paths:
    content = path.read_text(encoding="utf-8")
    assert re.search(r"^permissions:\s*\n[ \t]+contents: read\b", content, re.MULTILINE), path
    for line in content.splitlines():
        match = re.match(r"^\s*(?:-\s*)?uses:\s*['\"]?([^'\"\s#]+)", line)
        if not match:
            continue
        action = match.group(1)
        if action.startswith("./"):
            continue
        if action.startswith("docker://"):
            assert re.search(r"@sha256:[0-9a-f]{64}$", action), (path, action)
        else:
            assert re.search(r"@[0-9a-f]{40}$", action), (path, action)
        uses += 1
assert uses, "No external action references found"
nano = (workflows / "arduino-nano.yml").read_text(encoding="utf-8")
assert re.search(r"arduino-cli core install arduino:avr@\d+\.\d+\.\d+\b", nano)
assert re.search(r"arduino-cli lib install HX711@\d+\.\d+\.\d+\b", nano)
pico = (workflows / "pico-firmware.yml").read_text(encoding="utf-8")
assert re.search(r"repository:\s*raspberrypi/pico-sdk\s*\n\s*ref:\s*[0-9a-f]{40}\b", pico)
arm = (workflows / "raspberry-pi-trixie-arm64.yml").read_text(encoding="utf-8")
assert re.search(r"image:\s*debian:trixie@sha256:[0-9a-f]{64}\b", arm)
print(f"workflow_supply_chain_regression: PASS ({uses} immutable action references)")
