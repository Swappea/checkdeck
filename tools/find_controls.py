"""Finds where every clickable cockpit control is, from the aircraft's own 3D model.

  python find_controls.py "<X-Plane>/Aircraft/<folder>" out.json

Give the .acf file instead of the folder when there are several aircraft in it.

Positions come out in the same metres that sim/graphics/view/pilots_head_x/y/z use, so an "at:"
in a checklist file can take them as they are. Animated parts (gear lever, handles, knobs)
are placed where they are right now: X-Plane must be running with this aircraft loaded.
The output describes somebody else's aircraft: keep it on your own PC.
"""
import glob
import json
import math
import os
import re
import sys
import urllib.request

API = os.environ.get("XPLANE_API", "http://127.0.0.1:8086") + "/api/v2"


def get(path):
    with urllib.request.urlopen(API + path, timeout=20) as r:  # noqa: S310 - X-Plane, on the address you gave
        return json.loads(r.read())["data"]


class Live:
    def __init__(self):
        self.ids = {d["name"]: d["id"] for d in get("/datarefs")}
        self.seen = {}

    def __call__(self, name):
        m = re.match(r"^(.*?)(?:\[(\d+)\])?$", name)
        base, i = m[1], int(m[2] or 0)
        if base not in self.seen:
            try:
                self.seen[base] = get(f"/datarefs/{self.ids[base]}/value") if base in self.ids else None
            except OSError:
                self.seen[base] = None
        v = self.seen[base]
        if isinstance(v, list):
            v = v[i] if i < len(v) else 0
        return float(v) if isinstance(v, (int, float)) else 0.0


def mul(a, b):
    return [[sum(a[i][k] * b[k][j] for k in range(4)) for j in range(4)] for i in range(4)]


def move(x, y, z):
    return [[1, 0, 0, x], [0, 1, 0, y], [0, 0, 1, z], [0, 0, 0, 1]]


def turn(axis, deg):
    n = math.sqrt(sum(c * c for c in axis)) or 1
    x, y, z = (c / n for c in axis)
    c, s = math.cos(math.radians(deg)), math.sin(math.radians(deg))
    t = 1 - c
    return [[t*x*x + c, t*x*y - s*z, t*x*z + s*y, 0], [t*x*y + s*z, t*y*y + c, t*y*z - s*x, 0],
            [t*x*z - s*y, t*y*z + s*x, t*z*z + c, 0], [0, 0, 0, 1]]


def along(keys, v):
    """keys: [(value, [numbers])], straight lines between them, held at the ends."""
    keys = sorted(keys, key=lambda k: k[0])
    if v <= keys[0][0]:
        return keys[0][1]
    for (a, p), (b, q) in zip(keys, keys[1:]):
        if v <= b:
            f = (v - a) / (b - a) if b != a else 0
            return [m + (n - m) * f for m, n in zip(p, q)]
    return keys[-1][1]


def num(s):
    """Like X-Plane: as much of it as is a number. Real models have a "-2.5.000000" in them."""
    m = re.match(r"[-+]?(\d+\.?\d*|\.\d+)([eE][-+]?\d+)?", s)
    return float(m[0]) if m else 0.0


def scan(path, live, off, out):
    verts, idx, man, dev = [], [], None, None
    M, stack, keys, kind = move(0, 0, 0), [], [], None
    for line in open(path, errors="ignore"):
        p = line.split()
        if not p:
            continue
        c = p[0]
        if c == "VT":
            verts.append(tuple(map(num, p[1:4])))
        elif c in ("IDX", "IDX10"):
            idx += map(int, p[1:])
        elif c == "ANIM_begin":
            stack.append(M)
        elif c == "ANIM_end":
            M = stack.pop()
        elif c == "ANIM_trans":
            a, b = list(map(num, p[1:4])), list(map(num, p[4:7]))
            v = along([(num(p[7]), a), (num(p[8]), b)], live(p[9])) if len(p) > 9 and p[7] != p[8] else a
            M = mul(M, move(*v))
        elif c == "ANIM_rotate":
            ax, r1, r2 = list(map(num, p[1:4])), num(p[4]), num(p[5])
            r = along([(num(p[6]), [r1]), (num(p[7]), [r2])], live(p[8]))[0] if len(p) > 8 and p[6] != p[7] else r1
            M = mul(M, turn(ax, r))
        elif c == "ANIM_trans_begin":
            kind, keys = p[1] if len(p) > 1 else "none", []
        elif c == "ANIM_trans_key":
            keys.append((num(p[1]), list(map(num, p[2:5]))))
        elif c == "ANIM_trans_end" and keys:
            M = mul(M, move(*along(keys, live(kind))))
        elif c == "ANIM_rotate_begin":
            kind, keys = (list(map(num, p[1:4])), p[4] if len(p) > 4 else "none"), []
        elif c == "ANIM_rotate_key":
            keys.append((num(p[1]), [num(p[2])]))
        elif c == "ANIM_rotate_end" and keys:
            M = mul(M, turn(kind[0], along(keys, live(kind[1]))[0]))
        elif c.startswith("ATTR_manip_") and "wheel" not in c:
            man = None if c == "ATTR_manip_none" else sorted({t for t in p[1:] if "/" in t and not t.startswith("/")})
        elif c == "ATTR_cockpit_device":
            dev = "screen:" + p[1]
        elif c in ("ATTR_no_cockpit", "ATTR_cockpit"):
            dev = None
        elif c == "TRIS" and (man or dev):
            pts = [verts[i] for i in set(idx[int(p[1]):int(p[1]) + int(p[2])])]
            if not pts:
                continue
            pts = [[sum(M[r][k] * (q + (1,))[k] for k in range(4)) for r in range(3)] for q in pts]
            lo, hi = [min(q[k] for q in pts) for k in range(3)], [max(q[k] for q in pts) for k in range(3)]
            mid = [round((lo[k] + hi[k]) / 2 + off[k], 3) for k in range(3)]
            size = round(max(hi[k] - lo[k] for k in range(3)), 3)
            for name in (man or []) + ([dev] if dev else []):
                spot = {"at": mid, "size": size}
                if spot not in out.setdefault(name, []):
                    out[name].append(spot)


def main(folder, target):
    live = Live()
    if folder.lower().endswith(".acf"):
        plane, folder = folder, os.path.dirname(folder)
    else:
        plane = sorted(glob.glob(os.path.join(folder, "*.acf")))[0]
    acf = open(plane, errors="ignore").read()

    def val(k):
        return float(re.search(r"^P " + re.escape(k) + r" (\S+)", acf, re.M)[1])
    cg = [0, -val("acf/_cgY") * 0.3048, -val("acf/_cgZ") * 0.3048]
    out = {}
    for n, name in re.findall(r"^P _obja/(\d+)/_v10_att_file_stl (.+)$", acf, re.M):
        path = os.path.join(folder, "objects", name.strip())
        if not os.path.exists(path):
            continue
        at = [val(f"_obja/{n}/_v10_att_{a}_acf_prt_ref") * 0.3048 for a in "xyz"]
        scan(path, live, [cg[i] + at[i] for i in range(3)], out)
    with open(target, "w") as f:
        json.dump(out, f, indent=0)
    print(len(out), "controls and screens ->", target)


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    main(*sys.argv[1:])
