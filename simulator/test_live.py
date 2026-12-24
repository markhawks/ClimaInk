#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Test the Live Display Simulator window with SDL events and without a screen."""
import os
import re
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
OUT = HERE / "out"

# Action, then text expected in the state printed after it.
STEPS = [
    ("Right", "Classic 1/1 normal"),
    ("click:ClimaInk", "ClimaInk 1/4"),
    ("Right", "2/4"), ("click:>", "3/4"), ("Right", "4/4"), ("Right", "1/4"),
    ("Left", "4/4"), ("click:<", "3/4"), ("1", "1/4"), ("Keypad 4", "4/4"),
    ("click:2  Weather Outlook", "2/4"),
    ("click:Full refresh", "fast 1, partial 0"), ("3", "3/4"),
    ("click:Partial refresh", "fast 1, partial 1"), ("R", "fast 2, partial 1"),
    ("D", "Descriptive labels: on"), ("click:Labels", "Descriptive labels: off"),
    ("L", "Classic 1/1 normal"), ("D", "option of the ClimaInk layout"), ("click:frost", "Classic 1/1 frost"),
    ("Down", "misuse_left_on"), ("Up", "frost"), ("S", "Saved"),
    ("=", "zoom 2x"), ("S", "Saved"), ("click:3x", "zoom 3x"), ("-", "zoom 2x"),
    ("0", "zoom fit"), ("F11", "zoom fit"), ("S", "Saved"), ("Escape", "zoom fit"),
    ("click:1x", "zoom 1x"),
]


def main():
    env = dict(os.environ, SDL_VIDEODRIVER="dummy")
    result = subprocess.run(
        [HERE / "build/climaink-live", "--layout", "Classic", "--run",
         ",".join(a for a, _ in STEPS)],
        capture_output=True, text=True, timeout=120, env=env)
    lines = [line for line in result.stderr.splitlines() if " -> " in line]
    failed = result.returncode != 0 or len(lines) != len(STEPS)
    if failed:
        print(result.stderr)
    for (action, expected), line in zip(STEPS, lines):
        if not line.startswith(action + " -> ") or expected not in line:
            print(f"FAILED   {action}: expected '{expected}', found '{line}'")
            failed = True

    # Zoom and full screen must not change the exported framebuffer.
    names = dict.fromkeys(re.findall(r"Saved out/(\S+\.png)", result.stderr))
    exported = [OUT / name for name in names]
    if len(exported) != 3:
        print(f"FAILED   {len(exported)} PNG files exported instead of 3")
        failed = True
    for path in exported:
        diff = OUT / "live_diff.png"
        if subprocess.run([HERE / "build/climaink-sim", "--compare", path,
                           HERE / "expected/frost.png", diff],
                          stdout=subprocess.DEVNULL).returncode:
            print(f"FAILED   {path.name} is different from the approved image")
            failed = True
        else:
            path.unlink()
    print(f"window tests: {len(STEPS)} actions, {'FAILED' if failed else 'ok'}")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
