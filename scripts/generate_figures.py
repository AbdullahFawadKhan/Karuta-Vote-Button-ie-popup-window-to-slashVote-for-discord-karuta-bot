#!/usr/bin/env python3
"""Generate clean vector SVG charts directly from results/results.csv."""
import csv
import os

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CSV_PATH = os.path.join(ROOT, "results", "results.csv")
FIG_DIR = os.path.join(ROOT, "report", "figures")
os.makedirs(FIG_DIR, exist_ok=True)

rows = {}
with open(CSV_PATH) as f:
    for r in csv.DictReader(f):
        key = (r["workload"], r["index"], int(r["frames"]), r["policy"])
        rows[key] = float(r["hit_ratio"])

def grouped_bar_svg(title, groups, series_labels, colors, data_fn, out_path):
    W, H = 640, 310
    ml, mr, mt, mb = 58, 22, 52, 52
    pw, ph = W - ml - mr, H - mt - mb
    lines = [
        f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {W} {H}" width="{W}" height="{H}" font-family="Georgia, serif">',
        f'<rect width="{W}" height="{H}" fill="#ffffff"/>',
        f'<text x="{W/2}" y="22" text-anchor="middle" font-size="13" font-weight="bold" fill="#18181b">{title}</text>',
    ]
    # Legend
    lx = W / 2 - (len(series_labels) * 78) / 2
    for i, (lbl, col) in enumerate(zip(series_labels, colors)):
        x = lx + i * 78
        lines.append(f'<rect x="{x}" y="32" width="10" height="10" fill="{col}" stroke="#18181b" stroke-width="0.6"/>')
        lines.append(f'<text x="{x+14}" y="41" font-size="10.5" fill="#27272a">{lbl}</text>')

    # Grid & Y axis
    for k in range(6):
        v = k * 0.2
        y = mt + ph - v * ph
        lines.append(f'<line x1="{ml}" y1="{y:.1f}" x2="{ml+pw}" y2="{y:.1f}" stroke="#e4e4e7" stroke-width="1"/>')
        lines.append(f'<text x="{ml-8}" y="{y+3.5:.1f}" text-anchor="end" font-size="10" fill="#52525b">{v:.1f}</text>')
    lines.append(f'<line x1="{ml}" y1="{mt}" x2="{ml}" y2="{mt+ph}" stroke="#18181b" stroke-width="1"/>')
    lines.append(f'<line x1="{ml}" y1="{mt+ph}" x2="{ml+pw}" y2="{mt+ph}" stroke="#18181b" stroke-width="1"/>')
    lines.append(f'<text x="16" y="{mt+ph/2}" text-anchor="middle" font-size="11" fill="#18181b" transform="rotate(-90 16 {mt+ph/2})">Hit ratio</text>')

    # Bars
    ng = len(groups)
    ns = len(series_labels)
    gw = pw / ng
    bar_w = min(34.0, (gw * 0.72) / ns)
    cluster_w = bar_w * ns + 3 * (ns - 1)
    for gi, (g_key, g_lbl) in enumerate(groups):
        gx = ml + gi * gw + (gw - cluster_w) / 2
        for si in range(ns):
            val = data_fn(g_key, si)
            bh = val * ph
            bx = gx + si * (bar_w + 3)
            by = mt + ph - bh
            lines.append(f'<rect x="{bx:.1f}" y="{by:.1f}" width="{bar_w:.1f}" height="{bh:.1f}" fill="{colors[si]}" stroke="#18181b" stroke-width="0.6"/>')
            lines.append(f'<text x="{bx+bar_w/2:.1f}" y="{by-4:.1f}" text-anchor="middle" font-size="8.5" fill="#27272a">{val:.2f}</text>')
        lines.append(f'<text x="{ml + gi*gw + gw/2:.1f}" y="{mt+ph+20}" text-anchor="middle" font-size="11" fill="#18181b">{g_lbl}</text>')

    lines.append('</svg>')
    with open(out_path, "w") as f:
        f.write("\n".join(lines))

# Fig 2: Buffer hit ratio at 128 frames
grouped_bar_svg(
    "Fig. 2. Buffer Pool Hit Ratio by Policy (128 frames)",
    [("zipf_reads", "zipf_reads"), ("scan_pollution", "scan_pollution"), ("mixed", "mixed")],
    ["LRU", "Clock", "LRU-2", "ARC"],
    ["#cbd5e1", "#94a3b8", "#334155", "#1e3a8a"],
    lambda g, si: rows[(g, "none", 128, ["lru", "clock", "lru2", "arc"][si])],
    os.path.join(FIG_DIR, "fig2_buffer_128.svg"),
)

# Fig 3: Hash vs B+tree on idx_point at 128 frames
grouped_bar_svg(
    "Fig. 3. Hash vs B+tree on idx_point (128 frames)",
    [("lru", "LRU"), ("clock", "Clock"), ("lru2", "LRU-2"), ("arc", "ARC")],
    ["Hash", "B+tree"],
    ["#64748b", "#1e3a8a"],
    lambda g, si: rows[("idx_point", ["hash", "btree"][si], 128, g)],
    os.path.join(FIG_DIR, "fig3_index_point_128.svg"),
)

# Fig 4: B+tree on idx_range (32 vs 128 frames)
grouped_bar_svg(
    "Fig. 4. B+tree on idx_range (32 vs 128 frames)",
    [("lru", "LRU"), ("clock", "Clock"), ("lru2", "LRU-2"), ("arc", "ARC")],
    ["32 frames", "128 frames"],
    ["#94a3b8", "#1e3a8a"],
    lambda g, si: rows[("idx_range", "btree", [32, 128][si], g)],
    os.path.join(FIG_DIR, "fig4_btree_range.svg"),
)

print("Generated 3 SVG figures in", FIG_DIR)
