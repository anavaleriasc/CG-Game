"""
Pega Toto / Fur Away — Procedural 3D Modeling, UV Coat Baking & OpenGL Export
Character: Pipoca — Stylized Cozy Pembroke Welsh Corgi
Compatible with: Blender 3.6 LTS, 4.x, 5.x

Usage (from project root):
    "D:\\Importante\\Estudo\\UFPI\\2026.2\\Computação Gráfica\\blender-3.6.23-windows-x64\\blender-3.6.23-windows-x64\\blender.exe" \
        --background --factory-startup --python-exit-code 1 --python tools/blender/create_corgi.py
"""

import math
import os
import sys

import bmesh
import bpy
import numpy as np

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
if SCRIPT_DIR not in sys.path:
    sys.path.insert(0, SCRIPT_DIR)

import dog_model_utils as dmu


BREED_ID = "corgi"
DISPLAY_NAME = "Pipoca (Corgi)"


# =============================================================================
# 1. Analytical 3D Coat Pattern for Pembroke Welsh Corgi (Pipoca)
# =============================================================================

def corgi_coat_color(pts, normals, part_name):
    """
    Smooth anti-aliased Pembroke Welsh Corgi markings in normalized world space (Z in [0..0.65]):
    - Warm fox-ginger coat on back, flanks, crown, cheeks, and ear backs
    - Soft toasted caramel accent along dorsal saddle & ear tips
    - Marshmallow cream-white muzzle, forehead blaze, plush chest bib, belly, 4 socks, and peach-rump!
    """
    x = pts[:, 0]
    y = pts[:, 1]
    z = pts[:, 2]
    ax = np.abs(x)

    ginger = np.array([0.885, 0.555, 0.255], dtype=np.float32)
    deep_ginger = np.array([0.775, 0.440, 0.185], dtype=np.float32)
    cream = np.array([0.965, 0.945, 0.900], dtype=np.float32)

    # Subtle 3D plush fur micro-grain
    g1 = dmu.hash_noise_3d(pts, 0.045, 111)
    g2 = dmu.hash_noise_3d(pts, 0.018, 223)
    grain = (0.65 * g1 + 0.35 * g2 - 0.50) * 0.055

    # Dorsal deeper ginger saddle shading along upper back & ear tips
    dorsal = dmu.smoothstep(0.24, 0.33, z) * dmu.smoothstep(0.11, 0.02, ax) * dmu.smoothstep(0.14, -0.02, y)
    base = ginger[None, :] * (1.0 - 0.55 * dorsal[:, None]) + deep_ginger[None, :] * (0.55 * dorsal[:, None])

    white_mask = np.zeros(len(pts), dtype=np.float32)

    if part_name == "body":
        # Plush white chest bib wrapping around front (+Y)
        chest_bib = dmu.smoothstep(0.08, 0.16, y) * dmu.smoothstep(0.115, 0.060, ax) * dmu.smoothstep(0.32, 0.26, z)
        # Soft white underbelly
        belly = dmu.smoothstep(0.210, 0.165, z) * dmu.smoothstep(0.105, 0.055, ax)
        # Iconic fluffy white Corgi peach-rump ("Corgi butt") on rear (-Y)!
        peach_rump = dmu.smoothstep(-0.225, -0.265, y) * dmu.smoothstep(0.270, 0.225, z) * dmu.smoothstep(0.105, 0.055, ax)
        # White collar-ruff stripe wrapping slightly over upper chest
        ruff = dmu.smoothstep(0.125, 0.175, y) * dmu.smoothstep(0.095, 0.045, ax)
        white_mask = np.maximum.reduce([chest_bib, belly, peach_rump, ruff])

    elif part_name == "neck":
        # Fluffy cream front throat + ginger nape
        throat = dmu.smoothstep(0.130, 0.175, y) * dmu.smoothstep(0.075, 0.035, ax)
        white_mask = throat

    elif part_name == "head":
        # White muzzle & chin
        muzzle_w = dmu.smoothstep(0.242, 0.282, y) * dmu.smoothstep(0.455, 0.420, z)
        # Lower cheek & chin cream
        chin_w = dmu.smoothstep(0.418, 0.382, z) * dmu.smoothstep(0.185, 0.245, y)
        # Classic Pembroke forehead blaze running cleanly up between the eyes!
        blaze_half_w = 0.018 + 0.010 * dmu.smoothstep(0.48, 0.42, z)
        blaze = (
            dmu.smoothstep(0.220, 0.262, y)
            * dmu.smoothstep(blaze_half_w + 0.010, blaze_half_w - 0.004, ax)
            * dmu.smoothstep(0.515, 0.475, z)
            * dmu.smoothstep(0.390, 0.425, z)
        )
        white_mask = np.maximum.reduce([muzzle_w, chin_w, blaze])

    elif part_name in ("ear_left", "ear_right"):
        # Richer fox-ginger ear tip gradient + silky-smooth anti-aliased rosy-peach inner ear dish!
        tip = dmu.smoothstep(0.54, 0.63, z)
        base = ginger[None, :] * (1.0 - 0.55 * tip[:, None]) + deep_ginger[None, :] * (0.55 * tip[:, None])
        ear_pink = np.array([0.925, 0.745, 0.665], dtype=np.float32)
        s_ear = -1.0 if part_name == "ear_left" else 1.0
        t_z = np.clip((z - 0.495) / 0.140, 0.0, 1.0)
        x_mid = s_ear * (0.078 + 0.074 * t_z)
        half_w = 0.032 * (1.0 - 0.45 * t_z)
        pink_mask = (
            dmu.smoothstep(0.35, 0.72, normals[:, 1])
            * dmu.smoothstep(0.495, 0.525, z)
            * dmu.smoothstep(0.625, 0.585, z)
            * dmu.smoothstep(half_w + 0.008, half_w * 0.45, np.abs(x - x_mid))
        )
        base = base * (1.0 - pink_mask[:, None]) + ear_pink[None, :] * pink_mask[:, None]
        ear_base_fluff = dmu.smoothstep(0.525, 0.490, z) * dmu.smoothstep(0.165, 0.205, y)
        white_mask = ear_base_fluff * 0.75

    elif part_name in ("front_leg_left", "front_leg_right", "rear_leg_left", "rear_leg_right"):
        # Adorable crisp marshmallow-white Corgi socks + seamless white blend into front chest bib!
        sock_z = 0.115 if part_name.startswith("front") else 0.100
        sock = dmu.smoothstep(sock_z + 0.030, sock_z - 0.012, z)
        if part_name.startswith("front"):
            chest_blend = dmu.smoothstep(0.115, 0.155, y) * dmu.smoothstep(0.085, 0.045, ax)
            white_mask = np.maximum(sock, chest_blend * 0.90)
        else:
            white_mask = sock

    elif part_name == "tail":
        # Fluffy ginger top + warm cream-white underside on the Corgi pom-nub!
        white_mask = dmu.smoothstep(0.295, 0.250, z)

    col = base * (1.0 - white_mask[:, None]) + cream[None, :] * white_mask[:, None]
    col += grain[:, None]
    return np.clip(col, 0.0, 1.0)


# =============================================================================
# 2. Modeling the 12 Articulated Parts of Pipoca (Corgi)
# =============================================================================

def build_body(collection, mats):
    """Long adorable low-slung Corgi loaf torso with plush chest ruff & iconic peach-rump."""
    obj = dmu.make_empty_mesh_obj("body", collection)
    bm = bmesh.new()

    body_rings = [
        ((0.0, -0.272, 0.222), (0.0, 1.0,  0.04), 0.080, 0.070),  # plump Corgi peach-rump
        ((0.0, -0.218, 0.228), (0.0, 1.0,  0.00), 0.106, 0.088),
        ((0.0, -0.135, 0.224), (0.0, 1.0, -0.01), 0.108, 0.086),
        ((0.0, -0.038, 0.222), (0.0, 1.0,  0.01), 0.104, 0.084),  # cozy long Corgi back
        ((0.0,  0.062, 0.228), (0.0, 1.0,  0.05), 0.108, 0.090),
        ((0.0,  0.145, 0.238), (0.0, 1.0,  0.10), 0.106, 0.092),
        ((0.0,  0.198, 0.244), (0.0, 1.0,  0.14), 0.076, 0.076),  # plush front chest
    ]
    dmu.add_lofted_tube(bm, body_rings, cap_start=True, cap_end=True, segments=28)

    # Plush front chest bib (leaves clean room above for gold medal)
    dmu.add_deformed_blob(bm, (0.0, 0.180, 0.224), (0.098, 0.072, 0.076), (0.14, 0.0, 0.0))
    # Fluffy heart-shaped Corgi rump cheeks!
    for s in (-1.0, 1.0):
        dmu.add_deformed_blob(bm, (s * 0.058, -0.236, 0.214), (0.066, 0.076, 0.074), (-0.08, 0.0, 0.0))
        dmu.add_deformed_blob(bm, (s * 0.066,  0.125, 0.208), (0.058, 0.064, 0.066))
    # Upper shoulder/neck bridge
    dmu.add_deformed_blob(bm, (0.0, 0.152, 0.288), (0.070, 0.068, 0.054), (-0.20, 0.0, 0.0))

    bm.to_mesh(obj.data)
    bm.free()

    dmu.voxel_fuse_and_smooth(obj, voxel_size=0.0052, smooth_iters=14, smooth_factor=0.50)

    # Iconic cute vertical Corgi peach-rump crease on the back (-Y)
    mesh = obj.data
    co_arr = np.empty(len(mesh.vertices) * 3, dtype=np.float32)
    mesh.vertices.foreach_get("co", co_arr)
    co_arr = co_arr.reshape((-1, 3))
    rear_band = (co_arr[:, 1] < -0.215) & (co_arr[:, 2] < 0.268) & (co_arr[:, 2] > 0.145)
    cx = np.clip(1.0 - np.abs(co_arr[:, 0]) / 0.036, 0.0, 1.0)
    cx = cx * cx * (3.0 - 2.0 * cx)
    co_arr[rear_band, 1] += cx[rear_band] * 0.0115
    mesh.vertices.foreach_set("co", np.ascontiguousarray(co_arr, dtype=np.float32).ravel())
    mesh.update()

    # Soft plush double-coat chest/rump fluff volume
    def fur_mask(co, no):
        chest = max(0.0, min(1.0, (co[1] - 0.08) / 0.12))
        rump = max(0.0, min(1.0, (-0.18 - co[1]) / 0.10))
        return max(chest, rump * 0.85) * 0.90

    dmu.sculpt_organic_fur(obj, fur_mask, cell_size=0.030, amplitude=0.0045, seed=1101, polish_iters=3)
    dmu.assign_single_material(obj, mats["coat"])
    dmu.decimate_clean_and_uv(obj, target_tris=2100)
    dmu.set_object_pivot_world(obj, (0.0, 0.0, 0.0))
    return obj


def build_neck(collection, mats):
    """Plush fluffy Corgi neck ruff bridging chest to foxy head."""
    obj = dmu.make_empty_mesh_obj("neck", collection)
    bm = bmesh.new()

    neck_rings = [
        ((0.0, 0.150, 0.262), (0.0, 0.18, 1.0), 0.068, 0.070),
        ((0.0, 0.158, 0.298), (0.0, 0.16, 1.0), 0.062, 0.064),
        ((0.0, 0.165, 0.334), (0.0, 0.14, 1.0), 0.060, 0.062),
        ((0.0, 0.172, 0.370), (0.0, 0.10, 1.0), 0.064, 0.066),
    ]
    dmu.add_lofted_tube(bm, neck_rings, cap_start=True, cap_end=True, segments=22)
    bm.to_mesh(obj.data)
    bm.free()

    dmu.voxel_fuse_and_smooth(obj, voxel_size=0.0060, smooth_iters=8, smooth_factor=0.50)
    dmu.assign_single_material(obj, mats["coat"])
    dmu.decimate_clean_and_uv(obj, target_tris=320)
    dmu.set_object_pivot_world(obj, (0.0, 0.155, 0.286))
    return obj


def build_head(collection, mats):
    """
    Adorable foxy Pembroke Welsh Corgi head:
    - Broad plump smiling cheeks + smooth rounded cranium (no tall poodle topknot)
    - Charming slightly tapered foxy muzzle with crisp black nose & big happy grin
    - Big warm glossy dark eyes with sclera & dual catchlights
    """
    head_obj = dmu.make_empty_mesh_obj("head", collection)
    bm = bmesh.new()

    # Rounded foxy cranium (slightly wider than Poodle!)
    dmu.add_deformed_blob(bm, (0.0, 0.178, 0.432), (0.114, 0.112, 0.096), subdivisions=3)
    dmu.add_deformed_blob(bm, (0.0, 0.162, 0.468), (0.094, 0.092, 0.056), subdivisions=3)

    # Plump fluffy Corgi cheek ruffs flaring gently sideways
    for s in (-1.0, 1.0):
        dmu.add_deformed_blob(bm, (s * 0.068, 0.214, 0.402), (0.072, 0.066, 0.054), (0.0, 0.0, s * 0.18))
        # Cute soft cheerful brows
        dmu.add_deformed_blob(bm, (s * 0.048, 0.258, 0.468), (0.028, 0.022, 0.013), (0.04, s * 0.08, 0.0))

    # Tapered charming foxy Corgi muzzle
    muzzle_rings = [
        ((0.0, 0.232, 0.408), (0.0, 1.0, -0.04), 0.072, 0.054),
        ((0.0, 0.280, 0.405), (0.0, 1.0, -0.02), 0.054, 0.043),
        ((0.0, 0.320, 0.405), (0.0, 1.0,  0.00), 0.036, 0.030),
    ]
    dmu.add_lofted_tube(bm, muzzle_rings, cap_start=True, cap_end=True, segments=24)
    dmu.add_deformed_blob(bm, (0.0, 0.302, 0.410), (0.044, 0.034, 0.030))
    dmu.add_deformed_blob(bm, (0.0, 0.284, 0.380), (0.038, 0.034, 0.022))

    # Full back-of-head volume
    dmu.add_deformed_blob(bm, (0.0, 0.106, 0.436), (0.094, 0.068, 0.076))

    bm.to_mesh(head_obj.data)
    bm.free()

    dmu.voxel_fuse_and_smooth(head_obj, voxel_size=0.0044, smooth_iters=14, smooth_factor=0.50)

    # Gentle eye sockets
    mesh = head_obj.data
    co_arr = np.empty(len(mesh.vertices) * 3, dtype=np.float32)
    mesh.vertices.foreach_get("co", co_arr)
    co_arr = co_arr.reshape((-1, 3))
    for s in (-1.0, 1.0):
        sc = np.array([s * 0.050, 0.270, 0.438], dtype=np.float32)
        d = np.linalg.norm(co_arr - sc, axis=-1)
        w = np.clip(1.0 - d / 0.038, 0.0, 1.0)
        w = w * w * (3.0 - 2.0 * w)
        co_arr[:, 1] -= w * 0.011
    mesh.vertices.foreach_set("co", np.ascontiguousarray(co_arr, dtype=np.float32).ravel())
    mesh.update()

    # Subtle plush cheek/back fur texture (smooth clean face!)
    def head_fur_mask(co, no):
        cheek = max(0.0, min(1.0, (abs(co[0]) - 0.075) / 0.045))
        back = max(0.0, min(1.0, (0.16 - co[1]) / 0.06))
        return max(cheek, back) * 0.75

    dmu.sculpt_organic_fur(head_obj, head_fur_mask, cell_size=0.028, amplitude=0.0032, seed=1202, polish_iters=3)
    dmu.assign_single_material(head_obj, mats["coat"])
    dmu.decimate_clean_and_uv(head_obj, target_tris=2050)

    dmu.add_facial_features(
        head_obj,
        collection,
        mats,
        eye_cfg={"x": 0.050, "y": 0.270, "z": 0.438, "radii": (0.0250, 0.0195, 0.0265), "yaw": 0.24},
        nose_cfg={"center": (0.0, 0.340, 0.418), "radii": (0.0215, 0.0155, 0.0145)},
        smile_cfg={"y": 0.345, "z_top": 0.408, "z_mid": 0.394, "half_width": 0.046},
        use_iris=False,
    )

    dmu.set_object_pivot_world(head_obj, (0.0, 0.172, 0.368))
    return head_obj


def build_ear(side_name, side_sign, collection, mats):
    """
    Iconic BIG upright rounded-triangular foxy Corgi ears!
    - Broad sturdy base on upper-side cranium, flaring cheerfully outward to soft rounded tips (Z ≈ 0.650 m)
    - Warm pink-peach inner concavity strictly on front-inner face (ZERO pink peeking from behind!)
    """
    obj = dmu.make_empty_mesh_obj(f"ear_{side_name}", collection)
    bm = bmesh.new()
    s = float(side_sign)

    # Wider, rounder classic Pembroke Welsh Corgi ears (adorably foxy, never bunny-tall!)
    ear_rings = [
        ((s * 0.074, 0.174, 0.476), (s * 0.44, 0.08, 1.0), 0.050, 0.032),
        ((s * 0.104, 0.178, 0.514), (s * 0.42, 0.06, 1.0), 0.056, 0.028),
        ((s * 0.130, 0.180, 0.556), (s * 0.34, 0.04, 1.0), 0.048, 0.022),
        ((s * 0.146, 0.180, 0.592), (s * 0.22, 0.02, 1.0), 0.030, 0.016),
    ]
    dmu.add_lofted_tube(bm, ear_rings, cap_start=True, cap_end=True, segments=22)
    dmu.add_deformed_blob(bm, (s * 0.148, 0.180, 0.598), (0.029, 0.016, 0.024), (0.0, -s * 0.30, 0.0), subdivisions=2)

    bm.to_mesh(obj.data)
    bm.free()

    dmu.voxel_fuse_and_smooth(obj, voxel_size=0.0038, smooth_iters=10, smooth_factor=0.48)

    # Sculpt gentle front-facing ear dish concavity
    mesh = obj.data
    n_v = len(mesh.vertices)
    co_arr = np.empty(n_v * 3, dtype=np.float32)
    no_arr = np.empty(n_v * 3, dtype=np.float32)
    mesh.vertices.foreach_get("co", co_arr)
    mesh.vertices.foreach_get("normal", no_arr)
    co_arr = co_arr.reshape((-1, 3))
    no_arr = no_arr.reshape((-1, 3))

    front_face = no_arr[:, 1] > 0.45
    mid_z = (co_arr[:, 2] > 0.492) & (co_arr[:, 2] < 0.585)
    t_z = np.clip((co_arr[:, 2] - 0.476) / 0.120, 0.0, 1.0)
    x_mid = s * (0.074 + 0.074 * t_z)
    half_w = 0.036 * (1.0 - 0.42 * t_z)
    inner_x = np.clip(1.0 - np.abs(co_arr[:, 0] - x_mid) / np.maximum(half_w, 0.008), 0.0, 1.0)
    inner_x = inner_x * inner_x
    co_arr[front_face & mid_z, 1] -= inner_x[front_face & mid_z] * 0.011
    mesh.vertices.foreach_set("co", np.ascontiguousarray(co_arr, dtype=np.float32).ravel())
    mesh.update()

    # Use unified Mat_Coat so inner-ear pink bakes razor-smooth with ZERO jagged polygon edges!
    dmu.assign_single_material(obj, mats["coat"])
    dmu.decimate_clean_and_uv(obj, target_tris=680)
    dmu.set_object_pivot_world(obj, (s * 0.076, 0.175, 0.478))
    return obj


def build_front_leg(side_name, side_sign, collection, mats):
    """Short stubby energetic Corgi front leg with seamless tucked shoulder dome & 3-toed paw."""
    obj = dmu.make_empty_mesh_obj(f"front_leg_{side_name}", collection)
    bm = bmesh.new()
    s = float(side_sign)
    lx = s * 0.068
    ly = 0.130

    leg_rings = [
        ((s * 0.048, ly - 0.002, 0.212), (s * 0.30, 0.04, -1.0), 0.034, 0.040),
        ((s * 0.060, ly - 0.002, 0.184), (s * 0.14, 0.02, -1.0), 0.044, 0.046),
        ((lx,        ly - 0.002, 0.146), (0.0,      0.00, -1.0), 0.044, 0.046),
        ((lx,        ly + 0.000, 0.100), (0.0,      0.00, -1.0), 0.042, 0.044),
        ((lx,        ly + 0.004, 0.056), (0.0,      0.04, -1.0), 0.038, 0.040),
        ((lx,        ly + 0.012, 0.022), (0.0,      0.16, -1.0), 0.036, 0.040),
    ]
    dmu.add_lofted_tube(bm, leg_rings, cap_start=True, cap_end=True, segments=22)
    dmu.add_deformed_blob(bm, (s * 0.056, ly - 0.002, 0.192), (0.044, 0.048, 0.044), subdivisions=2)

    # Sturdy cute rounded Corgi paw + 3 toes
    dmu.add_deformed_blob(bm, (lx, ly + 0.028, 0.020), (0.040, 0.045, 0.023), subdivisions=2)
    for t_off, y_off in ((-0.020, 0.050), (0.0, 0.058), (0.020, 0.050)):
        dmu.add_deformed_blob(bm, (lx + t_off, ly + y_off, 0.017), (0.014, 0.018, 0.016), subdivisions=2)

    bm.to_mesh(obj.data)
    bm.free()

    dmu.voxel_fuse_and_smooth(obj, voxel_size=0.0040, smooth_iters=10, smooth_factor=0.48)

    mesh = obj.data
    co_arr = np.empty(len(mesh.vertices) * 3, dtype=np.float32)
    mesh.vertices.foreach_get("co", co_arr)
    co_arr = co_arr.reshape((-1, 3))
    co_arr[:, 2] -= float(np.min(co_arr[:, 2]))
    co_arr[co_arr[:, 2] < 0.004, 2] = 0.0
    mesh.vertices.foreach_set("co", np.ascontiguousarray(co_arr, dtype=np.float32).ravel())
    mesh.update()

    dmu.assign_single_material(obj, mats["coat"])
    dmu.decimate_clean_and_uv(obj, target_tris=640)
    dmu.set_object_pivot_world(obj, (lx, ly, 0.178))
    return obj


def build_rear_leg(side_name, side_sign, collection, mats):
    """Short sturdy adorable Corgi hind leg tucked seamlessly into the peach-rump hip."""
    obj = dmu.make_empty_mesh_obj(f"rear_leg_{side_name}", collection)
    bm = bmesh.new()
    s = float(side_sign)
    lx = s * 0.072

    leg_rings = [
        ((s * 0.046, -0.195, 0.214), (s * 0.34,  0.08, -1.0), 0.038, 0.048),
        ((s * 0.062, -0.190, 0.184), (s * 0.16,  0.08, -1.0), 0.048, 0.056),
        ((lx,        -0.185, 0.146), (0.0,      -0.25, -1.0), 0.046, 0.052),
        ((lx,        -0.210, 0.098), (0.0,      -0.20, -1.0), 0.040, 0.044),
        ((lx,        -0.215, 0.054), (0.0,       0.04, -1.0), 0.038, 0.041),
        ((lx,        -0.206, 0.022), (0.0,       0.16, -1.0), 0.036, 0.040),
    ]
    dmu.add_lofted_tube(bm, leg_rings, cap_start=True, cap_end=True, segments=22)
    dmu.add_deformed_blob(bm, (s * 0.062, -0.192, 0.170), (0.048, 0.056, 0.054), (0.16, 0.0, 0.0))

    dmu.add_deformed_blob(bm, (lx, -0.190, 0.020), (0.039, 0.044, 0.023), subdivisions=2)
    for t_off, y_off in ((-0.019, 0.042), (0.0, 0.049), (0.019, 0.042)):
        dmu.add_deformed_blob(bm, (lx + t_off, -0.206 + y_off, 0.017), (0.014, 0.017, 0.016), subdivisions=2)

    bm.to_mesh(obj.data)
    bm.free()

    dmu.voxel_fuse_and_smooth(obj, voxel_size=0.0040, smooth_iters=11, smooth_factor=0.48)

    mesh = obj.data
    co_arr = np.empty(len(mesh.vertices) * 3, dtype=np.float32)
    mesh.vertices.foreach_get("co", co_arr)
    co_arr = co_arr.reshape((-1, 3))
    co_arr[:, 2] -= float(np.min(co_arr[:, 2]))
    co_arr[co_arr[:, 2] < 0.004, 2] = 0.0
    mesh.vertices.foreach_set("co", np.ascontiguousarray(co_arr, dtype=np.float32).ravel())
    mesh.update()

    dmu.assign_single_material(obj, mats["coat"])
    dmu.decimate_clean_and_uv(obj, target_tris=660)
    dmu.set_object_pivot_world(obj, (lx, -0.195, 0.180))
    return obj


def build_tail(collection, mats):
    """Cute plump fluffy Pembroke Corgi nub tail perched proudly atop the peach-rump!"""
    obj = dmu.make_empty_mesh_obj("tail", collection)
    bm = bmesh.new()

    tail_rings = [
        ((0.0, -0.260, 0.258), (0.0, -0.78, 0.62), 0.028, 0.028),
        ((0.0, -0.292, 0.282), (0.0, -0.58, 0.82), 0.038, 0.038),
        ((0.0, -0.312, 0.308), (0.0, -0.30, 0.95), 0.034, 0.034),
    ]
    dmu.add_lofted_tube(bm, tail_rings, cap_start=True, cap_end=True, segments=20)
    dmu.add_deformed_blob(bm, (0.0, -0.304, 0.298), (0.042, 0.044, 0.042), subdivisions=3)
    dmu.add_deformed_blob(bm, (0.0, -0.316, 0.314), (0.030, 0.032, 0.030), subdivisions=2)

    bm.to_mesh(obj.data)
    bm.free()

    dmu.voxel_fuse_and_smooth(obj, voxel_size=0.0036, smooth_iters=10, smooth_factor=0.48)
    dmu.sculpt_organic_fur(obj, lambda co, no: 0.85, cell_size=0.022, amplitude=0.0040, seed=1607, polish_iters=2)
    dmu.assign_single_material(obj, mats["coat"])
    dmu.decimate_clean_and_uv(obj, target_tris=460)
    dmu.set_object_pivot_world(obj, (0.0, -0.264, 0.262))
    return obj


# =============================================================================
# 3. Main Entrypoint
# =============================================================================

def main():
    paths = dmu.get_project_paths(BREED_ID)
    bpy.ops.wm.read_factory_settings(use_empty=True)

    char_col = bpy.data.collections.new("Corgi_Character")
    studio_col = bpy.data.collections.new("Presentation_Studio")
    bpy.context.scene.collection.children.link(char_col)
    bpy.context.scene.collection.children.link(studio_col)

    collar_rgb = (0.88, 0.20, 0.18)
    collar_img, collar_tex_path = dmu.generate_collar_texture(paths["textures_dir"], collar_rgb, seed=211)
    mats = dmu.create_standard_dog_materials(
        coat_base_rgba=(0.885, 0.555, 0.255, 1.0),
        ear_inner_rgba=(0.910, 0.720, 0.640, 1.0),
        collar_rgba=(collar_rgb[0], collar_rgb[1], collar_rgb[2], 1.0),
        collar_img=collar_img,
        iris_rgba=None,
    )

    body = build_body(char_col, mats)
    neck = build_neck(char_col, mats)
    head = build_head(char_col, mats)
    ear_l = build_ear("left", -1.0, char_col, mats)
    ear_r = build_ear("right", 1.0, char_col, mats)
    leg_fl = build_front_leg("left", -1.0, char_col, mats)
    leg_fr = build_front_leg("right", 1.0, char_col, mats)
    leg_rl = build_rear_leg("left", -1.0, char_col, mats)
    leg_rr = build_rear_leg("right", 1.0, char_col, mats)
    tail = build_tail(char_col, mats)
    collar, collar_tag = dmu.build_tailored_collar_and_tag(
        char_col, mats, cx=0.0, cy=0.165, cz=0.326, rx=0.072, ry=0.076, tilt_deg=17.0
    )

    parts = {
        "body": body,
        "neck": neck,
        "head": head,
        "ear_left": ear_l,
        "ear_right": ear_r,
        "front_leg_left": leg_fl,
        "front_leg_right": leg_fr,
        "rear_leg_left": leg_rl,
        "rear_leg_right": leg_rr,
        "tail": tail,
        "collar": collar,
        "collar_tag": collar_tag,
    }

    scale_used = dmu.normalize_height_and_ground(parts, target_height=dmu.TARGET_STANDING_HEIGHT)
    parent_map = dmu.setup_hierarchy(parts)

    # Bake 1024x1024 UV coat atlas (PNG + BMP) AFTER exact height normalization!
    coat_part_names = [
        "body", "neck", "head", "ear_left", "ear_right",
        "front_leg_left", "front_leg_right", "rear_leg_left", "rear_leg_right", "tail",
    ]
    coat_img, coat_tex_path = dmu.bake_coat_atlas(
        parts, coat_part_names, "Mat_Coat", corgi_coat_color, paths["textures_dir"], (0.885, 0.555, 0.255)
    )
    dmu.attach_image_to_coat_material(mats["coat"], coat_img, ao_strength=0.44)

    dmu.setup_studio_scene(studio_col)
    cams = dmu.create_review_cameras(studio_col)

    bpy.ops.wm.save_as_mainfile(filepath=paths["blend_output"])
    dmu.render_all_review_sheets(parts, cams, paths["review_dir"], upright_ears=True)

    dmu.set_materials_direct_tex_for_mtl_export(mats, True)
    metadata = dmu.export_dog_for_opengl(
        BREED_ID, DISPLAY_NAME, parts, parent_map, [coat_tex_path, collar_tex_path], paths
    )
    dmu.set_materials_direct_tex_for_mtl_export(mats, False)

    bpy.context.scene.camera = cams["05_three_quarter_hero"]
    bpy.ops.wm.save_as_mainfile(filepath=paths["blend_output"])

    print(f"=== {BREED_ID.upper()} GENERATION COMPLETE ===")
    print(f"SCALE_NORM={scale_used:.5f}")
    print(f"OBJECTS={metadata['totals']['objects']} VERTS={metadata['totals']['vertices']} TRIS={metadata['totals']['triangles']}")
    print(f"DIMS_OPENGL={metadata['dimensions_meters_opengl']}")
    for pname, info in metadata["parts"].items():
        print(f"  PART {pname:16s} tris={info['triangles']:4d} verts={info['vertices']:4d} pivot_gl={info['pivot_world_opengl']}")


if __name__ == "__main__":
    main()
