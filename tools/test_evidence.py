import csv
import json
from pathlib import Path
import re
import statistics
import unittest

ROOT = Path(__file__).resolve().parents[1]
LOGS = ROOT / "logs"


def rows(path):
    with path.open() as stream:
        return list(csv.DictReader(stream))


class Archive(unittest.TestCase):
    def test_windows(self):
        data = rows(LOGS / "windows-init.csv")
        self.assertEqual(sum(int(r["observations"]) for r in data), 21)
        self.assertEqual(sum(int(r["observations"]) for r in data if r["step"] == "13"), 4)
        self.assertEqual({r["code"] for r in data}, {"0x1440"})

    def test_bank_traces(self):
        for trial, after in (("T-12", 0), ("T-20", 1)):
            data = rows(LOGS / f"{trial}-banks.csv")
            self.assertEqual(len(data), 24)
            for i, row in enumerate(data):
                self.assertEqual(int(row["bank"]), i // 3)
                self.assertEqual(row["stage"], ("before", "F9", "after")[i % 3])
                status = (0, 1, after)[i % 3]
                self.assertEqual(int(row["wait"]), 0)
                self.assertEqual(int(row["status"]), status)
                self.assertEqual(int(row["detail"], 16), status * 225)

    def test_calibration(self):
        for row in rows(ROOT / "success-story/evidence/calibration.csv"):
            text = (LOGS / (row["trial"] + "-rx.txt")).read_text()
            gaps = [int(x) for x in re.findall(r"bank 0 .*?Thin_Delay .*?gap=(-?\d+)", text)]
            self.assertEqual(len(gaps), int(row["total"]))
            self.assertEqual(sum(x > 0 for x in gaps), int(row["positive_windows"]))
            self.assertEqual(statistics.median(gaps), float(row["median"]))
            self.assertEqual((min(gaps), max(gaps)), (int(row["min"]), int(row["max"])))

    def test_timing(self):
        fields = rows(ROOT / "configs/timing-differences.csv")
        changes = rows(ROOT / "configs/timing-bytes.csv")
        self.assertEqual(len(fields), 9)
        self.assertEqual(len({r["offset"] for r in changes}), 19)
        for row in changes:
            self.assertNotEqual(row["F-66"], row["F-62"])

    def test_boot_pair(self):
        first, second = [json.loads((LOGS / f"boot-{n}.json").read_text()) for n in (1, 2)]
        for key in ("slot", "ids", "model", "firmware", "width"):
            self.assertEqual(first[key], second[key])
        for boot in (first, second):
            drive = boot["controller"] + "n1"
            self.assertNotEqual(drive, boot["system_disk"])
            self.assertEqual(boot["namespace_bytes"], {drive: 512110190592})
        self.assertNotEqual(first["controller"], second["controller"])


if __name__ == "__main__":
    unittest.main()
