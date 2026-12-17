#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later

import argparse
import re
import time
from pathlib import Path

from esptool.cmds import detect_chip, load_ram
from esptool.reset import HardReset


REPORT_FIELDS = re.compile(rb"\bstatus=(\w+) seconds=(\d+)\b")
FACTORY_PROMPT = re.compile(rb"(?:^|[\r\n])cmd>")
TRACE_PREFIXES = (b"WIO_MESHTASTIC ", b"WIO_MESHCORE ", b"WIO_MESHCORE_PHY ", b"WIO_RX_IRQ ", b"WIO_REARM ")


def observe(port, seconds):
    port.timeout = 0.25
    started = time.monotonic()
    remaining = b""
    seen_report = False
    while time.monotonic() < started + seconds + 8:
        lines = (remaining + port.read(512)).split(b"\n")
        remaining = lines.pop()[-2048:]
        for line in lines:
            if line.startswith(TRACE_PREFIXES):
                print(line.strip().decode("ascii", errors="replace"), flush=True)
            if not line.startswith(b"WIO_MULTISF "):
                continue
            report = REPORT_FIELDS.search(line)
            if not report:
                raise RuntimeError("Invalid receive report")
            seen_report = True
            print(line.strip().decode("ascii", errors="replace"), flush=True)
            if report[1] != b"listening":
                raise RuntimeError("Receive bench entered a fault state")
            if int(report[2]) >= seconds:
                return
        if not seen_report and time.monotonic() > started + 8:
            raise RuntimeError("No receive reports at startup")
    raise RuntimeError("Receive observation window did not finish")


def restore_factory(port):
    HardReset(port)()
    port.timeout = 0.2
    remaining = b""
    deadline = time.monotonic() + 8
    while time.monotonic() < deadline:
        remaining += port.read(256)
        if FACTORY_PROMPT.search(remaining):
            print("Original factory console responded after reset", flush=True)
            return
        remaining = remaining[-16:]
    raise RuntimeError("Board reset, but factory console did not respond")


def main():
    parser = argparse.ArgumentParser(description="Listen from RAM on the Wio-LR2021 and restore the factory boot.")
    parser.add_argument("image", type=Path, help="ESP32-S3 RAM image built from integration/wio-rx-bench")
    parser.add_argument("--port", required=True, help="USB serial device of the Wio")
    parser.add_argument("--seconds", type=int, default=30, help="Positive listening time in seconds")
    args = parser.parse_args()
    if args.seconds <= 0 or not args.image.is_file():
        parser.error("provide an existing RAM image and a positive listening time")

    esp = detect_chip(args.port)
    port = esp._port  # Keep the loader's USB handle open through the test and reset.
    try:
        if esp.CHIP_NAME != "ESP32-S3":
            raise RuntimeError(f"Expected ESP32-S3, found {esp.CHIP_NAME}")
        try:
            load_ram(esp, str(args.image))
            observe(port, args.seconds)
        finally:
            restore_factory(port)
    finally:
        port.close()


if __name__ == "__main__":
    main()
