#!/usr/bin/env python3
"""Measure the robot STL and emit sim/geometry/robot_geometry.json.

Streams the ASCII STL (no dependencies). Wheel/QRE/ToF positions were derived
from contact and cluster analysis in PLAN-REV2.md; this tool records the box
and ground plane from the file and pins the constants the simulator uses.
"""
import hashlib
import json
import sys

STL = sys.argv[1] if len(sys.argv) > 1 else "/Users/wed/Downloads/robot-bottlesumo.stl"

minv = [float("inf")] * 3
maxv = [float("-inf")] * 3
vertices = 0
with open(STL, "rb") as fh:
    digest = hashlib.sha256()
    for chunk in iter(lambda: fh.read(1 << 20), b""):
        digest.update(chunk)
    fh.seek(0)
    for raw in fh:
        line = raw.decode("ascii", "ignore").strip()
        if not line.startswith("vertex "):
            continue
        _, x, y, z = line.split()[:4]
        x, y, z = float(x), float(y), float(z)
        vertices += 1
        for i, v in enumerate((x, y, z)):
            if v < minv[i]:
                minv[i] = v
            if v > maxv[i]:
                maxv[i] = v

out = {
    "units": "mm",
    "source": STL,
    "sha256": digest.hexdigest(),
    "vertices": vertices,
    "bbox": {"min": minv, "max": maxv,
             "extents": [maxv[i] - minv[i] for i in range(3)]},
    "ground_z": minv[2],
    "forward_axis": "-y",
    "body_frame": "body_x = -cad_y (forward), body_y = cad_x (left)",
    "wheels": {
        "radius_mm": 35.9825,
        "track_mm": 189.03,
        "centres_cad": [[94.514, 0.0, 26.786], [-94.514, 0.0, 26.786]],
        "width_mm": 20.0,
        "note": "width not separable from side plates in the STL; measure with calipers",
    },
    "qre": {
        "body_xy": [[76.0, 87.5], [76.0, -87.5], [-76.0, 87.5], [-76.0, -87.5]],
        "order": ["FL", "FR", "RL", "RR"],
        "height_above_ground_mm": 7.5,
        "note": "CAD tessellates only two modules; positions are parameters to verify",
    },
    "tof": {"body_xy": [56.0, 0.0], "height_above_ground_mm": 61.7,
            "note": "one centre head; the STL has no three-head geometry"},
    "front_face": {"body_x_mm": 87.5, "width_mm": 180.0},
    "tof_to_front_mm": 31.5,
    "diagonal_mm": 272.6,
}
print(json.dumps(out, indent=2))
