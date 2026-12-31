#!/usr/bin/env python3
"""Generates radio recordings with a made-up ID and decodes them with rtl_433.

Usage: test_decoder.py <pulses program> <rtl_433 with the StiebelEltron-FFB decoder>
"""
import json
import math
import random
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

US_PER_SAMPLE = 4  # 250 kHz
EXPECTED_ID = "123456"  # tests/stubs/local_config.h
SETPOINTS = range(300, 605, 5)


def make_recording(pulses, seed):
    """8 bit I/Q samples: a carrier 5 kHz off center, plus noise."""
    noise = random.Random(seed)
    levels = [0] * 25000
    for line in pulses.splitlines():
        on, us = map(int, line.split())
        levels += [90 * on] * (us // US_PER_SAMPLE)
    levels += [0] * 40000
    samples = bytearray()
    for n, level in enumerate(levels):
        angle = 2 * math.pi * 0.02 * n
        for value in (level * math.cos(angle), level * math.sin(angle)):
            samples.append(max(0, min(255, round(127.5 + value + noise.gauss(0, 3)))))
    return samples


def round_trip(tenths):
    pulses = subprocess.run([sys.argv[1], str(tenths)], check=True, capture_output=True, text=True)
    with tempfile.TemporaryDirectory() as folder:
        recording = Path(folder) / "test_433.92M_250k.cu8"
        recording.write_bytes(make_recording(pulses.stdout, tenths))
        result = subprocess.run([sys.argv[2], "-r", str(recording), "-F", "json"],
                                check=True, capture_output=True, text=True)
    found = [json.loads(line) for line in result.stdout.splitlines() if line.startswith("{")]
    ok = (len(found) == 1 and found[0]["model"] == "StiebelEltron-FFB"
          and found[0]["id"] == EXPECTED_ID and abs(found[0]["setpoint_C"] - tenths / 10) < 0.01)
    if not ok:
        print(f"FAIL {tenths / 10}: {found}")
    return ok


if __name__ == "__main__":
    with ThreadPoolExecutor(4) as pool:
        results = list(pool.map(round_trip, SETPOINTS))
    print(f"{sum(results)} of {len(results)} setpoints decoded correctly")
    sys.exit(not all(results))
