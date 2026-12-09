#!/usr/bin/env python3
"""Generate the low-poly title backdrop used by the main menu."""

import os
import struct
import sys


WIDTH = 640
HEIGHT = 360


def blend(a, b, t):
    return tuple(int(a[i] + (b[i] - a[i]) * t) for i in range(3))


def main():
    output = sys.argv[1] if len(sys.argv) > 1 else "assets/textures/title_screen.bmp"
    pixels = bytearray(WIDTH * HEIGHT * 3)

    def put(x, y, color):
        if 0 <= x < WIDTH and 0 <= y < HEIGHT:
            offset = (y * WIDTH + x) * 3
            pixels[offset:offset + 3] = bytes(color)

    def rect(x0, y0, x1, y1, color):
        for y in range(max(0, y0), min(HEIGHT, y1)):
            for x in range(max(0, x0), min(WIDTH, x1)):
                put(x, y, color)

    def ellipse(cx, cy, rx, ry, color):
        for y in range(max(0, cy - ry), min(HEIGHT, cy + ry + 1)):
            for x in range(max(0, cx - rx), min(WIDTH, cx + rx + 1)):
                dx = (x - cx) / float(max(1, rx))
                dy = (y - cy) / float(max(1, ry))
                if dx * dx + dy * dy <= 1.0:
                    put(x, y, color)

    def triangle(points, color):
        (x0, y0), (x1, y1), (x2, y2) = points
        area = (x1 - x0) * (y2 - y0) - (y1 - y0) * (x2 - x0)
        if area == 0:
            return
        for y in range(max(0, min(y0, y1, y2)), min(HEIGHT, max(y0, y1, y2) + 1)):
            for x in range(max(0, min(x0, x1, x2)), min(WIDTH, max(x0, x1, x2) + 1)):
                w0 = (x1 - x) * (y2 - y) - (y1 - y) * (x2 - x)
                w1 = (x2 - x) * (y0 - y) - (y2 - y) * (x0 - x)
                w2 = (x0 - x) * (y1 - y) - (y0 - y) * (x1 - x)
                if (w0 >= 0 and w1 >= 0 and w2 >= 0) or (w0 <= 0 and w1 <= 0 and w2 <= 0):
                    put(x, y, color)

    sky_top = (112, 166, 211)
    sky_horizon = (246, 190, 133)
    grass_horizon = (113, 159, 111)
    grass_bottom = (71, 123, 86)
    for y in range(HEIGHT):
        if y < 218:
            color = blend(sky_top, sky_horizon, y / 218.0)
        else:
            color = blend(grass_horizon, grass_bottom, (y - 218) / 142.0)
        rect(0, y, WIDTH, y + 1, color)

    # Distant hills and soft clouds establish the cozy neighborhood setting.
    triangle([(0, 226), (92, 176), (184, 226)], (135, 174, 138))
    triangle([(112, 226), (248, 164), (377, 226)], (121, 164, 133))
    triangle([(320, 226), (486, 170), (640, 226)], (137, 173, 132))
    for cx, cy in ((90, 62), (122, 57), (150, 65), (470, 72), (503, 66), (531, 76)):
        ellipse(cx, cy, 24, 9, (248, 230, 205))
        ellipse(cx - 13, cy - 3, 12, 8, (252, 240, 221))
        ellipse(cx + 13, cy - 2, 14, 8, (252, 240, 221))

    # Simplified houses on both sides of the street.
    rect(28, 155, 134, 232, (224, 185, 143))
    triangle([(18, 157), (80, 112), (143, 157)], (157, 101, 82))
    rect(51, 184, 76, 213, (101, 151, 164))
    rect(92, 184, 117, 213, (101, 151, 164))
    rect(81, 194, 101, 232, (133, 87, 67))
    rect(510, 160, 610, 232, (211, 165, 132))
    triangle([(500, 162), (560, 118), (620, 162)], (93, 112, 137))
    rect(526, 185, 549, 211, (103, 151, 165))
    rect(568, 185, 591, 211, (103, 151, 165))

    # Warm path narrowing into the neighborhood.
    triangle([(240, 226), (400, 226), (560, 360)], (139, 128, 113))
    triangle([(280, 226), (360, 226), (425, 360)], (161, 147, 127))
    for y in (254, 292, 334):
        rect(317 - (y - 226) // 5, y, 323 + (y - 226) // 5, y + 4, (231, 207, 165))

    # A friendly owner and a fluffy dog, kept deliberately graphic and readable.
    ellipse(266, 242, 19, 9, (48, 71, 58))
    rect(254, 184, 278, 238, (65, 139, 128))
    triangle([(254, 190), (242, 225), (253, 229)], (65, 139, 128))
    triangle([(278, 190), (290, 222), (280, 228)], (65, 139, 128))
    ellipse(266, 168, 15, 17, (229, 178, 142))
    ellipse(266, 151, 16, 8, (82, 57, 48))
    rect(255, 242, 261, 270, (62, 67, 82))
    rect(271, 242, 277, 270, (62, 67, 82))
    rect(253, 267, 264, 272, (233, 219, 196))
    rect(269, 267, 280, 272, (233, 219, 196))

    ellipse(361, 253, 25, 16, (217, 171, 109))
    ellipse(380, 243, 15, 14, (226, 190, 137))
    ellipse(391, 247, 6, 5, (81, 61, 54))
    triangle([(370, 232), (372, 213), (383, 234)], (113, 80, 70))
    triangle([(385, 232), (397, 219), (394, 239)], (113, 80, 70))
    ellipse(380, 252, 8, 6, (244, 224, 194))
    rect(345, 263, 352, 278, (104, 76, 59))
    rect(367, 263, 374, 278, (104, 76, 59))
    ellipse(355, 246, 3, 3, (49, 45, 43))
    ellipse(385, 240, 2, 2, (49, 45, 43))

    row_bytes = WIDTH * 3
    padding = (4 - row_bytes % 4) % 4
    image_size = (row_bytes + padding) * HEIGHT
    header = struct.pack("<2sIHHI", b"BM", 54 + image_size, 0, 0, 54)
    dib = struct.pack("<IiiHHIIiiII", 40, WIDTH, HEIGHT, 1, 24, 0,
                      image_size, 2835, 2835, 0, 0)
    os.makedirs(os.path.dirname(output) or ".", exist_ok=True)
    with open(output, "wb") as target:
        target.write(header)
        target.write(dib)
        pad = bytes(padding)
        for y in range(HEIGHT - 1, -1, -1):
            start = y * row_bytes
            row = pixels[start:start + row_bytes]
            for i in range(0, len(row), 3):
                row[i], row[i + 2] = row[i + 2], row[i]
            target.write(row)
            target.write(pad)


if __name__ == "__main__":
    main()
