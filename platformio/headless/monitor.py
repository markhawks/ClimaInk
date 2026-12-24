#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Record the serial log of the headless test without private data.

    ~/.platformio/penv/bin/python headless/monitor.py PORT SECONDS LOG [--no-reset]

The values of include/secrets.h, IP and MAC addresses are replaced before anything is
printed or saved.
"""
import re
import sys
import time
from pathlib import Path

import serial

SECRETS = Path(__file__).resolve().parent.parent / "include/secrets.h"


def rules():
    found = re.findall(r'^\s*#define\s+SECRET_(\w+)\s+"([^"]+)"',
                       SECRETS.read_text(encoding="utf-8"), re.M)
    # The longest first: a value can contain another one.
    result = [(re.compile(re.escape(value)), f"<{name}>")
              for name, value in sorted(found, key=lambda item: -len(item[1]))]
    result += [(re.compile(r"\b(?:[0-9A-Fa-f]{2}[:-]){5}[0-9A-Fa-f]{2}\b"), "<MAC>"),
               (re.compile(r"\b\d{1,3}(?:\.\d{1,3}){3}\b"), "<IP>"),
               (re.compile(r"(lat|lon|appid)=[^&\s]+"), r"\1=<hidden>")]
    return result


def main():
    if len(sys.argv) < 4:
        print(__doc__)
        return 2
    port, seconds, path = sys.argv[1], float(sys.argv[2]), Path(sys.argv[3])
    hidden = rules()
    link = serial.Serial()
    link.port, link.baudrate, link.timeout = port, 115200, 1
    link.dtr = link.rts = False
    link.open()
    if "--no-reset" not in sys.argv:
        link.rts = True  # EN low, as esptool does
        time.sleep(0.1)
        link.rts = False
    start = time.monotonic()
    with link, path.open("a", encoding="utf-8") as log:
        pending = b""
        while time.monotonic() - start < seconds:
            pending += link.read(link.in_waiting or 1)
            *lines, pending = pending.split(b"\n")
            for raw in lines:  # whole lines only: a value cannot be split in two
                text = raw.decode("utf-8", "replace").rstrip()
                for pattern, name in hidden:
                    text = pattern.sub(name, text)
                line = f"{time.strftime('%H:%M:%S')} {text}"
                print(line, flush=True)
                print(line, file=log, flush=True)
    return 0


if __name__ == "__main__":
    sys.exit(main())
