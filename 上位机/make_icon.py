# -*- coding: utf-8 -*-
"""Generate a 256x256 fish icon (fish.ico) without external dependencies.

Run:  python make_icon.py
The icon is embedded into the Qt executable via app.rc and also shown in the tray.
"""

import math
import os
import struct
import zlib

S = 2                 # supersampling factor
N = 256 * S           # render at 512, downsample to 256


def clamp(v, lo=0.0, hi=1.0):
    return lo if v < lo else hi if v > hi else v


def mix(a, b, t):
    t = clamp(t)
    return tuple(a[i] + (b[i] - a[i]) * t for i in range(3))


def in_ellipse(x, y, cx, cy, rx, ry):
    return ((x - cx) / rx) ** 2 + ((y - cy) / ry) ** 2 <= 1.0


def in_circle(x, y, cx, cy, r):
    return (x - cx) ** 2 + (y - cy) ** 2 <= r * r


def in_rounded_rect(x, y, x0, y0, x1, y1, r):
    if not (x0 <= x <= x1 and y0 <= y <= y1):
        return False
    cx = min(max(x, x0 + r), x1 - r)
    cy = min(max(y, y0 + r), y1 - r)
    return (x - cx) ** 2 + (y - cy) ** 2 <= r * r


def sign(p1, p2, p3):
    return (p1[0] - p3[0]) * (p2[1] - p3[1]) - (p2[0] - p3[0]) * (p1[1] - p3[1])


def in_triangle(x, y, a, b, c):
    d1 = sign((x, y), a, b)
    d2 = sign((x, y), b, c)
    d3 = sign((x, y), c, a)
    neg = d1 < 0 or d2 < 0 or d3 < 0
    pos = d1 > 0 or d2 > 0 or d3 > 0
    return not (neg and pos)


# ---- canvas: list of [r, g, b, a] with float alpha 0..1 ----
canvas = [[(0.0, 0.0, 0.0, 0.0) for _ in range(N)] for _ in range(N)]


def blend(x, y, color, alpha=1.0):
    if alpha <= 0 or x < 0 or y < 0 or x >= N or y >= N:
        return
    r, g, b, a = canvas[y][x]
    na = alpha + a * (1 - alpha)
    if na <= 0:
        return
    canvas[y][x] = (
        (color[0] * alpha + r * a * (1 - alpha)) / na,
        (color[1] * alpha + g * a * (1 - alpha)) / na,
        (color[2] * alpha + b * a * (1 - alpha)) / na,
        na,
    )


def main():
    # Coordinates are in the 512x512 supersampled canvas.
    for y in range(N):
        for x in range(N):
            # 1) rounded-square badge background with a diagonal gradient
            if in_rounded_rect(x, y, 8, 8, N - 8, N - 8, 112):
                t = clamp(((x + y) / (2.0 * N)) * 1.15)
                bg = mix((16, 76, 122), (12, 166, 166), t)
                blend(x, y, bg)

                # soft radial glow behind the fish
                d = math.hypot(x - 246, y - 268) / 250.0
                glow = clamp(1.0 - d) * 0.18
                if glow > 0:
                    blend(x, y, (255, 255, 255), glow)

            # 2) tail (two triangles)
            if in_triangle(x, y, (146, 282), (48, 188), (66, 282)) or \
               in_triangle(x, y, (146, 282), (66, 282), (48, 376)):
                blend(x, y, (231, 105, 46))

            # 3) dorsal and lower fins
            if in_triangle(x, y, (190, 206), (258, 120), (302, 204)):
                blend(x, y, (240, 124, 52))
            if in_triangle(x, y, (206, 348), (268, 420), (306, 352)):
                blend(x, y, (235, 112, 48))

            # 4) white outline then body
            if in_ellipse(x, y, 252, 282, 166, 113):
                blend(x, y, (255, 246, 230), 0.85)
            if in_ellipse(x, y, 252, 282, 158, 106):
                t = clamp((y - 176) / 212.0)
                body = mix((255, 200, 92), (247, 121, 62), t)
                blend(x, y, body)

                # subtle belly highlight
                if in_ellipse(x, y, 262, 320, 118, 44):
                    blend(x, y, (255, 226, 160), 0.16)

                # scale arcs (thin rings)
                for cx, cy, r in [(196, 268, 34), (230, 276, 34), (264, 284, 34)]:
                    d = math.hypot(x - cx, y - cy)
                    if r - 2.5 <= d <= r + 0.5 and x < 300:
                        blend(x, y, (255, 240, 205), 0.22)

            # 5) small side fin
            if in_ellipse(x, y, 224, 316, 44, 22):
                blend(x, y, (235, 122, 56), 0.75)

            # 6) eye: white, dark pupil, catchlight
            if in_circle(x, y, 332, 258, 30):
                blend(x, y, (255, 252, 244))
            if in_circle(x, y, 338, 259, 16):
                blend(x, y, (28, 46, 62))
            if in_circle(x, y, 331, 251, 6):
                blend(x, y, (255, 255, 255))

            # 7) mouth
            if 388 <= x <= 402 and 300 <= y <= 304 and abs(x - 395) + abs(y - 302) < 8:
                blend(x, y, (150, 62, 40), 0.8)

            # 8) bubbles
            for cx, cy, r, a in [(398, 150, 13, 0.50), (436, 108, 8, 0.42), (382, 96, 6, 0.35)]:
                d = math.hypot(x - cx, y - cy)
                if r - 2.5 <= d <= r:
                    blend(x, y, (235, 252, 255), a)

    # ---- downsample 2x2 ----
    out = [[(0, 0, 0, 0) for _ in range(256)] for _ in range(256)]
    for y in range(256):
        for x in range(256):
            acc = [0.0, 0.0, 0.0, 0.0]
            for dy in range(S):
                for dx in range(S):
                    p = canvas[y * S + dy][x * S + dx]
                    for i in range(4):
                        acc[i] += p[i]
            n = S * S
            out[y][x] = tuple(
                int(clamp(acc[i] / n * (255 if i == 3 else 1), 0, 255))
                for i in range(4)
            )

    def png_chunk(tag, data):
        return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)

    raw = b"".join(b"\x00" + b"".join(bytes(px) for px in row) for row in out)
    png = (b"\x89PNG\r\n\x1a\n"
           + png_chunk(b"IHDR", struct.pack(">IIBBBBB", 256, 256, 8, 6, 0, 0, 0))
           + png_chunk(b"IDAT", zlib.compress(raw, 9))
           + png_chunk(b"IEND", b""))

    here = os.path.dirname(os.path.abspath(__file__))
    with open(os.path.join(here, "fish.png"), "wb") as f:
        f.write(png)

    # ICO with an embedded PNG (Vista+)
    header = struct.pack("<HHH", 0, 1, 1)
    entry = struct.pack("<BBBBHHII", 0, 0, 0, 0, 1, 32, len(png), 22)
    with open(os.path.join(here, "fish.ico"), "wb") as f:
        f.write(header + entry + png)

    print("fish.ico / fish.png generated (256x256)")


if __name__ == "__main__":
    main()
