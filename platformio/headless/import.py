#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Bring the weather data downloaded by the board into the simulator.

    python3 headless/import.py LOG

LOG is a file recorded by monitor.py. The last data of each provider become the scenarios
board/open-meteo and board/openweathermap, ignored by Git. Then: make live
SCENARIO=board/open-meteo in simulator/.
"""
import json
import sys
import time
from pathlib import Path

TARGET = Path(__file__).resolve().parents[2] / "simulator/scenarios/board"
NAMES = {1: ("open-meteo", "Open-Meteo"), 2: ("openweathermap", "OpenWeatherMap")}


def main():
    if len(sys.argv) != 2:
        print(__doc__)
        return 2
    found = {}
    for line in Path(sys.argv[1]).read_text(encoding="utf-8").splitlines():
        _, marker, text = line.partition("[DATA] ")
        if not marker:
            continue
        try:
            data = json.loads(text)
            found[data["forecast"]["source"]] = data
        except (ValueError, KeyError) as error:
            print(f"Damaged line ignored: {error}")
    for source, data in found.items():
        file, name = NAMES[source]
        moment = time.strftime("%d/%m %H:%M", time.localtime(data["forecast"]["received"]))
        scenario = {
            "description": f"Real data: {name}, downloaded by the ESP32 on {moment}",
            "board": {key: data.get(key) for key in ("forecast", "air")},
            "rssi": data["rssi"],
            # The bare board has no sensors and no batteries: nothing is invented.
            "indoor": None,
            "climaink": {"place": "Location of the station", "outdoor": {"age_min": 100000},
                         "outdoor_battery": -1, "power": "usb", "battery": -1,
                         "charge": "unknown"},
        }
        TARGET.mkdir(parents=True, exist_ok=True)
        (TARGET / f"{file}.json").write_text(json.dumps(scenario) + "\n", encoding="utf-8")
        print(f"board/{file}: {scenario['description']}")
    if not found:
        print("No data in this log")
    return 0 if found else 1


if __name__ == "__main__":
    sys.exit(main())
