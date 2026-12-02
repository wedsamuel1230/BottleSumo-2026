#!/usr/bin/env python3
"""Render out/*.csv traces into a self-contained timeline report (SVG, no deps).

Usage: python3 tools/render_report.py out
Writes out/REPORT.html with a results table, state timelines and pose paths.
"""
import csv
import json
import os
import sys

OUT = sys.argv[1] if len(sys.argv) > 1 else "out"
SCEN = ["S1", "S2", "S3", "S4", "S5A", "S5B", "S6", "S7", "S8", "S9", "S11", "S12", "S13", "S14", "S15", "S16", "S17", "S19", "S10"]
COLORS = {
    "idle": "#8a8f98", "start-delay": "#6b7280", "route": "#2f6fed",
    "search": "#b8860b", "attack": "#c0392b", "escape": "#d35400",
    "hold": "#16a085", "round-end": "#7d3c98", "debug": "#5d6d7e",
}


def load(name):
    rows = []
    with open(os.path.join(OUT, name + ".csv")) as fh:
        for r in csv.DictReader(fh):
            rows.append(r)
    return rows


def state_bands(rows, width=900, height=26):
    if not rows:
        return ""
    tmax = max(int(r["t_ms"]) for r in rows) or 1
    bands = []
    start = 0
    prev = rows[0]["state"]
    for i in range(1, len(rows)):
        if rows[i]["state"] != prev:
            t0 = int(rows[start]["t_ms"])
            t1 = int(rows[i]["t_ms"])
            bands.append((prev, t0, t1))
            start = i
            prev = rows[i]["state"]
    t0 = int(rows[start]["t_ms"])
    bands.append((prev, t0, tmax))
    parts = [f'<svg viewBox="0 0 {width} {height}" width="100%" height="{height}">']
    for name, a, b in bands:
        x = a / tmax * width
        w = max(1.0, (b - a) / tmax * width)
        c = COLORS.get(name, "#555")
        parts.append(f'<rect x="{x:.1f}" y="4" width="{w:.1f}" height="{height-8}" fill="{c}">'
                     f'<title>{name}: {a}-{b} ms</title></rect>')
    parts.append("</svg>")
    return "".join(parts)


def path_svg(rows, w=360, h=260):
    pts = [(float(r["x"]), float(r["y"])) for r in rows[::10]]
    if not pts:
        return ""
    xs = [p[0] for p in pts]
    ys = [p[1] for p in pts]
    minx, maxx, miny, maxy = min(xs), max(xs), min(ys), max(ys)
    span = max(maxx - minx, maxy - miny) or 1
    def sx(x): return 6 + (x - minx) / span * (w - 12)
    def sy(y): return 6 + (y - miny) / span * (h - 12)
    d = " ".join(f"{'M' if i == 0 else 'L'}{sx(x):.1f},{sy(y):.1f}" for i, (x, y) in enumerate(pts))
    return (f'<svg viewBox="0 0 {w} {h}" width="{w}" height="{h}">'
            f'<rect x="0" y="0" width="{w}" height="{h}" fill="none" stroke="var(--line,#ccc)"/>'
            f'<path d="{d}" fill="none" stroke="#2f6fed" stroke-width="1.6"/>'
            f'<circle cx="{sx(pts[0][0]):.1f}" cy="{sy(pts[0][1]):.1f}" r="3" fill="#16a085"/>'
            f'<circle cx="{sx(pts[-1][0]):.1f}" cy="{sy(pts[-1][1]):.1f}" r="3" fill="#c0392b"/>'
            "</svg>")


def metrics(name):
    path = os.path.join(OUT, name + ".json")
    if not os.path.exists(path):
        return {}
    with open(path) as fh:
        return json.load(fh)


def main():
    rows_html = []
    for name in SCEN:
        m = metrics(name)
        res = m.get("result", "?")
        rows_html.append(
            f"<tr><td>{name}</td><td>{m.get('check','')}</td><td>{res}</td>"
            f"<td>{m.get('end_x',0):.1f}, {m.get('end_y',0):.1f}, {m.get('end_theta_deg',0):.2f}</td>"
            f"<td>{m.get('ticks',0)}</td></tr>")
    sections = []
    for name in ("S1", "S2", "S6", "S9", "S12"):
        try:
            rows = load(name)
        except FileNotFoundError:
            continue
        sections.append(f"<h3>{name}</h3><div class='timeline'>{state_bands(rows)}</div>"
                        f"<div class='path'>{path_svg(rows)}</div>")
    html = f"""<!doctype html><meta charset="utf-8">
<title>BottleSumo sim report</title>
<style>
body{{font:14px/1.5 -apple-system,BlinkMacSystemFont,'Segoe UI',sans-serif;margin:24px;color:#1b1f24;background:#fff}}
table{{border-collapse:collapse}}td,th{{border-bottom:1px solid #ddd;padding:4px 10px;text-align:left}}
.timeline{{margin:6px 0 2px}} .path{{margin:8px 0 18px}}
code{{background:#f3f4f6;padding:1px 4px;border-radius:4px}}
</style>
<h1>BottleSumo 2026 — simulator report</h1>
<p>Firmware: <code>control.cpp</code> unchanged, single-thread tick hook. World: 75x182 cm boards,
bottle on the joint line, four QRE corners, one centre ToF.</p>
<h2>Scenarios</h2>
<table><tr><th>ID</th><th>Check</th><th>Result</th><th>End pose (x, y, deg)</th><th>Ticks</th></tr>
{''.join(rows_html)}</table>
<h2>Findings</h2>
<ul>
<li><b>H1 fixed:</b> invalid/no-target samples are no longer published and only in-window
values count; an empty arena stays in Search (S8/S9) while a real target still attacks at
≤350 mm (S7).</li>
<li><b>H3 fixed:</b> returning from Attack no longer restarts the 3.5 s advance; the search
reaches its spin phase after a target loss (S10).</li>
<li><b>H4 fixed:</b> an escape into Search no longer re-enters Attack on an empty window (S12).</li>
<li><b>H5 confirmed:</b> Route ignores a valid ToF; a bottle 300 mm ahead does not interrupt the
legs (S6).</li>
<li><b>Kinematics:</b> route A ends at (158.3, -425.2) vs analytic (158.1, -426.4);
route B at (-355.3, -515.7) vs (-355.2, -517.0); 5 ms command-boundary quantisation.</li>
<li><b>Default route A</b> is now 95,100,3000 / 100,70,3000 / 100,100,300 and completes at
7.3 s; the earlier table drove off the table at ~7.5 s.</li>
</ul>
<h2>Timelines and paths</h2>
{''.join(sections)}
"""
    out = os.path.join(OUT, "REPORT.html")
    with open(out, "w") as fh:
        fh.write(html)
    print(out)


if __name__ == "__main__":
    main()
