#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later

import argparse
import csv
import sys
from dataclasses import dataclass


@dataclass(frozen=True)
class TxBounds:
    start_min: int
    start_max: int
    end_min: int
    end_max: int

    def __post_init__(self):
        if self.start_min > self.start_max or self.end_min > self.end_max or self.start_min >= self.end_max:
            raise ValueError("edge bounds must allow a positive TX interval")

    @classmethod
    def from_row(cls, row, prefix):
        return cls(*(int(row[f"{prefix}_{edge}_us"]) for edge in ("start_min", "start_max", "end_min", "end_max")))


def overlap_bounds(first, second):
    guaranteed = min(first.end_min, second.end_min) - max(first.start_max, second.start_max)
    possible = min(first.end_max, second.end_max) - max(first.start_min, second.start_min)
    return max(0, guaranteed), max(0, possible)


def analyze(source, output):
    rows = csv.DictReader(source)
    columns = rows.fieldnames or []
    if len(set(columns)) != len(columns):
        raise ValueError("CSV contains duplicate column names")
    fields = ["trial", "classification", "overlap_min_us", "overlap_max_us", "meshtastic_rx", "meshcore_rx"]
    results = csv.DictWriter(output, fieldnames=fields)
    results.writeheader()
    trial_ids = set()
    for row in rows:
        trial = row.get("trial")
        try:
            if not trial or trial in trial_ids:
                raise ValueError("trial identifier must be nonempty and unique")
            tx = [TxBounds.from_row(row, prefix) for prefix in ("meshtastic", "meshcore")]
            reception = [row[field] for field in ("meshtastic_rx", "meshcore_rx")]
            if any(value not in {"yes", "no", "unknown"} for value in reception):
                raise ValueError("reception status must be yes, no or unknown")
        except (KeyError, TypeError, ValueError) as error:
            raise ValueError(f"CSV line {rows.line_num}: {error}") from error

        trial_ids.add(trial)
        minimum, maximum = overlap_bounds(*tx)
        classification = "overlap" if minimum else "disjoint" if not maximum else "indeterminate"
        results.writerow(dict(zip(fields, (trial, classification, minimum, maximum, *reception))))
    if not trial_ids:
        raise ValueError("CSV contains no trials")


def main():
    parser = argparse.ArgumentParser(description="Classify RF overlap from bounded TX timestamps on a common clock.")
    parser.add_argument("csv", type=argparse.FileType("r"), help="CSV containing observed TX edge bounds for each trial")
    args = parser.parse_args()
    try:
        with args.csv as source:
            analyze(source, sys.stdout)
    except ValueError as error:
        parser.exit(2, f"{error}\n")


if __name__ == "__main__":
    main()
