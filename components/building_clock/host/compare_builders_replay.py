#!/usr/bin/env python3
"""Compare exact-quantum fingerprints from firmware and --replay-checkpoints.

Run the viewer with the logged root seed, generator version and initial clock
input. These selected-field fingerprints detect divergence; they are not a
serialization format or a mathematical proof of complete state equality.
"""

import argparse
import json
from pathlib import Path
import re


def read(text):
    worlds = re.findall(r"replay: world=([0-9a-f]{8}) initial=([0-9a-f]{8})", text, re.I)
    if len(worlds) != 1:
        raise ValueError("Each log must contain exactly one initial world/state record")
    checkpoints = {}
    for stamp, value in re.findall(r"replay: ms=(\d+) state=([0-9a-f]{8})", text, re.I):
        stamp = int(stamp)
        if stamp in checkpoints and checkpoints[stamp] != value:
            raise ValueError(f"Conflicting checkpoints at {stamp} ms")
        checkpoints[stamp] = value
    return worlds[0], checkpoints


def compare(hardware, host):
    hardware_initial, actual = read(hardware)
    host_initial, expected = read(host)
    compared = sorted(actual.keys() & expected.keys())
    missing = sorted(actual.keys() - expected.keys())
    mismatches = [stamp for stamp in compared if actual[stamp] != expected[stamp]]
    return {
        "world_match": hardware_initial[0] == host_initial[0],
        "initial_state_match": hardware_initial[1] == host_initial[1],
        "checkpoints_compared": len(compared),
        "last_ms": compared[-1] if compared else None,
        "mismatched_ms": mismatches,
        "missing_host_ms": missing,
        "passed": hardware_initial == host_initial and bool(compared) and not missing and not mismatches,
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("hardware_log", type=Path)
    parser.add_argument("host_log", type=Path)
    args = parser.parse_args()
    try:
        result = compare(args.hardware_log.read_text(errors="replace"), args.host_log.read_text(errors="replace"))
    except ValueError as error:
        parser.error(str(error))
    print(json.dumps(result, indent=2))
    return 0 if result["passed"] else 1


if __name__ == "__main__":
    raise SystemExit(main())
