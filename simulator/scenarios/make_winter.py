#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Generate the "winter" scenario: invented data in the OpenWeatherMap format."""
import json
import math
from datetime import datetime, timedelta, timezone
from pathlib import Path

CET = timezone(timedelta(hours=1))
NOW = datetime(2026, 12, 24, 10, 0, tzinfo=CET)
ICONS = {800: "01", 801: "02", 803: "04", 500: "10", 600: "13", 741: "50"}


def ts(moment):
    return int(moment.timestamp())


def weather(code, night=False):
    return [{"id": code, "main": "", "description": "",
             "icon": ICONS[code] + ("n" if night else "d")}]


def temperature(moment):
    hours = (moment - NOW).total_seconds() / 3600
    return round(4 - hours / 16 + 5 * math.sin((moment.hour - 9) / 24 * 2 * math.pi), 2)


def hour(i):
    t = NOW + timedelta(hours=i)
    pop = round(max(0.0, 0.85 * math.exp(-((i - 13) / 5) ** 2)), 2)
    code = 500 if pop > 0.4 else 803 if pop > 0.1 else 801
    return {"dt": ts(t), "temp": temperature(t), "feels_like": temperature(t) - 2,
            "pressure": 1018, "humidity": 70, "dew_point": 0, "clouds": 40, "uvi": 0.5,
            "visibility": 10000, "wind_speed": 3.5, "wind_gust": 7, "wind_deg": 320,
            "pop": pop, "weather": weather(code, not 8 <= t.hour < 17)}


def day(i):
    code = [801, 500, 803, 600, 741, 800, 801, 803][i]
    noon = NOW.replace(hour=12) + timedelta(days=i)
    low, high = [(-1, 9), (2, 7), (0, 6), (-3, 2), (-4, 3), (-5, 5), (-2, 7), (1, 8)][i]
    data = {"dt": ts(noon), "sunrise": ts(noon.replace(hour=7, minute=52)),
            "sunset": ts(noon.replace(hour=16, minute=48)),
            "moonrise": ts(noon.replace(hour=16, minute=30)),
            "moonset": ts(noon.replace(hour=8, minute=10)), "moon_phase": 0.5,
            "temp": {"min": low, "max": high, "morn": low, "day": high, "eve": low + 3,
                     "night": low + 1},
            "feels_like": {"morn": low, "day": high, "eve": low, "night": low},
            "pressure": 1018, "humidity": 70, "dew_point": 0, "clouds": 40, "uvi": 1.2,
            "wind_speed": 4, "wind_gust": 8, "wind_deg": 320, "pop": 0.2,
            "weather": weather(code)}
    if code == 500:
        data.update(rain=6.4, pop=0.85)
    if code == 600:
        data.update(snow=3.2, pop=0.7)
    return data


today = day(0)
onecall = {
    "lat": 0, "lon": 0, "timezone": "Europe/Rome", "timezone_offset": 3600,
    "current": {"dt": ts(NOW), "sunrise": today["sunrise"], "sunset": today["sunset"],
                "temp": 4.4, "feels_like": 1.8, "pressure": 1018, "humidity": 72,
                "dew_point": -0.2, "clouds": 30, "uvi": 0.6, "visibility": 10000,
                "wind_speed": 3.6, "wind_gust": 7.2, "wind_deg": 320,
                "weather": weather(801)},
    "hourly": [hour(i) for i in range(48)],
    "daily": [day(i) for i in range(8)],
    "alerts": [{"event": "Allerta gelo", "start": ts(NOW),
                "end": ts(NOW + timedelta(hours=20)), "tags": ["Extreme low temperature"]}],
}


def to_kelvin(value, key=""):
    """The firmware requests temperatures in Kelvin."""
    if isinstance(value, dict):
        in_celsius = key in ("temp", "feels_like")
        return {k: to_kelvin(v, "temp" if in_celsius else k) for k, v in value.items()}
    if isinstance(value, list):
        return [to_kelvin(v) for v in value]
    return round(value + 273.15, 2) if key in ("temp", "feels_like", "dew_point") else value


air = {"coord": {"lat": 0, "lon": 0}, "list": [
    {"dt": ts(NOW - timedelta(hours=23 - i)), "main": {"aqi": 2},
     "components": {"co": 250, "no": 1, "no2": 18, "o3": 45, "so2": 2, "pm2_5": 11,
                    "pm10": 17, "nh3": 1}} for i in range(24)]}

target = Path(__file__).parent / "winter"
target.mkdir(exist_ok=True)
(target / "onecall.json").write_text(json.dumps(to_kelvin(onecall), indent=1) + "\n")
(target / "air_pollution.json").write_text(json.dumps(air, indent=1) + "\n")
