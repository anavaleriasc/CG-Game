"""
Pega Toto / Fur Away — Procedural 3D Modeling, UV Coat Baking & OpenGL Export
Character: Thor — Stylized Cozy Siberian Husky
Compatible with: Blender 3.6 LTS, 4.x, 5.x

Usage (from project root):
    "D:\\Importante\\Estudo\\UFPI\\2026.2\\Computação Gráfica\\blender-3.6.23-windows-x64\\blender-3.6.23-windows-x64\\blender.exe" \
        --background --factory-startup --python-exit-code 1 --python tools/blender/create_husky.py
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


BREED_ID = "husky"
DISPLAY_NAME = "Thor (Husky)"


# =============================================================================
# 1. Analytical 3D Coat Pattern for Siberian Husky (Thor)
# =============================================================================

def husky_coat_color(pts, normals, part_name):
    """
    Smooth anti-aliased Siberian Husky markings in normalized world space (Z in [0..0.65]):
    - Deep charcoal-slate wolf cap, dorsal coat, ear backs, and outer tail plume
    - Cool wolf-silver mid-flanks & upper limbs
    - Crisp snow-white Husky facial mask (widow's peak + eye arches + muzzle + cheeks),
      plush snow-white chest ruff, belly, legs/boots, and inner tail underside!
    """
    x = pts[:, 0]
    y = pts[:, 1]
    z = pts[:, 2]
    ax = np.abs(x)

    charcoal = np.array([0.275, 0.310, 0.370], dtype=np.float32)
    silver = np.array([0.500, 0.550, 0.620], dtype=np.float32)
    snow = np.array([0.960, 0.970, 0.985], dtype=np.float32)

    g1 = dmu.hash_noise_3d(pts, 0.042, 311)
    g2 = dmu.hash_noise_3d(pts, 0.017, 421)
    grain = (0.65 * g1 + 0.35 * g2 - 0.50) * 0.045

    # Smooth charcoal dorsal ridge transitioning to wolf-silver along sides
    dorsal = dmu.smoothstep(0.29, 0.36, z) * dmu.smoothstep(0.105, 0.025, ax)
    base = silver[None, :] * (1.0 - dorsal[:, None]) + charcoal[None, :] * dorsal[:, None]

    white_mask = np.zeros(len(pts), dtype=np.float32)

    if part_name == "body":
        # Plush snow-white wolf chest ruff & full underbelly
        chest_ruff = dmu.smoothstep(0.06, 0.145, y) * dmu.smoothstep(0.115, 0.055, ax) * dmu.smoothstep(0.36, 0.29, z)
        belly = dmu.smoothstep(0.255, 0.205, z) * dmu.smoothstep(0.105, 0.045, ax)
        rear_under = dmu.smoothstep(-0.18, -0.23, y) * dmu.smoothstep(0.265, 0.215, z)
        white_mask = np.maximum.reduce([chest_ruff, belly, rear_under])

    elif part_name == "neck":
        # Snow-white throat & side ruff, charcoal nape
        white_mask = dmu.smoothstep(0.105, 0.155, y)

    elif part_name == "head":
        # Dark charcoal cap over top & back of skull, silver temples
        cap_dark = dmu.smoothstep(0.470, 0.525, z) + dmu.smoothstep(0.165, 0.100, y) * 0.70
        cap_dark = np.clip(cap_dark, 0.0, 1.0)
        base = silver[None, :] * (1.0 - cap_dark[:, None]) + charcoal[None, :] * cap_dark[:, None]

        # Iconic Siberian Husky white facial mask:
        # 1) Full white muzzle, chin, and lower cheeks
        muzzle_w = dmu.smoothstep(0.215, 0.262, y) * dmu.smoothstep(0.495, 0.455, z)
        cheeks_w = dmu.smoothstep(0.468, 0.422, z) * dmu.smoothstep(0.145, 0.205, y)
        # 2) Twin snow-white eye/brow spectacles with subtle charcoal widow's peak dipping down center!
        eye_l = np.sqrt(((x + 0.048) / 0.046) ** 2 + ((z - 0.478) / 0.042) ** 2)
        eye_r = np.sqrt(((x - 0.048) / 0.046) ** 2 + ((z - 0.478) / 0.042) ** 2)
        eye_mask = np.maximum(dmu.smoothstep(1.12, 0.76, eye_l), dmu.smoothstep(1.12, 0.76, eye_r))
        eye_mask *= dmu.smoothstep(0.195, 0.240, y)
        # Keep crisp narrow snow bridge between eyes while preserving widow's peak above Z > 0.505
        widow_peak = (
            dmu.smoothstep(0.030, 0.008, ax)
            * dmu.smoothstep(0.488, 0.518, z)
            * dmu.smoothstep(0.180, 0.240, y)
        )
        white_mask = np.clip(np.maximum.reduce([muzzle_w, cheeks_w, eye_mask]) - 0.85 * widow_peak, 0.0, 1.0)

    elif part_name in ("ear_left", "ear_right"):
        # Sleek charcoal-slate Husky ears + silky-smooth soft blush-white inner ear dish!
        base = charcoal[None, :] * np.ones((len(pts), 1), dtype=np.float32)
        ear_blush = np.array([0.890, 0.790, 0.770], dtype=np.float32)
        s_ear = -1.0 if part_name == "ear_left" else 1.0
        t_z = np.clip((z - 0.540) / 0.110, 0.0, 1.0)
        x_mid = s_ear * (0.060 + 0.023 * t_z)
        half_w = 0.021 * (1.0 - 0.52 * t_z)
        inner_mask = (
            dmu.smoothstep(0.38, 0.72, normals[:, 1])
            * dmu.smoothstep(0.548, 0.572, z)
            * dmu.smoothstep(0.635, 0.605, z)
            * dmu.smoothstep(half_w + 0.007, half_w * 0.40, np.abs(x - x_mid))
        )
        base = base * (1.0 - inner_mask[:, None]) + ear_blush[None, :] * inner_mask[:, None]
        fluff = dmu.smoothstep(0.570, 0.540, z) * dmu.smoothstep(0.155, 0.190, y)
        white_mask = fluff * 0.70

    elif part_name in ("front_leg_left", "front_leg_right", "rear_leg_left", "rear_leg_right"):
        # Wolf-silver upper shoulder/thigh blending into crisp snow-white Husky boots!
        boot_z = 0.165 if part_name.startswith("front") else 0.155
        white_mask = dmu.smoothstep(boot_z + 0.045, boot_z - 0.015, z)

    elif part_name == "tail":
        # Lush charcoal outer back-arch + crisp snow-white inner plume underside!
        base = charcoal[None, :] * np.ones((len(pts), 1), dtype=np.float32)
        # Inner-facing & lower side (+Y or -Z facing dog's back) is snowy white
        inner_plume = dmu.smoothstep(-0.245, -0.195, y) * dmu.smoothstep(0.320, 0.410, z)
        lower_plume = dmu.smoothstep(0.420, 0.335, z) * dmu.smoothstep(0.15, -0.35, normals[:, 2])
        white_mask = np.maximum(inner_plume, lower_plume)

    col = base * (1.0 - white_mask[:, None]) + snow[None, :] * white_mask[:, None]
    col += grain[:, None]
    return np.clip(col, 0.0, 1.0)


# =============================================================================
# 2. Modeling the 12 Articulated Parts of Thor (Husky)
# =============================================================================

def build_body(collection, mats):
    """Sleek athletic Siberian Husky torso with plush snowy wolf-chest ruff & sturdy hips."""
    obj = dmu.make_empty_mesh_obj("body", collection)
    bm = bmesh.new()

    body_rings = [
        ((0.0, -0.225, 0.285), (0.0, 1.0,  0.04), 0.070, 0.064),
        ((0.0, -0.175, 0.292), (0.0, 1.0,  0.01), 0.092, 0.082),
        ((0.0, -0.105, 0.288), (0.0, 1.0, -0.02), 0.090, 0.078),
        ((0.0, -0.028, 0.286), (0.0, 1.0,  0.03), 0.086, 0.076),  # athletic wolf waist
        ((0.0,  0.058, 0.296), (0.0, 1.0,  0.08), 0.098, 0.090),  # deep agile chest
        ((0.0,  0.132, 0.305), (0.0, 1.0,  0.12), 0.102, 0.094),
        ((0.0,  0.182, 0.308), (0.0, 1.0,  0.15), 0.074, 0.076),
    ]
    dmu.add_lofted_tube(bm, body_rings, cap_start=True, cap_end=True, segments=28)

    # Plush wolf-pup chest ruff (just below gold tag height)
    dmu.add_deformed_blob(bm, (0.0, 0.160, 0.282), (0.096, 0.070, 0.082), (0.16, 0.0, 0.0))
    for s in (-1.0, 1.0):
        dmu.add_deformed_blob(bm, (s * 0.060,  0.108, 0.272), (0.056, 0.064, 0.068))
        dmu.add_deformed_blob(bm, (s * 0.056, -0.162, 0.272), (0.064, 0.074, 0.076), (-0.10, 0.0, 0.0))
    dmu.add_deformed_blob(bm, (0.0, 0.132, 0.352), (0.066, 0.068, 0.056), (-0.22, 0.0, 0.0))
    dmu.add_deformed_blob(bm, (0.0, -0.205, 0.314), (0.058, 0.056, 0.050))

    bm.to_mesh(obj.data)
    bm.free()

    dmu.voxel_fuse_and_smooth(obj, voxel_size=0.0052, smooth_iters=14, smooth_factor=0.50)

    def fur_mask(co, no):
        chest = max(0.0, min(1.0, (co[1] - 0.04) / 0.14))
        back = max(0.0, min(1.0, (co[2] - 0.26) / 0.10))
        return max(chest, back * 0.45)

    dmu.sculpt_organic_fur(obj, fur_mask, cell_size=0.032, amplitude=0.0046, seed=2101, polish_iters=3)
    dmu.assign_single_material(obj, mats["coat"])
    dmu.decimate_clean_and_uv(obj, target_tris=2100)
    dmu.set_object_pivot_world(obj, (0.0, 0.0, 0.0))
    return obj


def build_neck(collection, mats):
    """Proud fluffy double-coat Husky neck."""
    obj = dmu.make_empty_mesh_obj("neck", collection)
    bm = bmesh.new()

    neck_rings = [
        ((0.0, 0.128, 0.322), (0.0, 0.18, 1.0), 0.066, 0.068),
        ((0.0, 0.136, 0.360), (0.0, 0.16, 1.0), 0.060, 0.062),
        ((0.0, 0.144, 0.398), (0.0, 0.14, 1.0), 0.058, 0.060),
        ((0.0, 0.150, 0.432), (0.0, 0.10, 1.0), 0.062, 0.064),
    ]
    dmu.add_lofted_tube(bm, neck_rings, cap_start=True, cap_end=True, segments=22)
    bm.to_mesh(obj.data)
    bm.free()

    dmu.voxel_fuse_and_smooth(obj, voxel_size=0.0060, smooth_iters=8, smooth_factor=0.50)
    dmu.assign_single_material(obj, mats["coat"])
    dmu.decimate_clean_and_uv(obj, target_tris=320)
    dmu.set_object_pivot_world(obj, (0.0, 0.135, 0.348))
    return obj


def build_head(collection, mats):
    """
    Charismatic Siberian Husky wolf-pup head:
    - Rounded cranium + fluffy sideways cheek tufts
    - Sleek athletic wolf-pup muzzle
    - Striking glossy ice-blue eyes (Mat_Eye_Iris + dark pupil + sclera + dual catchlights!)
    """
    head_obj = dmu.make_empty_mesh_obj("head", collection)
    bm = bmesh.new()

    dmu.add_deformed_blob(bm, (0.0, 0.158, 0.486), (0.106, 0.108, 0.094), subdivisions=3)
    dmu.add_deformed_blob(bm, (0.0, 0.144, 0.520), (0.088, 0.088, 0.054), subdivisions=3)

    # Subtle expressive wolf-pup brow ridges framing the recessed eyes naturally
    for s in (-1.0, 1.0):
        dmu.add_deformed_blob(bm, (s * 0.066, 0.194, 0.454), (0.068, 0.062, 0.052), (0.0, 0.0, s * 0.18))
        dmu.add_deformed_blob(bm, (s * 0.047, 0.236, 0.519), (0.030, 0.025, 0.015), (0.04, s * 0.07, 0.0))

    # Sleek tapered wolf-pup muzzle
    muzzle_rings = [
        ((0.0, 0.214, 0.460), (0.0, 1.0, -0.04), 0.068, 0.052),
        ((0.0, 0.264, 0.457), (0.0, 1.0, -0.02), 0.052, 0.042),
        ((0.0, 0.306, 0.457), (0.0, 1.0,  0.00), 0.036, 0.030),
    ]
    dmu.add_lofted_tube(bm, muzzle_rings, cap_start=True, cap_end=True, segments=24)
    dmu.add_deformed_blob(bm, (0.0, 0.288, 0.462), (0.042, 0.034, 0.029))
    dmu.add_deformed_blob(bm, (0.0, 0.270, 0.432), (0.036, 0.034, 0.022))

    # Sleek athletic back-of-head volume
    dmu.add_deformed_blob(bm, (0.0, 0.104, 0.488), (0.084, 0.056, 0.070))

    bm.to_mesh(head_obj.data)
    bm.free()

    dmu.voxel_fuse_and_smooth(head_obj, voxel_size=0.0044, smooth_iters=14, smooth_factor=0.50)

    # Deeper natural eye sockets so the ice-blue eyes sit flush and sleek (zero bulging!)
    mesh = head_obj.data
    co_arr = np.empty(len(mesh.vertices) * 3, dtype=np.float32)
    mesh.vertices.foreach_get("co", co_arr)
    co_arr = co_arr.reshape((-1, 3))
    for s in (-1.0, 1.0):
        sc = np.array([s * 0.047, 0.240, 0.489], dtype=np.float32)
        d = np.linalg.norm(co_arr - sc, axis=-1)
        w = np.clip(1.0 - d / 0.040, 0.0, 1.0)
        w = w * w * (3.0 - 2.0 * w)
        co_arr[:, 1] -= w * 0.016
    mesh.vertices.foreach_set("co", np.ascontiguousarray(co_arr, dtype=np.float32).ravel())
    mesh.update()

    def head_fur_mask(co, no):
        cheek = max(0.0, min(1.0, (abs(co[0]) - 0.072) / 0.042))
        back = max(0.0, min(1.0, (0.14 - co[1]) / 0.06))
        return max(cheek, back) * 0.72

    dmu.sculpt_organic_fur(head_obj, head_fur_mask, cell_size=0.028, amplitude=0.0034, seed=2202, polish_iters=3)
    dmu.assign_single_material(head_obj, mats["coat"])
    dmu.decimate_clean_and_uv(head_obj, target_tris=2050)

    dmu.add_facial_features(
        head_obj,
        collection,
        mats,
        eye_cfg={"x": 0.047, "y": 0.241, "z": 0.491, "radii": (0.0242, 0.0145, 0.0255), "yaw": 0.26},
        nose_cfg={"center": (0.0, 0.326, 0.470), "radii": (0.0215, 0.0155, 0.0145)},
        smile_cfg={"y": 0.332, "z_top": 0.460, "z_mid": 0.446, "half_width": 0.045},
        use_iris=True,  # Striking iconic Siberian Husky ice-blue eyes nestled cleanly in sockets!
    )

    dmu.set_object_pivot_world(head_obj, (0.0, 0.152, 0.424))
    return head_obj


def build_ear(side_name, side_sign, collection, mats):
    """Alert upright pointed triangular Siberian Husky ears (more upright & sleeker than Corgi)."""
    obj = dmu.make_empty_mesh_obj(f"ear_{side_name}", collection)
    bm = bmesh.new()
    s = float(side_sign)

    ear_rings = [
        ((s * 0.060, 0.152, 0.540), (s * 0.14, 0.08, 1.0), 0.036, 0.028),
        ((s * 0.070, 0.156, 0.580), (s * 0.12, 0.06, 1.0), 0.035, 0.024),
        ((s * 0.078, 0.158, 0.618), (s * 0.08, 0.04, 1.0), 0.024, 0.018),
        ((s * 0.082, 0.158, 0.646), (s * 0.04, 0.02, 1.0), 0.012, 0.011),
    ]
    dmu.add_lofted_tube(bm, ear_rings, cap_start=True, cap_end=True, segments=22)
    dmu.add_deformed_blob(bm, (s * 0.083, 0.158, 0.650), (0.013, 0.011, 0.014), subdivisions=2)

    bm.to_mesh(obj.data)
    bm.free()

    dmu.voxel_fuse_and_smooth(obj, voxel_size=0.0036, smooth_iters=10, smooth_factor=0.46)

    # Gentle front-facing inner ear concavity
    mesh = obj.data
    n_v = len(mesh.vertices)
    co_arr = np.empty(n_v * 3, dtype=np.float32)
    no_arr = np.empty(n_v * 3, dtype=np.float32)
    mesh.vertices.foreach_get("co", co_arr)
    mesh.vertices.foreach_get("normal", no_arr)
    co_arr = co_arr.reshape((-1, 3))
    no_arr = no_arr.reshape((-1, 3))

    front_face = no_arr[:, 1] > 0.48
    mid_z = (co_arr[:, 2] > 0.556) & (co_arr[:, 2] < 0.635)
    t_z = np.clip((co_arr[:, 2] - 0.540) / 0.110, 0.0, 1.0)
    x_mid = s * (0.060 + 0.023 * t_z)
    half_w = 0.024 * (1.0 - 0.55 * t_z)
    inner_x = np.clip(1.0 - np.abs(co_arr[:, 0] - x_mid) / np.maximum(half_w, 0.006), 0.0, 1.0)
    co_arr[front_face & mid_z, 1] -= (inner_x[front_face & mid_z] ** 2) * 0.009
    mesh.vertices.foreach_set("co", np.ascontiguousarray(co_arr, dtype=np.float32).ravel())
    mesh.update()

    # Unified Mat_Coat so inner-ear blush bakes razor-smooth with ZERO jagged polygon edges!
    dmu.assign_single_material(obj, mats["coat"])
    dmu.decimate_clean_and_uv(obj, target_tris=620)
    dmu.set_object_pivot_world(obj, (s * 0.062, 0.152, 0.542))
    return obj


def build_front_leg(side_name, side_sign, collection, mats):
    """Athletic agile Husky front leg with tucked shoulder dome & sturdy 3-toed paw."""
    obj = dmu.make_empty_mesh_obj(f"front_leg_{side_name}", collection)
    bm = bmesh.new()
    s = float(side_sign)
    lx = s * 0.064
    ly = 0.118

    leg_rings = [
        ((s * 0.044, ly - 0.002, 0.278), (s * 0.30, 0.04, -1.0), 0.032, 0.038),
        ((s * 0.056, ly - 0.002, 0.246), (s * 0.14, 0.02, -1.0), 0.042, 0.046),
        ((lx,        ly - 0.002, 0.205), (0.0,      0.01, -1.0), 0.041, 0.044),
        ((lx,        ly - 0.004, 0.148), (0.0,      0.00, -1.0), 0.037, 0.040),
        ((lx,        ly - 0.002, 0.090), (0.0,      0.00, -1.0), 0.035, 0.038),
        ((lx,        ly + 0.002, 0.048), (0.0,      0.04, -1.0), 0.033, 0.036),
        ((lx,        ly + 0.010, 0.022), (0.0,      0.16, -1.0), 0.034, 0.038),
    ]
    dmu.add_lofted_tube(bm, leg_rings, cap_start=True, cap_end=True, segments=22)
    dmu.add_deformed_blob(bm, (s * 0.054, ly - 0.002, 0.252), (0.042, 0.046, 0.044), subdivisions=2)

    dmu.add_deformed_blob(bm, (lx, ly + 0.026, 0.020), (0.038, 0.043, 0.022), subdivisions=2)
    for t_off, y_off in ((-0.019, 0.048), (0.0, 0.056), (0.019, 0.048)):
        dmu.add_deformed_blob(bm, (lx + t_off, ly + y_off, 0.017), (0.013, 0.017, 0.015), subdivisions=2)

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
    dmu.decimate_clean_and_uv(obj, target_tris=680)
    dmu.set_object_pivot_world(obj, (lx, ly, 0.240))
    return obj


def build_rear_leg(side_name, side_sign, collection, mats):
    """Athletic Siberian Husky hind leg with clean curved hock & tucked hip dome."""
    obj = dmu.make_empty_mesh_obj(f"rear_leg_{side_name}", collection)
    bm = bmesh.new()
    s = float(side_sign)
    lx = s * 0.068

    leg_rings = [
        ((s * 0.044, -0.156, 0.284), (s * 0.34,  0.08, -1.0), 0.036, 0.046),
        ((s * 0.058, -0.150, 0.248), (s * 0.16,  0.10, -1.0), 0.046, 0.056),
        ((lx,        -0.140, 0.205), (0.0,       0.06, -1.0), 0.046, 0.056),
        ((lx,        -0.136, 0.154), (0.0,      -0.46, -1.0), 0.039, 0.045),
        ((lx,        -0.180, 0.104), (0.0,      -0.24, -1.0), 0.036, 0.040),
        ((lx,        -0.184, 0.056), (0.0,       0.04, -1.0), 0.035, 0.038),
        ((lx,        -0.178, 0.022), (0.0,       0.16, -1.0), 0.034, 0.038),
    ]
    dmu.add_lofted_tube(bm, leg_rings, cap_start=True, cap_end=True, segments=22)
    dmu.add_deformed_blob(bm, (s * 0.058, -0.148, 0.222), (0.048, 0.058, 0.058), (0.18, 0.0, 0.0))

    dmu.add_deformed_blob(bm, (lx, -0.162, 0.020), (0.037, 0.042, 0.022), subdivisions=2)
    for t_off, y_off in ((-0.018, 0.042), (0.0, 0.049), (0.018, 0.042)):
        dmu.add_deformed_blob(bm, (lx + t_off, -0.178 + y_off, 0.017), (0.013, 0.017, 0.015), subdivisions=2)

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
    dmu.decimate_clean_and_uv(obj, target_tris=700)
    dmu.set_object_pivot_world(obj, (lx, -0.155, 0.244))
    return obj


def build_tail(collection, mats):
    """Iconic lush curled Siberian Husky sickle/brush tail curving proudly over the rump!"""
    obj = dmu.make_empty_mesh_obj("tail", collection)
    bm = bmesh.new()

    tail_rings = [
        ((0.0, -0.214, 0.312), (0.0, -0.78,  0.62), 0.026, 0.026),
        ((0.0, -0.254, 0.344), (0.0, -0.62,  0.78), 0.036, 0.040),
        ((0.0, -0.284, 0.390), (0.0, -0.25,  0.96), 0.046, 0.052),
        ((0.0, -0.288, 0.442), (0.0,  0.22,  0.97), 0.048, 0.054),
        ((0.0, -0.264, 0.484), (0.0,  0.68,  0.72), 0.042, 0.046),
        ((0.0, -0.224, 0.500), (0.0,  0.95,  0.22), 0.028, 0.030),
        ((0.0, -0.194, 0.494), (0.0,  0.96, -0.25), 0.015, 0.016),
    ]
    dmu.add_lofted_tube(bm, tail_rings, cap_start=True, cap_end=True, segments=22)

    bm.to_mesh(obj.data)
    bm.free()

    dmu.voxel_fuse_and_smooth(obj, voxel_size=0.0040, smooth_iters=10, smooth_factor=0.48)
    dmu.sculpt_organic_fur(obj, lambda co, no: max(0.25, min(1.0, (co[2] - 0.32) / 0.12)), cell_size=0.024, amplitude=0.0052, seed=2607, polish_iters=2)
    dmu.assign_single_material(obj, mats["coat"])
    dmu.decimate_clean_and_uv(obj, target_tris=720)
    dmu.set_object_pivot_world(obj, (0.0, -0.218, 0.316))
    return obj


# =============================================================================
# 3. Main Entrypoint
# =============================================================================

def main():
    paths = dmu.get_project_paths(BREED_ID)
    bpy.ops.wm.read_factory_settings(use_empty=True)

    char_col = bpy.data.collections.new("Husky_Character")
    studio_col = bpy.data.collections.new("Presentation_Studio")
    bpy.context.scene.collection.children.link(char_col)
    bpy.context.scene.collection.children.link(studio_col)

    collar_rgb = (0.18, 0.46, 0.92)
    collar_img, collar_tex_path = dmu.generate_collar_texture(paths["textures_dir"], collar_rgb, seed=317)
    mats = dmu.create_standard_dog_materials(
        coat_base_rgba=(0.480, 0.530, 0.600, 1.0),
        ear_inner_rgba=(0.865, 0.765, 0.745, 1.0),
        collar_rgba=(collar_rgb[0], collar_rgb[1], collar_rgb[2], 1.0),
        collar_img=collar_img,
        iris_rgba=(0.300, 0.720, 0.960, 1.0),  # Iconic Husky bright ice-blue eyes!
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
        char_col, mats, cx=0.0, cy=0.144, cz=0.388, rx=0.070, ry=0.074, tilt_deg=17.0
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

    coat_part_names = [
        "body", "neck", "head", "ear_left", "ear_right",
        "front_leg_left", "front_leg_right", "rear_leg_left", "rear_leg_right", "tail",
    ]
    coat_img, coat_tex_path = dmu.bake_coat_atlas(
        parts, coat_part_names, "Mat_Coat", husky_coat_color, paths["textures_dir"], (0.480, 0.530, 0.600)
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
