"""Makes ring/ring.obj and ring/ring.png: the ring round a control for VR, where nothing can be
drawn over the picture. Four sizes in two colours; checkdeck/ring_shape says which one shows."""
import math
import os
import struct
import zlib

SIZES = [0.021, 0.035, 0.06, 0.11]       # radius in metres, as kRings in src/Eye.h
COLOURS = [(255, 162, 31), (69, 196, 107)]          # not set, set
ROUND, TUBE = 40, 6
OUT = os.path.join(os.path.dirname(__file__), "..", "ring")


def png(path, w, h, pixel):
    raw = b"".join(b"\0" + b"".join(bytes(pixel(x, y)) for x in range(w)) for y in range(h))

    def part(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))
    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + part(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)))
        f.write(part(b"IDAT", zlib.compress(raw, 9)) + part(b"IEND", b""))


def main():
    points, corners, shapes = [], [], []
    for c in range(len(COLOURS)):
        for size in SIZES:
            thick, start, first = max(0.0011, size * 0.045), len(points), len(corners)
            for i in range(ROUND):
                a = 2 * math.pi * i / ROUND
                for j in range(TUBE):
                    b = 2 * math.pi * j / TUBE
                    n = (math.cos(a) * math.cos(b), math.sin(a) * math.cos(b), math.sin(b))
                    at = (math.cos(a) * size + n[0] * thick, math.sin(a) * size + n[1] * thick, n[2] * thick)
                    points.append(at + n + ((c + 0.5) / 2, 0.5))
            for i in range(ROUND):
                for j in range(TUBE):
                    a, b = start + i * TUBE + j, start + i * TUBE + (j + 1) % TUBE
                    d, e = start + (i + 1) % ROUND * TUBE + j, start + (i + 1) % ROUND * TUBE + (j + 1) % TUBE
                    corners += [a, b, e, a, e, d]          # clockwise from outside, as X-Plane wants it
            shapes.append((first, len(corners) - first))
    lines = ["I", "800", "OBJ", "", "TEXTURE ring.png", "TEXTURE_LIT ring.png", "GLOBAL_no_shadow",
             f"POINT_COUNTS {len(points)} 0 0 {len(corners)}"]
    lines += ["VT " + " ".join(f"{v:.5f}" for v in p) for p in points]
    whole = len(corners) // 10 * 10
    lines += ["IDX10 " + " ".join(map(str, corners[i:i + 10])) for i in range(0, whole, 10)]
    lines += [f"IDX {i}" for i in corners[whole:]]
    for k, (first, count) in enumerate(shapes):
        lines += ["ANIM_begin", "ANIM_hide -1 99 checkdeck/ring_shape", f"ANIM_show {k - 0.5} {k + 0.5} checkdeck/ring_shape",
                  f"TRIS {first} {count}", "ANIM_end"]
    os.makedirs(OUT, exist_ok=True)
    with open(os.path.join(OUT, "ring.obj"), "w", newline="\n") as f:
        f.write("\n".join(lines) + "\n")
    png(os.path.join(OUT, "ring.png"), 16, 8, lambda x, y: COLOURS[x // 8])


if __name__ == "__main__":
    main()
