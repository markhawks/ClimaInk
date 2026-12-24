#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Run the simulator scenarios and compare the result with the approved images.

    run_tests.py            run all the tests
    run_tests.py --update   replace the approved images: check them by eye afterwards
"""
import json
import shutil
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from datetime import datetime
from pathlib import Path

HERE = Path(__file__).resolve().parent
SIM = HERE / "build/climaink-sim"
WEATHER = HERE / "build/weather"
OUT = HERE / "out"
EXPECTED = HERE / "expected"
EVENTS = {"motion", "button", "gesture", "battery", "power", "charging"}


def simulate(path, out):
    out.mkdir(parents=True, exist_ok=True)
    return subprocess.run([SIM, path, WEATHER, out], capture_output=True, text=True,
                          timeout=60)


def check(path, update):
    """Return (errors, notes) for one scenario."""
    expect = json.loads(path.read_text())["expect"]
    result = simulate(path, OUT)
    lines = result.stdout.splitlines()
    refreshes = [line.split() for line in lines if line.startswith("refresh ")]
    problems = [line for line in lines if line.startswith("problem ")]
    wanted = expect.get("problems", [])
    errors = []

    if result.returncode != (1 if wanted else 0):
        errors.append(f"exit code {result.returncode}\n{result.stdout}{result.stderr}")
        return errors, ""
    if "Busy Timeout" in result.stderr or "runtime error" in result.stderr:
        errors.append(result.stderr)
    if [r[1] for r in refreshes] != expect["refreshes"]:
        errors.append(f"refreshes {[r[1] for r in refreshes]}")
    if len(problems) != len(wanted) or not all(
            any(text in line for line in problems) for text in wanted):
        errors.append(f"problems {problems}")
    limit = expect.get("max_partial_pixels")
    pixels = [int(r[2]) for r in refreshes if r[1] == "partial"]
    if limit is not None and any(p > limit for p in pixels):
        errors.append(f"partial refresh of {pixels} pixels, limit {limit}")

    # The same scenario must always give the same image.
    image = path.stem + ".png"
    simulate(path, OUT / "again")
    if (OUT / image).read_bytes() != (OUT / "again" / image).read_bytes():
        errors.append("the image changes between two runs")

    if expect.get("compare", True):
        if update and not errors:
            shutil.copy(OUT / image, EXPECTED / image)
        diff = OUT / "diff" / image
        diff.parent.mkdir(exist_ok=True)
        diff.unlink(missing_ok=True)
        compared = subprocess.run([SIM, "--compare", OUT / image, EXPECTED / image, diff],
                                  capture_output=True, text=True, timeout=60)
        if compared.returncode:
            errors.append(f"image: {compared.stdout.strip()}, see {diff}")
    return errors, ", ".join(f"{r[1]} {r[2]} px" for r in refreshes)


def check_future(path):
    """These scenarios need modules that do not exist yet: validate only the file."""
    data = json.loads(path.read_text())
    errors = []
    try:
        start, end = (datetime.fromisoformat(data[k]) for k in ("start", "end"))
        times = [datetime.fromisoformat(e["at"]) for e in data["events"]]
        if times != sorted(times) or start >= end or any(
                not start <= t <= end for t in times):
            errors.append("events not in order or outside the period")
        unknown = {e["type"] for e in data["events"]} - EVENTS
        if unknown:
            errors.append(f"unknown events {unknown}")
        if data["status"] != "future" or not data["expect"] or not data["requires"]:
            errors.append("incomplete")
    except (KeyError, ValueError) as error:
        errors.append(repr(error))
    return errors, "needs " + ", ".join(data.get("requires", []))


def main():
    update = "--update" in sys.argv[1:]
    current = sorted((HERE / "scenarios").glob("*.json"))
    future = sorted((HERE / "scenarios/future").glob("*.json"))
    EXPECTED.mkdir(exist_ok=True)
    OUT.mkdir(exist_ok=True)
    failed = 0
    with ThreadPoolExecutor() as pool:
        jobs = [(p, "ok", pool.submit(check, p, update)) for p in current]
        jobs += [(p, "NOT RUN", pool.submit(check_future, p)) for p in future]
        for path, label, job in jobs:
            errors, note = job.result()
            failed += bool(errors)
            print(f"{'FAILED' if errors else label:8} {path.stem:24} {note}")
            for error in errors:
                print("         " + error.replace("\n", "\n         "))
    names = {p.stem for p in current}
    for image in EXPECTED.glob("*.png"):
        if image.stem not in names:
            print(f"FAILED   {image.name}: approved image without a scenario")
            failed += 1
    print(f"\n{len(current)} scenarios run, {len(future)} future scenarios valid but not "
          f"run, {failed} failed")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
