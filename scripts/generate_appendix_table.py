#!/usr/bin/env python3
"""Generate Table IX (all 48 runs) in Markdown directly from results/results.csv."""
import csv
import os

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CSV_PATH = os.path.join(ROOT, "results", "results.csv")
OUT_PATH = os.path.join(ROOT, "report", "appendix_table_ix.md")

data = {}
with open(CSV_PATH) as f:
    for r in csv.DictReader(f):
        key = (r["workload"], r["index"], int(r["frames"]), r["policy"])
        data[key] = f"{r['hits']}/{r['misses']}/{r['writebacks']} ({r['hit_ratio']})"

rows = [
    ("zipf_reads", "none", "zipf_reads"),
    ("scan_pollution", "none", "scan_pollution"),
    ("mixed", "none", "mixed"),
    ("idx_point", "hash", "idx_point, hash"),
    ("idx_point", "btree", "idx_point, B+tree"),
    ("idx_range", "btree", "idx_range, B+tree"),
]

lines = [
    "| Workload / index | Frames | LRU | Clock | LRU-2 | ARC |",
    "| --- | ---: | --- | --- | --- | --- |",
]
for wl, idx, label in rows:
    for fr in (32, 128):
        cells = [data[(wl, idx, fr, p)] for p in ("lru", "clock", "lru2", "arc")]
        lines.append(f"| `{label}` | {fr} | " + " | ".join(cells) + " |")

with open(OUT_PATH, "w") as f:
    f.write("\n".join(lines) + "\n")

print("Wrote", OUT_PATH)
