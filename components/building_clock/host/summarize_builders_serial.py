#!/usr/bin/env python3
"""Summarize Builders five-second hardware logs, not simulation predictions."""

import argparse
import json
import re
from pathlib import Path


def summarize(path):
    text = re.sub(r"\x1b\[[0-9;]*m", "", Path(path).read_text(errors="replace"))
    render = [tuple(map(float, row)) for row in re.findall(
        r"submit=([\d.]+) FPS unique=(\d+) frames/(\d+)ms render=(\d+)/(\d+)us "
        r"capture\+lock=(\d+)/(\d+)us wait=(\d+)/(\d+)us late=(\d+)", text)]
    sim = [tuple(map(int, row)) for row in re.findall(
        r"sim: steps=(\d+) mean=(\d+)us window-max=(\d+)us worst-ever=(\d+)us "
        r"backlog=(\d+)/(\d+)ms late-passes=(\d+) errors=(\d+)", text)]
    memory = [tuple(map(int, row)) for row in re.findall(
        r"internal=(\d+) largest=(\d+) psram=(\d+) stacks\(sim/render\)=(\d+)/(\d+) B", text)]
    damage = [tuple(map(int, row)) for row in re.findall(
        r"damage: commands-max=(\d+) tiles\(mean/max\)=(\d+)/(\d+) copied-mean=(\d+) fallbacks=(\d+) unchanged=(\d+)", text)]
    pacing = [tuple(map(int, row)) for row in re.findall(
        r"pacing: intervals=(\d+) us\(min/mean/max\)=(\d+)/(\d+)/(\d+) "
        r"bins\(<20/25/30/40/60/>=60ms\)=(\d+)/(\d+)/(\d+)/(\d+)/(\d+)/(\d+)", text)]
    seeds = re.findall(r"builders: seed=([0-9a-f]+).*?family=(\d+)", text)
    sites = []
    for row in re.findall(r"site: ms=(\d+) clock=([\d:]+) current=([\d:]+) target=([\d:]+) phases=(\d+/\d+/\d+/\d+)", text):
        sites.append({"ms": int(row[0]), "clock": row[1], "current": row[2], "target": row[3], "phases": tuple(map(int, row[4].split("/")))})
    result = {"log": str(path), "boots": len(seeds), "seed": seeds[0][0] if seeds else None,
              "family": int(seeds[0][1]) if seeds else None, "render_windows": len(render)}
    if render:
        result.update({
            "logged_seconds": round(sum(row[2] for row in render) / 1000, 3),
            "fps_range": [min(row[0] for row in render), max(row[0] for row in render)],
            "render_window_mean_ms_range": [min(row[3] for row in render) / 1000, max(row[3] for row in render) / 1000],
            "render_max_ms": max(row[4] for row in render) / 1000,
            "capture_lock_max_ms": max(row[6] for row in render) / 1000,
            "buffer_wait_max_ms": max(row[8] for row in render) / 1000,
            "late_frames": int(sum(row[9] for row in render)),
        })
    if sim:
        result.update({"sim_step_max_ms": max(row[2] for row in sim) / 1000,
                       "sim_window_mean_ms_range": [min(row[1] for row in sim) / 1000, max(row[1] for row in sim) / 1000],
                       "backlog_max_ms": max(row[5] for row in sim),
                       "late_catchup_passes": max(row[6] for row in sim), "sim_errors": max(row[7] for row in sim)})
    if damage:
        result.update({"commands_max": max(row[0] for row in damage),
                       "dirty_tiles_mean_range": [min(row[1] for row in damage), max(row[1] for row in damage)],
                       "dirty_tiles_max": max(row[2] for row in damage),
                       "full_redraw_fallbacks": sum(row[4] for row in damage),
                       "unchanged_frames_skipped": sum(row[5] for row in damage)})
    if pacing:
        result.update({"submission_interval_max_ms": max(row[3] for row in pacing) / 1000,
                       "submission_interval_bins": {label: sum(row[index + 4] for row in pacing)
                                                    for index, label in enumerate(["under20", "20to25", "25to30", "30to40", "40to60", "60plus"])}})
    route_failures = re.findall(r"routes-failed=(\d+)", text)
    if route_failures:
        result["route_failures"] = max(map(int, route_failures))
    if memory:
        result.update({"internal_free_range": [min(row[0] for row in memory), max(row[0] for row in memory)],
                       "psram_free_range": [min(row[2] for row in memory), max(row[2] for row in memory)],
                       "minimum_free_stacks": {"simulation": min(row[3] for row in memory), "render": min(row[4] for row in memory)}})
    errors = re.findall(r"[^\n]*(?:Guru Meditation|panic'ed|abort\(\)|invalid scene|assert failed|Stack canary)[^\n]*", text)
    result["fatal_lines"] = errors
    result["sampled_timeline"] = sites

    start = re.search(r"profiling clock: \d+-\d+-\d+ (\d+):(\d+):(\d+)", text)
    if start and sites:
        boundary_ms = (60 - int(start[3])) * 1000
        initial = sites[0]["target"]
        changed = next((site for site in sites if site["target"] != initial), None)
        if changed:
            target = changed["target"]
            changed_digits = [i for i, (a, b) in enumerate(zip(initial.replace(":", ""), target.replace(":", ""))) if a != b]
            project = {"target": target, "boundary_ms": boundary_ms, "recognizable_seconds_interval": None, "stable_seconds_interval": None}
            previous = boundary_ms
            recognizable_seen = False
            for site in sites:
                if site["ms"] < boundary_ms:
                    continue
                if site["target"] != target:
                    break
                recognizable = all(site["phases"][digit] == 0 or site["phases"][digit] >= 8 for digit in changed_digits)
                if recognizable and not recognizable_seen:
                    project["recognizable_seconds_interval"] = [max(0, previous - boundary_ms) / 1000, (site["ms"] - boundary_ms) / 1000]
                    recognizable_seen = True
                if site["current"] == target and all(phase == 0 for phase in site["phases"]):
                    project["stable_seconds_interval"] = [max(0, previous - boundary_ms) / 1000, (site["ms"] - boundary_ms) / 1000]
                    break
                previous = site["ms"]
            result["first_project"] = project
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("logs", nargs="+")
    args = parser.parse_args()
    print(json.dumps([summarize(path) for path in args.logs], indent=2))


if __name__ == "__main__":
    main()
