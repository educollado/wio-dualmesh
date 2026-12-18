# SPDX-License-Identifier: GPL-3.0-or-later

import csv
import io
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path


SCRIPT = Path(__file__).resolve().parents[1] / "scripts" / "measure-tx-overlap.py"
HEADER = (
    "trial,meshtastic_start_min_us,meshtastic_start_max_us,meshtastic_end_min_us,meshtastic_end_max_us,"
    "meshcore_start_min_us,meshcore_start_max_us,meshcore_end_min_us,meshcore_end_max_us,meshtastic_rx,meshcore_rx"
)


class MeasureTxOverlapTest(unittest.TestCase):
    def run_measurement(self, rows, header=HEADER):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "trials.csv"
            path.write_text(f"{header}\n{rows}\n", encoding="utf-8")
            return subprocess.run([sys.executable, str(SCRIPT), str(path)], text=True, capture_output=True)

    def test_classifies_guaranteed_touching_and_uncertain_intervals(self):
        result = self.run_measurement(
            "covered,0,10,90,100,50,60,130,140,yes,no\n"
            "touching,0,10,90,100,100,110,130,140,yes,yes\n"
            "uncertain,0,10,90,100,95,105,130,140,unknown,yes"
        )
        self.assertEqual(result.returncode, 0, result.stderr)
        reported = list(csv.DictReader(io.StringIO(result.stdout)))
        self.assertEqual(
            [tuple(row.values()) for row in reported],
            [
                ("covered", "overlap", "30", "50", "yes", "no"),
                ("touching", "disjoint", "0", "0", "yes", "yes"),
                ("uncertain", "indeterminate", "0", "5", "unknown", "yes"),
            ],
        )

    def test_rejects_reversed_timestamp_bounds(self):
        result = self.run_measurement("invalid,10,0,90,100,50,60,130,140,yes,no")
        self.assertEqual(result.returncode, 2)
        self.assertIn("edge bounds", result.stderr)

    def test_rejects_duplicate_column_that_overwrites_an_edge(self):
        result = self.run_measurement(
            "ambiguous,0,10,90,100,50,60,130,140,yes,no,900",
            header=HEADER + ",meshtastic_start_min_us",
        )
        self.assertEqual(result.returncode, 2)
        self.assertIn("duplicate column names", result.stderr)

    def test_rejects_duplicate_trial(self):
        row = "same,0,10,90,100,50,60,130,140,yes,no"
        result = self.run_measurement(f"{row}\n{row}")
        self.assertEqual(result.returncode, 2)
        self.assertIn("CSV line 3", result.stderr)


if __name__ == "__main__":
    unittest.main()
