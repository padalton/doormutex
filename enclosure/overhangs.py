#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 The DoorMutex contributors
# SPDX-License-Identifier: CERN-OHL-S-2.0
"""Lists what a part's STL asks the printer to print over air.

Every part has to print without supports, the way its STL lies. A region
counts as an overhang when it faces down, lies above the bed and is flatter
than 45°: a flat underside (a bridge, a ledge, the roof of a pocket) or a
slope. The script cannot tell whether such a region prints - a 5 mm bridge
does, a ledge of the same size does not. So each one has to be listed in
overhangs.txt, with the reason why it prints. A region that is not listed, or
a listed one that is gone, fails the run: someone has to look at it.

  overhangs.py BUILD STL...            check against overhangs.txt
  overhangs.py --print BUILD STL...    print the regions as lines for the list
"""
import math
import os
import re
import sys

SLOPE = -0.72   # normal z below this: flatter than about 46° (a 45° chamfer passes)
FLAT = -0.999
TINY = 0.5      # mm², smaller regions are ignored (facets of a rounded edge)
VERTEX = re.compile(r"vertex\s+(\S+)\s+(\S+)\s+(\S+)")


def regions(path):
    """Connected down-facing regions above the bed: (kind, z0, z1, dx, dy, area)."""
    with open(path) as f:
        v = [tuple(map(float, m)) for m in VERTEX.findall(f.read())]
    tris = [v[i:i + 3] for i in range(0, len(v), 3)]
    bed = min(p[2] for p in v)
    parent, group, stats = {}, {}, []

    def find(i):
        while parent[i] != i:
            parent[i] = parent[parent[i]]
            i = parent[i]
        return i

    for a, b, c in tris:
        ux, uy, uz = (b[k] - a[k] for k in range(3))
        wx, wy, wz = (c[k] - a[k] for k in range(3))
        n = (uy * wz - uz * wy, uz * wx - ux * wz, ux * wy - uy * wx)
        length = math.sqrt(sum(k * k for k in n))
        if length < 1e-12:
            continue
        nz = n[2] / length
        top = max(a[2], b[2], c[2]) - bed
        if nz >= SLOPE or top < 1e-3:
            continue
        kind = ("flat", round(top, 2)) if nz < FLAT else ("slope", 0)
        i = len(stats)
        parent[i] = i
        stats.append((kind, a, b, c, length / 2))
        # triangles of one kind that share a corner belong to one region
        for p in (a, b, c):
            key = (kind, round(p[0], 3), round(p[1], 3), round(p[2], 3))
            if key in group:
                parent[find(i)] = find(group[key])
            else:
                group[key] = i

    merged = {}
    for i, (kind, a, b, c, area) in enumerate(stats):
        r = merged.setdefault(find(i), [kind[0], [], 0.0])
        r[1] += [a, b, c]
        r[2] += area
    out = []
    for kind, pts, area in merged.values():
        if area < TINY:
            continue
        xs, ys, zs = ([p[k] for p in pts] for k in range(3))
        out.append((kind, min(zs) - bed, max(zs) - bed, max(xs) - min(xs), max(ys) - min(ys), area))
    return sorted(out)


def grouped(regs):
    """Equal regions as one entry with a count: {(kind, z0, z1, dx, dy, area): n}."""
    g = {}
    for kind, z0, z1, dx, dy, area in regs:
        key = (kind, round(z0, 2), round(z1, 2), round(dx, 1), round(dy, 1), round(area, 1))
        g[key] = g.get(key, 0) + 1
    return g


def same(a, b):
    return (a[0] == b[0] and abs(a[1] - b[1]) <= 0.02 and abs(a[2] - b[2]) <= 0.02
            and abs(a[3] - b[3]) <= 0.15 and abs(a[4] - b[4]) <= 0.15
            and abs(a[5] - b[5]) <= max(0.3, 0.02 * b[5]))


def listed(path, build):
    """overhangs.txt: build part kind z0 z1 dx dy area count reason..."""
    want = {}
    with open(path) as f:
        for no, line in enumerate(f, 1):
            line = line.split("#")[0].split()
            if not line:
                continue
            if len(line) < 10:
                sys.exit(f"{path}:{no}: needs build, part, kind, z0, z1, dx, dy, area, count and a reason")
            if line[0] in (build, "*"):
                key = (line[2],) + tuple(float(x) for x in line[3:8])
                want.setdefault(line[1], []).append([key, int(line[8]), " ".join(line[9:])])
    return want


def main(argv):
    show = argv[:1] == ["--print"]
    if show:
        argv = argv[1:]
    if len(argv) < 2:
        sys.exit(__doc__)
    build, stls = argv[0], argv[1:]
    want = {} if show else listed(os.path.join(os.path.dirname(os.path.abspath(__file__)), "overhangs.txt"), build)
    bad = 0
    for stl in stls:
        part = os.path.basename(stl).removeprefix("doormutex-").removesuffix(".stl")
        entries = want.get(part, [])
        for key, n in sorted(grouped(regions(stl)).items()):
            line = f"{build:<10} {part:<10} {key[0]:<5} {key[1]:6.2f} {key[2]:6.2f} {key[3]:6.1f} {key[4]:6.1f} {key[5]:7.1f} {n:2d}"
            if show:
                print(line)
                continue
            for e in entries:
                if same(key, e[0]) and e[1] >= n:
                    e[1] -= n
                    break
            else:
                bad += 1
                print(f"not in overhangs.txt:  {line}", file=sys.stderr)
        for key, n, reason in entries:
            if n:
                bad += 1
                print(f"listed, but not in the part ({n} ×): {build} {part} {key[0]} z {key[1]:.2f} – {reason}", file=sys.stderr)
    if bad:
        sys.exit("Overhangs changed. Look at each region in the slicer or a render from below: does it print "
                 "without supports? Then bring enclosure/overhangs.txt up to date (overhangs.py --print).")


if __name__ == "__main__":
    main(sys.argv[1:])
