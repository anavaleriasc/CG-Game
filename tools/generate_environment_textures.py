"""
Generates stylized cozy cartoon environment textures (512x512 PNG + sibling BMP for OpenGL 1.1)
for Pega Toto! (UFPI - Computacao Grafica 2026.2).

Outputs into assets/textures/environment/:
  - asphalt_diffuse.png / .bmp    (512x512, seamless tileable matte asphalt #64666F)
  - sidewalk_diffuse.png / .bmp   (512x512, seamless tileable concrete paving slabs #D7CEC0)
  - grass_diffuse.png / .bmp      (512x512, seamless tileable desaturated lawn #91B36B / #A1BC7C)
  - driveway_diffuse.png / .bmp   (512x512, seamless tileable garden walkway & driveway stone)
  - blob_shadow_rgba.png / .bmp   (256x256, 32-bit RGBA feathered radial contact shadow)
  - cloud_stylized_rgba.png / .bmp(256x128, 32-bit RGBA stylized warm-afternoon cartoon cloud)
"""

import math
import os
import struct
import zlib
import numpy as np

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
OUT_DIR = os.path.join(ROOT, "assets", "textures", "environment")


def _png_chunk(tag, data):
    return (
        struct.pack(">I", len(data))
        + tag
        + data
        + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)
    )


def save_png(path, arr_u8):
    """Save HxWx3 or HxWx4 uint8 array (bottom-up OpenGL order) as top-down PNG."""
    h, w, c = arr_u8.shape
    color_type = 2 if c == 3 else 6
    top_down = np.flipud(arr_u8)
    raw_rows = b"".join(b"\x00" + top_down[y].tobytes() for y in range(h))
    ihdr = struct.pack(">IIBBBBB", w, h, 8, color_type, 0, 0, 0)
    png = (
        b"\x89PNG\r\n\x1a\n"
        + _png_chunk(b"IHDR", ihdr)
        + _png_chunk(b"IDAT", zlib.compress(raw_rows, level=6))
        + _png_chunk(b"IEND", b"")
    )
    with open(path, "wb") as f:
        f.write(png)


def save_bmp(path, arr_u8):
    """Save HxWx3 (24-bit BGR) or HxWx4 (32-bit BGRA) uint8 array (bottom-up) as uncompressed BMP."""
    h, w, c = arr_u8.shape
    bpp = 24 if c == 3 else 32
    row_stride = ((w * c + 3) // 4) * 4
    pad = b"\x00" * (row_stride - w * c)
    pixel_bytes = row_stride * h
    file_size = 54 + pixel_bytes
    header = struct.pack(
        "<2sIHHI", b"BM", file_size, 0, 0, 54
    ) + struct.pack(
        "<IiiHHIIiiII", 40, w, h, 1, bpp, 0, pixel_bytes, 2835, 2835, 0, 0
    )
    if c == 3:
        reordered = arr_u8[:, :, ::-1]
    else:
        reordered = arr_u8[:, :, [2, 1, 0, 3]]
    with open(path, "wb") as f:
        f.write(header)
        for y in range(h):
            f.write(reordered[y].tobytes())
            if pad:
                f.write(pad)


def periodic_value_noise(u, v, freq_x, freq_y, seed):
    """Seamless periodic smooth value noise in [0, 1] over [0, 1) x [0, 1)."""
    rng = np.random.RandomState(seed)
    grid = rng.rand(freq_y, freq_x).astype(np.float32)

    gx = u * freq_x
    gy = v * freq_y
    ix0 = np.floor(gx).astype(np.int32) % freq_x
    iy0 = np.floor(gy).astype(np.int32) % freq_y
    ix1 = (ix0 + 1) % freq_x
    iy1 = (iy0 + 1) % freq_y

    fx = gx - np.floor(gx)
    fy = gy - np.floor(gy)
    sx = fx * fx * (3.0 - 2.0 * fx)
    sy = fy * fy * (3.0 - 2.0 * fy)

    v00 = grid[iy0, ix0]
    v10 = grid[iy0, ix1]
    v01 = grid[iy1, ix0]
    v11 = grid[iy1, ix1]

    top = v00 * (1.0 - sx) + v10 * sx
    bot = v01 * (1.0 - sx) + v11 * sx
    return top * (1.0 - sy) + bot * sy


def to_u8(arr_f32):
    return np.clip(arr_f32 * 255.0 + 0.5, 0.0, 255.0).astype(np.uint8)


def generate_asphalt(size=512):
    lin = np.linspace(0.0, 1.0, size, endpoint=False, dtype=np.float32)
    u, v = np.meshgrid(lin, lin)

    # Base #64666F -> (0.392, 0.400, 0.435)
    broad = periodic_value_noise(u, v, 4, 4, 101)
    med = periodic_value_noise(u, v, 14, 14, 102)
    fine = periodic_value_noise(u, v, 48, 48, 103)
    grain = periodic_value_noise(u, v, 128, 128, 104)

    # Subtle longitudinal tire wear bands (very gentle, periodic across u)
    wear = 0.5 + 0.5 * np.cos(2.0 * math.pi * (u * 3.0 - 0.5))
    wear_band = np.power(wear, 3.0) * 0.022

    # Tiny light/dark aggregate mineral speckles
    speckle = (grain - 0.5) * 0.055 + (fine - 0.5) * 0.042
    patch = (broad - 0.5) * 0.045 + (med - 0.5) * 0.028

    # Subtle warm/cool mineral undertone
    r = 0.394 + patch + speckle - wear_band * 0.7
    g = 0.402 + patch + speckle - wear_band * 0.7
    b = 0.436 + patch * 1.05 + speckle * 0.95 - wear_band * 0.6

    # Soft weathered micro-seam crack accent (very faint cartoon wear)
    crack_field = np.abs(periodic_value_noise(u, v, 8, 8, 109) - 0.5)
    crack = np.clip((0.018 - crack_field) / 0.018, 0.0, 1.0) * 0.045
    r -= crack
    g -= crack
    b -= crack * 0.9

    return to_u8(np.stack([r, g, b], axis=-1))


def generate_sidewalk(size=512):
    lin = np.linspace(0.0, 1.0, size, endpoint=False, dtype=np.float32)
    u, v = np.meshgrid(lin, lin)

    # Base #D7CEC0 -> (0.843, 0.808, 0.753) warm stone/concrete
    # 2 columns across sidewalk width x 4 paving slabs along length
    cols = 2
    rows = 4
    su = (u * cols) % 1.0
    sv = (v * rows) % 1.0
    col_id = np.floor(u * cols).astype(np.int32)
    row_id = np.floor(v * rows).astype(np.int32)

    # Subtle deterministic per-slab warm/cool concrete tint
    slab_hash = ((col_id * 37 + row_id * 91) % 11) / 10.0 - 0.5
    slab_tint = slab_hash * 0.036

    broad = periodic_value_noise(u, v, 6, 6, 201)
    fine = periodic_value_noise(u, v, 36, 36, 202)
    grain = periodic_value_noise(u, v, 96, 96, 203)

    # Distance to slab joints (discreet mortar grooves + subtle sunlit bevel)
    du = np.minimum(su, 1.0 - su)
    dv = np.minimum(sv, 1.0 - sv)
    joint_u = np.clip((0.022 - du) / 0.022, 0.0, 1.0)
    joint_v = np.clip((0.020 - dv) / 0.020, 0.0, 1.0)
    joint = np.maximum(joint_u, joint_v)

    # Gentle bevel highlight just inside joint
    bevel_u = np.clip(1.0 - np.abs(du - 0.036) / 0.018, 0.0, 1.0)
    bevel_v = np.clip(1.0 - np.abs(dv - 0.034) / 0.018, 0.0, 1.0)
    bevel = np.maximum(bevel_u, bevel_v) * 0.026

    tex = (broad - 0.5) * 0.038 + (fine - 0.5) * 0.026 + (grain - 0.5) * 0.022
    r = 0.842 + slab_tint + tex + bevel - joint * 0.145
    g = 0.808 + slab_tint * 0.95 + tex + bevel - joint * 0.142
    b = 0.752 + slab_tint * 0.85 + tex * 0.92 + bevel * 0.85 - joint * 0.132

    return to_u8(np.stack([r, g, b], axis=-1))


def generate_grass(size=512):
    lin = np.linspace(0.0, 1.0, size, endpoint=False, dtype=np.float32)
    u, v = np.meshgrid(lin, lin)

    # Palette: Rich darker cozy lawn #5B8043 (0.357, 0.502, 0.263) -> #6B8E4F (0.420, 0.557, 0.310)
    # Dark foliage clump accents #3C5E2E, subtle dark earth mottling #6A5A45
    n_macro = periodic_value_noise(u, v, 4, 4, 301)
    n_meadow = periodic_value_noise(u, v, 10, 10, 302)
    n_tuft = periodic_value_noise(u, v, 28, 28, 303)
    n_micro = periodic_value_noise(u, v, 64, 64, 304)
    n_earth = periodic_value_noise(u, v, 12, 12, 305)

    blend = np.clip(0.55 * n_macro + 0.30 * n_meadow + 0.15 * n_tuft, 0.0, 1.0)

    r = 0.345 * (1.0 - blend) + 0.425 * blend
    g = 0.490 * (1.0 - blend) + 0.562 * blend
    b = 0.255 * (1.0 - blend) + 0.315 * blend

    # Soft stylized grass-clump strokes (deeper sage dabs for cozy hand-painted look)
    clump = np.clip((0.38 - n_tuft) / 0.38, 0.0, 1.0) * 0.28
    r = r * (1.0 - clump) + 0.235 * clump
    g = g * (1.0 - clump) + 0.368 * clump
    b = b * (1.0 - clump) + 0.180 * clump

    # Very subtle warm earth mottling in tiny spots (breaks up uniformity without brightening)
    earth_mask = np.clip((n_earth - 0.78) / 0.22, 0.0, 1.0) * 0.22
    r = r * (1.0 - earth_mask) + 0.416 * earth_mask
    g = g * (1.0 - earth_mask) + 0.353 * earth_mask
    b = b * (1.0 - earth_mask) + 0.271 * earth_mask

    # Gentle fine brushstroke grain
    detail = (n_micro - 0.5) * 0.028
    r += detail * 0.9
    g += detail
    b += detail * 0.8

    return to_u8(np.stack([r, g, b], axis=-1))


def generate_driveway(size=512):
    lin = np.linspace(0.0, 1.0, size, endpoint=False, dtype=np.float32)
    u, v = np.meshgrid(lin, lin)

    # Cozy warm interlocking garden stone / driveway pavers (#C7BBB0 / #B7AEA1)
    rows = 8
    cols = 4
    row_id = np.floor(v * rows).astype(np.int32)
    u_stagger = (u + 0.5 * (row_id % 2) / cols) % 1.0
    col_id = np.floor(u_stagger * cols).astype(np.int32)

    su = (u_stagger * cols) % 1.0
    sv = (v * rows) % 1.0

    du = np.minimum(su, 1.0 - su)
    dv = np.minimum(sv, 1.0 - sv)
    joint = np.maximum(
        np.clip((0.032 - du) / 0.032, 0.0, 1.0),
        np.clip((0.050 - dv) / 0.050, 0.0, 1.0),
    )

    paver_hash = ((col_id * 53 + row_id * 97) % 13) / 12.0 - 0.5
    n1 = periodic_value_noise(u, v, 16, 16, 401)
    n2 = periodic_value_noise(u, v, 64, 64, 402)
    grain = (n1 - 0.5) * 0.042 + (n2 - 0.5) * 0.025

    r = 0.775 + paver_hash * 0.065 + grain - joint * 0.165
    g = 0.728 + paver_hash * 0.052 + grain - joint * 0.155
    b = 0.668 + paver_hash * 0.042 + grain - joint * 0.145

    return to_u8(np.stack([r, g, b], axis=-1))


def generate_blob_shadow(size=256):
    lin = np.linspace(-1.0, 1.0, size, dtype=np.float32)
    x, y = np.meshgrid(lin, lin)
    r = np.sqrt(x * x + y * y)
    t = np.clip(1.0 - r, 0.0, 1.0)
    smooth = t * t * (3.0 - 2.0 * t)
    alpha = 0.22 * smooth + 0.78 * (smooth * smooth)

    # Cool muted slate-indigo shadow (never pure black)
    rr = np.full_like(alpha, 28.0 / 255.0)
    gg = np.full_like(alpha, 34.0 / 255.0)
    bb = np.full_like(alpha, 54.0 / 255.0)
    return to_u8(np.stack([rr, gg, bb, alpha], axis=-1))


def generate_cloud(width=256, height=128):
    u = (np.arange(width, dtype=np.float32) + 0.5) / width
    v = (np.arange(height, dtype=np.float32) + 0.5) / height
    uu, vv = np.meshgrid(u, v)

    puffs = [
        (0.24, 0.42, 0.18, 0.25),
        (0.40, 0.56, 0.23, 0.34),
        (0.57, 0.52, 0.22, 0.32),
        (0.75, 0.42, 0.18, 0.24),
        (0.50, 0.37, 0.35, 0.20),
    ]
    density = np.zeros_like(uu)
    for cx, cy, rx, ry in puffs:
        d2 = ((uu - cx) / rx) ** 2 + ((vv - cy) / ry) ** 2
        s = np.clip(1.0 - np.sqrt(np.maximum(d2, 0.0)), 0.0, 1.0)
        smooth = s * s * (3.0 - 2.0 * s)
        density = np.maximum(density, smooth)

    # Gently flatten cloud belly for cozy stylized sky
    base_fade = np.clip((vv - 0.14) / 0.15, 0.0, 1.0)
    density = density * base_fade

    alpha = np.clip(density / 0.34, 0.0, 1.0) * 0.94
    top_warm = np.clip((vv - 0.24) / 0.58, 0.0, 1.0)

    # Warm cream sunlit top -> soft peach-lavender underside
    r = 0.935 + 0.065 * top_warm
    g = 0.875 + 0.105 * top_warm
    b = 0.855 + 0.095 * top_warm
    return to_u8(np.stack([r, g, b, alpha], axis=-1))


def main():
    os.makedirs(OUT_DIR, exist_ok=True)
    specs = [
        ("asphalt_diffuse", generate_asphalt(512)),
        ("sidewalk_diffuse", generate_sidewalk(512)),
        ("grass_diffuse", generate_grass(512)),
        ("driveway_diffuse", generate_driveway(512)),
        ("blob_shadow_rgba", generate_blob_shadow(256)),
        ("cloud_stylized_rgba", generate_cloud(256, 128)),
    ]
    for name, arr in specs:
        png_path = os.path.join(OUT_DIR, name + ".png")
        bmp_path = os.path.join(OUT_DIR, name + ".bmp")
        save_png(png_path, arr)
        save_bmp(bmp_path, arr)
        print(f"Generated {name}: {arr.shape[1]}x{arr.shape[0]}x{arr.shape[2]} -> PNG + BMP")


if __name__ == "__main__":
    main()
