#!/usr/bin/env python3
"""gen_icons.py — author the 16x16 1-bit menu icons and emit src/ui/gui/icons.h.

Icons are drawn on a 4x supersampled grid with coverage thresholding, so the
emitted bitmaps have clean diagonals without hand-typed hex. Run:

    python3 tools/gen_icons.py > src/ui/gui/icons.h

Bit order matches pack.h: MSB first (bit7 of byte 0 = x=0), 1 = ink.
"""
import math

S = 16          # icon size (px)
SS = 4          # supersample factor
N = S * SS


def blank():
    return [[0.0] * N for _ in range(N)]


def dot(g, x, y, r):
    """filled circle, float pixel coords"""
    for py in range(N):
        for px in range(N):
            dx = px + 0.5 - x * SS
            dy = py + 0.5 - y * SS
            if dx * dx + dy * dy <= (r * SS) ** 2:
                g[py][px] = 1.0


def ring(g, x, y, r, t):
    for py in range(N):
        for px in range(N):
            dx = px + 0.5 - x * SS
            dy = py + 0.5 - y * SS
            d = math.hypot(dx, dy)
            if abs(d - r * SS) <= t * SS * 0.5:
                g[py][px] = 1.0


def arc(g, x, y, r, t, a0, a1):
    for py in range(N):
        for px in range(N):
            dx = px + 0.5 - x * SS
            dy = py + 0.5 - y * SS
            d = math.hypot(dx, dy)
            if abs(d - r * SS) > t * SS * 0.5:
                continue
            # screen y grows downward; angle 0 = +x, 90 = up
            a = math.degrees(math.atan2(-dy, dx)) % 360.0
            if a0 <= a <= a1:
                g[py][px] = 1.0


def rect(g, x, y, w, h, t=1.0, fill=False):
    x0, y0, x1, y1 = x * SS, y * SS, (x + w) * SS - 1, (y + h) * SS - 1
    th = t * SS
    for py in range(N):
        for px in range(N):
            if not (x0 <= px <= x1 and y0 <= py <= y1):
                continue
            if fill:
                g[py][px] = 1.0
                continue
            if (px - x0) < th or (x1 - px) < th or (py - y0) < th or (y1 - py) < th:
                g[py][px] = 1.0


def round_rect(g, x, y, w, h, r, t=1.0):
    x0, y0 = x * SS, y * SS
    x1, y1 = (x + w) * SS - 1, (y + h) * SS - 1
    rr = r * SS
    for py in range(N):
        for px in range(N):
            if not (x0 <= px <= x1 and y0 <= py <= y1):
                continue
            # distance to the inner rect shrunk by r, for corner rounding
            cx = min(max(px, x0 + rr), x1 - rr)
            cy = min(max(py, y0 + rr), y1 - rr)
            d = math.hypot(px - cx, py - cy)
            if d > rr + 0.5:
                continue
            edge = d > rr - t * SS
            straight = (px < x0 + rr or px > x1 - rr or py < y0 + rr or py > y1 - rr)
            if straight:
                if (px - x0) < t * SS or (x1 - px) < t * SS or \
                   (py - y0) < t * SS or (y1 - py) < t * SS:
                    g[py][px] = 1.0
            elif edge:
                g[py][px] = 1.0


def line(g, x0, y0, x1, y1, t=1.0):
    ax, ay, bx, by = x0 * SS, y0 * SS, x1 * SS, y1 * SS
    steps = int(max(abs(bx - ax), abs(by - ay)) * 2) + 1
    for i in range(steps + 1):
        f = i / steps
        dot(g, (ax + (bx - ax) * f) / SS, (ay + (by - ay) * f) / SS, t * 0.5)


def poly_fill(g, pts):
    pts = [(x * SS, y * SS) for x, y in pts]
    for py in range(N):
        for px in range(N):
            inside = False
            j = len(pts) - 1
            for i in range(len(pts)):
                xi, yi = pts[i]
                xj, yj = pts[j]
                if ((yi > py) != (yj > py)) and \
                   (px < (xj - xi) * (py - yi) / (yj - yi) + xi):
                    inside = not inside
                j = i
            if inside:
                g[py][px] = 1.0


def downsample(g, thresh=0.45):
    rows = []
    for y in range(S):
        val = 0
        nbits = 0
        for x in range(S):
            acc = 0.0
            for sy in range(SS):
                for sx in range(SS):
                    acc += g[y * SS + sy][x * SS + sx]
            cov = acc / (SS * SS)
            val = (val << 1) | (1 if cov >= thresh else 0)
            nbits += 1
            if nbits == 8:
                rows.append(val)
                val = 0
                nbits = 0
    return rows


def icon_wifi():
    g = blank()
    arc(g, 8, 14.5, 10.0, 1.6, 25, 155)
    arc(g, 8, 14.5, 6.5, 1.6, 25, 155)
    arc(g, 8, 14.5, 3.2, 1.6, 25, 155)
    dot(g, 8, 14.0, 1.2)
    return g


def icon_text():
    g = blank()
    # a page: rounded frame + 4 text rules, last one short
    round_rect(g, 2, 1, 12, 14, 1.5, 1.2)
    for y, x1 in ((5, 11), (7.5, 11), (10, 11), (12.5, 8)):
        line(g, 4.5, y, x1, y, 1.1)
    return g


def icon_audio():
    g = blank()
    # monitor frame + 3-bar level meter inside (audio through image)
    round_rect(g, 1.5, 2, 13, 9, 1.5, 1.2)
    rect(g, 4.6, 7.0, 2.2, 3.2, fill=True)   # level bars, bottom-aligned
    rect(g, 7.0, 5.0, 2.2, 5.2, fill=True)
    rect(g, 9.4, 7.6, 2.2, 2.6, fill=True)
    line(g, 5.0, 14.3, 11.0, 14.3, 1.1)      # stand
    line(g, 8.0, 11.2, 8.0, 14.3, 1.1)
    return g


def icon_camera():
    g = blank()
    rect(g, 5.0, 2.5, 6.0, 2.5, t=1.0)          # viewfinder bump
    round_rect(g, 1.5, 4.5, 13, 9.5, 1.5, 1.2)  # body
    ring(g, 8, 9.3, 2.9, 1.3)                   # lens
    dot(g, 8, 9.3, 1.0)
    return g


def icon_gallery():
    g = blank()
    round_rect(g, 1.5, 2, 13, 12, 1.5, 1.2)
    poly_fill(g, [(2.8, 12.0), (6.4, 6.6), (10.0, 12.0)])
    poly_fill(g, [(8.4, 12.0), (10.8, 9.2), (13.2, 12.0)])
    dot(g, 10.6, 4.7, 1.15)                     # sun
    return g


ICONS = [
    ("wifi", icon_wifi()),
    ("text", icon_text()),
    ("audio", icon_audio()),
    ("camera", icon_camera()),
    ("gallery", icon_gallery()),
]


def ascii_art(rows):
    out = []
    for y in range(S):
        v = (rows[y * 2] << 8) | rows[y * 2 + 1]
        out.append("".join("#" if (v >> (15 - x)) & 1 else "." for x in range(S)))
    return out


if __name__ == "__main__":
    import sys
    if "--ascii" in sys.argv:
        for name, g in ICONS:
            print(name)
            for r in ascii_art(downsample(g)):
                print("  " + r)
        sys.exit(0)

    print("/* icons.h — generated by tools/gen_icons.py; do not edit by hand.")
    print(" * 16x16 1-bit glyphs, MSB-first rows (bit7 of byte0 = x=0), 1 = ink. */")
    print("#ifndef GUI_ICONS_H")
    print("#define GUI_ICONS_H")
    print()
    print("#include <stdint.h>")
    print()
    print("#define GUI_ICON_W 16u")
    print("#define GUI_ICON_H 16u")
    print("#define GUI_ICON_BYTES (GUI_ICON_W / 8u)")
    print()
    for name, g in ICONS:
        rows = downsample(g)
        print("static const uint8_t gui_icon_%s[GUI_ICON_H * GUI_ICON_BYTES] = {" % name)
        for y in range(S):
            print("   0x%02X, 0x%02X," % (rows[y * 2], rows[y * 2 + 1]))
        print("};")
        print()
    print("#endif /* GUI_ICONS_H */")
