#!/usr/bin/env python3
"""Summarize a public MiniLab workload log."""
import argparse
import math
import re
import statistics
from pathlib import Path


def parse(text):
    """Validate the version-2 records and compute the public workload metrics."""
    if "BENCHFAIL" in text:
        raise ValueError("benchmark reported a failure")
    headers = [line for line in text.splitlines() if line.startswith("RUN ")]
    if len(headers) != 1 or not re.search(
        r"(?m)^student_scheduler mixed total time ticks: \d+\r?$", text
    ):
        raise ValueError("expected one completed public workload")

    header = dict(field.split("=", 1) for field in headers[0].split()[1:])
    identity = {"version": "2", "policy": "student_scheduler", "workload": "mixed"}
    expected_header = {**identity, "timing": "userspace-uptime", "tasks": "64"}
    if any(header.get(key) != value for key, value in expected_header.items()):
        raise ValueError("invalid RUN header")
    start = int(header["start"]) & 0xffffffff

    rows = [
        dict(field.split("=", 1) for field in line.split()[1:])
        for line in text.splitlines()
        if line.startswith("STAT ")
    ]
    if (
        len(rows) != 64
        or {int(row["idx"]) for row in rows} != set(range(64))
        or len({int(row["pid"]) for row in rows}) != 64
    ):
        raise ValueError("expected 64 distinct public workload jobs")

    durations = {"batch": [], "latency": []}
    completions = []
    lateness = []
    for row in rows:
        if any(row.get(key) != value for key, value in identity.items()):
            raise ValueError("unexpected STAT record")
        if row["class"] not in durations or row["prio"] != "0":
            raise ValueError("unexpected job class or priority")
        arrival = int(row["arrival"])
        launch = (int(row["launch"]) - start) & 0xffffffff
        complete = (int(row["complete"]) - start) & 0xffffffff
        if arrival != int(row["idx"]) or not 0 <= arrival <= launch <= complete < 0x80000000:
            raise ValueError(f"invalid timing for job {row['idx']}")
        durations[row["class"]].append(complete - arrival)
        completions.append(complete)
        lateness.append(launch - arrival)

    batch = durations["batch"]
    latency = sorted(durations["latency"])
    if not batch or not latency:
        raise ValueError("expected both batch and latency jobs")
    return {
        "makespan": max(completions),
        "batch_jct": statistics.mean(batch),
        "latency_p90": latency[math.ceil(0.9 * len(latency)) - 1],
        "max_late": max(lateness),
    }


def print_summary(metrics):
    print("Public mixed workload (ticks)")
    print(f"  Makespan: {metrics['makespan']}")
    print(f"  Mean batch job completion time: {metrics['batch_jct']:.1f}")
    print(f"  90th percentile latency job completion time: {metrics['latency_p90']}")
    print(f"  Maximum launch lateness: {metrics['max_late']}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", type=Path)
    args = parser.parse_args()
    try:
        print_summary(parse(args.log.read_text(errors="replace")))
    except (OSError, KeyError, ValueError) as error:
        parser.exit(1, f"Invalid public workload log: {error}\n")
