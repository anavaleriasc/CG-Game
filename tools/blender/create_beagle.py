"""
Pega Toto / Fur Away — Procedural 3D Modeling, UV Coat Baking & OpenGL Export
Character: Mel — Stylized Cozy Tricolor Beagle
Compatible with: Blender 3.6 LTS, 4.x, 5.x

Usage (from project root):
    "D:\\Importante\\Estudo\\UFPI\\2026.2\\Computação Gráfica\\blender-3.6.23-windows-x64\\blender-3.6.23-windows-x64\\blender.exe" \
        --background --factory-startup --python-exit-code 1 --python tools/blender/create_beagle.py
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


BREED_ID = "beagle"
DISPLAY_NAME = "Mel (Beagle)"


# =============================================================================
# 1. Analytical 3D Coat Pattern for Tricolor Beagle (Mel)
# =============================================================================

def beagle_coat_color(pts, normals, part_name):
    """
    Smooth anti-aliased Tricolor Beagle markings in normalized world space (Z in [0..0.65]):
    - Warm honey-tan / caramel across head, droopy ears, shoulders, and flanks
    - Iconic rich dark chocolate-black dorsal saddle across back, rump, and tail base
    - Crisp warm snow-cream muzzle, thin forehead blaze, chest bib, belly, 4 white socks,
      and iconic bright white flag-tip on the upright Beagle tail!
    """
    x = pts[:, 0]
    y = pts[:, 1]
    z = pts[:, 2]
    ax = np.abs(x)

    tan = np.array([0.805, 0.520, 0.275], dtype=np.float32)
    deep_tan = np.array([0.700, 0.420, 0.205], dtype=np.float32)
    saddle_dark = np.array([0.195, 0.145, 0.125], dtype=np.float32)
    cream = np.array([0.960, 0.940, 0.890], dtype=np.float32)

    g1 = dmu.hash_noise_3d(pts, 0.045, 511)
    g2 = dmu.hash_noise_3d(pts, 0.018, 619)
    grain = (0.65 * g1 + 0.35 * g2 - 0.50) * 0.045

    base = tan[None, :] * np.ones((len(pts), 1), dtype=np.float32)
    saddle_mask = np.zeros(len(pts), dtype=np.float32)
    white_mask = np.zeros(len(pts), dtype=np.float32)

    if part_name == "body":
        # Classic dark tricolor Beagle saddle smoothly draped across back, upper flanks, and rump
        saddle_y = dmu.smoothstep(0.065, -0.015, y) * dmu.smoothstep(-0.238, -0.175, y)
        saddle_z = dmu.smoothstep(0.245, 0.305, z)
        saddle_mask = saddle_y * saddle_z

        # Crisp white chest bib, collar-ring front, underbelly, and lower flanks
        chest_bib = dmu.smoothstep(0.065, 0.145, y) * dmu.smoothstep(0.115, 0.055, ax) * dmu.smoothstep(0.37, 0.28, z)
        belly = dmu.smoothstep(0.240, 0.190, z)
        rear_under = dmu.smoothstep(-0.185, -0.228, y) * dmu.smoothstep(0.255, 0.210, z)
        white_mask = np.maximum.reduce([chest_bib, belly, rear_under])

    elif part_name == "neck":
        # Classic Beagle white throat, warm honey-tan nape
        white_mask = dmu.smoothstep(0.105, 0.150, y)

    elif part_name == "head":
        # Rich honey-tan head & cheeks; subtle deeper caramel crown
        crown_shade = dmu.smoothstep(0.54, 0.62, z)
        base = tan[None, :] * (1.0 - 0.35 * crown_shade[:, None]) + deep_tan[None, :] * (0.35 * crown_shade[:, None])

        # Snow-cream muzzle, chin, and sweet thin Beagle forehead blaze!
        muzzle_w = dmu.smoothstep(0.245, 0.288, y) * dmu.smoothstep(0.515, 0.472, z)
        chin_w = dmu.smoothstep(0.468, 0.425, z) * dmu.smoothstep(0.175, 0.235, y)
        blaze = (
            dmu.smoothstep(0.215, 0.262, y)
            * dmu.smoothstep(0.024, 0.010, ax)
            * dmu.smoothstep(0.595, 0.545, z)
            * dmu.smoothstep(0.445, 0.485, z)
        )
        white_mask = np.maximum.reduce([muzzle_w, chin_w, blaze])

    elif part_name in ("ear_left", "ear_right"):
        # Warm velvety caramel-tan droopy hound ears + silky-smooth soft peach medial underside!
        tip = dmu.smoothstep(0.46, 0.37, z)
        base = tan[None, :] * (1.0 - 0.42 * tip[:, None]) + deep_tan[None, :] * (0.42 * tip[:, None])
        ear_peach = np.array([0.850, 0.665, 0.545], dtype=np.float32)
        s_ear = -1.0 if part_name == "ear_left" else 1.0
        medial = dmu.smoothstep(0.45, 0.80, -s_ear * normals[:, 0]) * dmu.smoothstep(-0.15, 0.25, normals[:, 1])
        inner_z = dmu.smoothstep(0.375, 0.415, z) * dmu.smoothstep(0.515, 0.475, z)
        inner_y = dmu.smoothstep(0.048, 0.018, np.abs(y - 0.162))
        inner_mask = medial * inner_z * inner_y * 0.72
        base = base * (1.0 - inner_mask[:, None]) + ear_peach[None, :] * inner_mask[:, None]

    elif part_name in ("front_leg_left", "front_leg_right", "rear_leg_left", "rear_leg_right"):
        # Honey-tan upper shoulder/thigh blending cleanly into crisp white Beagle legs/socks!
        sock_z = 0.155 if part_name.startswith("front") else 0.145
        white_mask = dmu.smoothstep(sock_z + 0.042, sock_z - 0.014, z)

    elif part_name == "tail":
        # Iconic Beagle tricolor tail: dark chocolate-black base + BRIGHT WHITE FLAG TIP!
        saddle_mask = dmu.smoothstep(0.425, 0.375, z) * dmu.smoothstep(0.285, 0.325, z)
        white_mask = dmu.smoothstep(0.395, 0.440, z)

    col = base * (1.0 - saddle_mask[:, None]) + saddle_dark[None, :] * saddle_mask[:, None]
    col = col * (1.0 - white_mask[:, None]) + cream[None, :] * white_mask[:, None]
    col += grain[:, None]
    return np.clip(col, 0.0, 1.0)


# =============================================================================
# 2. Modeling the 12 Articulated Parts of Mel (Beagle)
# =============================================================================

def build_body(collection, mats):
    """Sturdy compact Beagle hound torso with rounded chest & clean agile hips."""
    obj = dmu.make_empty_mesh_obj("body", collection)
    bm = bmesh.new()

    body_rings = [
        ((0.0, -0.222, 0.275), (0.0, 1.0,  0.04), 0.072, 0.066),
        ((0.0, -0.172, 0.282), (0.0, 1.0,  0.01), 0.095, 0.084),
        ((0.0, -0.102, 0.278), (0.0, 1.0, -0.01), 0.094, 0.082),
        ((0.0, -0.025, 0.276), (0.0, 1.0,  0.02), 0.090, 0.080),
        ((0.0,  0.060, 0.285), (0.0, 1.0,  0.07), 0.098, 0.090),
        ((0.0,  0.132, 0.294), (0.0, 1.0,  0.11), 0.102, 0.092),
        ((0.0,  0.180, 0.298), (0.0, 1.0,  0.14), 0.074, 0.074),
    ]
    dmu.add_lofted_tube(bm, body_rings, cap_start=True, cap_end=True, segments=28)

    dmu.add_deformed_blob(bm, (0.0, 0.156, 0.272), (0.092, 0.068, 0.078), (0.14, 0.0, 0.0))
    for s in (-1.0, 1.0):
        dmu.add_deformed_blob(bm, (s * 0.060,  0.108, 0.262), (0.056, 0.062, 0.066))
        dmu.add_deformed_blob(bm, (s * 0.058, -0.158, 0.262), (0.066, 0.074, 0.076), (-0.10, 0.0, 0.0))
    dmu.add_deformed_blob(bm, (0.0, 0.130, 0.342), (0.064, 0.066, 0.054), (-0.22, 0.0, 0.0))
    dmu.add_deformed_blob(bm, (0.0, -0.200, 0.304), (0.058, 0.054, 0.048))

    bm.to_mesh(obj.data)
    bm.free()

    dmu.voxel_fuse_and_smooth(obj, voxel_size=0.0052, smooth_iters=14, smooth_factor=0.50)

    # Smooth short-haired Beagle coat (very gentle organic softness)
    dmu.sculpt_organic_fur(obj, lambda co, no: 0.35, cell_size=0.040, amplitude=0.0020, seed=3101, polish_iters=4)
    dmu.assign_single_material(obj, mats["coat"])
    dmu.decimate_clean_and_uv(obj, target_tris=2050)
    dmu.set_object_pivot_world(obj, (0.0, 0.0, 0.0))
    return obj


def build_neck(collection, mats):
    """Smooth sturdy Beagle hound neck."""
    obj = dmu.make_empty_mesh_obj("neck", collection)
    bm = bmesh.new()

    neck_rings = [
        ((0.0, 0.125, 0.310), (0.0, 0.18, 1.0), 0.064, 0.066),
        ((0.0, 0.132, 0.344), (0.0, 0.16, 1.0), 0.058, 0.060),
        ((0.0, 0.139, 0.376), (0.0, 0.14, 1.0), 0.056, 0.058),
        ((0.0, 0.145, 0.408), (0.0, 0.10, 1.0), 0.060, 0.062),
    ]
    dmu.add_lofted_tube(bm, neck_rings, cap_start=True, cap_end=True, segments=22)
    bm.to_mesh(obj.data)
    bm.free()

    dmu.voxel_fuse_and_smooth(obj, voxel_size=0.0060, smooth_iters=8, smooth_factor=0.50)
    dmu.assign_single_material(obj, mats["coat"])
    dmu.decimate_clean_and_uv(obj, target_tris=320)
    dmu.set_object_pivot_world(obj, (0.0, 0.132, 0.336))
    return obj


def build_head(collection, mats):
    """
    Adorable curious Tricolor Beagle hound head:
    - Sits cozily close above the emerald collar (no tall giraffe neck!)
    - Smooth gently domed skull + charming rounded sniffing muzzle
    - Big warm soulful glossy dark eyes + black button nose + cheerful friendly smile
    """
    head_obj = dmu.make_empty_mesh_obj("head", collection)
    bm = bmesh.new()

    # Lowered ~0.028 m so chin nestles warmly right above the emerald collar!
    dmu.add_deformed_blob(bm, (0.0, 0.156, 0.492), (0.114, 0.116, 0.106), subdivisions=3)
    dmu.add_deformed_blob(bm, (0.0, 0.150, 0.542), (0.098, 0.100, 0.074), subdivisions=3)

    # Soft rounded Beagle cheeks & gentle curious brows
    for s in (-1.0, 1.0):
        dmu.add_deformed_blob(bm, (s * 0.060, 0.210, 0.458), (0.066, 0.064, 0.054), (0.0, 0.0, s * 0.14))
        dmu.add_deformed_blob(bm, (s * 0.050, 0.246, 0.534), (0.030, 0.024, 0.014), (0.04, s * 0.08, 0.0))

    # Charming rounded sniffing Beagle muzzle
    muzzle_rings = [
        ((0.0, 0.214, 0.466), (0.0, 1.0, -0.05), 0.074, 0.058),
        ((0.0, 0.268, 0.460), (0.0, 1.0, -0.03), 0.060, 0.048),
        ((0.0, 0.312, 0.458), (0.0, 1.0,  0.00), 0.046, 0.038),
    ]
    dmu.add_lofted_tube(bm, muzzle_rings, cap_start=True, cap_end=True, segments=24)
    dmu.add_deformed_blob(bm, (0.0, 0.296, 0.464), (0.052, 0.040, 0.036))
    dmu.add_deformed_blob(bm, (0.0, 0.278, 0.428), (0.044, 0.038, 0.025))

    # Full back-of-head volume
    dmu.add_deformed_blob(bm, (0.0, 0.084, 0.498), (0.094, 0.068, 0.080))

    bm.to_mesh(head_obj.data)
    bm.free()

    dmu.voxel_fuse_and_smooth(head_obj, voxel_size=0.0044, smooth_iters=14, smooth_factor=0.50)

    # Gentle eye sockets
    mesh = head_obj.data
    co_arr = np.empty(len(mesh.vertices) * 3, dtype=np.float32)
    mesh.vertices.foreach_get("co", co_arr)
    co_arr = co_arr.reshape((-1, 3))
    for s in (-1.0, 1.0):
        sc = np.array([s * 0.051, 0.258, 0.500], dtype=np.float32)
        d = np.linalg.norm(co_arr - sc, axis=-1)
        w = np.clip(1.0 - d / 0.040, 0.0, 1.0)
        w = w * w * (3.0 - 2.0 * w)
        co_arr[:, 1] -= w * 0.012
    mesh.vertices.foreach_set("co", np.ascontiguousarray(co_arr, dtype=np.float32).ravel())
    mesh.update()

    dmu.assign_single_material(head_obj, mats["coat"])
    dmu.decimate_clean_and_uv(head_obj, target_tris=2050)

    dmu.add_facial_features(
        head_obj,
        collection,
        mats,
        eye_cfg={"x": 0.051, "y": 0.258, "z": 0.500, "radii": (0.0260, 0.0200, 0.0280), "yaw": 0.22},
        nose_cfg={"center": (0.0, 0.338, 0.474), "radii": (0.0235, 0.0165, 0.0155)},
        smile_cfg={"y": 0.344, "z_top": 0.463, "z_mid": 0.446, "half_width": 0.050},
        use_iris=False,
    )

    dmu.set_object_pivot_world(head_obj, (0.0, 0.148, 0.414))
    return head_obj


def build_ear(side_name, side_sign, collection, mats):
    """
    Signature LONG, PLUSH, VELVETY DROOPY BEAGLE EARS!
    - Fuller soft rounded ear lobes hugging gently beside the cheeks & collar
    - Unified Mat_Coat so soft peach inner face bakes seamlessly (ZERO rectangular seam!)
    """
    obj = dmu.make_empty_mesh_obj(f"ear_{side_name}", collection)
    bm = bmesh.new()
    s = float(side_sign)

    ear_rings = [
        ((s * 0.098, 0.152, 0.518), (s * 0.32,  0.04, -1.0), 0.030, 0.052),
        ((s * 0.122, 0.156, 0.472), (s * 0.18,  0.06, -1.0), 0.032, 0.066),
        ((s * 0.132, 0.162, 0.422), (s * 0.08,  0.06, -1.0), 0.030, 0.072),
        ((s * 0.134, 0.168, 0.376), (s * 0.00,  0.04, -1.0), 0.026, 0.062),
        ((s * 0.130, 0.170, 0.348), (s * -0.08, 0.02, -1.0), 0.020, 0.042),
    ]
    dmu.add_lofted_tube(bm, ear_rings, cap_start=True, cap_end=True, segments=24)
    dmu.add_deformed_blob(bm, (s * 0.132, 0.170, 0.352), (0.025, 0.048, 0.026), subdivisions=2)

    bm.to_mesh(obj.data)
    bm.free()

    dmu.voxel_fuse_and_smooth(obj, voxel_size=0.0040, smooth_iters=12, smooth_factor=0.50)

    dmu.assign_single_material(obj, mats["coat"])
    dmu.decimate_clean_and_uv(obj, target_tris=700)
    dmu.set_object_pivot_world(obj, (s * 0.102, 0.152, 0.516))
    return obj


def build_front_leg(side_name, side_sign, collection, mats):
    """Sturdy agile Beagle hound front leg with seamless tucked shoulder dome & 3-toed paw."""
    obj = dmu.make_empty_mesh_obj(f"front_leg_{side_name}", collection)
    bm = bmesh.new()
    s = float(side_sign)
    lx = s * 0.064
    ly = 0.115

    leg_rings = [
        ((s * 0.044, ly - 0.002, 0.268), (s * 0.30, 0.04, -1.0), 0.032, 0.038),
        ((s * 0.056, ly - 0.002, 0.238), (s * 0.14, 0.02, -1.0), 0.042, 0.046),
        ((lx,        ly - 0.002, 0.198), (0.0,      0.01, -1.0), 0.040, 0.043),
        ((lx,        ly - 0.004, 0.142), (0.0,      0.00, -1.0), 0.037, 0.040),
        ((lx,        ly - 0.002, 0.088), (0.0,      0.00, -1.0), 0.035, 0.038),
        ((lx,        ly + 0.002, 0.046), (0.0,      0.04, -1.0), 0.033, 0.036),
        ((lx,        ly + 0.010, 0.022), (0.0,      0.16, -1.0), 0.034, 0.038),
    ]
    dmu.add_lofted_tube(bm, leg_rings, cap_start=True, cap_end=True, segments=22)
    dmu.add_deformed_blob(bm, (s * 0.054, ly - 0.002, 0.244), (0.042, 0.046, 0.044), subdivisions=2)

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
    dmu.decimate_clean_and_uv(obj, target_tris=660)
    dmu.set_object_pivot_world(obj, (lx, ly, 0.232))
    return obj


def build_rear_leg(side_name, side_sign, collection, mats):
    """Sturdy agile Beagle hound hind leg with tucked hip dome & 3-toed paw."""
    obj = dmu.make_empty_mesh_obj(f"rear_leg_{side_name}", collection)
    bm = bmesh.new()
    s = float(side_sign)
    lx = s * 0.068

    leg_rings = [
        ((s * 0.044, -0.152, 0.274), (s * 0.34,  0.08, -1.0), 0.036, 0.046),
        ((s * 0.058, -0.146, 0.240), (s * 0.16,  0.10, -1.0), 0.046, 0.056),
        ((lx,        -0.138, 0.198), (0.0,       0.06, -1.0), 0.046, 0.056),
        ((lx,        -0.134, 0.150), (0.0,      -0.45, -1.0), 0.039, 0.045),
        ((lx,        -0.176, 0.102), (0.0,      -0.24, -1.0), 0.036, 0.040),
        ((lx,        -0.180, 0.054), (0.0,       0.04, -1.0), 0.035, 0.038),
        ((lx,        -0.174, 0.022), (0.0,       0.16, -1.0), 0.034, 0.038),
    ]
    dmu.add_lofted_tube(bm, leg_rings, cap_start=True, cap_end=True, segments=22)
    dmu.add_deformed_blob(bm, (s * 0.058, -0.146, 0.214), (0.048, 0.058, 0.058), (0.18, 0.0, 0.0))

    dmu.add_deformed_blob(bm, (lx, -0.158, 0.020), (0.037, 0.042, 0.022), subdivisions=2)
    for t_off, y_off in ((-0.018, 0.042), (0.0, 0.049), (0.018, 0.042)):
        dmu.add_deformed_blob(bm, (lx + t_off, -0.174 + y_off, 0.017), (0.013, 0.017, 0.015), subdivisions=2)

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
    dmu.decimate_clean_and_uv(obj, target_tris=680)
    dmu.set_object_pivot_world(obj, (lx, -0.152, 0.236))
    return obj


def build_tail(collection, mats):
    """Iconic jaunty upright Beagle 'flag' tail (dark base + bright crisp white tip!)."""
    obj = dmu.make_empty_mesh_obj("tail", collection)
    bm = bmesh.new()

    tail_rings = [
        ((0.0, -0.212, 0.302), (0.0, -0.72, 0.68), 0.024, 0.024),
        ((0.0, -0.246, 0.336), (0.0, -0.50, 0.86), 0.026, 0.026),
        ((0.0, -0.270, 0.382), (0.0, -0.24, 0.97), 0.027, 0.027),
        ((0.0, -0.278, 0.432), (0.0,  0.02, 1.00), 0.025, 0.025),
        ((0.0, -0.272, 0.474), (0.0,  0.24, 0.97), 0.019, 0.019),
    ]
    dmu.add_lofted_tube(bm, tail_rings, cap_start=True, cap_end=True, segments=20)
    dmu.add_deformed_blob(bm, (0.0, -0.270, 0.482), (0.018, 0.019, 0.018), subdivisions=2)

    bm.to_mesh(obj.data)
    bm.free()

    dmu.voxel_fuse_and_smooth(obj, voxel_size=0.0036, smooth_iters=10, smooth_factor=0.48)
    dmu.assign_single_material(obj, mats["coat"])
    dmu.decimate_clean_and_uv(obj, target_tris=520)
    dmu.set_object_pivot_world(obj, (0.0, -0.215, 0.306))
    return obj


# =============================================================================
# 3. Main Entrypoint
# =============================================================================

def main():
    paths = dmu.get_project_paths(BREED_ID)
    bpy.ops.wm.read_factory_settings(use_empty=True)

    char_col = bpy.data.collections.new("Beagle_Character")
    studio_col = bpy.data.collections.new("Presentation_Studio")
    bpy.context.scene.collection.children.link(char_col)
    bpy.context.scene.collection.children.link(studio_col)

    collar_rgb = (0.16, 0.72, 0.46)
    collar_img, collar_tex_path = dmu.generate_collar_texture(paths["textures_dir"], collar_rgb, seed=419)
    mats = dmu.create_standard_dog_materials(
        coat_base_rgba=(0.805, 0.520, 0.275, 1.0),
        ear_inner_rgba=(0.855, 0.675, 0.560, 1.0),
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
        char_col, mats, cx=0.0, cy=0.138, cz=0.372, rx=0.068, ry=0.072, tilt_deg=17.0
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
        parts, coat_part_names, "Mat_Coat", beagle_coat_color, paths["textures_dir"], (0.805, 0.520, 0.275)
    )
    dmu.attach_image_to_coat_material(mats["coat"], coat_img, ao_strength=0.44)

    dmu.setup_studio_scene(studio_col)
    cams = dmu.create_review_cameras(studio_col)

    bpy.ops.wm.save_as_mainfile(filepath=paths["blend_output"])
    dmu.render_all_review_sheets(parts, cams, paths["review_dir"], upright_ears=False)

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
