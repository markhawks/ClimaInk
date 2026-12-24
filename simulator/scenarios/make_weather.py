#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Generate invented weather data in the OpenWeatherMap format.

    make_weather.py <output directory>

The result depends only on this file: fixed date, no random values, no real location.
"""
import json
import math
import sys
from datetime import datetime, timedelta, timezone
from pathlib import Path

CET = timezone(timedelta(hours=1))
NOW = datetime(2026, 12, 24, 10, 0, tzinfo=CET)
ICONS = {800: "01", 801: "02", 803: "04", 500: "10", 600: "13", 741: "50"}

DATASETS = {
    "normal": {
        "offset": 0, "feels_like": -2.6, "peak_pop": 0.85, "rain_code": 500,
        "codes": [801, 500, 803, 600, 741, 800, 801, 803],
        "days": [(-1, 9), (2, 7), (0, 6), (-3, 2), (-4, 3), (-5, 5), (-2, 7), (1, 8)],
        "alerts": [],
    },
    "frost": {
        "offset": -10, "feels_like": -6, "peak_pop": 0.3, "rain_code": 600,
        "codes": [800, 800, 600, 600, 801, 800, 803, 801],
        "days": [(-12, -2), (-14, -4), (-9, -1), (-8, 0), (-11, -3), (-10, 1), (-6, 3),
                 (-4, 4)],
        "alerts": [("Allerta gelo", "Extreme low temperature")],
    },
    "mild": {
        "offset": 14, "feels_like": 0, "peak_pop": 0, "rain_code": 801,
        "codes": [800, 801, 800, 803, 801, 800, 801, 803],
        "days": [(9, 23), (10, 24), (8, 22), (11, 21), (12, 25), (10, 24), (9, 23),
                 (11, 22)],
        "alerts": [],
    },
    # Fields missing from the answer of the weather service.
    "partial": {
        "offset": 0, "feels_like": 0, "peak_pop": 0.85, "rain_code": 500, "partial": True,
        "codes": [801, 500, 803, 600, 741, 800, 801, 803],
        "days": [(-1, 9), (2, 7), (0, 6), (-3, 2), (-4, 3), (-5, 5), (-2, 7), (1, 8)],
        "alerts": [],
    },
    "hot": {
        "air": {"pm2_5": 160, "pm10": 300},
        "offset": 38, "feels_like": 3, "peak_pop": 0.95, "rain_code": 500,
        "codes": [800, 500, 800, 500, 500, 800, 801, 803],
        "days": [(29, 45), (28, 44), (30, 46), (29, 43), (27, 42), (30, 45), (29, 44),
                 (28, 43)],
        "alerts": [("Severe thunderstorm and strong wind warning", "Thunderstorm"),
                   ("Extreme high temperature warning", "Extreme high temperature")],
    },
}


def ts(moment):
    return int(moment.timestamp())


def weather(code, night=False):
    return [{"id": code, "main": "", "description": "",
             "icon": ICONS[code] + ("n" if night else "d")}]


def temperature(moment, data):
    hours = (moment - NOW).total_seconds() / 3600
    wave = 5 * math.sin((moment.hour - 9) / 24 * 2 * math.pi)
    return round(4 - hours / 16 + wave + data["offset"], 2)


def hour(i, data):
    t = NOW + timedelta(hours=i)
    pop = round(data["peak_pop"] * math.exp(-((i - 13) / 5) ** 2), 2)
    code = data["rain_code"] if pop > 0.4 else 803 if pop > 0.1 else 801
    temp = temperature(t, data)
    result = {"dt": ts(t), "temp": temp, "feels_like": temp - 2, "pressure": 1018,
            "humidity": round(92 - 2.6 * (temp - data["offset"])), "dew_point": 0,
            "clouds": 40, "uvi": 0.5,
            "visibility": 10000, "wind_speed": 3.5, "wind_gust": 7, "wind_deg": 320,
            "pop": pop, "weather": weather(code, not 8 <= t.hour < 17)}
    if data.get("partial"):
        del result["humidity"], result["feels_like"]
    return result


def day(i, data):
    code = data["codes"][i]
    low, high = data["days"][i]
    noon = NOW.replace(hour=12) + timedelta(days=i)
    result = {"dt": ts(noon), "sunrise": ts(noon.replace(hour=7, minute=52)),
              "sunset": ts(noon.replace(hour=16, minute=48)),
              "moonrise": ts(noon.replace(hour=16, minute=30)),
              "moonset": ts(noon.replace(hour=8, minute=10)), "moon_phase": 0.5,
              "temp": {"min": low, "max": high, "morn": low, "day": high,
                       "eve": low + 3, "night": low + 1},
              "feels_like": {"morn": low, "day": high, "eve": low, "night": low},
              "pressure": 1018, "humidity": 70, "dew_point": 0, "clouds": 40,
              "uvi": 1.2, "wind_speed": 4, "wind_gust": 8, "wind_deg": 320, "pop": 0.2,
              "weather": weather(code)}
    if code == 500:
        result.update(rain=6.4, pop=0.85)
    if code == 600:
        result.update(snow=3.2, pop=0.7)
    return result


def onecall(data):
    today = day(0, data)
    temp = 4.4 + data["offset"]
    result = {
        "lat": 0, "lon": 0, "timezone": "Europe/Rome", "timezone_offset": 3600,
        "current": {"dt": ts(NOW), "sunrise": today["sunrise"],
                    "sunset": today["sunset"], "temp": temp,
                    "feels_like": temp + data["feels_like"], "pressure": 1018,
                    "humidity": 72, "dew_point": -0.2, "clouds": 30, "uvi": 0.6,
                    "visibility": 10000, "wind_speed": 3.6, "wind_gust": 7.2,
                    "wind_deg": 320, "weather": weather(data["codes"][0])},
        "hourly": [hour(i, data) for i in range(48)],
        "daily": [day(i, data) for i in range(8)],
        "alerts": [{"event": event, "start": ts(NOW), "end": ts(NOW + timedelta(hours=20)),
                    "tags": [tag]} for event, tag in data["alerts"]],
    }
    if data.get("partial"):
        for name in ("feels_like", "humidity", "pressure"):
            del result["current"][name]
    return result


def to_kelvin(value, key=""):
    """The firmware requests temperatures in Kelvin."""
    if isinstance(value, dict):
        inside = key in ("temp", "feels_like")
        return {k: to_kelvin(v, "temp" if inside else k) for k, v in value.items()}
    if isinstance(value, list):
        return [to_kelvin(v) for v in value]
    if key in ("temp", "feels_like", "dew_point"):
        return round(value + 273.15, 2)
    return value


def air_pollution(data):
    result = {"coord": {"lat": 0, "lon": 0}, "list": [
        {"dt": ts(NOW - timedelta(hours=23 - i)), "main": {"aqi": 2},
         "components": {"co": 250, "no": 1, "no2": 18, "o3": 45, "so2": 2, "pm2_5": 11,
                        "pm10": 17, "nh3": 1}} for i in range(24)]}
    for hour in result["list"]:
        hour["components"].update(data.get("air", {}))
        if data.get("partial"):
            del hour["components"]["pm2_5"]
    return result


def main():
    for name, data in DATASETS.items():
        target = Path(sys.argv[1]) / name
        target.mkdir(parents=True, exist_ok=True)
        (target / "onecall.json").write_text(json.dumps(to_kelvin(onecall(data))))
        (target / "air_pollution.json").write_text(json.dumps(air_pollution(data)))


if __name__ == "__main__":
    main()
