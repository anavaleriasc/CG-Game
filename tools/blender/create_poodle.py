"""
Pega Toto — Procedural 3D Modeling, Rigging/Pivots, Studio Render & OpenGL Export
Character: Stylized Cozy Toy Poodle Protagonist (Iteration 3 — Seamless Joints, Velvety Matte Fur & Full MTL map_Kd)
Reference: docs/concepts/toy_poodle_turnaround.png
Tested on: Blender 3.6.23 LTS & Blender 5.3.0 (compatible with Blender 3.6 / 4.x / 5.x)

Usage (from project root):
    "D:\\Importante\\Estudo\\UFPI\\2026.2\\Computação Gráfica\\blender-3.6.23-windows-x64\\blender-3.6.23-windows-x64\\blender.exe" \
        --background --factory-startup --python-exit-code 1 --python tools/blender/create_poodle.py
"""

import json
import math
import os

import bmesh
import bpy
import numpy as np
from mathutils import Euler, Matrix, Vector


# =============================================================================
# 1. Paths & Canonical Game Dimensions
# =============================================================================

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
PROJECT_ROOT = os.path.abspath(os.path.join(SCRIPT_DIR, "..", ".."))

BLEND_OUTPUT_PATH = os.path.join(PROJECT_ROOT, "assets", "source", "poodle", "poodle.blend")
EXPORT_ROOT = os.path.join(PROJECT_ROOT, "assets", "models", "characters", "poodle")
PARTS_EXPORT_DIR = os.path.join(EXPORT_ROOT, "parts")
TEXTURES_EXPORT_DIR = os.path.join(EXPORT_ROOT, "textures")
REVIEW_RENDER_DIR = os.path.join(PROJECT_ROOT, "docs", "concepts", "poodle_model_review")

# Canonical physical dimensions of Pega Toto (src/core/GameConfig.h)
# Blender axes: +X right, +Y forward (nose), +Z up (paws at Z=0, crown at Z=0.650)
# OpenGL export (forward_axis='NEGATIVE_Z', up_axis='Y'): +X right, +Y up, -Z forward
TARGET_STANDING_HEIGHT = 0.650


def ensure_dirs():
    for d in (
        os.path.dirname(BLEND_OUTPUT_PATH),
        EXPORT_ROOT,
        PARTS_EXPORT_DIR,
        TEXTURES_EXPORT_DIR,
        REVIEW_RENDER_DIR,
    ):
        os.makedirs(d, exist_ok=True)


def blender_to_opengl_vec(v):
    """Exact mapping matching wm.obj_export(forward_axis='NEGATIVE_Z', up_axis='Y')."""
    return [round(float(v[0]), 6), round(float(v[2]), 6), round(float(-v[1]), 6)]


# =============================================================================
# 2. Procedural Diffuse Texture Generation (Baked PNGs for Blender & OpenGL)
# =============================================================================

def _hash_grid_noise_2d(u, v, freq, seed):
    """Smooth tileable 2D value noise (NumPy 2.x uint32-safe)."""
    x = u * freq
    y = v * freq
    ix = np.floor(x).astype(np.int32)
    iy = np.floor(y).astype(np.int32)
    fx = (x - ix).astype(np.float32)
    fy = (y - iy).astype(np.float32)
    sx = fx * fx * (3.0 - 2.0 * fx)
    sy = fy * fy * (3.0 - 2.0 * fy)

    s_u32 = np.uint32((seed * 1442695041) & 0xFFFFFFFF)

    def h(a, b):
        aa = (a % int(freq)).astype(np.uint32)
        bb = (b % int(freq)).astype(np.uint32)
        n = (aa * np.uint32(374761393) + bb * np.uint32(668265263) + s_u32)
        n = (n ^ (n >> np.uint32(13))) * np.uint32(1274126177)
        n = n ^ (n >> np.uint32(16))
        return (n & np.uint32(0xFFFF)).astype(np.float32) / np.float32(65535.0)

    n00 = h(ix, iy)
    n10 = h(ix + 1, iy)
    n01 = h(ix, iy + 1)
    n11 = h(ix + 1, iy + 1)
    nx0 = n00 * (np.float32(1.0) - sx) + n10 * sx
    nx1 = n01 * (np.float32(1.0) - sx) + n11 * sx
    return (nx0 * (np.float32(1.0) - sy) + nx1 * sy).astype(np.float32)


def _save_rgb_bmp24(filepath, rgba_float):
    """Save HxWx4 float32 [0..1] array as an uncompressed bottom-up 24-bit BMP for OpenGL 1.1 loadBmp24."""
    import struct
    h, w, _ = rgba_float.shape
    rgb = np.clip(np.round(rgba_float[:, :, :3] * 255.0), 0, 255).astype(np.uint8)
    bgr = rgb[:, :, ::-1]
    row_pad = (4 - (w * 3) % 4) % 4
    row_stride = w * 3 + row_pad
    pixel_bytes = row_stride * h
    file_size = 54 + pixel_bytes
    header = struct.pack(
        "<2sIHHI",
        b"BM", file_size, 0, 0, 54
    ) + struct.pack(
        "<IiiHHIIiiII",
        40, w, h, 1, 24, 0, pixel_bytes, 2835, 2835, 0, 0
    )
    with open(filepath, "wb") as f:
        f.write(header)
        pad_bytes = b"\x00" * row_pad
        for y in range(h):
            f.write(bgr[y].tobytes())
            if row_pad:
                f.write(pad_bytes)


def _save_rgba_png(filepath, rgba_float):
    """Save HxWx4 float32 [0..1] array as an sRGB PNG (and sibling BMP for OpenGL 1.1) using Blender's Image API."""
    h, w, _ = rgba_float.shape
    arr32 = np.ascontiguousarray(rgba_float, dtype=np.float32)
    img = bpy.data.images.new(os.path.basename(filepath), width=w, height=h, alpha=True)
    img.colorspace_settings.name = "sRGB"
    img.pixels.foreach_set(arr32.ravel())
    img.filepath_raw = filepath
    img.file_format = "PNG"
    img.save()
    img.reload()
    if filepath.lower().endswith(".png") and os.path.dirname(filepath) == TEXTURES_EXPORT_DIR:
        _save_rgb_bmp24(filepath[:-4] + ".bmp", arr32)
    return img


def generate_baked_textures():
    """
    Generate warm cozy Base Color PNG textures (512x512) matching toy_poodle_turnaround.png:
    - fur_primary_diffuse.png: warm soft cream-ivory (not stark white!) with gentle curl micro-shading
    - fur_secondary_diffuse.png: warm champagne-biscuit cream for droopy poodle ears
    - collar_diffuse.png: rich cozy crimson leather strap
    """
    size = 512
    lin = np.linspace(0.0, 1.0, size, endpoint=False, dtype=np.float32)
    u, v = np.meshgrid(lin, lin)

    # 1. Primary soft warm cream fur (#EDE5D6 .. #F8F3EA) — luminous cozy ivory matching turnaround
    n1 = _hash_grid_noise_2d(u, v, 10, 11)
    n2 = _hash_grid_noise_2d(u, v, 24, 29)
    n3 = _hash_grid_noise_2d(u, v, 48, 53)
    curl_tone = np.float32(0.55) * n1 + np.float32(0.30) * n2 + np.float32(0.15) * n3
    r = np.clip(np.float32(0.905) + np.float32(0.065) * curl_tone, 0.0, 1.0)
    g = np.clip(np.float32(0.865) + np.float32(0.070) * curl_tone, 0.0, 1.0)
    b = np.clip(np.float32(0.790) + np.float32(0.080) * curl_tone, 0.0, 1.0)
    a = np.ones_like(r)
    fur_primary_path = os.path.join(TEXTURES_EXPORT_DIR, "fur_primary_diffuse.png")
    img_fur_primary = _save_rgba_png(fur_primary_path, np.stack([r, g, b, a], axis=-1))

    # 2. Secondary warm biscuit-champagne fur (#DEC4A2 .. #EEDAC0) for droopy ears
    m1 = _hash_grid_noise_2d(u, v, 12, 71)
    m2 = _hash_grid_noise_2d(u, v, 28, 97)
    warm_tone = np.float32(0.60) * m1 + np.float32(0.40) * m2
    r2 = np.clip(np.float32(0.850) + np.float32(0.080) * warm_tone, 0.0, 1.0)
    g2 = np.clip(np.float32(0.735) + np.float32(0.085) * warm_tone, 0.0, 1.0)
    b2 = np.clip(np.float32(0.590) + np.float32(0.085) * warm_tone, 0.0, 1.0)
    fur_secondary_path = os.path.join(TEXTURES_EXPORT_DIR, "fur_secondary_diffuse.png")
    img_fur_secondary = _save_rgba_png(fur_secondary_path, np.stack([r2, g2, b2, a], axis=-1))

    # 3. Collar cozy rose-pink leather texture (Bela)
    c1 = _hash_grid_noise_2d(u, v, 32, 131)
    rc = np.clip(np.float32(0.88) + np.float32(0.08) * c1, 0.0, 1.0)
    gc = np.clip(np.float32(0.32) + np.float32(0.08) * c1, 0.0, 1.0)
    bc = np.clip(np.float32(0.58) + np.float32(0.08) * c1, 0.0, 1.0)
    collar_path = os.path.join(TEXTURES_EXPORT_DIR, "collar_diffuse.png")
    img_collar = _save_rgba_png(collar_path, np.stack([rc, gc, bc, a], axis=-1))

    return {
        "fur_primary": (img_fur_primary, fur_primary_path),
        "fur_secondary": (img_fur_secondary, fur_secondary_path),
        "collar": (img_collar, collar_path),
    }


# =============================================================================
# 3. Materials (8 Clean Materials with Soft AO Curl Shading + OBJ/MTL Support)
# =============================================================================

def _make_material(name, base_rgba, roughness=0.84, metallic=0.0, coat=0.0, specular=None, image=None, ao_strength=0.0):
    mat = bpy.data.materials.new(name=name)
    if not getattr(mat, "node_tree", None):
        mat.use_nodes = True
    nt = mat.node_tree
    bsdf = next(n for n in nt.nodes if n.type == "BSDF_PRINCIPLED")
    bsdf.inputs["Base Color"].default_value = base_rgba
    bsdf.inputs["Roughness"].default_value = roughness
    bsdf.inputs["Metallic"].default_value = metallic
    spec_val = specular if specular is not None else (0.07 if roughness > 0.75 else 0.55)
    if "Specular IOR Level" in bsdf.inputs:
        bsdf.inputs["Specular IOR Level"].default_value = spec_val
    elif "Specular" in bsdf.inputs:
        bsdf.inputs["Specular"].default_value = spec_val
    if coat > 0.0:
        if "Coat Weight" in bsdf.inputs:
            bsdf.inputs["Coat Weight"].default_value = coat
            bsdf.inputs["Coat Roughness"].default_value = 0.05
        elif "Clearcoat" in bsdf.inputs:
            bsdf.inputs["Clearcoat"].default_value = coat
            bsdf.inputs["Clearcoat Roughness"].default_value = 0.05
    if roughness > 0.8 and metallic == 0.0:
        if "Sheen Weight" in bsdf.inputs:
            bsdf.inputs["Sheen Weight"].default_value = 0.34
            bsdf.inputs["Sheen Roughness"].default_value = 0.72
        elif "Sheen" in bsdf.inputs:
            bsdf.inputs["Sheen"].default_value = 0.34

    color_source = None
    if image is not None:
        tex_node = nt.nodes.new("ShaderNodeTexImage")
        tex_node.name = "DiffuseImageTex"
        tex_node.image = image
        tex_node.location = (-620, 260)
        color_source = tex_node.outputs["Color"]

    # Soft warm Ambient Occlusion multiplies gently into sculpted curl creases in EEVEE.
    # Right before OBJ/MTL export we temporarily wire DiffuseImageTex directly to Base Color so
    # wm.obj_export emits exact relative map_Kd paths, then restore this AO multiply graph!
    if ao_strength > 0.0 and color_source is not None:
        ao = nt.nodes.new("ShaderNodeAmbientOcclusion")
        ao.name = "CurlAO"
        ao.samples = 16
        ao.inputs["Distance"].default_value = 0.052
        ao.location = (-620, -40)

        ramp = nt.nodes.new("ShaderNodeMix")
        ramp.name = "CurlAOTint"
        ramp.data_type = "RGBA"
        ramp.inputs[6].default_value = (0.76, 0.66, 0.55, 1.0)  # warm caramel crevice
        ramp.inputs[7].default_value = (1.00, 1.00, 1.00, 1.0)  # soft sunlit crown
        ramp.location = (-400, -40)
        nt.links.new(ao.outputs["AO"], ramp.inputs[0])

        mix_ao = nt.nodes.new("ShaderNodeMix")
        mix_ao.name = "CurlAOMultiply"
        mix_ao.data_type = "RGBA"
        mix_ao.blend_type = "MULTIPLY"
        mix_ao.inputs[0].default_value = ao_strength
        mix_ao.location = (-180, 180)
        nt.links.new(color_source, mix_ao.inputs[6])
        nt.links.new(ramp.outputs[2], mix_ao.inputs[7])
        nt.links.new(mix_ao.outputs[2], bsdf.inputs["Base Color"])
    elif color_source is not None:
        nt.links.new(color_source, bsdf.inputs["Base Color"])

    mat.diffuse_color = base_rgba
    return mat


def _set_materials_direct_tex_for_mtl_export(mats, direct_mode):
    """
    When direct_mode=True, connect DiffuseImageTex directly to Principled BSDF Base Color
    so Blender 5.3's wm.obj_export emits valid relative `map_Kd` lines in every `.mtl`.
    When direct_mode=False, restore the CurlAOMultiply node for rich Blender/EEVEE shading.
    """
    for mat in mats.values():
        nt = getattr(mat, "node_tree", None)
        if nt is None:
            continue
        bsdf = next((n for n in nt.nodes if n.type == "BSDF_PRINCIPLED"), None)
        tex = nt.nodes.get("DiffuseImageTex")
        mix_ao = nt.nodes.get("CurlAOMultiply")
        if bsdf is None or tex is None or mix_ao is None:
            continue
        bc_in = bsdf.inputs["Base Color"]
        for lnk in list(bc_in.links):
            nt.links.remove(lnk)
        if direct_mode:
            nt.links.new(tex.outputs["Color"], bc_in)
        else:
            nt.links.new(mix_ao.outputs[2], bc_in)


def create_materials(textures):
    return {
        "fur_primary": _make_material(
            "Mat_Fur_Primary",
            (0.935, 0.895, 0.825, 1.0),
            roughness=0.95,
            metallic=0.0,
            specular=0.07,
            image=textures["fur_primary"][0],
            ao_strength=0.58,
        ),
        "fur_secondary": _make_material(
            "Mat_Fur_Secondary",
            (0.880, 0.770, 0.625, 1.0),
            roughness=0.95,
            metallic=0.0,
            specular=0.07,
            image=textures["fur_secondary"][0],
            ao_strength=0.55,
        ),
        "ear_inner": _make_material(
            "Mat_Ear_Inner",
            (0.835, 0.675, 0.560, 1.0),
            roughness=0.94,
            metallic=0.0,
            specular=0.08,
        ),
        "eyes": _make_material(
            "Mat_Eyes",
            (0.032, 0.018, 0.014, 1.0),
            roughness=0.05,
            metallic=0.0,
            coat=1.0,
            specular=0.65,
        ),
        "nose": _make_material(
            "Mat_Nose",
            (0.068, 0.044, 0.036, 1.0),
            roughness=0.18,
            metallic=0.0,
            coat=0.55,
            specular=0.55,
        ),
        "mouth": _make_material(
            "Mat_Mouth",
            (0.145, 0.088, 0.068, 1.0),
            roughness=0.70,
            metallic=0.0,
            specular=0.12,
        ),
        "collar": _make_material(
            "Mat_Collar",
            (0.920, 0.360, 0.620, 1.0),
            roughness=0.42,
            metallic=0.0,
            coat=0.16,
            specular=0.40,
            image=textures["collar"][0],
            ao_strength=0.22,
        ),
        "tag_gold": _make_material(
            "Mat_Tag_Gold",
            (0.950, 0.720, 0.160, 1.0),
            roughness=0.20,
            metallic=0.88,
            coat=0.25,
            specular=0.65,
        ),
    }


# =============================================================================
# 4. Sculpted Organic Geometry Utilities (Lofting, Voxel Remesh, Curl Sculpting)
# =============================================================================

def _make_empty_mesh_obj(name, collection):
    mesh = bpy.data.meshes.new(name)
    obj = bpy.data.objects.new(name, mesh)
    collection.objects.link(obj)
    return obj


def _add_lofted_tube_to_bmesh(bm, rings, cap_start=True, cap_end=True, segments=24):
    """Create a smooth organic closed-loft volume along elliptical cross-sections."""
    ring_verts = []
    for center, tangent, r_x, r_perp in rings:
        c = Vector(center)
        t = Vector(tangent).normalized()
        world_x = Vector((1.0, 0.0, 0.0))
        if abs(t.dot(world_x)) > 0.92:
            world_x = Vector((0.0, 1.0, 0.0))
        perp = t.cross(world_x).normalized()
        side = perp.cross(t).normalized()

        verts = []
        for i in range(segments):
            ang = 2.0 * math.pi * i / segments
            offset = side * (math.cos(ang) * r_x) + perp * (math.sin(ang) * r_perp)
            verts.append(bm.verts.new(c + offset))
        ring_verts.append(verts)

    for r_idx in range(len(ring_verts) - 1):
        r0 = ring_verts[r_idx]
        r1 = ring_verts[r_idx + 1]
        for i in range(segments):
            j = (i + 1) % segments
            bm.faces.new((r0[i], r0[j], r1[j], r1[i]))

    if cap_start and len(ring_verts) > 0:
        c0 = Vector(rings[0][0]) - Vector(rings[0][1]).normalized() * (0.45 * min(rings[0][2], rings[0][3]))
        v_cap = bm.verts.new(c0)
        r0 = ring_verts[0]
        for i in range(segments):
            j = (i + 1) % segments
            bm.faces.new((r0[j], r0[i], v_cap))

    if cap_end and len(ring_verts) > 0:
        cn = Vector(rings[-1][0]) + Vector(rings[-1][1]).normalized() * (0.45 * min(rings[-1][2], rings[-1][3]))
        v_cap = bm.verts.new(cn)
        rn = ring_verts[-1]
        for i in range(segments):
            j = (i + 1) % segments
            bm.faces.new((rn[i], rn[j], v_cap))


def _add_deformed_blob(bm, center, radii, rot_euler=(0.0, 0.0, 0.0), subdivisions=3):
    """Add an organic sculpted guide volume to be fused by localized Voxel Remesh."""
    ret = bmesh.ops.create_icosphere(bm, subdivisions=subdivisions, radius=1.0)
    verts = ret["verts"]
    rot_m = Euler(rot_euler, "XYZ").to_matrix().to_4x4()
    scale_m = Matrix.Diagonal((radii[0], radii[1], radii[2], 1.0))
    trans_m = Matrix.Translation(Vector(center))
    bmesh.ops.transform(bm, matrix=trans_m @ rot_m @ scale_m, verts=verts)
    return verts


def _select_only(obj):
    bpy.ops.object.select_all(action="DESELECT")
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj


def _apply_all_modifiers(obj):
    _select_only(obj)
    for mod in list(obj.modifiers):
        bpy.ops.object.modifier_apply(modifier=mod.name)


def _voxel_fuse_and_smooth(obj, voxel_size=0.0044, smooth_iters=14, smooth_factor=0.50):
    """
    Fuse guide volumes of ONE single articulated part into a seamless continuous watertight mesh
    using localized Voxel Remesh + organic smoothing (NEVER global across parts).
    """
    _select_only(obj)
    remesh = obj.modifiers.new(name="LocalVoxelRemesh", type="REMESH")
    remesh.mode = "VOXEL"
    remesh.voxel_size = voxel_size
    remesh.use_smooth_shade = True

    smooth = obj.modifiers.new(name="OrganicSmooth", type="SMOOTH")
    smooth.factor = smooth_factor
    smooth.iterations = smooth_iters
    _apply_all_modifiers(obj)


def _sculpt_poodle_curls(obj, mask_fn, cell_size=0.024, amplitude=0.0085, seed=42, octaves=2, polish_iters=2):
    """
    Sculpt plump rounded outward poodle-curl puffs with crisp cozy valleys onto the remeshed mesh
    using multi-octave 3D Worley cellular domes, masked cleanly by `mask_fn(co, no) -> float [0..1]`.
    """
    mesh = obj.data
    n_verts = len(mesh.vertices)
    if n_verts == 0:
        return

    coords = np.empty(n_verts * 3, dtype=np.float32)
    normals = np.empty(n_verts * 3, dtype=np.float32)
    mesh.vertices.foreach_get("co", coords)
    mesh.vertices.foreach_get("normal", normals)
    coords = coords.reshape((-1, 3))
    normals = normals.reshape((-1, 3))

    masks = np.array(
        [max(0.0, min(1.0, float(mask_fn(coords[i], normals[i])))) for i in range(n_verts)],
        dtype=np.float32,
    )
    active = masks > 1e-4
    if not np.any(active):
        return

    pts = coords[active]
    disp = np.zeros(pts.shape[0], dtype=np.float32)

    for oct_i in range(octaves):
        scale = cell_size / (1.0 + 0.62 * oct_i)
        weight = 0.74 if oct_i == 0 else 0.26
        scaled = pts / scale
        base_cell = np.floor(scaled).astype(np.int32)
        min_d2 = np.full(pts.shape[0], 10.0, dtype=np.float32)
        seed_u32 = np.uint32(((seed + oct_i * 31) * 2654435761) & 0xFFFFFFFF)

        for dx in (-1, 0, 1):
            for dy in (-1, 0, 1):
                for dz in (-1, 0, 1):
                    c = base_cell + np.array([dx, dy, dz], dtype=np.int32)
                    cx_u = np.bitwise_and(c[:, 0].astype(np.int64), 0xFFFFFFFF).astype(np.uint32)
                    cy_u = np.bitwise_and(c[:, 1].astype(np.int64), 0xFFFFFFFF).astype(np.uint32)
                    cz_u = np.bitwise_and(c[:, 2].astype(np.int64), 0xFFFFFFFF).astype(np.uint32)
                    h1 = ((cx_u * np.uint32(73856093))
                          ^ (cy_u * np.uint32(19349663))
                          ^ (cz_u * np.uint32(83492791))
                          ^ seed_u32)
                    jx = ((h1 & np.uint32(0x3FF)).astype(np.float32) / np.float32(1023.0)) * np.float32(0.70) + np.float32(0.15)
                    jy = (((h1 >> np.uint32(10)) & np.uint32(0x3FF)).astype(np.float32) / np.float32(1023.0)) * np.float32(0.70) + np.float32(0.15)
                    jz = (((h1 >> np.uint32(20)) & np.uint32(0x3FF)).astype(np.float32) / np.float32(1023.0)) * np.float32(0.70) + np.float32(0.15)
                    feat = c.astype(np.float32) + np.stack([jx, jy, jz], axis=-1)
                    d2 = np.sum((scaled - feat) ** 2, axis=-1)
                    min_d2 = np.minimum(min_d2, d2)

        d = np.sqrt(np.clip(min_d2, 0.0, 2.0))
        puff = np.clip(1.0 - d * 1.15, 0.0, 1.0)
        puff = np.power(puff, 0.55)  # plump sculpted poodle curl dome with defined valley
        disp += weight * (puff - 0.34)

    coords[active] += normals[active] * (disp * masks[active] * amplitude)[:, None]
    mesh.vertices.foreach_set("co", np.ascontiguousarray(coords, dtype=np.float32).ravel())
    mesh.update()

    if polish_iters > 0:
        _select_only(obj)
        pol = obj.modifiers.new(name="CurlPolish", type="SMOOTH")
        pol.factor = 0.32
        pol.iterations = polish_iters
        _apply_all_modifiers(obj)


def _decimate_clean_and_uv(obj, target_tris):
    """Optimize mesh to target triangle budget, clean degenerates, smooth shade & unwrap UVs."""
    _select_only(obj)

    bm = bmesh.new()
    bm.from_mesh(obj.data)
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=0.00025)
    bmesh.ops.triangulate(bm, faces=bm.faces)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(obj.data)
    bm.free()

    cur_tris = len(obj.data.polygons)
    if target_tris > 0 and cur_tris > target_tris:
        ratio = max(0.04, min(1.0, float(target_tris) / float(cur_tris)))
        dec = obj.modifiers.new(name="OptimizeBudget", type="DECIMATE")
        dec.decimate_type = "COLLAPSE"
        dec.ratio = ratio
        dec.use_collapse_triangulate = True
        _apply_all_modifiers(obj)

    bm = bmesh.new()
    bm.from_mesh(obj.data)
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=0.0002)
    bmesh.ops.triangulate(bm, faces=bm.faces)
    bad_faces = [f for f in bm.faces if f.calc_area() < 1e-10]
    if bad_faces:
        bmesh.ops.delete(bm, geom=bad_faces, context="FACES")
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(obj.data)
    bm.free()

    n_polys = len(obj.data.polygons)
    if n_polys > 0:
        obj.data.polygons.foreach_set("use_smooth", [True] * n_polys)

    _select_only(obj)
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.smart_project(angle_limit=math.radians(66.0), island_margin=0.02)
    bpy.ops.object.mode_set(mode="OBJECT")
    obj.data.update()


def _set_object_pivot_world(obj, pivot_world):
    """Shift mesh vertices so object.location == pivot_world while keeping world geometry fixed."""
    p = Vector(pivot_world)
    delta = p - obj.location
    if delta.length > 1e-9:
        obj.data.transform(Matrix.Translation(-delta))
        obj.location = p
        obj.data.update()


def _assign_single_material(obj, mat):
    obj.data.materials.clear()
    obj.data.materials.append(mat)
    for poly in obj.data.polygons:
        poly.material_index = 0


def _build_bezier_tube_obj(name, points_with_radii, bevel_resolution, collection, mat, closed=False):
    """Build a clean mesh from a smooth 3D Bézier curve with per-point radii."""
    curve_data = bpy.data.curves.new(name + "_curve", type="CURVE")
    curve_data.dimensions = "3D"
    curve_data.bevel_depth = 1.0
    curve_data.bevel_resolution = bevel_resolution
    curve_data.resolution_u = 16
    curve_data.use_fill_caps = not closed

    spline = curve_data.splines.new("BEZIER")
    spline.bezier_points.add(len(points_with_radii) - 1)
    spline.use_cyclic_u = closed

    for i, (co, rad) in enumerate(points_with_radii):
        bp = spline.bezier_points[i]
        bp.co = Vector(co)
        bp.radius = float(rad)
        bp.handle_left_type = "AUTO"
        bp.handle_right_type = "AUTO"

    curve_obj = bpy.data.objects.new(name, curve_data)
    collection.objects.link(curve_obj)
    _select_only(curve_obj)
    bpy.ops.object.convert(target="MESH")
    mesh_obj = bpy.context.active_object
    _assign_single_material(mesh_obj, mat)
    return mesh_obj


# =============================================================================
# 5. Modeling the 12 Articulated Parts of the Toy Poodle (Refined Iteration 2)
# =============================================================================

def build_body(collection, mats):
    """
    Sculpted compact Toy Poodle torso:
    - Plump sculpted curly chest bib in front (+Y)
    - Sturdy ribcage & gently tucked canine waist
    - Adorable smoothly rounded hips/rump (-Y) with subtle natural rear crease for 3rd-person camera
    """
    obj = _make_empty_mesh_obj("body", collection)
    bm = bmesh.new()

    body_rings = [
        ((0.0, -0.215, 0.268), (0.0, 1.0,  0.04), 0.072, 0.064),
        ((0.0, -0.172, 0.273), (0.0, 1.0,  0.01), 0.096, 0.084),
        ((0.0, -0.110, 0.270), (0.0, 1.0, -0.02), 0.096, 0.082),
        ((0.0, -0.035, 0.268), (0.0, 1.0,  0.03), 0.090, 0.078),  # cozy compact waist
        ((0.0,  0.048, 0.276), (0.0, 1.0,  0.08), 0.100, 0.090),  # sturdy ribcage
        ((0.0,  0.118, 0.285), (0.0, 1.0,  0.12), 0.104, 0.094),  # chest
        ((0.0,  0.168, 0.288), (0.0, 1.0,  0.14), 0.074, 0.074),  # front chest (leaves clean room for gold tag!)
    ]
    _add_lofted_tube_to_bmesh(bm, body_rings, cap_start=True, cap_end=True, segments=28)

    # Front chest puff slightly below tag level so golden tag hangs cleanly in front without clipping
    _add_deformed_blob(bm, (0.0, 0.140, 0.262), (0.092, 0.068, 0.076), (0.14, 0.0, 0.0))
    for s in (-1.0, 1.0):
        _add_deformed_blob(bm, (s * 0.062, 0.100, 0.252), (0.058, 0.064, 0.068))
    for s in (-1.0, 1.0):
        _add_deformed_blob(bm, (s * 0.060, -0.150, 0.252), (0.068, 0.076, 0.078), (-0.10, 0.0, 0.0))
    _add_deformed_blob(bm, (0.0, -0.195, 0.302), (0.060, 0.056, 0.050))
    _add_deformed_blob(bm, (0.0, 0.120, 0.334), (0.062, 0.064, 0.054), (-0.22, 0.0, 0.0))

    bm.to_mesh(obj.data)
    bm.free()

    _voxel_fuse_and_smooth(obj, voxel_size=0.0052, smooth_iters=14, smooth_factor=0.50)

    # Subtle cute canine rear gluteal contour on the lower back (-Y) matching Back View of reference!
    mesh = obj.data
    n_v = len(mesh.vertices)
    co_arr = np.empty(n_v * 3, dtype=np.float32)
    mesh.vertices.foreach_get("co", co_arr)
    co_arr = co_arr.reshape((-1, 3))
    rear_band = (co_arr[:, 1] < -0.155) & (co_arr[:, 2] < 0.295) & (co_arr[:, 2] > 0.195)
    center_x = np.clip(1.0 - np.abs(co_arr[:, 0]) / 0.032, 0.0, 1.0)
    center_x = center_x * center_x * (3.0 - 2.0 * center_x)
    co_arr[rear_band, 1] += center_x[rear_band] * 0.0085  # gentle cute rear dimple line
    mesh.vertices.foreach_set("co", np.ascontiguousarray(co_arr, dtype=np.float32).ravel())
    mesh.update()

    # Plump sculpted poodle curls on chest & mid-back; clean smooth contoured hips & rump
    def body_curl_mask(co, no):
        chest = max(0.0, min(1.0, (co[1] + 0.04) / 0.16))
        mid_coat = max(0.0, min(1.0, (co[1] + 0.14) / 0.11))
        belly_fade = max(0.0, min(1.0, (co[2] - 0.200) / 0.055))
        return max(chest * 1.0, 0.58 * mid_coat) * belly_fade

    _sculpt_poodle_curls(obj, body_curl_mask, cell_size=0.024, amplitude=0.0082, seed=101, octaves=2, polish_iters=2)
    _assign_single_material(obj, mats["fur_primary"])
    _decimate_clean_and_uv(obj, target_tris=2200)
    _set_object_pivot_world(obj, (0.0, 0.0, 0.0))
    return obj


def build_neck(collection, mats):
    """Short sturdy articulated neck bridging chest to head cleanly under the red collar."""
    obj = _make_empty_mesh_obj("neck", collection)
    bm = bmesh.new()

    neck_rings = [
        ((0.0, 0.115, 0.304), (0.0, 0.18, 1.0), 0.062, 0.064),
        ((0.0, 0.123, 0.342), (0.0, 0.16, 1.0), 0.056, 0.058),
        ((0.0, 0.130, 0.378), (0.0, 0.14, 1.0), 0.055, 0.057),
        ((0.0, 0.136, 0.415), (0.0, 0.10, 1.0), 0.060, 0.062),
    ]
    _add_lofted_tube_to_bmesh(bm, neck_rings, cap_start=True, cap_end=True, segments=22)
    bm.to_mesh(obj.data)
    bm.free()

    _voxel_fuse_and_smooth(obj, voxel_size=0.0062, smooth_iters=8, smooth_factor=0.50)
    _assign_single_material(obj, mats["fur_primary"])
    _decimate_clean_and_uv(obj, target_tris=320)
    _set_object_pivot_world(obj, (0.0, 0.120, 0.332))
    return obj


def build_head(collection, mats):
    """
    Refined Toy Poodle head matching docs/concepts/toy_poodle_turnaround.png:
    - Head sits cozily close to collar (no awkward long neck gap)
    - Plump rounded cheeks & short soft muzzle
    - Big, glossy, expressive dark eyes (+18% larger!) with crisp catchlights & gentle brow puffs
    - Clearly visible cheerful 'w' Bézier smile seated cleanly on muzzle surface
    - Sculpted puffy curly poodle topknot crown reaching Z = 0.650 m
    """
    head_obj = _make_empty_mesh_obj("head", collection)
    bm = bmesh.new()

    # Lowered ~0.016 m relative to iter 1 so chin rests warmly right above collar!
    # 1. Rounded cranium
    _add_deformed_blob(bm, (0.0, 0.145, 0.474), (0.108, 0.110, 0.098), subdivisions=3)

    # 2. Cute plump cheek cushions
    for s in (-1.0, 1.0):
        _add_deformed_blob(bm, (s * 0.058, 0.200, 0.444), (0.066, 0.064, 0.054), (0.0, 0.0, s * 0.16))

    # 3. Short plump rounded muzzle & chin (projects cleanly forward to Y ≈ +0.292)
    muzzle_rings = [
        ((0.0, 0.200, 0.450), (0.0, 1.0, -0.04), 0.072, 0.054),
        ((0.0, 0.244, 0.448), (0.0, 1.0, -0.02), 0.056, 0.045),
        ((0.0, 0.276, 0.448), (0.0, 1.0,  0.00), 0.041, 0.034),
    ]
    _add_lofted_tube_to_bmesh(bm, muzzle_rings, cap_start=True, cap_end=True, segments=24)
    _add_deformed_blob(bm, (0.0, 0.260, 0.452), (0.050, 0.036, 0.032))
    _add_deformed_blob(bm, (0.0, 0.246, 0.422), (0.042, 0.036, 0.024))

    # 4. Soft cheerful arched brow puffs framing the large expressive eyes (happy, never furrowed!)
    for s in (-1.0, 1.0):
        _add_deformed_blob(bm, (s * 0.050, 0.228, 0.515), (0.030, 0.024, 0.014), (0.04, s * 0.08, 0.0))

    # 5. Iconic sculpted curly Toy Poodle topknot/crown (tall fluffy dome matching all 5 turnaround views!)
    _add_deformed_blob(bm, (0.0, 0.146, 0.566), (0.108, 0.110, 0.072), subdivisions=3)
    _add_deformed_blob(bm, (0.0, 0.160, 0.590), (0.092, 0.094, 0.056), subdivisions=3)
    crown_lobes = [
        (0.0,    0.194, 0.568, (0.068, 0.056, 0.048)),
        (0.0,    0.092, 0.562, (0.076, 0.062, 0.052)),
        (-0.070, 0.148, 0.558, (0.056, 0.064, 0.050)),
        ( 0.070, 0.148, 0.558, (0.056, 0.064, 0.050)),
        (0.0,    0.146, 0.610, (0.074, 0.076, 0.040)),
    ]
    for lx, ly, lz, lrad in crown_lobes:
        _add_deformed_blob(bm, (lx, ly, lz), lrad, subdivisions=2)

    # Full fluffy back-of-head volume
    _add_deformed_blob(bm, (0.0, 0.072, 0.484), (0.092, 0.068, 0.078))

    bm.to_mesh(head_obj.data)
    bm.free()

    _voxel_fuse_and_smooth(head_obj, voxel_size=0.0044, smooth_iters=14, smooth_factor=0.50)

    # Sculpt gentle eye sockets so the big glossy eyes nestle naturally
    mesh = head_obj.data
    n_v = len(mesh.vertices)
    co_arr = np.empty(n_v * 3, dtype=np.float32)
    mesh.vertices.foreach_get("co", co_arr)
    co_arr = co_arr.reshape((-1, 3))
    for s in (-1.0, 1.0):
        socket_c = np.array([s * 0.049, 0.242, 0.480], dtype=np.float32)
        d = np.linalg.norm(co_arr - socket_c, axis=-1)
        w = np.clip(1.0 - d / 0.038, 0.0, 1.0)
        w = w * w * (3.0 - 2.0 * w)
        co_arr[:, 1] -= w * 0.012
    mesh.vertices.foreach_set("co", np.ascontiguousarray(co_arr, dtype=np.float32).ravel())
    mesh.update()

    # Plump sculpted curls on topknot crown & back of head; velvety smooth face & muzzle!
    def head_curl_mask(co, no):
        topknot = max(0.0, min(1.0, (co[2] - 0.502) / 0.042))
        back_skull = max(0.0, min(1.0, (0.145 - co[1]) / 0.068)) * max(0.0, min(1.0, (co[2] - 0.420) / 0.055))
        face_protect = max(0.0, min(1.0, (0.212 - co[1]) / 0.045)) if co[2] < 0.525 else 1.0
        return max(topknot, back_skull * 0.80) * (0.12 + 0.88 * face_protect)

    _sculpt_poodle_curls(head_obj, head_curl_mask, cell_size=0.022, amplitude=0.0096, seed=202, octaves=2, polish_iters=2)
    _assign_single_material(head_obj, mats["fur_primary"])
    _decimate_clean_and_uv(head_obj, target_tris=2250)

    # --- Facial Features (Joined into `head` with dedicated clean materials) ---
    feature_objs = []

    # A. Big, Dark, Expressive Glossy Eyes + Subtle Sclera Rim + Dual Glossy Catchlights
    for s in (-1.0, 1.0):
        # Soft ivory sclera crescent tucked slightly behind the outer/lower eye margin (cozy Pixar/Nintendo charm!)
        sclera_obj = _make_empty_mesh_obj(f"_eye_sclera_{'R' if s > 0 else 'L'}", collection)
        bm = bmesh.new()
        _add_deformed_blob(
            bm,
            (s * 0.052, 0.236, 0.479),
            (0.0285, 0.0185, 0.0295),
            (0.05, 0.0, -s * 0.22),
            subdivisions=2,
        )
        bm.to_mesh(sclera_obj.data)
        bm.free()
        _assign_single_material(sclera_obj, mats["fur_primary"])
        _decimate_clean_and_uv(sclera_obj, target_tris=64)
        feature_objs.append(sclera_obj)

        eye_obj = _make_empty_mesh_obj(f"_eye_{'R' if s > 0 else 'L'}", collection)
        bm = bmesh.new()
        _add_deformed_blob(bm, (s * 0.048, 0.241, 0.480), (0.0250, 0.0195, 0.0270), (0.05, 0.0, -s * 0.22), subdivisions=3)
        bm.to_mesh(eye_obj.data)
        bm.free()
        _assign_single_material(eye_obj, mats["eyes"])
        _decimate_clean_and_uv(eye_obj, target_tris=128)
        feature_objs.append(eye_obj)

        # Primary upper-right glossy catchlight (clearly readable even in OpenGL 1.1!)
        shine_obj = _make_empty_mesh_obj(f"_eye_shine_{'R' if s > 0 else 'L'}", collection)
        bm = bmesh.new()
        _add_deformed_blob(
            bm,
            (s * 0.048 + 0.007, 0.259, 0.489),
            (0.0062, 0.0036, 0.0066),
            (0.0, 0.0, -s * 0.22),
            subdivisions=2,
        )
        # Tiny lower-left sparkle dot
        _add_deformed_blob(
            bm,
            (s * 0.048 - 0.007, 0.258, 0.472),
            (0.0030, 0.0022, 0.0030),
            (0.0, 0.0, -s * 0.22),
            subdivisions=1,
        )
        bm.to_mesh(shine_obj.data)
        bm.free()
        _assign_single_material(shine_obj, mats["fur_primary"])
        _decimate_clean_and_uv(shine_obj, target_tris=48)
        feature_objs.append(shine_obj)

        # Crisp dark upper lash contour framing the eye
        lid_pts = [
            ((s * 0.026, 0.249, 0.488), 0.0028),
            ((s * 0.049, 0.252, 0.505), 0.0036),
            ((s * 0.072, 0.238, 0.488), 0.0026),
        ]
        lid_obj = _build_bezier_tube_obj(f"_eyelid_{'R' if s > 0 else 'L'}", lid_pts, 2, collection, mats["mouth"], closed=False)
        _decimate_clean_and_uv(lid_obj, target_tris=48)
        feature_objs.append(lid_obj)

    # B. Cute Rounded Heart/Button Dog Nose
    nose_obj = _make_empty_mesh_obj("_nose", collection)
    bm = bmesh.new()
    _add_deformed_blob(bm, (0.0, 0.296, 0.463), (0.0220, 0.0155, 0.0145), (0.08, 0.0, 0.0), subdivisions=3)
    _add_deformed_blob(bm, (0.0, 0.294, 0.456), (0.0135, 0.0125, 0.0105), subdivisions=2)
    bm.to_mesh(nose_obj.data)
    bm.free()
    _voxel_fuse_and_smooth(nose_obj, voxel_size=0.0026, smooth_iters=6, smooth_factor=0.45)
    _assign_single_material(nose_obj, mats["nose"])
    _decimate_clean_and_uv(nose_obj, target_tris=120)
    feature_objs.append(nose_obj)

    # C. Clearly Visible Joyful Toy Poodle Smile (snapped onto exact front muzzle surface!)
    # Helper projects each smile control point cleanly onto the sculpted muzzle surface + 0.0018m proud!
    head_mw_inv = head_obj.matrix_world.inverted()

    def snap_to_muzzle(pt_vec, push_out=0.0018):
        local_p = head_mw_inv @ Vector(pt_vec)
        ok, hit_loc, hit_no, _ = head_obj.closest_point_on_mesh(local_p)
        if ok:
            return tuple(hit_loc + hit_no.normalized() * push_out)
        return pt_vec

    philtrum_raw = [
        ((0.0, 0.305, 0.454), 0.0025),
        ((0.0, 0.305, 0.446), 0.0026),
        ((0.0, 0.305, 0.439), 0.0028),
    ]
    phil_pts = [(snap_to_muzzle(p, 0.0018), r) for p, r in philtrum_raw]
    phil_obj = _build_bezier_tube_obj("_philtrum", phil_pts, 2, collection, mats["mouth"], closed=False)
    _decimate_clean_and_uv(phil_obj, target_tris=32)
    feature_objs.append(phil_obj)

    for s in (-1.0, 1.0):
        smile_raw = [
            ((0.0,       0.305, 0.439), 0.0028),
            ((s * 0.017, 0.305, 0.434), 0.0030),
            ((s * 0.035, 0.295, 0.441), 0.0028),
            ((s * 0.045, 0.285, 0.449), 0.0022),
        ]
        sm_pts = [(snap_to_muzzle(p, 0.0018), r) for p, r in smile_raw]
        sm_obj = _build_bezier_tube_obj(f"_smile_{'R' if s > 0 else 'L'}", sm_pts, 2, collection, mats["mouth"], closed=False)
        _decimate_clean_and_uv(sm_obj, target_tris=52)
        feature_objs.append(sm_obj)

    bpy.ops.object.select_all(action="DESELECT")
    head_obj.select_set(True)
    for fo in feature_objs:
        fo.select_set(True)
    bpy.context.view_layer.objects.active = head_obj
    bpy.ops.object.join()

    _set_object_pivot_world(head_obj, (0.0, 0.138, 0.408))
    return head_obj


def build_ear(side_name, side_sign, collection, mats):
    """
    Droopy, voluminous, sculpted biscuit-cream poodle ears (Mat_Fur_Secondary + Mat_Ear_Inner),
    flaring gently outward with plump billowing curls matching Front, Side, Back, and Top views.
    """
    obj = _make_empty_mesh_obj(f"ear_{side_name}", collection)
    bm = bmesh.new()
    s = float(side_sign)

    ear_rings = [
        ((s * 0.098, 0.146, 0.508), (s * 0.36, -0.08, -1.0), 0.034, 0.042),
        ((s * 0.124, 0.140, 0.470), (s * 0.28, -0.06, -1.0), 0.040, 0.058),
        ((s * 0.139, 0.136, 0.426), (s * 0.16, -0.04, -1.0), 0.046, 0.066),
        ((s * 0.141, 0.136, 0.382), (s * 0.04, -0.02, -1.0), 0.042, 0.056),
    ]
    _add_lofted_tube_to_bmesh(bm, ear_rings, cap_start=True, cap_end=True, segments=22)

    _add_deformed_blob(bm, (s * 0.148, 0.144, 0.438), (0.044, 0.058, 0.056))
    _add_deformed_blob(bm, (s * 0.145, 0.122, 0.394), (0.046, 0.056, 0.050))
    _add_deformed_blob(bm, (s * 0.136, 0.158, 0.390), (0.042, 0.050, 0.046))

    bm.to_mesh(obj.data)
    bm.free()

    _voxel_fuse_and_smooth(obj, voxel_size=0.0044, smooth_iters=12, smooth_factor=0.50)

    # Subtle concave inner ear facing cheek
    mesh = obj.data
    n_v = len(mesh.vertices)
    co_arr = np.empty(n_v * 3, dtype=np.float32)
    no_arr = np.empty(n_v * 3, dtype=np.float32)
    mesh.vertices.foreach_get("co", co_arr)
    mesh.vertices.foreach_get("normal", no_arr)
    co_arr = co_arr.reshape((-1, 3))
    no_arr = no_arr.reshape((-1, 3))
    inward = (-s * no_arr[:, 0]) > 0.45
    mid_z = (co_arr[:, 2] > 0.380) & (co_arr[:, 2] < 0.492)
    co_arr[inward & mid_z, 0] += s * 0.007
    mesh.vertices.foreach_set("co", np.ascontiguousarray(co_arr, dtype=np.float32).ravel())
    mesh.update()

    def ear_curl_mask(co, no):
        if (-s * no[0]) > 0.42 and (0.380 < co[2] < 0.492):
            return 0.08
        return max(0.30, min(1.0, (0.515 - co[2]) / 0.095))

    _sculpt_poodle_curls(obj, ear_curl_mask, cell_size=0.021, amplitude=0.0090, seed=303 + (0 if s < 0 else 17), octaves=2, polish_iters=2)
    _decimate_clean_and_uv(obj, target_tris=780)

    obj.data.materials.clear()
    obj.data.materials.append(mats["fur_secondary"])
    obj.data.materials.append(mats["ear_inner"])
    for poly in obj.data.polygons:
        c = poly.center
        n = poly.normal
        # Strictly medial inward-facing cheek concavity so zero pink peeks out from rear view!
        if (-s * n.x) > 0.68 and n.y > -0.10 and (0.392 < c.z < 0.474) and (abs(c.y - 0.142) < 0.032):
            poly.material_index = 1
        else:
            poly.material_index = 0

    _set_object_pivot_world(obj, (s * 0.104, 0.144, 0.502))
    return obj


def build_front_leg(side_name, side_sign, collection, mats):
    """
    Sturdy cozy stylized front leg (uniform Mat_Fur_Primary — zero jagged sock line!):
    - Seamless shoulder cap nested inside torso
    - Plump sculpted poodle cuff curls on forearm
    - Adorable rounded 3-toed canine paw resting flat at Z = 0
    """
    obj = _make_empty_mesh_obj(f"front_leg_{side_name}", collection)
    bm = bmesh.new()
    s = float(side_sign)
    lx = s * 0.064
    ly = 0.106

    # Tapered hemispherical shoulder dome tucked medially inside torso -> ZERO visible shelf seam!
    leg_rings = [
        ((s * 0.044, ly - 0.002, 0.264), (s * 0.30, 0.04, -1.0), 0.032, 0.038),
        ((s * 0.056, ly - 0.002, 0.236), (s * 0.14, 0.03, -1.0), 0.042, 0.046),
        ((lx,        ly - 0.002, 0.200), (0.0,      0.02, -1.0), 0.043, 0.046),
        ((lx,        ly - 0.004, 0.148), (0.0,      0.00, -1.0), 0.040, 0.043),
        ((lx,        ly - 0.001, 0.092), (0.0,      0.00, -1.0), 0.048, 0.050),  # plush poodle bracelet cuff
        ((lx,        ly + 0.002, 0.048), (0.0,      0.02, -1.0), 0.036, 0.039),  # slim ankle above paw
        ((lx,        ly + 0.010, 0.022), (0.0,      0.15, -1.0), 0.035, 0.039),
    ]
    _add_lofted_tube_to_bmesh(bm, leg_rings, cap_start=True, cap_end=True, segments=22)
    # Soft rounded ball joint hidden seamlessly inside shoulder pocket for wide run/jump/duck arcs
    _add_deformed_blob(bm, (s * 0.054, ly - 0.002, 0.242), (0.042, 0.046, 0.044), subdivisions=2)

    # Rounded paw + 3 adorable sculpted toes
    _add_deformed_blob(bm, (lx, ly + 0.024, 0.020), (0.039, 0.043, 0.023), subdivisions=2)
    for t_off, y_off in ((-0.019, 0.046), (0.0, 0.053), (0.019, 0.046)):
        _add_deformed_blob(bm, (lx + t_off, ly + y_off, 0.017), (0.014, 0.017, 0.016), subdivisions=2)

    bm.to_mesh(obj.data)
    bm.free()

    _voxel_fuse_and_smooth(obj, voxel_size=0.0040, smooth_iters=10, smooth_factor=0.48)

    mesh = obj.data
    n_v = len(mesh.vertices)
    co_arr = np.empty(n_v * 3, dtype=np.float32)
    mesh.vertices.foreach_get("co", co_arr)
    co_arr = co_arr.reshape((-1, 3))
    co_arr[:, 2] -= float(np.min(co_arr[:, 2]))
    co_arr[co_arr[:, 2] < 0.004, 2] = 0.0
    mesh.vertices.foreach_set("co", np.ascontiguousarray(co_arr, dtype=np.float32).ravel())
    mesh.update()

    def cuff_mask(co, no):
        low = max(0.0, min(1.0, (co[2] - 0.042) / 0.024))
        high = max(0.0, min(1.0, (0.210 - co[2]) / 0.035))
        return low * high

    _sculpt_poodle_curls(obj, cuff_mask, cell_size=0.019, amplitude=0.0068, seed=401 + (0 if s < 0 else 19), octaves=2, polish_iters=2)
    _assign_single_material(obj, mats["fur_primary"])
    _decimate_clean_and_uv(obj, target_tris=740)
    _set_object_pivot_world(obj, (lx, ly, 0.226))
    return obj


def build_rear_leg(side_name, side_sign, collection, mats):
    """
    Sturdy stylized canine hind leg (uniform Mat_Fur_Primary, matches Side & Back turnaround views):
    - Muscular rounded thigh curving smoothly to knee -> hock -> fluffy ankle cuff -> 3-toed paw at Z = 0
    """
    obj = _make_empty_mesh_obj(f"rear_leg_{side_name}", collection)
    bm = bmesh.new()
    s = float(side_sign)
    lx = s * 0.068

    # Upper thigh tapers smoothly medially into the hip socket -> ZERO flat horizontal ledge in profile!
    leg_rings = [
        ((s * 0.044, -0.146, 0.268), (s * 0.34,  0.08, -1.0), 0.036, 0.046),
        ((s * 0.058, -0.140, 0.236), (s * 0.16,  0.10, -1.0), 0.046, 0.056),
        ((lx,        -0.132, 0.198), (0.0,       0.06, -1.0), 0.048, 0.058),
        ((lx,        -0.128, 0.150), (0.0,      -0.45, -1.0), 0.041, 0.047),
        ((lx,        -0.168, 0.104), (0.0,      -0.24, -1.0), 0.040, 0.043),
        ((lx,        -0.175, 0.068), (0.0,       0.00, -1.0), 0.046, 0.048),  # plush hind poodle ankle cuff
        ((lx,        -0.172, 0.042), (0.0,       0.04, -1.0), 0.036, 0.039),
        ((lx,        -0.168, 0.022), (0.0,       0.15, -1.0), 0.035, 0.039),
    ]
    _add_lofted_tube_to_bmesh(bm, leg_rings, cap_start=True, cap_end=True, segments=22)
    _add_deformed_blob(bm, (s * 0.058, -0.140, 0.214), (0.048, 0.058, 0.058), (0.18, 0.0, 0.0))

    _add_deformed_blob(bm, (lx, -0.152, 0.020), (0.038, 0.042, 0.023), subdivisions=2)
    for t_off, y_off in ((-0.018, 0.040), (0.0, 0.047), (0.018, 0.040)):
        _add_deformed_blob(bm, (lx + t_off, -0.168 + y_off, 0.017), (0.014, 0.017, 0.016), subdivisions=2)

    bm.to_mesh(obj.data)
    bm.free()

    _voxel_fuse_and_smooth(obj, voxel_size=0.0040, smooth_iters=11, smooth_factor=0.48)

    mesh = obj.data
    n_v = len(mesh.vertices)
    co_arr = np.empty(n_v * 3, dtype=np.float32)
    mesh.vertices.foreach_get("co", co_arr)
    co_arr = co_arr.reshape((-1, 3))
    co_arr[:, 2] -= float(np.min(co_arr[:, 2]))
    co_arr[co_arr[:, 2] < 0.004, 2] = 0.0
    mesh.vertices.foreach_set("co", np.ascontiguousarray(co_arr, dtype=np.float32).ravel())
    mesh.update()

    def hind_cuff_mask(co, no):
        low = max(0.0, min(1.0, (co[2] - 0.040) / 0.022))
        high = max(0.0, min(1.0, (0.135 - co[2]) / 0.032))
        return low * high * 0.90

    _sculpt_poodle_curls(obj, hind_cuff_mask, cell_size=0.019, amplitude=0.0062, seed=501 + (0 if s < 0 else 23), octaves=2, polish_iters=2)
    _assign_single_material(obj, mats["fur_primary"])
    _decimate_clean_and_uv(obj, target_tris=760)
    _set_object_pivot_world(obj, (lx, -0.145, 0.230))
    return obj


def build_tail(collection, mats):
    """
    Playful curved upright Toy Poodle tail with sculpted fluffy curly plume
    (signature rear silhouette for 3rd-person gameplay camera).
    """
    obj = _make_empty_mesh_obj("tail", collection)
    bm = bmesh.new()

    tail_rings = [
        ((0.0, -0.205, 0.302), (0.0, -0.70, 0.70), 0.024, 0.024),
        ((0.0, -0.232, 0.328), (0.0, -0.55, 0.85), 0.026, 0.026),
        ((0.0, -0.254, 0.362), (0.0, -0.30, 0.95), 0.040, 0.040),
        ((0.0, -0.264, 0.402), (0.0, -0.10, 1.00), 0.056, 0.056),
    ]
    _add_lofted_tube_to_bmesh(bm, tail_rings, cap_start=True, cap_end=True, segments=20)

    _add_deformed_blob(bm, (0.0, -0.264, 0.400), (0.056, 0.056, 0.060), subdivisions=3)
    _add_deformed_blob(bm, (0.0, -0.272, 0.425), (0.046, 0.048, 0.044), subdivisions=2)
    for s in (-1.0, 1.0):
        _add_deformed_blob(bm, (s * 0.030, -0.258, 0.392), (0.036, 0.038, 0.040), subdivisions=2)

    bm.to_mesh(obj.data)
    bm.free()

    _voxel_fuse_and_smooth(obj, voxel_size=0.0038, smooth_iters=10, smooth_factor=0.48)

    def tail_curl_mask(co, no):
        return max(0.25, min(1.0, (co[2] - 0.322) / 0.055))

    _sculpt_poodle_curls(obj, tail_curl_mask, cell_size=0.018, amplitude=0.0088, seed=607, octaves=2, polish_iters=2)
    _assign_single_material(obj, mats["fur_primary"])
    _decimate_clean_and_uv(obj, target_tris=660)
    _set_object_pivot_world(obj, (0.0, -0.210, 0.308))
    return obj


def build_collar_and_tag(collection, mats):
    """
    Tailored flat beveled red collar snugly hugging the neck + fully visible round golden medal
    hanging cleanly in front of the chest (matches Front, Side, Back, Top & 3/4 reference views!).
    """
    # 1. Flat tailored leather strap built by lofting a beveled rectangle around an angled neck ellipse
    collar_obj = _make_empty_mesh_obj("collar", collection)
    bm = bmesh.new()

    cx, cy, cz = 0.0, 0.132, 0.370
    rx, ry = 0.065, 0.069
    tilt = math.radians(17.0)
    ring_segs = 32
    band_half_h = 0.0135
    band_thick = 0.0105  # sleek radial thickness (not a bulky donut!)

    # Cross-section profile (8-vertex rounded-bevel strap)
    prof = [
        (-0.50 * band_thick, -0.78 * band_half_h),
        ( 0.30 * band_thick, -1.00 * band_half_h),
        ( 0.50 * band_thick, -0.65 * band_half_h),
        ( 0.50 * band_thick,  0.65 * band_half_h),
        ( 0.30 * band_thick,  1.00 * band_half_h),
        (-0.50 * band_thick,  0.78 * band_half_h),
    ]
    n_p = len(prof)
    loop_verts = []
    for i in range(ring_segs):
        ang = 2.0 * math.pi * i / ring_segs
        ca, sa = math.cos(ang), math.sin(ang)
        base = Vector((cx + ca * rx, cy + sa * ry, cz - sa * ry * math.tan(tilt)))
        radial = Vector((ca, sa, 0.0)).normalized()
        up = Vector((0.0, math.sin(tilt), math.cos(tilt))).normalized()
        verts = []
        for dr, du in prof:
            verts.append(bm.verts.new(base + radial * dr + up * du))
        loop_verts.append(verts)

    for i in range(ring_segs):
        j = (i + 1) % ring_segs
        for k in range(n_p):
            kn = (k + 1) % n_p
            bm.faces.new((loop_verts[i][k], loop_verts[j][k], loop_verts[j][kn], loop_verts[i][kn]))

    bm.to_mesh(collar_obj.data)
    bm.free()

    _assign_single_material(collar_obj, mats["collar"])
    _decimate_clean_and_uv(collar_obj, target_tris=420)
    _set_object_pivot_world(collar_obj, (cx, cy, cz))

    # 2. Fully visible golden circular medal + brass jump-ring hanging proudly in front of the chest!
    tag_obj = _make_empty_mesh_obj("collar_tag", collection)
    bm = bmesh.new()

    # Collar front bottom edge is at Y = cy + ry + 0.005 = 0.206, Z = cz - ry*tan(17) - 0.013 = 0.336.
    # Seat brass jump-ring RIGHT onto the front bottom rim of the collar (zero side gap!)
    # and hang the gold coin cleanly outside the chest fur below it!
    bail_c = Vector((0.0, 0.202, 0.335))
    tag_center = Vector((0.0, 0.211, 0.312))

    ret_cyl = bmesh.ops.create_cone(
        bm,
        cap_ends=True,
        cap_tris=False,
        segments=24,
        radius1=0.0210,
        radius2=0.0210,
        depth=0.0055,
    )
    tag_rot = Matrix.Rotation(math.radians(78.0), 4, "X")  # face forward & slightly upward to catch light!
    bmesh.ops.transform(bm, matrix=Matrix.Translation(tag_center) @ tag_rot, verts=ret_cyl["verts"])

    rim_edges = [e for e in bm.edges if len(e.link_faces) == 2 and abs(e.link_faces[0].normal.dot(e.link_faces[1].normal)) < 0.5]
    if rim_edges:
        bmesh.ops.bevel(bm, geom=rim_edges, offset=0.0018, segments=2, affect="EDGES", clamp_overlap=True)

    # Solid brass jump-ring physically embracing the collar lower rim and top of the gold coin
    bail_rings = []
    for i in range(12):
        ang = 2.0 * math.pi * i / 12
        p = bail_c + Vector((math.cos(ang) * 0.0068, 0.0055 + math.sin(ang) * 0.0022, math.sin(ang) * 0.0105))
        t = Vector((-math.sin(ang), 0.0, math.cos(ang)))
        bail_rings.append((p, t, 0.0024, 0.0024))
    bail_rings.append(bail_rings[0])
    _add_lofted_tube_to_bmesh(bm, bail_rings, cap_start=False, cap_end=False, segments=8)

    bm.to_mesh(tag_obj.data)
    bm.free()

    _assign_single_material(tag_obj, mats["tag_gold"])
    _decimate_clean_and_uv(tag_obj, target_tris=260)
    _set_object_pivot_world(tag_obj, (0.0, 0.205, 0.337))

    return collar_obj, tag_obj


# =============================================================================
# 6. Exact Physical Height Normalization (0.6500 m) & Clean Articulated Hierarchy
# =============================================================================

def normalize_height_and_ground(parts_dict):
    """
    Uniformly scale all parts around world origin so total standing height == EXACTLY 0.6500 m
    and lowest paw sole rests at Z == 0.0000 m, keeping body root pivot at (0, 0, 0).
    """
    bpy.context.view_layer.update()  # CRITICAL: ensure matrix_world reflects all pivot moves!

    min_z = 1e9
    max_z = -1e9
    for obj in parts_dict.values():
        mw = obj.matrix_world
        for v in obj.data.vertices:
            wz = (mw @ v.co).z
            if wz < min_z:
                min_z = wz
            if wz > max_z:
                max_z = wz

    raw_height = max_z - min_z
    if raw_height <= 1e-5:
        return 1.0

    scale = TARGET_STANDING_HEIGHT / raw_height
    for name, obj in parts_dict.items():
        if name == "body":
            # Keep body pivot cleanly at world (0, 0, 0) and shift mesh vertically by -min_z
            obj.data.transform(Matrix.Translation(Vector((0.0, 0.0, -min_z))))
            obj.data.transform(Matrix.Diagonal((scale, scale, scale, 1.0)))
            obj.location = Vector((0.0, 0.0, 0.0))
        else:
            obj.data.transform(Matrix.Diagonal((scale, scale, scale, 1.0)))
            obj.location = Vector((
                obj.location.x * scale,
                obj.location.y * scale,
                (obj.location.z - min_z) * scale,
            ))
        obj.data.update()

    bpy.context.view_layer.update()
    return scale


def setup_hierarchy(parts):
    """
    Parent parts cleanly while preserving world transforms.
    Hierarchy:
        body
          ├── neck
          │     ├── head
          │     │     ├── ear_left
          │     │     └── ear_right
          │     └── collar
          │           └── collar_tag
          ├── front_leg_left
          ├── front_leg_right
          ├── rear_leg_left
          ├── rear_leg_right
          └── tail
    """
    parent_map = {
        "neck": "body",
        "head": "neck",
        "ear_left": "head",
        "ear_right": "head",
        "collar": "neck",
        "collar_tag": "collar",
        "front_leg_left": "body",
        "front_leg_right": "body",
        "rear_leg_left": "body",
        "rear_leg_right": "body",
        "tail": "body",
    }

    bpy.context.view_layer.update()
    order = [
        "neck", "head", "ear_left", "ear_right", "collar", "collar_tag",
        "front_leg_left", "front_leg_right", "rear_leg_left", "rear_leg_right", "tail",
    ]
    for child_name in order:
        parent_name = parent_map[child_name]
        child = parts[child_name]
        parent = parts[parent_name]
        world_loc = child.matrix_world.translation.copy()
        child.parent = parent
        child.matrix_parent_inverse = Matrix.Identity(4)
        child.location = world_loc - parent.matrix_world.translation
        child.rotation_euler = Euler((0.0, 0.0, 0.0), "XYZ")
        child.scale = Vector((1.0, 1.0, 1.0))
        bpy.context.view_layer.update()

    return parent_map


# =============================================================================
# 7. Calibrated Neutral Studio Lighting, Cameras & Real Blender EEVEE Renders
# =============================================================================

def setup_studio_scene(studio_col):
    scene = bpy.context.scene
    scene.render.engine = "BLENDER_EEVEE"
    if hasattr(scene, "eevee"):
        if hasattr(scene.eevee, "use_gtao"):
            scene.eevee.use_gtao = True
        if hasattr(scene.eevee, "gtao_distance"):
            scene.eevee.gtao_distance = 0.08
        if hasattr(scene.eevee, "use_soft_shadows"):
            scene.eevee.use_soft_shadows = True
        if hasattr(scene.eevee, "taa_render_samples"):
            scene.eevee.taa_render_samples = 64
    scene.render.image_settings.file_format = "PNG"
    scene.render.image_settings.color_mode = "RGBA"
    scene.render.film_transparent = False

    # Bright clean cozy light-gray studio backdrop matching the reference turnaround tone!
    world = bpy.data.worlds.new("StudioWorld")
    scene.world = world
    if not getattr(world, "node_tree", None):
        world.use_nodes = True
    w_nt = world.node_tree
    bg = next((n for n in w_nt.nodes if n.type == "BACKGROUND"), None)
    if bg is not None:
        bg.inputs["Color"].default_value = (0.68, 0.71, 0.76, 1.0)
        bg.inputs["Strength"].default_value = 0.62

    for vt_choice, look_choice in (
        ("AgX", "AgX - Medium High Contrast"),
        ("Filmic", "Medium High Contrast"),
        ("Standard", "None"),
    ):
        try:
            scene.view_settings.view_transform = vt_choice
            try:
                scene.view_settings.look = look_choice
            except Exception:
                pass
            break
        except Exception:
            continue
    scene.view_settings.exposure = -0.06

    # Clean matte light-gray studio turntable floor (soft contact shadow, ZERO blow-out!)
    floor_mesh = bpy.data.meshes.new("StudioFloor")
    bm = bmesh.new()
    bmesh.ops.create_grid(bm, x_segments=1, y_segments=1, size=10.0)
    bm.to_mesh(floor_mesh)
    bm.free()
    floor_obj = bpy.data.objects.new("StudioFloor", floor_mesh)
    floor_obj.location = (0.0, 0.0, -0.001)
    studio_col.objects.link(floor_obj)
    floor_mat = _make_material("Mat_Studio_Floor", (0.62, 0.65, 0.70, 1.0), roughness=0.98, specular=0.02)
    _assign_single_material(floor_obj, floor_mat)

    # Calibrated soft directional studio lighting (sculpts curl shadows crisply with ZERO clipping!)
    def add_area_light(name, loc, target, energy, size, color=(1.0, 1.0, 1.0)):
        ldata = bpy.data.lights.new(name, type="AREA")
        ldata.energy = energy
        ldata.size = size
        ldata.color = color
        lobj = bpy.data.objects.new(name, ldata)
        lobj.location = Vector(loc)
        direction = Vector(target) - Vector(loc)
        lobj.rotation_euler = direction.to_track_quat("-Z", "Y").to_euler()
        studio_col.objects.link(lobj)
        return lobj

    target = (0.0, 0.0, 0.32)
    add_area_light("KeyLight_FrontRight", (1.8,  1.9, 2.3), target, 38.0, 1.5, (1.00, 0.98, 0.94))
    add_area_light("FillLight_FrontLeft", (-2.2, 1.5, 1.4), target, 20.0, 2.4, (0.93, 0.96, 1.00))
    add_area_light("RimLight_RearLeft",   (-1.5,-2.0, 2.0), target, 28.0, 1.6, (1.00, 0.97, 0.92))
    add_area_light("FillLight_RearRight", (1.8, -1.7, 1.3), target, 18.0, 2.2, (0.94, 0.97, 1.00))
    add_area_light("TopSoftBox",          (0.4,  0.2, 3.2), target, 10.0, 2.4, (1.00, 0.99, 0.97))

    return floor_obj


def create_review_cameras(studio_col):
    """Create all 6 studio & gameplay cameras aimed cleanly at the character."""
    cams = {}

    def make_cam(name, loc, target, ortho=True, ortho_scale=0.86, lens=55.0, up_axis="Y"):
        cdata = bpy.data.cameras.new(name)
        cdata.type = "ORTHO" if ortho else "PERSP"
        if ortho:
            cdata.ortho_scale = ortho_scale
        else:
            cdata.lens = lens
        cdata.clip_start = 0.05
        cdata.clip_end = 50.0
        cobj = bpy.data.objects.new(name, cdata)
        cobj.location = Vector(loc)
        direction = Vector(target) - Vector(loc)
        cobj.rotation_euler = direction.to_track_quat("-Z", up_axis).to_euler()
        studio_col.objects.link(cobj)
        return cobj

    mid = (0.0, 0.02, 0.330)
    cams["01_front_ortho"] = make_cam("Cam_Front_Ortho", (0.0, 2.2, 0.330), mid, ortho=True, ortho_scale=0.84)
    cams["02_left_side_ortho"] = make_cam("Cam_LeftSide_Ortho", (-2.2, 0.02, 0.330), mid, ortho=True, ortho_scale=0.88)
    cams["03_back_ortho"] = make_cam("Cam_Back_Ortho", (0.0, -2.2, 0.330), mid, ortho=True, ortho_scale=0.84)
    cams["04_top_ortho"] = make_cam("Cam_Top_Ortho", (0.0, 0.02, 2.5), (0.0, 0.02, 0.30), ortho=True, ortho_scale=0.84, up_axis="Y")
    cams["05_three_quarter_hero"] = make_cam("Cam_Hero_3Q", (-1.05, 1.38, 0.58), (0.0, 0.04, 0.32), ortho=False, lens=60.0)
    # Gameplay 3rd-person camera angle (~25 deg above & behind) framed cleanly showing ALL 4 paws + crown!
    cams["06_gameplay_rear_cam"] = make_cam("Cam_Gameplay_Rear", (0.0, -1.62, 0.86), (0.0, 0.05, 0.29), ortho=False, lens=38.0)

    return cams


def render_camera(cam_obj, filepath, res_x=900, res_y=900):
    scene = bpy.context.scene
    scene.camera = cam_obj
    scene.render.resolution_x = res_x
    scene.render.resolution_y = res_y
    scene.render.resolution_percentage = 100
    scene.render.filepath = filepath
    bpy.ops.render.render(write_still=True)


def compose_image_grid(image_paths, out_path, cols, rows, cell_w, cell_h):
    """Composite multiple real Blender PNG renders into a clean review sheet."""
    grid = np.full((rows * cell_h, cols * cell_w, 4), [0.65, 0.68, 0.73, 1.0], dtype=np.float32)
    for idx, p in enumerate(image_paths):
        if not os.path.exists(p):
            continue
        img = bpy.data.images.load(p, check_existing=False)
        w, h = img.size[0], img.size[1]
        arr = np.empty(w * h * 4, dtype=np.float32)
        img.pixels.foreach_get(arr)
        arr = arr.reshape((h, w, 4))
        if w != cell_w or h != cell_h:
            ys = np.linspace(0, h - 1, cell_h).astype(np.int32)
            xs = np.linspace(0, w - 1, cell_w).astype(np.int32)
            arr = arr[np.ix_(ys, xs)]
        r = idx // cols
        c = idx % cols
        row_slot = (rows - 1 - r)
        grid[row_slot * cell_h:(row_slot + 1) * cell_h, c * cell_w:(c + 1) * cell_w] = arr
        bpy.data.images.remove(img)

    out_img = _save_rgba_png(out_path, grid)
    bpy.data.images.remove(out_img)


# =============================================================================
# 8. Articulation Pose Validation (6 Required Poses — Temporary, Reset Afterwards)
# =============================================================================

def _reset_pose(parts, rest_locals):
    for name, obj in parts.items():
        obj.location = rest_locals[name].copy()
        obj.rotation_euler = Euler((0.0, 0.0, 0.0), "XYZ")
        obj.scale = Vector((1.0, 1.0, 1.0))
    bpy.context.view_layer.update()


def render_articulation_poses(parts, cams):
    """
    Validate all 6 gameplay articulation poses (Run, Jump, Duck/Slide, Land, Ears, Tail)
    using ONLY local rotations/offsets on the articulated hierarchy, then restore neutral pose.
    """
    rest_locals = {name: obj.location.copy() for name, obj in parts.items()}
    pose_cam = cams["05_three_quarter_hero"]
    rear_cam = cams["06_gameplay_rear_cam"]

    poses = [
        ("pose_01_run", pose_cam, {
            "body": {"loc_dz": 0.025, "rot": (math.radians(-6), 0, 0)},
            "head": {"rot": (math.radians(5), 0, 0)},
            "front_leg_left":  {"rot": (math.radians(34), 0, 0)},
            "front_leg_right": {"rot": (math.radians(-30), 0, 0)},
            "rear_leg_left":   {"rot": (math.radians(-32), 0, 0)},
            "rear_leg_right":  {"rot": (math.radians(30), 0, 0)},
            "ear_left":  {"rot": (math.radians(-14), math.radians(-14), 0)},
            "ear_right": {"rot": (math.radians(-14), math.radians(14), 0)},
            "tail": {"rot": (math.radians(-10), 0, math.radians(24))},
        }),
        ("pose_02_jump", pose_cam, {
            "body": {"loc_dz": 0.085, "rot": (math.radians(20), 0, 0)},
            "head": {"rot": (math.radians(-8), 0, 0)},
            "front_leg_left":  {"rot": (math.radians(38), 0, 0)},
            "front_leg_right": {"rot": (math.radians(38), 0, 0)},
            "rear_leg_left":   {"rot": (math.radians(-38), 0, 0)},
            "rear_leg_right":  {"rot": (math.radians(-38), 0, 0)},
            "ear_left":  {"rot": (math.radians(-22), math.radians(-20), 0)},
            "ear_right": {"rot": (math.radians(-22), math.radians(20), 0)},
            "tail": {"rot": (math.radians(-22), 0, 0)},
        }),
        ("pose_03_duck_slide", pose_cam, {
            "body": {"loc_dz": -0.115, "rot": (math.radians(-5), 0, 0)},
            "neck": {"rot": (math.radians(-20), 0, 0)},
            "head": {"rot": (math.radians(22), 0, 0)},
            "front_leg_left":  {"rot": (math.radians(72), math.radians(-12), 0)},
            "front_leg_right": {"rot": (math.radians(72), math.radians(12), 0)},
            "rear_leg_left":   {"rot": (math.radians(-74), math.radians(-12), 0)},
            "rear_leg_right":  {"rot": (math.radians(-74), math.radians(12), 0)},
            "ear_left":  {"rot": (math.radians(-42), math.radians(-20), 0)},
            "ear_right": {"rot": (math.radians(-42), math.radians(20), 0)},
            "tail": {"rot": (math.radians(-52), 0, 0)},
        }),
        ("pose_04_landing", pose_cam, {
            "body": {"loc_dz": -0.045, "rot": (math.radians(-12), 0, 0)},
            "head": {"rot": (math.radians(10), 0, 0)},
            "front_leg_left":  {"rot": (math.radians(22), math.radians(-6), 0)},
            "front_leg_right": {"rot": (math.radians(22), math.radians(6), 0)},
            "rear_leg_left":   {"rot": (math.radians(-18), math.radians(-6), 0)},
            "rear_leg_right":  {"rot": (math.radians(-18), math.radians(6), 0)},
            "ear_left":  {"rot": (math.radians(12), math.radians(-26), 0)},
            "ear_right": {"rot": (math.radians(12), math.radians(26), 0)},
            "tail": {"rot": (math.radians(12), 0, math.radians(-15))},
        }),
        ("pose_05_ears_motion", cams["01_front_ortho"], {
            "head": {"rot": (0, math.radians(10), 0)},
            "ear_left":  {"rot": (math.radians(-18), math.radians(-32), 0)},
            "ear_right": {"rot": (math.radians(-10), math.radians(34), 0)},
            "collar_tag": {"rot": (0, math.radians(-12), 0)},
        }),
        ("pose_06_tail_wag_rear", rear_cam, {
            "body": {"rot": (0, math.radians(5), 0)},
            "tail": {"rot": (math.radians(-12), 0, math.radians(44))},
            "ear_left":  {"rot": (math.radians(-12), math.radians(-16), 0)},
            "ear_right": {"rot": (math.radians(-12), math.radians(16), 0)},
        }),
    ]

    pose_paths = []
    for pname, cam, cfg in poses:
        _reset_pose(parts, rest_locals)
        for part_name, tr in cfg.items():
            obj = parts[part_name]
            if "loc_dz" in tr:
                obj.location.z += tr["loc_dz"]
            if "rot" in tr:
                obj.rotation_euler = Euler(tr["rot"], "XYZ")
        bpy.context.view_layer.update()
        out_p = os.path.join(REVIEW_RENDER_DIR, f"{pname}.png")
        render_camera(cam, out_p, res_x=640, res_y=640)
        pose_paths.append(out_p)

    _reset_pose(parts, rest_locals)

    sheet_path = os.path.join(REVIEW_RENDER_DIR, "08_poses_articulation.png")
    compose_image_grid(pose_paths, sheet_path, cols=3, rows=2, cell_w=512, cell_h=512)
    return pose_paths, sheet_path


# =============================================================================
# 9. Export Complete OBJ/MTL + Individual Pivot-Preserving Parts + metadata.json
# =============================================================================

def export_for_opengl(parts, parent_map, textures):
    """
    Export complete OBJ/MTL + 12 individual pivot-preserving parts + metadata.json.
    Axis conversion applied ONCE: Blender (+X right, +Y fwd, +Z up) -> OpenGL (+X right, +Y up, -Z fwd).
    """
    bpy.context.view_layer.update()

    complete_obj_path = os.path.join(EXPORT_ROOT, "poodle_complete.obj")
    bpy.ops.object.select_all(action="DESELECT")
    for obj in parts.values():
        obj.select_set(True)
    bpy.context.view_layer.objects.active = parts["body"]

    bpy.ops.wm.obj_export(
        filepath=complete_obj_path,
        export_selected_objects=True,
        forward_axis="NEGATIVE_Z",
        up_axis="Y",
        global_scale=1.0,
        apply_modifiers=True,
        export_uv=True,
        export_normals=True,
        export_materials=True,
        export_triangulated_mesh=True,
        path_mode="RELATIVE",
    )

    part_entries = {}
    total_verts = 0
    total_tris = 0
    world_min = Vector((1e9, 1e9, 1e9))
    world_max = Vector((-1e9, -1e9, -1e9))

    for name, obj in parts.items():
        n_verts = len(obj.data.vertices)
        n_tris = len(obj.data.polygons)
        total_verts += n_verts
        total_tris += n_tris

        mw = obj.matrix_world
        for v in obj.data.vertices:
            wv = mw @ v.co
            for k in range(3):
                world_min[k] = min(world_min[k], wv[k])
                world_max[k] = max(world_max[k], wv[k])

        tmp_mesh = obj.data.copy()
        tmp_obj = bpy.data.objects.new(name, tmp_mesh)
        tmp_obj.location = Vector((0.0, 0.0, 0.0))
        tmp_obj.rotation_euler = Euler((0.0, 0.0, 0.0), "XYZ")
        tmp_obj.scale = Vector((1.0, 1.0, 1.0))
        bpy.context.scene.collection.objects.link(tmp_obj)

        part_obj_path = os.path.join(PARTS_EXPORT_DIR, f"{name}.obj")
        _select_only(tmp_obj)
        bpy.ops.wm.obj_export(
            filepath=part_obj_path,
            export_selected_objects=True,
            forward_axis="NEGATIVE_Z",
            up_axis="Y",
            global_scale=1.0,
            apply_modifiers=True,
            export_uv=True,
            export_normals=True,
            export_materials=True,
            export_triangulated_mesh=True,
            path_mode="RELATIVE",
        )

        bpy.data.objects.remove(tmp_obj, do_unlink=True)
        bpy.data.meshes.remove(tmp_mesh, do_unlink=True)

        world_pivot = obj.matrix_world.translation
        local_pivot = obj.location
        part_entries[name] = {
            "id": name,
            "parent": parent_map.get(name, None),
            "mesh_path": f"assets/models/characters/poodle/parts/{name}.obj",
            "material_path": f"assets/models/characters/poodle/parts/{name}.mtl",
            "materials": [m.name for m in obj.data.materials if m is not None],
            "vertices": n_verts,
            "triangles": n_tris,
            "pivot_world_opengl": blender_to_opengl_vec(world_pivot),
            "pivot_local_opengl": blender_to_opengl_vec(local_pivot),
            "pivot_world_blender": [round(float(world_pivot[i]), 6) for i in range(3)],
            "pivot_local_blender": [round(float(local_pivot[i]), 6) for i in range(3)],
            "local_rotation_deg": [0.0, 0.0, 0.0],
            "local_scale": [1.0, 1.0, 1.0],
        }

    gl_width = float(world_max.x - world_min.x)
    gl_height = float(world_max.z - world_min.z)
    gl_length = float(world_max.y - world_min.y)

    metadata = {
        "character": "toy_poodle",
        "display_name": "Bela (Poodle)",
        "game": "Pega Toto",
        "blender_version": bpy.app.version_string,
        "source_blend": "assets/source/poodle/poodle.blend",
        "complete_mesh": "assets/models/characters/poodle/poodle_complete.obj",
        "complete_material": "assets/models/characters/poodle/poodle_complete.mtl",
        "coordinate_convention": {
            "game_opengl": {"right": "+X", "up": "+Y", "forward": "-Z"},
            "blender_source": {"right": "+X", "forward": "+Y", "up": "+Z"},
            "export_operator": "bpy.ops.wm.obj_export(forward_axis='NEGATIVE_Z', up_axis='Y')",
            "conversion_applied_once": True,
        },
        "scale": 1.0,
        "dimensions_meters_opengl": {
            "width_x": round(gl_width, 4),
            "height_y": round(gl_height, 4),
            "length_z": round(gl_length, 4),
            "min_y": round(float(world_min.z), 5),
            "max_y": round(float(world_max.z), 5),
            "target_game_standing_height": TARGET_STANDING_HEIGHT,
            "aabb_reference": {
                "half_width": 0.30,
                "normal_height": 0.65,
                "duck_height": 0.32,
                "half_length": 0.58,
            },
        },
        "totals": {
            "objects": len(parts),
            "vertices": total_verts,
            "triangles": total_tris,
        },
        "textures": [
            f"assets/models/characters/poodle/textures/{os.path.basename(v[1])}"
            for v in textures.values()
        ],
        "materials": sorted({m for entry in part_entries.values() for m in entry["materials"]}),
        "hierarchy_root": "body",
        "parts": part_entries,
    }

    meta_path = os.path.join(EXPORT_ROOT, "metadata.json")
    with open(meta_path, "w", encoding="utf-8") as f:
        json.dump(metadata, f, indent=2)

    return metadata


# =============================================================================
# 10. Main Entrypoint
# =============================================================================

def main():
    ensure_dirs()
    bpy.ops.wm.read_factory_settings(use_empty=True)

    char_col = bpy.data.collections.new("ToyPoodle_Character")
    studio_col = bpy.data.collections.new("Presentation_Studio")
    bpy.context.scene.collection.children.link(char_col)
    bpy.context.scene.collection.children.link(studio_col)

    textures = generate_baked_textures()
    mats = create_materials(textures)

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
    collar, collar_tag = build_collar_and_tag(char_col, mats)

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

    scale_used = normalize_height_and_ground(parts)
    parent_map = setup_hierarchy(parts)

    setup_studio_scene(studio_col)
    cams = create_review_cameras(studio_col)

    bpy.ops.wm.save_as_mainfile(filepath=BLEND_OUTPUT_PATH)

    render_files = {}
    for key, cam in cams.items():
        res_x, res_y = (1280, 720) if key == "06_gameplay_rear_cam" else (800, 800)
        out_png = os.path.join(REVIEW_RENDER_DIR, f"{key}.png")
        render_camera(cam, out_png, res_x=res_x, res_y=res_y)
        render_files[key] = out_png

    turnaround_5 = [
        render_files["01_front_ortho"],
        render_files["02_left_side_ortho"],
        render_files["03_back_ortho"],
        render_files["04_top_ortho"],
        render_files["05_three_quarter_hero"],
    ]
    compose_image_grid(
        turnaround_5,
        os.path.join(REVIEW_RENDER_DIR, "07_turnaround_5views.png"),
        cols=5,
        rows=1,
        cell_w=480,
        cell_h=480,
    )

    render_articulation_poses(parts, cams)

    # Wire DiffuseImageTex directly during OBJ/MTL export so every .mtl gets exact relative map_Kd lines,
    # then restore the AO multiply node graph before saving the final editable poodle.blend!
    _set_materials_direct_tex_for_mtl_export(mats, True)
    metadata = export_for_opengl(parts, parent_map, textures)
    _set_materials_direct_tex_for_mtl_export(mats, False)

    bpy.context.scene.camera = cams["05_three_quarter_hero"]
    bpy.ops.wm.save_as_mainfile(filepath=BLEND_OUTPUT_PATH)

    print("=== POODLE GENERATION COMPLETE (ITERATION 3) ===")
    print(f"SCALE_NORM={scale_used:.5f}")
    print(f"OBJECTS={metadata['totals']['objects']} VERTS={metadata['totals']['vertices']} TRIS={metadata['totals']['triangles']}")
    print(f"DIMS_OPENGL={metadata['dimensions_meters_opengl']}")
    for pname, info in metadata["parts"].items():
        print(f"  PART {pname:16s} tris={info['triangles']:4d} verts={info['vertices']:4d} pivot_gl={info['pivot_world_opengl']}")


if __name__ == "__main__":
    main()
