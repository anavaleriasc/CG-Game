"""
Pega Toto! — Procedural Articulated 3D Owner Character Generator for Blender
Compatible with Blender 3.6 LTS, 4.x, and 5.x (verified on Blender 5.3.0).

Builds the definitive stylized 3D cartoon young adult female owner matching
`docs/concepts/owner_turnaround_sheet.png` and harmonizing artistically with
Bela the Toy Poodle (`assets/source/poodle/poodle.blend`).

Outputs:
  - Editable Blender source:
      assets/source/owner/owner.blend
  - Game-ready OpenGL 1.1 exports (X right, Y up, -Z forward, height = 1.7200 m):
      assets/models/characters/owner/owner_complete.obj
      assets/models/characters/owner/owner_complete.mtl
      assets/models/characters/owner/parts/<part_id>.obj + .mtl (20 articulated parts)
      assets/models/characters/owner/textures/*.png + *.bmp (512x512 diffuse textures)
      assets/models/characters/owner/metadata.json
  - Real Blender EEVEE visual validation renders:
      docs/concepts/owner_model_review/01_front_ortho.png
      docs/concepts/owner_model_review/02_left_side_ortho.png
      docs/concepts/owner_model_review/03_back_ortho.png
      docs/concepts/owner_model_review/04_top_ortho.png
      docs/concepts/owner_model_review/05_three_quarter_hero.png
      docs/concepts/owner_model_review/06_rescue_mode_cam.png
      docs/concepts/owner_model_review/07_turnaround_5views.png
      docs/concepts/owner_model_review/pose_01_run.png
      docs/concepts/owner_model_review/pose_02_jump.png
      docs/concepts/owner_model_review/pose_03_slide.png
      docs/concepts/owner_model_review/pose_04_capture.png
      docs/concepts/owner_model_review/08_poses_articulation.png
      docs/concepts/owner_model_review/09_owner_and_poodle_together.png

Run via:
  blender --background --python tools/blender/create_owner.py
"""

import json
import math
import os
import struct

import bmesh
import bpy
import numpy as np
from mathutils import Euler, Matrix, Vector
from mathutils.bvhtree import BVHTree


TARGET_STANDING_HEIGHT = 1.720  # Matches config::kOwnerHeight in src/core/GameConfig.h
ARM_A_POSE_ANGLE_DEG = 24.0     # Clean neutral A-pose matching turnaround sheet


# =============================================================================
# 0. Paths & Coordinate Conversion
# =============================================================================

def get_paths():
    script_dir = os.path.dirname(os.path.abspath(__file__))
    project_root = os.path.abspath(os.path.join(script_dir, "..", ".."))
    export_root = os.path.join(project_root, "assets", "models", "characters", "owner")
    paths = {
        "project_root": project_root,
        "blend_output": os.path.join(project_root, "assets", "source", "owner", "owner.blend"),
        "export_root": export_root,
        "parts_dir": os.path.join(export_root, "parts"),
        "textures_dir": os.path.join(export_root, "textures"),
        "review_dir": os.path.join(project_root, "docs", "concepts", "owner_model_review"),
        "poodle_blend": os.path.join(project_root, "assets", "source", "poodle", "poodle.blend"),
        "poodle_obj": os.path.join(project_root, "assets", "models", "characters", "poodle", "poodle_complete.obj"),
    }
    for key in ("export_root", "parts_dir", "textures_dir", "review_dir"):
        os.makedirs(paths[key], exist_ok=True)
    os.makedirs(os.path.dirname(paths["blend_output"]), exist_ok=True)
    return paths


def blender_to_opengl_vec(v):
    """Exact mapping matching wm.obj_export(forward_axis='NEGATIVE_Z', up_axis='Y')."""
    return [round(float(v[0]), 6), round(float(v[2]), 6), round(float(-v[1]), 6)]


# =============================================================================
# 1. Texture Generation (PNG + OpenGL 1.1 Uncompressed 24-bit BMP)
# =============================================================================

def hash_grid_noise_2d(u, v, freq, seed):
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
        n = aa * np.uint32(374761393) + bb * np.uint32(668265263) + s_u32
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


def smoothstep(edge0, edge1, x):
    t = np.clip((x - np.float32(edge0)) / np.float32(edge1 - edge0), 0.0, 1.0)
    return (t * t * (np.float32(3.0) - np.float32(2.0) * t)).astype(np.float32)


def save_rgb_bmp24(filepath, rgba_float):
    h, w, _ = rgba_float.shape
    rgb = np.clip(np.round(rgba_float[:, :, :3] * 255.0), 0, 255).astype(np.uint8)
    bgr = rgb[:, :, ::-1]
    row_pad = (4 - (w * 3) % 4) % 4
    row_stride = w * 3 + row_pad
    pixel_bytes = row_stride * h
    header = struct.pack("<2sIHHI", b"BM", 54 + pixel_bytes, 0, 0, 54) + struct.pack(
        "<IiiHHIIiiII", 40, w, h, 1, 24, 0, pixel_bytes, 2835, 2835, 0, 0
    )
    with open(filepath, "wb") as f:
        f.write(header)
        pad = b"\x00" * row_pad
        for y in range(h):
            f.write(bgr[y].tobytes())
            if pad:
                f.write(pad)


def save_rgba_png(filepath, rgba_float, also_save_bmp=False):
    h, w, _ = rgba_float.shape
    arr32 = np.ascontiguousarray(rgba_float, dtype=np.float32)
    img = bpy.data.images.new(os.path.basename(filepath), width=w, height=h, alpha=True)
    img.colorspace_settings.name = "sRGB"
    img.pixels.foreach_set(arr32.ravel())
    img.filepath_raw = filepath
    img.file_format = "PNG"
    img.save()
    img.reload()
    if also_save_bmp and filepath.lower().endswith(".png"):
        save_rgb_bmp24(filepath[:-4] + ".bmp", arr32)
    return img


def generate_owner_textures(textures_dir):
    """Generate clean 512x512 cozy matte stylized diffuse textures (PNG + OpenGL 1.1 BMP)."""
    size = 512
    lin = np.linspace(0.0, 1.0, size, endpoint=False, dtype=np.float32)
    u, v = np.meshgrid(lin, lin)
    textures = {}
    paths = []

    # 1. Matte lavender cotton t-shirt (#B492D4)
    n_s1 = hash_grid_noise_2d(u, v, 24, 101)
    n_s2 = hash_grid_noise_2d(u, v, 96, 102)
    knit = (n_s1 - 0.5) * 0.022 + (n_s2 - 0.5) * 0.014
    shirt_rgba = np.stack([
        np.clip(0.718 + knit, 0.0, 1.0),
        np.clip(0.582 + knit * 0.92, 0.0, 1.0),
        np.clip(0.835 + knit * 1.05, 0.0, 1.0),
        np.ones_like(u),
    ], axis=-1)
    p = os.path.join(textures_dir, "shirt_diffuse.png")
    textures["shirt"] = save_rgba_png(p, shirt_rgba, also_save_bmp=True)
    paths.extend([p, p[:-4] + ".bmp"])

    # 2. Comfortable matte medium-blue denim jeans (#4E739E)
    twill = 0.5 + 0.5 * np.sin(2.0 * math.pi * (u * 72.0 + v * 72.0))
    n_j1 = hash_grid_noise_2d(u, v, 14, 201)
    n_j2 = hash_grid_noise_2d(u, v, 48, 202)
    denim = (n_j1 - 0.5) * 0.042 + (n_j2 - 0.5) * 0.022 + (twill - 0.5) * 0.016
    jeans_rgba = np.stack([
        np.clip(0.308 + denim * 0.88, 0.0, 1.0),
        np.clip(0.452 + denim * 0.96, 0.0, 1.0),
        np.clip(0.622 + denim * 1.08, 0.0, 1.0),
        np.ones_like(u),
    ], axis=-1)
    p = os.path.join(textures_dir, "jeans_diffuse.png")
    textures["jeans"] = save_rgba_png(p, jeans_rgba, also_save_bmp=True)
    paths.extend([p, p[:-4] + ".bmp"])

    # 3. Sculpted chestnut-brown hair (#80492B) — smooth warm clay tone (zero UV zebra stripes!)
    n_h1 = hash_grid_noise_2d(u, v, 12, 301)
    n_h2 = hash_grid_noise_2d(u, v, 36, 302)
    hmod = (n_h1 - 0.5) * 0.032 + (n_h2 - 0.5) * 0.018
    hair_rgba = np.stack([
        np.clip(0.525 + hmod * 1.08, 0.0, 1.0),
        np.clip(0.288 + hmod * 0.80, 0.0, 1.0),
        np.clip(0.165 + hmod * 0.55, 0.0, 1.0),
        np.ones_like(u),
    ], axis=-1)
    p = os.path.join(textures_dir, "hair_diffuse.png")
    textures["hair"] = save_rgba_png(p, hair_rgba, also_save_bmp=True)
    paths.extend([p, p[:-4] + ".bmp"])

    # 4. Warm peach stylized matte skin (#F5C6A8)
    n_k = hash_grid_noise_2d(u, v, 18, 401)
    kvar = (n_k - 0.5) * 0.014
    skin_rgba = np.stack([
        np.clip(0.960 + kvar, 0.0, 1.0),
        np.clip(0.778 + kvar * 0.90, 0.0, 1.0),
        np.clip(0.658 + kvar * 0.82, 0.0, 1.0),
        np.ones_like(u),
    ], axis=-1)
    p = os.path.join(textures_dir, "skin_diffuse.png")
    textures["skin"] = save_rgba_png(p, skin_rgba, also_save_bmp=True)
    paths.extend([p, p[:-4] + ".bmp"])

    # 5. Caramel-tan leather/canvas treat bag (#C48444)
    n_t1 = hash_grid_noise_2d(u, v, 32, 501)
    n_t2 = hash_grid_noise_2d(u, v, 96, 502)
    leather = (n_t1 - 0.5) * 0.042 + (n_t2 - 0.5) * 0.022
    bag_rgba = np.stack([
        np.clip(0.768 + leather * 1.05, 0.0, 1.0),
        np.clip(0.515 + leather * 0.85, 0.0, 1.0),
        np.clip(0.268 + leather * 0.65, 0.0, 1.0),
        np.ones_like(u),
    ], axis=-1)
    p = os.path.join(textures_dir, "treat_bag_diffuse.png")
    textures["treat_bag"] = save_rgba_png(p, bag_rgba, also_save_bmp=True)
    paths.extend([p, p[:-4] + ".bmp"])

    # 6. Cream athletic sneaker upper (#EFE6D6)
    n_sn = hash_grid_noise_2d(u, v, 40, 601)
    svar = (n_sn - 0.5) * 0.020
    sneaker_rgba = np.stack([
        np.clip(0.938 + svar, 0.0, 1.0),
        np.clip(0.904 + svar * 0.95, 0.0, 1.0),
        np.clip(0.832 + svar * 0.90, 0.0, 1.0),
        np.ones_like(u),
    ], axis=-1)
    p = os.path.join(textures_dir, "sneaker_diffuse.png")
    textures["sneaker"] = save_rgba_png(p, sneaker_rgba, also_save_bmp=True)
    paths.extend([p, p[:-4] + ".bmp"])

    return textures, paths


def bake_head_skin_blush_texture(head_obj, skin_mat_name, textures_dir):
    """
    Bake a dedicated 512x512 face diffuse texture (`head_skin_diffuse.png` + `.bmp`)
    with soft cozy rosy cheek blush, subtle warm nose tip, and gentle soft lips.
    """
    bpy.context.view_layer.update()
    size = 512
    base_rgb = np.array([0.960, 0.778, 0.658], dtype=np.float32)
    atlas_rgb = np.empty((size, size, 3), dtype=np.float32)
    atlas_rgb[:, :, :] = base_rgb
    covered = np.zeros((size, size), dtype=bool)

    mesh = head_obj.data
    uv_layer = mesh.uv_layers.active
    skin_idx = -1
    for mi, m in enumerate(mesh.materials):
        if m is not None and m.name == skin_mat_name:
            skin_idx = mi
            break
    if uv_layer is None or skin_idx < 0:
        return None, None

    mw = head_obj.matrix_world
    verts_w = [mw @ v.co for v in mesh.vertices]

    s_px, s_py, s_pos = [], [], []
    for poly in mesh.polygons:
        if poly.material_index != skin_idx:
            continue
        loops = poly.loop_indices
        if len(loops) < 3:
            continue
        puv = [(float(uv_layer.data[li].uv.x), float(uv_layer.data[li].uv.y)) for li in loops]
        pv = [mesh.loops[li].vertex_index for li in loops]
        for k in range(1, len(loops) - 1):
            u0, v0 = puv[0]
            u1, v1 = puv[k]
            u2, v2 = puv[k + 1]
            p0, p1, p2 = verts_w[pv[0]], verts_w[pv[k]], verts_w[pv[k + 1]]
            x0, y0 = u0 * size, v0 * size
            x1, y1 = u1 * size, v1 * size
            x2, y2 = u2 * size, v2 * size
            bx0 = max(0, int(math.floor(min(x0, x1, x2))) - 1)
            bx1 = min(size - 1, int(math.ceil(max(x0, x1, x2))) + 1)
            by0 = max(0, int(math.floor(min(y0, y1, y2))) - 1)
            by1 = min(size - 1, int(math.ceil(max(y0, y1, y2))) + 1)
            if bx1 < bx0 or by1 < by0:
                continue
            denom = (y1 - y2) * (x0 - x2) + (x2 - x1) * (y0 - y2)
            if abs(denom) < 1e-8:
                continue
            inv_d = 1.0 / denom
            xs = np.arange(bx0, bx1 + 1, dtype=np.float32) + 0.5
            ys = np.arange(by0, by1 + 1, dtype=np.float32) + 0.5
            gx, gy = np.meshgrid(xs, ys)
            w0 = ((y1 - y2) * (gx - x2) + (x2 - x1) * (gy - y2)) * inv_d
            w1 = ((y2 - y0) * (gx - x2) + (x0 - x2) * (gy - y2)) * inv_d
            w2 = 1.0 - w0 - w1
            inside = (w0 >= -0.02) & (w1 >= -0.02) & (w2 >= -0.02)
            if not np.any(inside):
                continue
            iy, ix = np.where(inside)
            cw0 = np.clip(w0[inside], 0.0, 1.0)
            cw1 = np.clip(w1[inside], 0.0, 1.0)
            cw2 = np.clip(w2[inside], 0.0, 1.0)
            wsum = np.maximum(cw0 + cw1 + cw2, 1e-6)
            cw0 /= wsum
            cw1 /= wsum
            cw2 /= wsum
            pts = (
                cw0[:, None] * np.array(p0, dtype=np.float32)
                + cw1[:, None] * np.array(p1, dtype=np.float32)
                + cw2[:, None] * np.array(p2, dtype=np.float32)
            )
            s_px.append(ix + bx0)
            s_py.append(iy + by0)
            s_pos.append(pts)

    if s_px:
        all_px = np.concatenate(s_px)
        all_py = np.concatenate(s_py)
        pts = np.concatenate(s_pos, axis=0)
        x, y, z = pts[:, 0], pts[:, 1], pts[:, 2]

        rgb = np.tile(base_rgb, (len(x), 1))

        # Cozy warm rosy cheeks (clearly soft & charming!)
        front_mask = smoothstep(0.055, 0.115, y)
        d_cheek = np.sqrt(((np.abs(x) - 0.070) / 0.042) ** 2 + ((z - 1.448) / 0.026) ** 2)
        blush = (1.0 - smoothstep(0.0, 1.0, d_cheek)) * front_mask * 0.32
        rgb = rgb * (1.0 - blush[:, None]) + np.array([0.96, 0.54, 0.50], dtype=np.float32) * blush[:, None]

        # Delicate warm nose tip
        d_nose = np.sqrt((x / 0.020) ** 2 + ((z - 1.454) / 0.016) ** 2)
        nose_t = (1.0 - smoothstep(0.0, 1.0, d_nose)) * smoothstep(0.11, 0.145, y) * 0.16
        rgb = rgb * (1.0 - nose_t[:, None]) + np.array([0.94, 0.66, 0.56], dtype=np.float32) * nose_t[:, None]

        # Warm inner ear tint
        d_ear = np.sqrt(((np.abs(x) - 0.140) / 0.024) ** 2 + ((y - 0.004) / 0.026) ** 2 + ((z - 1.472) / 0.028) ** 2)
        ear_t = (1.0 - smoothstep(0.0, 1.0, d_ear)) * 0.18
        rgb = rgb * (1.0 - ear_t[:, None]) + np.array([0.92, 0.63, 0.55], dtype=np.float32) * ear_t[:, None]

        # Warm soft lip tint around the sculpted smile
        d_lip = np.sqrt((x / 0.036) ** 2 + ((z - 1.414) / 0.013) ** 2)
        lip_t = (1.0 - smoothstep(0.0, 1.0, d_lip)) * smoothstep(0.095, 0.130, y) * 0.30
        rgb = rgb * (1.0 - lip_t[:, None]) + np.array([0.88, 0.50, 0.46], dtype=np.float32) * lip_t[:, None]

        atlas_rgb[all_py, all_px] = np.clip(rgb, 0.0, 1.0)
        covered[all_py, all_px] = True

    for _ in range(8):
        uncov = ~covered
        if not np.any(uncov):
            break
        acc = np.zeros_like(atlas_rgb)
        cnt = np.zeros((size, size), dtype=np.float32)
        for dy, dx in ((-1, 0), (1, 0), (0, -1), (0, 1), (-1, -1), (-1, 1), (1, -1), (1, 1)):
            sc = np.roll(np.roll(covered, dy, axis=0), dx, axis=1)
            sr = np.roll(np.roll(atlas_rgb, dy, axis=0), dx, axis=1)
            m = uncov & sc
            if np.any(m):
                acc[m] += sr[m]
                cnt[m] += 1.0
        fill = uncov & (cnt > 0.0)
        if not np.any(fill):
            break
        atlas_rgb[fill] = acc[fill] / cnt[fill, None]
        covered[fill] = True

    rgba = np.concatenate([atlas_rgb, np.ones((size, size, 1), dtype=np.float32)], axis=-1)
    out_path = os.path.join(textures_dir, "head_skin_diffuse.png")
    img = save_rgba_png(out_path, rgba, also_save_bmp=True)
    return img, out_path


# =============================================================================
# 2. Materials (Cross-Version Blender 3.6/4.x/5.x + Clean Wavefront MTL)
# =============================================================================

def srgb_to_linear_rgba(rgba):
    def conv(c):
        return c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4
    return (conv(rgba[0]), conv(rgba[1]), conv(rgba[2]), rgba[3])


def make_material(name, base_srgb, roughness=0.88, metallic=0.0, coat=0.0, specular=None, image=None, ao_strength=0.0):
    mat = bpy.data.materials.new(name=name)
    if not getattr(mat, "node_tree", None):
        mat.use_nodes = True
    nt = mat.node_tree
    bsdf = next(n for n in nt.nodes if n.type == "BSDF_PRINCIPLED")
    lin_rgba = srgb_to_linear_rgba(base_srgb)
    bsdf.inputs["Base Color"].default_value = lin_rgba
    bsdf.inputs["Roughness"].default_value = roughness
    bsdf.inputs["Metallic"].default_value = metallic

    spec_val = specular if specular is not None else (0.10 if roughness > 0.72 else 0.55)
    if "Specular IOR Level" in bsdf.inputs:
        bsdf.inputs["Specular IOR Level"].default_value = spec_val
    elif "Specular" in bsdf.inputs:
        bsdf.inputs["Specular"].default_value = spec_val

    if coat > 0.0:
        if "Coat Weight" in bsdf.inputs:
            bsdf.inputs["Coat Weight"].default_value = coat
            bsdf.inputs["Coat Roughness"].default_value = 0.04
        elif "Clearcoat" in bsdf.inputs:
            bsdf.inputs["Clearcoat"].default_value = coat
            bsdf.inputs["Clearcoat Roughness"].default_value = 0.04

    if roughness > 0.80 and metallic == 0.0:
        if "Sheen Weight" in bsdf.inputs:
            bsdf.inputs["Sheen Weight"].default_value = 0.16
            bsdf.inputs["Sheen Roughness"].default_value = 0.75
        elif "Sheen" in bsdf.inputs:
            bsdf.inputs["Sheen"].default_value = 0.16

    color_source = None
    if image is not None:
        tex_node = nt.nodes.new("ShaderNodeTexImage")
        tex_node.name = "DiffuseImageTex"
        tex_node.image = image
        tex_node.location = (-620, 260)
        color_source = tex_node.outputs["Color"]

    if ao_strength > 0.0 and color_source is not None:
        ao = nt.nodes.new("ShaderNodeAmbientOcclusion")
        ao.name = "SoftAO"
        ao.samples = 16
        ao.inputs["Distance"].default_value = 0.055
        ao.location = (-620, -40)

        ramp = nt.nodes.new("ShaderNodeMix")
        ramp.name = "SoftAOTint"
        ramp.data_type = "RGBA"
        ramp.inputs[6].default_value = (0.82, 0.76, 0.72, 1.0)
        ramp.inputs[7].default_value = (1.00, 1.00, 1.00, 1.0)
        ramp.location = (-400, -40)
        nt.links.new(ao.outputs["AO"], ramp.inputs[0])

        mix_ao = nt.nodes.new("ShaderNodeMix")
        mix_ao.name = "SoftAOMultiply"
        mix_ao.data_type = "RGBA"
        mix_ao.blend_type = "MULTIPLY"
        mix_ao.inputs[0].default_value = ao_strength
        mix_ao.location = (-180, 180)
        nt.links.new(color_source, mix_ao.inputs[6])
        nt.links.new(ramp.outputs[2], mix_ao.inputs[7])
        nt.links.new(mix_ao.outputs[2], bsdf.inputs["Base Color"])
    elif color_source is not None:
        nt.links.new(color_source, bsdf.inputs["Base Color"])

    mat.diffuse_color = lin_rgba
    return mat


def set_materials_direct_tex_for_mtl_export(mats, direct_mode):
    for mat in mats.values():
        nt = getattr(mat, "node_tree", None)
        if nt is None:
            continue
        bsdf = next((n for n in nt.nodes if n.type == "BSDF_PRINCIPLED"), None)
        tex = nt.nodes.get("DiffuseImageTex")
        mix_ao = nt.nodes.get("SoftAOMultiply")
        if bsdf is None or tex is None or mix_ao is None:
            continue
        bc_in = bsdf.inputs["Base Color"]
        for lnk in list(bc_in.links):
            nt.links.remove(lnk)
        if direct_mode:
            nt.links.new(tex.outputs["Color"], bc_in)
        else:
            nt.links.new(mix_ao.outputs[2], bc_in)


def create_owner_materials(textures):
    # Subtle AO (0.10..0.16) keeps joint seams super smooth while preserving soft stylized depth!
    mats = {
        "skin": make_material(
            "Mat_Skin",
            (0.960, 0.778, 0.658, 1.0),
            roughness=0.76,
            specular=0.14,
            image=textures["skin"],
            ao_strength=0.10,
        ),
        "head_skin": make_material(
            "Mat_Head_Skin",
            (0.960, 0.778, 0.658, 1.0),
            roughness=0.74,
            specular=0.15,
            image=textures["skin"],
            ao_strength=0.14,
        ),
        "hair": make_material(
            "Mat_Hair",
            (0.525, 0.288, 0.165, 1.0),
            roughness=0.66,
            specular=0.22,
            image=textures["hair"],
            ao_strength=0.24,
        ),
        "eyebrows": make_material(
            "Mat_Eyebrows",
            (0.280, 0.148, 0.088, 1.0),
            roughness=0.76,
            specular=0.12,
        ),
        "eyes": make_material(
            "Mat_Eyes",
            (0.145, 0.072, 0.042, 1.0),
            roughness=0.04,
            coat=1.0,
            specular=0.72,
        ),
        "eye_pupil": make_material(
            "Mat_Eye_Pupil",
            (0.025, 0.014, 0.010, 1.0),
            roughness=0.03,
            coat=1.0,
            specular=0.75,
        ),
        "eye_white": make_material(
            "Mat_Eye_White",
            (0.988, 0.982, 0.970, 1.0),
            roughness=0.14,
            coat=0.45,
            specular=0.48,
        ),
        "mouth": make_material(
            "Mat_Mouth",
            (0.580, 0.270, 0.220, 1.0),
            roughness=0.66,
            specular=0.15,
        ),
        "shirt": make_material(
            "Mat_Shirt",
            (0.718, 0.582, 0.835, 1.0),
            roughness=0.88,
            specular=0.08,
            image=textures["shirt"],
            ao_strength=0.14,
        ),
        "jeans": make_material(
            "Mat_Jeans",
            (0.308, 0.452, 0.622, 1.0),
            roughness=0.86,
            specular=0.09,
            image=textures["jeans"],
            ao_strength=0.12,
        ),
        "sneaker_cream": make_material(
            "Mat_Sneaker_Cream",
            (0.938, 0.904, 0.832, 1.0),
            roughness=0.80,
            specular=0.12,
            image=textures["sneaker"],
            ao_strength=0.16,
        ),
        "sneaker_sole": make_material(
            "Mat_Sneaker_Sole",
            (0.958, 0.934, 0.880, 1.0),
            roughness=0.84,
            specular=0.10,
        ),
        "treat_bag": make_material(
            "Mat_TreatBag",
            (0.768, 0.515, 0.268, 1.0),
            roughness=0.68,
            specular=0.18,
            image=textures["treat_bag"],
            ao_strength=0.20,
        ),
        "belt": make_material(
            "Mat_Belt",
            (0.335, 0.230, 0.170, 1.0),
            roughness=0.65,
            specular=0.20,
        ),
    }
    return mats


# =============================================================================
# 3. Organic Geometry Helpers (Lofting, Spline Tubes, Surface Projection, UVs)
# =============================================================================

def clear_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)


def make_mesh_obj(name, collection):
    mesh = bpy.data.meshes.new(name)
    obj = bpy.data.objects.new(name, mesh)
    collection.objects.link(obj)
    return obj


def select_only(obj):
    bpy.ops.object.select_all(action="DESELECT")
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj


def apply_all_modifiers(obj):
    select_only(obj)
    for mod in list(obj.modifiers):
        bpy.ops.object.modifier_apply(modifier=mod.name)


def shade_smooth(obj):
    if obj.type != "MESH":
        return
    for poly in obj.data.polygons:
        poly.use_smooth = True


def assign_single_material(obj, mat):
    obj.data.materials.clear()
    obj.data.materials.append(mat)
    for p in obj.data.polygons:
        p.material_index = 0


def recalc_normals_outward(obj):
    select_only(obj)
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(obj.data)
    bm.free()
    obj.data.update()


def set_origin_world(obj, world_point):
    wp = Vector(world_point)
    delta = wp - obj.matrix_world.translation
    inv_rot_scale = obj.matrix_world.to_3x3().inverted()
    local_delta = inv_rot_scale @ delta
    for v in obj.data.vertices:
        v.co -= local_delta
    obj.data.update()
    obj.location = obj.location + delta


def voxel_fuse_and_smooth(obj, voxel_size=0.006, smooth_iters=10, smooth_factor=0.50, target_tris=None):
    select_only(obj)
    rem = obj.modifiers.new(name="LocalVoxelRemesh", type="REMESH")
    rem.mode = "VOXEL"
    rem.voxel_size = voxel_size
    rem.use_smooth_shade = True

    if smooth_iters > 0:
        sm = obj.modifiers.new(name="OrganicSmooth", type="SMOOTH")
        sm.factor = smooth_factor
        sm.iterations = smooth_iters

    apply_all_modifiers(obj)

    if target_tris is not None:
        cur_tris = sum(max(1, len(p.vertices) - 2) for p in obj.data.polygons)
        if cur_tris > target_tris * 1.10:
            dec = obj.modifiers.new(name="OptimizeDecimate", type="DECIMATE")
            dec.decimate_type = "COLLAPSE"
            dec.ratio = max(0.08, min(0.95, float(target_tris) / float(cur_tris)))
            dec.use_collapse_triangulate = True
            apply_all_modifiers(obj)

    recalc_normals_outward(obj)
    shade_smooth(obj)


def finalize_mesh_part(obj, subsurf_levels=0, target_tris=None):
    select_only(obj)
    if subsurf_levels > 0:
        sub = obj.modifiers.new(name="Subsurf", type="SUBSURF")
        sub.levels = subsurf_levels
        sub.render_levels = subsurf_levels
        apply_all_modifiers(obj)

    if target_tris is not None:
        cur_tris = sum(max(1, len(p.vertices) - 2) for p in obj.data.polygons)
        if cur_tris > target_tris * 1.10:
            dec = obj.modifiers.new(name="OptimizeDecimate", type="DECIMATE")
            dec.decimate_type = "COLLAPSE"
            dec.ratio = max(0.08, min(0.95, float(target_tris) / float(cur_tris)))
            dec.use_collapse_triangulate = True
            apply_all_modifiers(obj)

    tri = obj.modifiers.new(name="Triangulate", type="TRIANGULATE")
    tri.quad_method = "BEAUTY"
    apply_all_modifiers(obj)
    recalc_normals_outward(obj)
    shade_smooth(obj)


def unwrap_smart_uv(obj, island_margin=0.025):
    select_only(obj)
    if not obj.data.uv_layers:
        obj.data.uv_layers.new(name="UVMap")
    try:
        bpy.ops.object.mode_set(mode="EDIT")
        bpy.ops.mesh.select_all(action="SELECT")
        bpy.ops.uv.smart_project(angle_limit=math.radians(66.0), island_margin=island_margin)
        bpy.ops.object.mode_set(mode="OBJECT")
    except Exception:
        try:
            bpy.ops.object.mode_set(mode="OBJECT")
        except Exception:
            pass
        uv_layer = obj.data.uv_layers.active
        verts = obj.data.vertices
        bmin = Vector((min(v.co.x for v in verts), min(v.co.y for v in verts), min(v.co.z for v in verts)))
        bmax = Vector((max(v.co.x for v in verts), max(v.co.y for v in verts), max(v.co.z for v in verts)))
        span = Vector((max(bmax.x - bmin.x, 1e-4), max(bmax.y - bmin.y, 1e-4), max(bmax.z - bmin.z, 1e-4)))
        for poly in obj.data.polygons:
            for li in poly.loop_indices:
                co = verts[obj.data.loops[li].vertex_index].co
                u = (co.x - bmin.x) / span.x
                v = (co.z - bmin.z) / span.z
                uv_layer.data[li].uv = (max(0.005, min(0.995, u)), max(0.005, min(0.995, v)))

    uv_layer = obj.data.uv_layers.active
    if uv_layer is not None:
        for d in uv_layer.data:
            d.uv.x = max(0.002, min(0.998, float(d.uv.x)))
            d.uv.y = max(0.002, min(0.998, float(d.uv.y)))


def add_ellipsoid(bm, center, radii, rot_euler=(0.0, 0.0, 0.0), subdivisions=3):
    ret = bmesh.ops.create_icosphere(bm, subdivisions=subdivisions, radius=1.0)
    verts = ret["verts"]
    m = Matrix.Translation(Vector(center)) @ Euler(rot_euler, "XYZ").to_matrix().to_4x4() @ Matrix.Diagonal((radii[0], radii[1], radii[2], 1.0))
    bmesh.ops.transform(bm, matrix=m, verts=verts)
    return verts


def add_rounded_box(bm, center, half_extents, rot_euler=(0.0, 0.0, 0.0), bevel_width=0.012, bevel_segs=3):
    ret = bmesh.ops.create_cube(bm, size=2.0)
    verts = ret["verts"]
    bmesh.ops.transform(bm, matrix=Matrix.Diagonal((half_extents[0], half_extents[1], half_extents[2], 1.0)), verts=verts)
    edges = list({e for v in verts for e in v.link_edges})
    bmesh.ops.bevel(bm, geom=edges, offset=bevel_width, segments=bevel_segs, affect="EDGES", clamp_overlap=True)
    all_v = list({v for f in bm.faces for v in f.verts})
    m = Matrix.Translation(Vector(center)) @ Euler(rot_euler, "XYZ").to_matrix().to_4x4()
    bmesh.ops.transform(bm, matrix=m, verts=all_v)


def add_loft_along_z(bm, rings, segments=26, cap_bottom=True, cap_top=True, profile_fn=None):
    ring_verts = []
    for r_idx, (z, cx, cy, rx, ry) in enumerate(rings):
        verts = []
        for i in range(segments):
            ang = 2.0 * math.pi * i / segments
            ca = math.cos(ang)
            sa = math.sin(ang)
            sx, sy, dy = 1.0, 1.0, 0.0
            if profile_fn is not None:
                sx, sy, dy = profile_fn(ang, r_idx)
            verts.append(bm.verts.new((cx + ca * rx * sx, cy + sa * ry * sy + dy, z)))
        ring_verts.append(verts)

    for r_idx in range(len(ring_verts) - 1):
        r0 = ring_verts[r_idx]
        r1 = ring_verts[r_idx + 1]
        for i in range(segments):
            j = (i + 1) % segments
            bm.faces.new((r0[i], r0[j], r1[j], r1[i]))

    if cap_bottom and ring_verts:
        z0, cx0, cy0, rx0, ry0 = rings[0]
        vc = bm.verts.new((cx0, cy0, z0 - 0.16 * min(rx0, ry0)))
        r0 = ring_verts[0]
        for i in range(segments):
            j = (i + 1) % segments
            bm.faces.new((r0[j], r0[i], vc))

    if cap_top and ring_verts:
        zn, cxn, cyn, rxn, ryn = rings[-1]
        vc = bm.verts.new((cxn, cyn, zn + 0.16 * min(rxn, ryn)))
        rn = ring_verts[-1]
        for i in range(segments):
            j = (i + 1) % segments
            bm.faces.new((rn[i], rn[j], vc))


def eval_catmull_rom(pts, num_samples):
    p = [pts[0]] + list(pts) + [pts[-1]]
    out = []
    n_seg = len(pts) - 1
    for s in range(num_samples):
        u_total = (s / float(num_samples - 1)) * n_seg
        seg = min(int(math.floor(u_total)), n_seg - 1)
        t = u_total - seg
        t2 = t * t
        t3 = t2 * t
        p0, p1, p2, p3 = p[seg], p[seg + 1], p[seg + 2], p[seg + 3]
        vals = []
        for k in range(len(p0)):
            v = 0.5 * (
                (2.0 * p1[k])
                + (-p0[k] + p2[k]) * t
                + (2.0 * p0[k] - 5.0 * p1[k] + 4.0 * p2[k] - p3[k]) * t2
                + (-p0[k] + 3.0 * p1[k] - 3.0 * p2[k] + p3[k]) * t3
            )
            vals.append(v)
        out.append(tuple(vals))
    return out


def add_spline_tube(bm, control_pts, samples=16, segments=16, cap_start=True, cap_end=True, groove_amp=0.0, groove_freq=5):
    pts = eval_catmull_rom(control_pts, samples)
    centers = [Vector((q[0], q[1], q[2])) for q in pts]

    ring_verts = []
    prev_side = None
    for idx, q in enumerate(pts):
        c = centers[idx]
        if idx == 0:
            t = (centers[1] - centers[0]).normalized()
        elif idx == len(centers) - 1:
            t = (centers[-1] - centers[-2]).normalized()
        else:
            t = (centers[idx + 1] - centers[idx - 1]).normalized()

        if prev_side is None:
            ref = Vector((1.0, 0.0, 0.0)) if abs(t.x) < 0.85 else Vector((0.0, 1.0, 0.0))
            perp = t.cross(ref).normalized()
            side = perp.cross(t).normalized()
        else:
            side = prev_side - t * prev_side.dot(t)
            side = Vector((1.0, 0.0, 0.0)) if side.length < 1e-5 else side.normalized()
            perp = t.cross(side).normalized()
        prev_side = side

        rx, ry = q[3], q[4]
        u_frac = idx / float(max(1, len(pts) - 1))
        verts = []
        for i in range(segments):
            ang = 2.0 * math.pi * i / segments
            g = 1.0 + groove_amp * math.sin(groove_freq * ang + u_frac * 0.9) * math.sin(u_frac * math.pi)
            off = side * (math.cos(ang) * rx * g) + perp * (math.sin(ang) * ry * g)
            verts.append(bm.verts.new(c + off))
        ring_verts.append(verts)

    for r_idx in range(len(ring_verts) - 1):
        r0 = ring_verts[r_idx]
        r1 = ring_verts[r_idx + 1]
        for i in range(segments):
            j = (i + 1) % segments
            bm.faces.new((r0[i], r0[j], r1[j], r1[i]))

    if cap_start and ring_verts:
        t0 = (centers[1] - centers[0]).normalized()
        vc = bm.verts.new(centers[0] - t0 * (0.40 * min(pts[0][3], pts[0][4])))
        r0 = ring_verts[0]
        for i in range(segments):
            j = (i + 1) % segments
            bm.faces.new((r0[j], r0[i], vc))

    if cap_end and ring_verts:
        tn = (centers[-1] - centers[-2]).normalized()
        vc = bm.verts.new(centers[-1] + tn * (0.40 * min(pts[-1][3], pts[-1][4])))
        rn = ring_verts[-1]
        for i in range(segments):
            j = (i + 1) % segments
            bm.faces.new((rn[i], rn[j], vc))


def project_point_onto_front_surface(bvh, x, z, offset_along_normal=0.0025):
    """Raycast from front (+Y) onto face mesh so smile/eyebrows/lashes hug the face cleanly!"""
    hit_loc, hit_nrm, _, _ = bvh.ray_cast(Vector((x, 0.35, z)), Vector((0.0, -1.0, 0.0)), 0.50)
    if hit_loc is not None:
        return hit_loc + hit_nrm.normalized() * offset_along_normal
    return Vector((x, 0.138, z))


def join_objects(objs, target_name):
    bpy.ops.object.select_all(action="DESELECT")
    for o in objs:
        o.select_set(True)
    bpy.context.view_layer.objects.active = objs[0]
    bpy.ops.object.join()
    res = bpy.context.view_layer.objects.active
    res.name = target_name
    return res


# =============================================================================
# 4. Sculpted Body & Clothing Parts (Height = 1.720 m, Facing +Y, Up +Z)
# =============================================================================

def build_pelvis(col, mats):
    """Sculpted jeans hips/pelvis + waistband + back pockets + slim brown belt + buckle."""
    jeans_obj = make_mesh_obj("pelvis_jeans", col)
    bm = bmesh.new()

    def pelvis_profile(ang, r_idx):
        sa = math.sin(ang)
        sx, sy, dy = 1.0, 1.0, 0.0
        if sa < 0.0 and 1 <= r_idx <= 4:
            butt_w = math.sin(((r_idx - 0.5) / 4.5) * math.pi)
            sy = 1.0 + 0.14 * (-sa) * butt_w
            dy = -0.006 * butt_w
        if sa > 0.0 and 2 <= r_idx <= 5:
            sy = 0.94
        return sx, sy, dy

    rings = [
        (0.715, 0.0, -0.003, 0.156, 0.096),
        (0.752, 0.0, -0.004, 0.180, 0.114),
        (0.798, 0.0, -0.005, 0.185, 0.120),
        (0.844, 0.0, -0.003, 0.178, 0.115),
        (0.888, 0.0, -0.001, 0.164, 0.107),
        (0.922, 0.0,  0.000, 0.152, 0.101),
        (0.952, 0.0,  0.000, 0.149, 0.099),
    ]
    add_loft_along_z(bm, rings, segments=26, cap_bottom=True, cap_top=True, profile_fn=pelvis_profile)

    # Subtle sculpted back pockets on jeans
    for side in (-1.0, 1.0):
        add_ellipsoid(bm, (side * 0.076, -0.120, 0.824), (0.046, 0.014, 0.046), rot_euler=(0.06, 0.0, side * 0.24), subdivisions=2)

    bm.to_mesh(jeans_obj.data)
    bm.free()
    voxel_fuse_and_smooth(jeans_obj, voxel_size=0.0082, smooth_iters=8, smooth_factor=0.45, target_tris=820)
    assign_single_material(jeans_obj, mats["jeans"])

    # Slim dark-brown waist belt around z = 0.922 .. 0.952
    belt_obj = make_mesh_obj("pelvis_belt", col)
    bm = bmesh.new()
    belt_rings = [
        (0.922, 0.0, 0.000, 0.154, 0.104),
        (0.927, 0.0, 0.000, 0.160, 0.109),
        (0.947, 0.0, 0.000, 0.160, 0.109),
        (0.952, 0.0, 0.000, 0.153, 0.103),
    ]
    add_loft_along_z(bm, belt_rings, segments=28, cap_bottom=True, cap_top=True)
    add_ellipsoid(bm, (0.0, 0.111, 0.937), (0.022, 0.010, 0.019), subdivisions=2)
    bm.to_mesh(belt_obj.data)
    bm.free()
    finalize_mesh_part(belt_obj, subsurf_levels=0, target_tris=280)
    assign_single_material(belt_obj, mats["belt"])

    pelvis = join_objects([jeans_obj, belt_obj], "pelvis")
    finalize_mesh_part(pelvis, subsurf_levels=0)
    set_origin_world(pelvis, (0.0, 0.0, 0.785))
    return pelvis


def build_treat_bag(col, mats):
    """Crisp, cute beveled rectangular caramel-tan treat pouch clipped onto the right hip (+X) belt."""
    pouch_body = make_mesh_obj("treat_bag_body", col)
    bm = bmesh.new()
    px, py, pz = 0.188, 0.028, 0.858
    rot_bag = (0.0, 0.10, -0.22)
    add_rounded_box(bm, (px, py, pz), (0.036, 0.056, 0.064), rot_euler=rot_bag, bevel_width=0.015, bevel_segs=3)
    bm.to_mesh(pouch_body.data)
    bm.free()
    finalize_mesh_part(pouch_body, subsurf_levels=0, target_tris=260)
    assign_single_material(pouch_body, mats["treat_bag"])

    # Clean sculpted overhanging top flap
    pouch_flap = make_mesh_obj("treat_bag_flap", col)
    bm = bmesh.new()
    add_rounded_box(bm, (px + 0.011, py + 0.003, pz + 0.036), (0.036, 0.059, 0.029), rot_euler=(0.0, 0.16, -0.22), bevel_width=0.012, bevel_segs=3)
    bm.to_mesh(pouch_flap.data)
    bm.free()
    finalize_mesh_part(pouch_flap, subsurf_levels=0, target_tris=200)
    assign_single_material(pouch_flap, mats["treat_bag"])

    # Belt loop strap + neat dark-brown snap button on outer face of flap
    strap_obj = make_mesh_obj("treat_bag_strap", col)
    bm = bmesh.new()
    add_rounded_box(bm, (px - 0.022, py - 0.004, 0.933), (0.014, 0.022, 0.024), rot_euler=(0.0, 0.0, -0.22), bevel_width=0.005, bevel_segs=2)
    add_ellipsoid(bm, (px + 0.047, py + 0.011, pz + 0.016), (0.009, 0.011, 0.011), subdivisions=2)
    bm.to_mesh(strap_obj.data)
    bm.free()
    finalize_mesh_part(strap_obj, subsurf_levels=0, target_tris=120)
    assign_single_material(strap_obj, mats["belt"])

    bag = join_objects([pouch_body, pouch_flap, strap_obj], "treat_bag")
    finalize_mesh_part(bag, subsurf_levels=0)
    set_origin_world(bag, (0.168, 0.022, 0.930))
    return bag


def build_torso(col, mats):
    """Matte lavender short-sleeve t-shirt torso with graceful feminine shoulders & crew collar."""
    torso = make_mesh_obj("torso", col)
    bm = bmesh.new()

    def torso_profile(ang, r_idx):
        sa = math.sin(ang)
        sx, sy, dy = 1.0, 1.0, 0.0
        if sa > 0.0 and 4 <= r_idx <= 6:
            w = 1.0 if r_idx == 5 else 0.65
            sy = 1.0 + 0.22 * (sa ** 1.3) * w
            dy = 0.008 * w
        if sa < 0.0 and 5 <= r_idx <= 7:
            sy = 0.96
        return sx, sy, dy

    rings = [
        (0.916, 0.0,  0.000, 0.144, 0.096),  # Tucked cleanly inside waistband
        (0.956, 0.0,  0.002, 0.141, 0.095),  # Narrow cozy waist
        (1.012, 0.0,  0.004, 0.142, 0.098),
        (1.074, 0.0,  0.006, 0.152, 0.105),
        (1.132, 0.0,  0.008, 0.163, 0.112),  # Chest
        (1.184, 0.0,  0.003, 0.168, 0.109),  # Upper chest
        (1.224, 0.0, -0.003, 0.166, 0.096),  # Soft natural sloped shoulders (NOT boxy!)
        (1.258, 0.0, -0.004, 0.130, 0.084),  # Graceful trapezius slope
        (1.284, 0.0, -0.001, 0.078, 0.070),  # Crew-neck collar base
    ]
    add_loft_along_z(bm, rings, segments=28, cap_bottom=True, cap_top=True, profile_fn=torso_profile)

    # Gentle rounded shoulder caps sloping naturally downward into sleeves
    for side in (-1.0, 1.0):
        add_ellipsoid(bm, (side * 0.154, -0.005, 1.216), (0.056, 0.060, 0.052), rot_euler=(0.0, side * 0.28, 0.0), subdivisions=3)

    # Subtle crew-neck collar rib ring
    collar_pts = []
    for i in range(23):
        ang = 2.0 * math.pi * i / 22.0
        cx = 0.068 * math.cos(ang)
        cy = 0.064 * math.sin(ang) + 0.006
        cz = 1.276 - 0.015 * max(0.0, math.sin(ang))
        collar_pts.append((cx, cy, cz, 0.012, 0.010))
    add_spline_tube(bm, collar_pts, samples=24, segments=8, cap_start=False, cap_end=False)

    bm.to_mesh(torso.data)
    bm.free()
    voxel_fuse_and_smooth(torso, voxel_size=0.0076, smooth_iters=10, smooth_factor=0.48, target_tris=920)
    finalize_mesh_part(torso, subsurf_levels=0)
    assign_single_material(torso, mats["shirt"])
    set_origin_world(torso, (0.0, 0.0, 0.925))
    return torso


def build_neck(col, mats):
    """Smooth warm-skin neck connecting torso collar cleanly up into head base."""
    neck = make_mesh_obj("neck", col)
    bm = bmesh.new()
    rings = [
        (1.250, 0.0,  0.002, 0.062, 0.060),
        (1.280, 0.0,  0.004, 0.053, 0.053),
        (1.318, 0.0,  0.006, 0.049, 0.049),
        (1.360, 0.0,  0.008, 0.051, 0.051),
        (1.390, 0.0,  0.008, 0.058, 0.058),
    ]
    add_loft_along_z(bm, rings, segments=20, cap_bottom=True, cap_top=True)
    bm.to_mesh(neck.data)
    bm.free()
    finalize_mesh_part(neck, subsurf_levels=1, target_tris=240)
    assign_single_material(neck, mats["skin"])
    set_origin_world(neck, (0.0, 0.004, 1.278))
    return neck


def build_head_and_face(col, mats):
    """
    Smooth, appealing slightly-chibi young-adult cartoon head (clean heart-oval contour,
    delicate sculpted nose, rounded ears), surface-projected warm eyebrows & cute friendly smile!
    Returns (head_obj, head_skin_bvh) so build_eyes can nest eyes perfectly against the face!
    """
    head_skin = make_mesh_obj("head_skin_base", col)
    bm = bmesh.new()

    # Smooth heart-oval cartoon head loft (clean cheeks & delicate rounded chin — ZERO lumpy sides!)
    def head_profile(ang, r_idx):
        sa = math.sin(ang)
        sx, sy, dy = 1.0, 1.0, 0.0
        # Slight graceful rounding across front face
        if sa > 0.0 and 2 <= r_idx <= 6:
            sy = 1.03
        # Gentle fuller cranium in upper back
        if sa < 0.0 and r_idx >= 5:
            sy = 1.05
        return sx, sy, dy

    head_rings = [
        (1.356, 0.0,  0.030, 0.044, 0.042),  # Delicate rounded chin tip
        (1.380, 0.0,  0.022, 0.088, 0.086),  # Lower jaw
        (1.412, 0.0,  0.012, 0.118, 0.116),  # Mouth / lower cheeks
        (1.448, 0.0,  0.006, 0.136, 0.132),  # Soft warm cheeks
        (1.488, 0.0,  0.002, 0.142, 0.138),  # Eye level
        (1.535, 0.0, -0.002, 0.145, 0.142),  # Forehead
        (1.585, 0.0, -0.006, 0.138, 0.136),  # Upper cranium
        (1.630, 0.0, -0.010, 0.110, 0.110),  # Top dome
        (1.656, 0.0, -0.012, 0.058, 0.058),  # Crown
    ]
    add_loft_along_z(bm, head_rings, segments=32, cap_bottom=True, cap_top=True, profile_fn=head_profile)

    # Small delicate sculpted cartoon nose (bridge + cute tiny rounded tip)
    add_ellipsoid(bm, (0.0, 0.142, 1.454), (0.015, 0.024, 0.014), rot_euler=(-0.18, 0.0, 0.0), subdivisions=3)
    add_ellipsoid(bm, (0.0, 0.134, 1.466), (0.011, 0.016, 0.018), rot_euler=(-0.22, 0.0, 0.0), subdivisions=2)

    # Cute rounded ears on left and right
    for side in (-1.0, 1.0):
        add_ellipsoid(bm, (side * 0.140, -0.004, 1.472), (0.024, 0.026, 0.038), rot_euler=(0.0, side * 0.12, side * -0.16), subdivisions=3)

    bm.to_mesh(head_skin.data)
    bm.free()

    voxel_fuse_and_smooth(head_skin, voxel_size=0.0056, smooth_iters=14, smooth_factor=0.50, target_tris=1500)

    # Gently carve smooth subtle eye sockets & ear hollows
    for v in head_skin.data.vertices:
        co = v.co
        if co.y > 0.065:
            for side in (-1.0, 1.0):
                dx = (co.x - side * 0.058) / 0.040
                dz = (co.z - 1.486) / 0.036
                d2 = dx * dx + dz * dz
                if d2 < 1.0:
                    co.y -= ((1.0 - d2) ** 2) * 0.017
        for side in (-1.0, 1.0):
            dx = (co.x - side * 0.148) / 0.018
            dy = (co.y - 0.005) / 0.015
            dz = (co.z - 1.470) / 0.020
            d2 = dx * dx + dy * dy + dz * dz
            if d2 < 1.0 and co.y > -0.008:
                co.y -= ((1.0 - d2) ** 2) * 0.006
    head_skin.data.update()
    recalc_normals_outward(head_skin)
    shade_smooth(head_skin)
    assign_single_material(head_skin, mats["head_skin"])

    # Build BVH on the final face skin surface so eyebrows, smile, and eyes hug the face with 100% precision!
    bm_tmp = bmesh.new()
    bm_tmp.from_mesh(head_skin.data)
    face_bvh = BVHTree.FromBMesh(bm_tmp)
    bm_tmp.free()

    # 2. Well-defined sculpted brown eyebrows projected cleanly onto the brow!
    brows_obj = make_mesh_obj("head_eyebrows", col)
    bm = bmesh.new()
    for side in (-1.0, 1.0):
        raw_pts = [
            (side * 0.025, 1.531, 0.0068, 0.0052),
            (side * 0.057, 1.542, 0.0080, 0.0058),
            (side * 0.090, 1.532, 0.0060, 0.0046),
        ]
        proj = []
        for rx_p, rz_p, r1, r2 in raw_pts:
            sp = project_point_onto_front_surface(face_bvh, rx_p, rz_p, offset_along_normal=0.0022)
            proj.append((sp.x, sp.y, sp.z, r1, r2))
        add_spline_tube(bm, proj, samples=10, segments=8, cap_start=True, cap_end=True)
    bm.to_mesh(brows_obj.data)
    bm.free()
    finalize_mesh_part(brows_obj, subsurf_levels=0, target_tris=200)
    assign_single_material(brows_obj, mats["eyebrows"])

    # 3. Warm friendly gentle smile projected cleanly PROUD of the face skin (ZERO burial!)
    mouth_obj = make_mesh_obj("head_mouth", col)
    bm = bmesh.new()
    smile_specs = [
        (-0.036, 1.425, 0.0022, 0.0022),
        (-0.019, 1.417, 0.0038, 0.0030),
        ( 0.000, 1.414, 0.0042, 0.0032),
        ( 0.019, 1.417, 0.0038, 0.0030),
        ( 0.036, 1.425, 0.0022, 0.0022),
    ]
    smile_proj = []
    for sx_p, sz_p, r1, r2 in smile_specs:
        sp = project_point_onto_front_surface(face_bvh, sx_p, sz_p, offset_along_normal=0.0016)
        smile_proj.append((sp.x, sp.y, sp.z, r1, r2))
    add_spline_tube(bm, smile_proj, samples=14, segments=8, cap_start=True, cap_end=True)
    bm.to_mesh(mouth_obj.data)
    bm.free()
    finalize_mesh_part(mouth_obj, subsurf_levels=0, target_tris=180)
    assign_single_material(mouth_obj, mats["mouth"])

    head = join_objects([head_skin, brows_obj, mouth_obj], "head")
    finalize_mesh_part(head, subsurf_levels=0)
    set_origin_world(head, (0.0, 0.008, 1.352))
    return head, face_bvh


def build_eyes(col, mats, face_bvh):
    """
    Big, warm, expressive brown cartoon eyes matching the Toy Poodle's appeal:
    off-white sclera + warm dark-brown iris + deep pupil + crisp twin catchlights + bold clean upper lash!
    """
    sclera_obj = make_mesh_obj("eyes_sclera", col)
    iris_obj = make_mesh_obj("eyes_iris", col)
    pupil_obj = make_mesh_obj("eyes_pupil", col)
    lash_obj = make_mesh_obj("eyes_lashes", col)

    bm_s = bmesh.new()
    bm_i = bmesh.new()
    bm_p = bmesh.new()
    bm_l = bmesh.new()

    for side in (-1.0, 1.0):
        ex = side * 0.058
        ez = 1.486
        surf_pt = project_point_onto_front_surface(face_bvh, ex, ez, offset_along_normal=-0.004)
        ey = surf_pt.y
        yaw = -side * 0.25

        # Larger cozy expressive sclera dome nestled neatly into socket
        add_ellipsoid(bm_s, (ex, ey, ez), (0.0345, 0.0195, 0.0345), rot_euler=(0.0, 0.0, yaw), subdivisions=3)

        # Warm glossy dark-chocolate iris
        ix = ex - side * 0.001
        iy = ey + 0.0088
        iz = ez - 0.0005
        add_ellipsoid(bm_i, (ix, iy, iz), (0.0255, 0.0155, 0.0268), rot_euler=(0.0, 0.0, yaw), subdivisions=3)

        # Deep glossy pupil center for soulful expression
        add_ellipsoid(bm_p, (ix, iy + 0.0062, iz), (0.0145, 0.0110, 0.0155), rot_euler=(0.0, 0.0, yaw), subdivisions=2)

        # Crisp twin catchlights (bright upper-right + gentle lower-left sparkle!)
        add_ellipsoid(bm_s, (ix + 0.0088, iy + 0.0150, iz + 0.0095), (0.0064, 0.0042, 0.0064), subdivisions=2)
        add_ellipsoid(bm_s, (ix - 0.0075, iy + 0.0146, iz - 0.0082), (0.0032, 0.0026, 0.0032), subdivisions=2)

        # Expressive dark upper lash arc hugging the top rim of the eye
        lash_specs = [
            (ex - side * 0.032, ez + 0.008, 0.0038, 0.0032),
            (ex - side * 0.013, ez + 0.029, 0.0052, 0.0044),
            (ex + side * 0.015, ez + 0.030, 0.0055, 0.0046),
            (ex + side * 0.036, ez + 0.014, 0.0042, 0.0034),
        ]
        lash_proj = []
        for lx_p, lz_p, r1, r2 in lash_specs:
            sp = project_point_onto_front_surface(face_bvh, lx_p, lz_p, offset_along_normal=0.0095)
            lash_proj.append((sp.x, sp.y, sp.z, r1, r2))
        add_spline_tube(bm_l, lash_proj, samples=10, segments=8, cap_start=True, cap_end=True)

    bm_s.to_mesh(sclera_obj.data); bm_s.free()
    bm_i.to_mesh(iris_obj.data); bm_i.free()
    bm_p.to_mesh(pupil_obj.data); bm_p.free()
    bm_l.to_mesh(lash_obj.data); bm_l.free()

    finalize_mesh_part(sclera_obj, subsurf_levels=0, target_tris=340)
    finalize_mesh_part(iris_obj, subsurf_levels=0, target_tris=240)
    finalize_mesh_part(pupil_obj, subsurf_levels=0, target_tris=120)
    finalize_mesh_part(lash_obj, subsurf_levels=0, target_tris=180)

    assign_single_material(sclera_obj, mats["eye_white"])
    assign_single_material(iris_obj, mats["eyes"])
    assign_single_material(pupil_obj, mats["eye_pupil"])
    assign_single_material(lash_obj, mats["eyebrows"])

    eyes = join_objects([sclera_obj, iris_obj, pupil_obj, lash_obj], "eyes")
    finalize_mesh_part(eyes, subsurf_levels=0)
    set_origin_world(eyes, (0.0, 0.115, 1.486))
    return eyes


def build_hair_cap(col, mats):
    """
    Sculpted warm chestnut-brown hair cap + graceful side-swept curved bangs + sculpted directional
    volume locks (ZERO individual hair strands, ZERO zebra UV stripes).
    """
    hair = make_mesh_obj("hair", col)
    bm = bmesh.new()

    # Main smooth sculpted cranial hair dome
    add_ellipsoid(bm, (0.0, -0.024, 1.542), (0.156, 0.154, 0.142), subdivisions=4)
    # Back gathering pulled up toward the high ponytail base
    add_ellipsoid(bm, (0.0, -0.088, 1.560), (0.118, 0.095, 0.108), rot_euler=(-0.34, 0.0, 0.0), subdivisions=3)
    # Lower nape hair coverage behind ears
    add_ellipsoid(bm, (0.0, -0.068, 1.462), (0.118, 0.092, 0.082), subdivisions=3)

    # Side-swept bangs matching `owner_turnaround_sheet.png` (parted slightly to character's right/+X)
    bang_right = [
        ( 0.044,  0.068, 1.652, 0.046, 0.034),
        ( 0.106,  0.092, 1.608, 0.054, 0.038),
        ( 0.136,  0.066, 1.554, 0.044, 0.034),
        ( 0.138,  0.018, 1.500, 0.028, 0.026),
    ]
    add_spline_tube(bm, bang_right, samples=14, segments=12, cap_start=True, cap_end=True)

    bang_main = [
        ( 0.062,  0.068, 1.650, 0.050, 0.036),
        ( 0.015,  0.118, 1.618, 0.056, 0.036),
        (-0.064,  0.116, 1.588, 0.052, 0.034),
        (-0.122,  0.080, 1.546, 0.042, 0.032),
        (-0.136,  0.020, 1.498, 0.028, 0.024),
    ]
    add_spline_tube(bm, bang_main, samples=16, segments=12, cap_start=True, cap_end=True)

    bang_left = [
        (-0.042,  0.074, 1.648, 0.046, 0.032),
        (-0.110,  0.086, 1.602, 0.048, 0.034),
        (-0.142,  0.046, 1.542, 0.036, 0.030),
        (-0.138, -0.008, 1.488, 0.024, 0.022),
    ]
    add_spline_tube(bm, bang_left, samples=14, segments=12, cap_start=True, cap_end=True)

    # Smooth sculpted clay crown sweeps leading back to the ponytail tie
    for x_mid in (-0.092, -0.046, 0.0, 0.046, 0.092):
        ridge = [
            (x_mid * 0.72,  0.056, 1.642 - abs(x_mid) * 0.30, 0.030, 0.022),
            (x_mid * 0.90, -0.015, 1.654 - abs(x_mid) * 0.36, 0.034, 0.024),
            (x_mid * 0.54, -0.092, 1.628 - abs(x_mid) * 0.24, 0.030, 0.023),
            (x_mid * 0.14, -0.144, 1.592,                     0.022, 0.020),
        ]
        add_spline_tube(bm, ridge, samples=12, segments=10, cap_start=True, cap_end=True)

    bm.to_mesh(hair.data)
    bm.free()

    voxel_fuse_and_smooth(hair, voxel_size=0.0068, smooth_iters=10, smooth_factor=0.45, target_tris=1250)

    for v in hair.data.vertices:
        co = v.co
        if co.y > 0.050 and co.z < 1.558:
            rad_xz = math.sqrt((co.x / 0.138) ** 2 + ((co.z - 1.466) / 0.104) ** 2)
            if rad_xz < 1.0:
                co.y -= (1.0 - rad_xz) * 0.044
    hair.data.update()
    finalize_mesh_part(hair, subsurf_levels=0)
    assign_single_material(hair, mats["hair"])
    set_origin_world(hair, (0.0, -0.010, 1.530))
    return hair


def build_ponytail(col, mats):
    """
    Lush sculpted chestnut-brown ponytail with clearly visible soft lavender hair tie
    at pivot `(0.0, -0.152, 1.598)`, arching up to `z = 1.720 m` and sweeping gracefully down!
    """
    # 1. Clearly readable lavender hair band (scrunchie ring) wrapping the ponytail base
    tie_obj = make_mesh_obj("ponytail_tie", col)
    bm = bmesh.new()
    pivot = Vector((0.0, -0.156, 1.602))
    axis = Vector((0.0, -0.78, 0.62)).normalized()
    right = Vector((1.0, 0.0, 0.0))
    up_t = axis.cross(right).normalized()
    tie_pts = []
    for i in range(21):
        ang = 2.0 * math.pi * i / 20.0
        pt = pivot + right * (0.044 * math.cos(ang)) + up_t * (0.044 * math.sin(ang))
        tie_pts.append((pt.x, pt.y, pt.z, 0.020, 0.020))
    add_spline_tube(bm, tie_pts, samples=22, segments=10, cap_start=False, cap_end=False)
    bm.to_mesh(tie_obj.data)
    bm.free()
    finalize_mesh_part(tie_obj, subsurf_levels=0, target_tris=220)
    assign_single_material(tie_obj, mats["shirt"])

    # 2. Lush S-curved sculpted ponytail with chunky integrated clay locks
    tail_obj = make_mesh_obj("ponytail_hair", col)
    bm = bmesh.new()

    main_curve = [
        (0.0, -0.156, 1.602, 0.028, 0.028),
        (0.0, -0.200, 1.656, 0.064, 0.056),
        (0.0, -0.248, 1.664, 0.080, 0.070),
        (0.0, -0.282, 1.584, 0.082, 0.070),
        (0.0, -0.278, 1.482, 0.072, 0.062),
        (0.0, -0.266, 1.392, 0.054, 0.046),
        (0.0, -0.288, 1.332, 0.028, 0.026),
        (0.0, -0.320, 1.326, 0.010, 0.010),
    ]
    add_spline_tube(bm, main_curve, samples=22, segments=18, cap_start=True, cap_end=True, groove_amp=0.06, groove_freq=6)

    for side in (-1.0, 1.0):
        flank = [
            (side * 0.012, -0.164, 1.608, 0.024, 0.024),
            (side * 0.046, -0.220, 1.650, 0.042, 0.038),
            (side * 0.056, -0.266, 1.568, 0.044, 0.040),
            (side * 0.046, -0.264, 1.468, 0.038, 0.034),
            (side * 0.022, -0.268, 1.376, 0.024, 0.022),
            (side * 0.008, -0.292, 1.338, 0.011, 0.011),
        ]
        add_spline_tube(bm, flank, samples=14, segments=10, cap_start=True, cap_end=True)

    crest = [
        (0.0, -0.162, 1.614, 0.024, 0.020),
        (0.0, -0.212, 1.686, 0.046, 0.034),
        (0.0, -0.266, 1.674, 0.050, 0.036),
        (0.0, -0.298, 1.580, 0.044, 0.034),
        (0.0, -0.290, 1.462, 0.032, 0.026),
        (0.0, -0.284, 1.370, 0.018, 0.018),
    ]
    add_spline_tube(bm, crest, samples=14, segments=10, cap_start=True, cap_end=True)

    bm.to_mesh(tail_obj.data)
    bm.free()
    voxel_fuse_and_smooth(tail_obj, voxel_size=0.0068, smooth_iters=10, smooth_factor=0.45, target_tris=960)
    assign_single_material(tail_obj, mats["hair"])

    ponytail = join_objects([tail_obj, tie_obj], "ponytail")
    finalize_mesh_part(ponytail, subsurf_levels=0)
    set_origin_world(ponytail, (0.0, -0.156, 1.602))
    return ponytail


def build_arm_chain(col, mats, side):
    """
    Articulated UpperArm (sleek lavender short sleeve + smooth upper skin), Forearm (skin),
    and Stylized 5-Finger Hand in clean neutral A-pose (24 deg outward from vertical).
    """
    sfx = "l" if side < 0 else "r"
    ang = math.radians(ARM_A_POSE_ANGLE_DEG)
    axis_dir = Vector((side * math.sin(ang), -0.02, -math.cos(ang))).normalized()

    shoulder_p = Vector((side * 0.166, -0.005, 1.216))
    sleeve_len = 0.160
    upper_len = 0.252
    forearm_len = 0.232
    elbow_p = shoulder_p + axis_dir * upper_len
    wrist_p = elbow_p + axis_dir * forearm_len

    # 1. Upper Arm = Lavender Short Sleeve + Skin Upper Arm
    sleeve_obj = make_mesh_obj(f"upper_arm_sleeve_{sfx}", col)
    bm = bmesh.new()
    sleeve_pts = [
        (shoulder_p.x - side * 0.014, shoulder_p.y, shoulder_p.z + 0.008, 0.056, 0.058),
        (shoulder_p.x + axis_dir.x * 0.036, shoulder_p.y + axis_dir.y * 0.036, shoulder_p.z + axis_dir.z * 0.036, 0.058, 0.060),
        (shoulder_p.x + axis_dir.x * 0.098, shoulder_p.y + axis_dir.y * 0.098, shoulder_p.z + axis_dir.z * 0.098, 0.056, 0.058),
        (shoulder_p.x + axis_dir.x * sleeve_len, shoulder_p.y + axis_dir.y * sleeve_len, shoulder_p.z + axis_dir.z * sleeve_len, 0.055, 0.057),
        (shoulder_p.x + axis_dir.x * (sleeve_len + 0.005), shoulder_p.y + axis_dir.y * (sleeve_len + 0.005), shoulder_p.z + axis_dir.z * (sleeve_len + 0.005), 0.047, 0.049),
    ]
    add_spline_tube(bm, sleeve_pts, samples=10, segments=18, cap_start=True, cap_end=True)
    bm.to_mesh(sleeve_obj.data)
    bm.free()
    finalize_mesh_part(sleeve_obj, subsurf_levels=1, target_tris=280)
    assign_single_material(sleeve_obj, mats["shirt"])

    uarm_skin = make_mesh_obj(f"upper_arm_skin_{sfx}", col)
    bm = bmesh.new()
    s_start = shoulder_p + axis_dir * (sleeve_len - 0.040)
    uarm_pts = [
        (s_start.x, s_start.y, s_start.z, 0.042, 0.044),
        (shoulder_p.x + axis_dir.x * (sleeve_len + 0.014), shoulder_p.y + axis_dir.y * (sleeve_len + 0.014), shoulder_p.z + axis_dir.z * (sleeve_len + 0.014), 0.041, 0.043),
        (elbow_p.x, elbow_p.y, elbow_p.z, 0.039, 0.040),
    ]
    add_spline_tube(bm, uarm_pts, samples=8, segments=16, cap_start=True, cap_end=True)
    add_ellipsoid(bm, elbow_p, (0.039, 0.040, 0.039), subdivisions=2)
    bm.to_mesh(uarm_skin.data)
    bm.free()
    finalize_mesh_part(uarm_skin, subsurf_levels=1, target_tris=220)
    assign_single_material(uarm_skin, mats["skin"])

    upper_arm = join_objects([sleeve_obj, uarm_skin], f"upper_arm_{sfx}")
    finalize_mesh_part(upper_arm, subsurf_levels=0)
    set_origin_world(upper_arm, shoulder_p)

    # 2. Forearm (matched exact elbow radius -> seamless elbow transition!)
    forearm = make_mesh_obj(f"forearm_{sfx}", col)
    bm = bmesh.new()
    mid_f = elbow_p + axis_dir * (forearm_len * 0.45)
    f_pts = [
        (elbow_p.x, elbow_p.y, elbow_p.z, 0.039, 0.040),
        (mid_f.x, mid_f.y, mid_f.z, 0.036, 0.038),
        (wrist_p.x, wrist_p.y, wrist_p.z, 0.030, 0.032),
    ]
    add_spline_tube(bm, f_pts, samples=8, segments=16, cap_start=True, cap_end=True)
    add_ellipsoid(bm, elbow_p, (0.0385, 0.0395, 0.0385), subdivisions=2)
    add_ellipsoid(bm, wrist_p, (0.030, 0.032, 0.030), subdivisions=2)
    bm.to_mesh(forearm.data)
    bm.free()
    finalize_mesh_part(forearm, subsurf_levels=1, target_tris=240)
    assign_single_material(forearm, mats["skin"])
    set_origin_world(forearm, elbow_p)

    # 3. Stylized 5-finger cartoon hand
    hand = make_mesh_obj(f"hand_{sfx}", col)
    bm = bmesh.new()
    d_down = axis_dir
    d_fwd = Vector((0.0, 1.0, 0.0))
    d_out = d_fwd.cross(d_down).normalized()
    if d_out.x * side < 0:
        d_out = -d_out
    d_fwd = d_down.cross(d_out).normalized()
    if d_fwd.y < 0:
        d_fwd = -d_fwd

    palm_c = wrist_p + d_down * 0.043
    rot_m = Matrix((
        (d_out.x, d_fwd.x, d_down.x, 0.0),
        (d_out.y, d_fwd.y, d_down.y, 0.0),
        (d_out.z, d_fwd.z, d_down.z, 0.0),
        (0.0,     0.0,     0.0,      1.0),
    ))
    ret = bmesh.ops.create_icosphere(bm, subdivisions=3, radius=1.0)
    bmesh.ops.transform(
        bm,
        matrix=Matrix.Translation(palm_c) @ rot_m @ Matrix.Diagonal((0.021, 0.042, 0.045, 1.0)),
        verts=ret["verts"],
    )
    add_ellipsoid(bm, wrist_p + d_down * 0.005, (0.029, 0.031, 0.025), subdivisions=2)

    thumb_pts = [
        palm_c + d_fwd * 0.029 - d_out * 0.008 - d_down * 0.005,
        palm_c + d_fwd * 0.055 - d_out * 0.014 + d_down * 0.018,
        palm_c + d_fwd * 0.066 - d_out * 0.019 + d_down * 0.043,
    ]
    add_spline_tube(
        bm,
        [
            (thumb_pts[0].x, thumb_pts[0].y, thumb_pts[0].z, 0.0140, 0.0140),
            (thumb_pts[1].x, thumb_pts[1].y, thumb_pts[1].z, 0.0120, 0.0120),
            (thumb_pts[2].x, thumb_pts[2].y, thumb_pts[2].z, 0.0096, 0.0096),
        ],
        samples=7,
        segments=8,
        cap_start=True,
        cap_end=True,
    )

    finger_specs = [
        ( 0.027, 0.062, 0.0108),
        ( 0.008, 0.068, 0.0110),
        (-0.011, 0.062, 0.0104),
        (-0.030, 0.050, 0.0094),
    ]
    for f_off_y, f_len, f_rad in finger_specs:
        base = palm_c + d_fwd * f_off_y + d_down * 0.035
        mid = base + d_down * (f_len * 0.55) - d_out * 0.008
        tip = base + d_down * f_len - d_out * 0.018
        add_spline_tube(
            bm,
            [
                (base.x, base.y, base.z, f_rad, f_rad),
                (mid.x,  mid.y,  mid.z,  f_rad * 0.90, f_rad * 0.90),
                (tip.x,  tip.y,  tip.z,  f_rad * 0.72, f_rad * 0.72),
            ],
            samples=6,
            segments=8,
            cap_start=True,
            cap_end=True,
        )

    bm.to_mesh(hand.data)
    bm.free()
    voxel_fuse_and_smooth(hand, voxel_size=0.0044, smooth_iters=8, smooth_factor=0.45, target_tris=320)
    finalize_mesh_part(hand, subsurf_levels=0)
    assign_single_material(hand, mats["skin"])
    set_origin_world(hand, wrist_p)

    return upper_arm, forearm, hand


def build_leg_chain(col, mats, side):
    """
    Articulated Thigh (blue jeans), Shin (seamless knee + blue jeans + rolled cuff + skin ankle),
    and Foot (sleek cozy cream athletic sneaker with flush lavender wave, heel & laces!).
    """
    sfx = "l" if side < 0 else "r"
    hip_x = side * 0.095
    knee_x = side * 0.098
    ankle_x = side * 0.100

    hip_p = Vector((hip_x, 0.000, 0.785))
    knee_p = Vector((knee_x, 0.005, 0.485))
    ankle_p = Vector((ankle_x, 0.000, 0.125))

    # 1. Thigh (matched seamless radius at hip & knee!)
    thigh = make_mesh_obj(f"thigh_{sfx}", col)
    bm = bmesh.new()
    t_rings = [
        (0.476, knee_x, 0.005, 0.073, 0.077),
        (0.542, knee_x, 0.004, 0.079, 0.084),
        (0.628, hip_x,  0.001, 0.088, 0.094),
        (0.718, hip_x,  0.000, 0.096, 0.102),
        (0.786, hip_x,  0.000, 0.095, 0.100),
    ]
    add_loft_along_z(bm, t_rings, segments=22, cap_bottom=True, cap_top=True)
    add_ellipsoid(bm, hip_p, (0.094, 0.098, 0.090), subdivisions=2)
    add_ellipsoid(bm, knee_p, (0.072, 0.076, 0.072), subdivisions=2)
    bm.to_mesh(thigh.data)
    bm.free()
    voxel_fuse_and_smooth(thigh, voxel_size=0.0074, smooth_iters=8, smooth_factor=0.45, target_tris=420)
    finalize_mesh_part(thigh, subsurf_levels=0)
    assign_single_material(thigh, mats["jeans"])
    set_origin_world(thigh, hip_p)

    # 2. Shin (jeans lower leg + rolled cuff + warm skin ankle)
    shin_jeans = make_mesh_obj(f"shin_jeans_{sfx}", col)
    bm = bmesh.new()
    s_rings = [
        (0.168, ankle_x, 0.002, 0.067, 0.071),
        (0.174, ankle_x, 0.002, 0.075, 0.079),
        (0.214, ankle_x, 0.002, 0.075, 0.079),
        (0.220, ankle_x, 0.002, 0.067, 0.071),
        (0.298, ankle_x, -0.003, 0.069, 0.074),
        (0.390, knee_x,  -0.001, 0.074, 0.078),
        (0.478, knee_x,   0.005, 0.0725, 0.0765),
    ]
    add_loft_along_z(bm, s_rings, segments=22, cap_bottom=True, cap_top=True)
    add_ellipsoid(bm, knee_p, (0.0715, 0.0755, 0.0715), subdivisions=2)
    bm.to_mesh(shin_jeans.data)
    bm.free()
    voxel_fuse_and_smooth(shin_jeans, voxel_size=0.0070, smooth_iters=6, smooth_factor=0.42, target_tris=420)
    assign_single_material(shin_jeans, mats["jeans"])

    shin_ankle = make_mesh_obj(f"shin_ankle_{sfx}", col)
    bm = bmesh.new()
    a_rings = [
        (0.104, ankle_x, 0.000, 0.043, 0.047),
        (0.145, ankle_x, 0.002, 0.044, 0.048),
        (0.184, ankle_x, 0.002, 0.047, 0.051),
    ]
    add_loft_along_z(bm, a_rings, segments=16, cap_bottom=True, cap_top=True)
    bm.to_mesh(shin_ankle.data)
    bm.free()
    finalize_mesh_part(shin_ankle, subsurf_levels=0, target_tris=110)
    assign_single_material(shin_ankle, mats["skin"])

    shin = join_objects([shin_jeans, shin_ankle], f"shin_{sfx}")
    finalize_mesh_part(shin, subsurf_levels=0)
    set_origin_world(shin, knee_p)

    # 3. Foot = Sleek cozy cream athletic sneaker + off-white sole + flush lavender wave & laces!
    upper_obj = make_mesh_obj(f"foot_upper_{sfx}", col)
    bm = bmesh.new()
    add_ellipsoid(bm, (ankle_x, -0.012, 0.078), (0.062, 0.076, 0.050), subdivisions=3)
    add_ellipsoid(bm, (ankle_x,  0.072, 0.066), (0.063, 0.092, 0.043), subdivisions=3)
    add_ellipsoid(bm, (ankle_x,  0.128, 0.054), (0.057, 0.056, 0.032), subdivisions=3)
    add_ellipsoid(bm, (ankle_x,  0.032, 0.110), (0.046, 0.044, 0.034), rot_euler=(-0.35, 0.0, 0.0), subdivisions=2)
    bm.to_mesh(upper_obj.data)
    bm.free()
    voxel_fuse_and_smooth(upper_obj, voxel_size=0.0056, smooth_iters=8, smooth_factor=0.45, target_tris=360)
    for v in upper_obj.data.vertices:
        if v.co.z < 0.034:
            v.co.z = 0.034
    upper_obj.data.update()
    assign_single_material(upper_obj, mats["sneaker_cream"])

    sole_obj = make_mesh_obj(f"foot_sole_{sfx}", col)
    bm = bmesh.new()
    sole_rings = [
        (0.000, ankle_x, 0.048, 0.064, 0.130),
        (0.008, ankle_x, 0.048, 0.068, 0.136),
        (0.034, ankle_x, 0.048, 0.067, 0.134),
        (0.041, ankle_x, 0.048, 0.061, 0.126),
    ]
    add_loft_along_z(bm, sole_rings, segments=22, cap_bottom=True, cap_top=True)
    bm.to_mesh(sole_obj.data)
    bm.free()
    for v in sole_obj.data.vertices:
        if v.co.z < 0.001:
            v.co.z = 0.0
    sole_obj.data.update()
    finalize_mesh_part(sole_obj, subsurf_levels=0, target_tris=200)
    assign_single_material(sole_obj, mats["sneaker_sole"])

    # Flush lavender sport wave, heel collar, and crisp visible laces on instep
    accent_obj = make_mesh_obj(f"foot_accent_{sfx}", col)
    bm = bmesh.new()
    for s_side in (-1.0, 1.0):
        wave_pts = [
            (ankle_x + s_side * 0.053, -0.058, 0.056, 0.010, 0.016),
            (ankle_x + s_side * 0.059,  0.002, 0.046, 0.009, 0.014),
            (ankle_x + s_side * 0.058,  0.062, 0.052, 0.008, 0.013),
            (ankle_x + s_side * 0.049,  0.105, 0.045, 0.007, 0.010),
        ]
        add_spline_tube(bm, wave_pts, samples=8, segments=8, cap_start=True, cap_end=True)
    add_ellipsoid(bm, (ankle_x, -0.064, 0.066), (0.052, 0.020, 0.027), subdivisions=2)
    for ly, lz in ((0.062, 0.112), (0.086, 0.102), (0.108, 0.090)):
        lace_pts = [
            (ankle_x - 0.036, ly, lz - 0.003, 0.0075, 0.0062),
            (ankle_x,         ly + 0.005, lz + 0.004, 0.0080, 0.0065),
            (ankle_x + 0.036, ly, lz - 0.003, 0.0075, 0.0062),
        ]
        add_spline_tube(bm, lace_pts, samples=7, segments=8, cap_start=True, cap_end=True)
    bm.to_mesh(accent_obj.data)
    bm.free()
    finalize_mesh_part(accent_obj, subsurf_levels=0, target_tris=240)
    assign_single_material(accent_obj, mats["shirt"])

    foot = join_objects([upper_obj, sole_obj, accent_obj], f"foot_{sfx}")
    finalize_mesh_part(foot, subsurf_levels=0)
    set_origin_world(foot, ankle_p)

    return thigh, shin, foot


# =============================================================================
# 5. Assembly, Exact Height Normalization (1.7200 m), & UV Unwrapping
# =============================================================================

def assemble_owner(col, mats, textures_dir):
    pelvis = build_pelvis(col, mats)
    treat_bag = build_treat_bag(col, mats)
    torso = build_torso(col, mats)
    neck = build_neck(col, mats)
    head, face_bvh = build_head_and_face(col, mats)
    eyes = build_eyes(col, mats, face_bvh)
    hair = build_hair_cap(col, mats)
    ponytail = build_ponytail(col, mats)

    upper_arm_l, forearm_l, hand_l = build_arm_chain(col, mats, side=-1.0)
    upper_arm_r, forearm_r, hand_r = build_arm_chain(col, mats, side=+1.0)
    thigh_l, shin_l, foot_l = build_leg_chain(col, mats, side=-1.0)
    thigh_r, shin_r, foot_r = build_leg_chain(col, mats, side=+1.0)

    parts = {
        "pelvis": pelvis,
        "treat_bag": treat_bag,
        "torso": torso,
        "neck": neck,
        "head": head,
        "eyes": eyes,
        "hair": hair,
        "ponytail": ponytail,
        "upper_arm_l": upper_arm_l,
        "forearm_l": forearm_l,
        "hand_l": hand_l,
        "upper_arm_r": upper_arm_r,
        "forearm_r": forearm_r,
        "hand_r": hand_r,
        "thigh_l": thigh_l,
        "shin_l": shin_l,
        "foot_l": foot_l,
        "thigh_r": thigh_r,
        "shin_r": shin_r,
        "foot_r": foot_r,
    }

    bpy.context.view_layer.update()
    min_z = 1e9
    max_z = -1e9
    for obj in parts.values():
        mw = obj.matrix_world
        for v in obj.data.vertices:
            wz = (mw @ v.co).z
            min_z = min(min_z, wz)
            max_z = max(max_z, wz)

    cur_h = max(max_z - min_z, 1e-4)
    scale_f = TARGET_STANDING_HEIGHT / cur_h

    for obj in parts.values():
        old_origin = obj.location.copy()
        new_origin = Vector((old_origin.x * scale_f, old_origin.y * scale_f, (old_origin.z - min_z) * scale_f))
        for v in obj.data.vertices:
            v.co *= scale_f
        obj.data.update()
        obj.location = new_origin
    bpy.context.view_layer.update()

    for obj in parts.values():
        unwrap_smart_uv(obj, island_margin=0.025)

    head_img, head_tex_path = bake_head_skin_blush_texture(head, "Mat_Head_Skin", textures_dir)
    if head_img is not None:
        nt = mats["head_skin"].node_tree
        tex_n = nt.nodes.get("DiffuseImageTex")
        if tex_n is not None:
            tex_n.image = head_img

    root_empty = bpy.data.objects.new("Owner_Root", None)
    root_empty.empty_display_type = "PLAIN_AXES"
    root_empty.empty_display_size = 0.25
    root_empty.location = Vector((0.0, 0.0, 0.0))
    col.objects.link(root_empty)

    parent_map = {
        "pelvis": "Owner_Root",
        "treat_bag": "pelvis",
        "torso": "pelvis",
        "neck": "torso",
        "head": "neck",
        "eyes": "head",
        "hair": "head",
        "ponytail": "head",
        "upper_arm_l": "torso",
        "forearm_l": "upper_arm_l",
        "hand_l": "forearm_l",
        "upper_arm_r": "torso",
        "forearm_r": "upper_arm_r",
        "hand_r": "forearm_r",
        "thigh_l": "pelvis",
        "shin_l": "thigh_l",
        "foot_l": "shin_l",
        "thigh_r": "pelvis",
        "shin_r": "thigh_r",
        "foot_r": "shin_r",
    }

    world_locs = {name: obj.location.copy() for name, obj in parts.items()}
    world_locs["Owner_Root"] = Vector((0.0, 0.0, 0.0))

    for child_name, parent_name in parent_map.items():
        child = parts[child_name]
        parent_obj = root_empty if parent_name == "Owner_Root" else parts[parent_name]
        child.parent = parent_obj
        child.matrix_parent_inverse = Matrix.Identity(4)
        child.location = world_locs[child_name] - world_locs[parent_name]
    bpy.context.view_layer.update()

    return root_empty, parts, parent_map, head_tex_path


# =============================================================================
# 6. Export OBJ/MTL (Complete + Individual Local-Pivot Parts) & metadata.json
# =============================================================================

def export_owner_for_opengl(parts, parent_map, textures_list, paths, mats):
    bpy.context.view_layer.update()
    set_materials_direct_tex_for_mtl_export(mats, True)

    complete_obj_path = os.path.join(paths["export_root"], "owner_complete.obj")
    bpy.ops.object.select_all(action="DESELECT")
    for obj in parts.values():
        obj.select_set(True)
    bpy.context.view_layer.objects.active = parts["pelvis"]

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

        part_obj_path = os.path.join(paths["parts_dir"], f"{name}.obj")
        select_only(tmp_obj)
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
            "mesh_path": f"assets/models/characters/owner/parts/{name}.obj",
            "material_path": f"assets/models/characters/owner/parts/{name}.mtl",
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

    set_materials_direct_tex_for_mtl_export(mats, False)

    metadata = {
        "character": "owner",
        "display_name": "Tutora",
        "game": "Pega Toto!",
        "blender_version": bpy.app.version_string,
        "source_blend": "assets/source/owner/owner.blend",
        "complete_mesh": "assets/models/characters/owner/owner_complete.obj",
        "complete_material": "assets/models/characters/owner/owner_complete.mtl",
        "coordinate_convention": {
            "game_opengl": {"right": "+X", "up": "+Y", "forward": "-Z"},
            "blender_source": {"right": "+X", "forward": "+Y", "up": "+Z"},
            "export_operator": "bpy.ops.wm.obj_export(forward_axis='NEGATIVE_Z', up_axis='Y')",
            "conversion_applied_once": True,
        },
        "rest_pose": {
            "type": "A-Pose",
            "arm_a_pose_angle_deg": ARM_A_POSE_ANGLE_DEG,
        },
        "scale": 1.0,
        "dimensions_meters_opengl": {
            "width_x": round(float(world_max.x - world_min.x), 4),
            "height_y": round(float(world_max.z - world_min.z), 4),
            "depth_z": round(float(world_max.y - world_min.y), 4),
            "min_y": round(float(world_min.z), 5),
            "max_y": round(float(world_max.z), 5),
            "target_game_standing_height": TARGET_STANDING_HEIGHT,
            "aabb_reference": {
                "half_width": 0.35,
                "normal_height": 1.72,
                "slide_height": 0.92,
                "half_length": 0.34,
            },
        },
        "totals": {
            "objects": len(parts),
            "vertices": total_verts,
            "triangles": total_tris,
        },
        "textures": [
            f"assets/models/characters/owner/textures/{os.path.basename(p)}"
            for p in textures_list
        ],
        "materials": sorted({m for e in part_entries.values() for m in e["materials"]}),
        "hierarchy_root": "Owner_Root",
        "parts": part_entries,
    }

    with open(os.path.join(paths["export_root"], "metadata.json"), "w", encoding="utf-8") as f:
        json.dump(metadata, f, indent=2)
    return metadata


# =============================================================================
# 7. Studio Lighting, Cameras, Pose Validation & Joint Owner + Poodle Render
# =============================================================================

def setup_studio_scene(studio_col):
    scene = bpy.context.scene
    for engine in ("BLENDER_EEVEE_NEXT", "BLENDER_EEVEE", "CYCLES"):
        try:
            scene.render.engine = engine
            break
        except Exception:
            continue

    if hasattr(scene, "eevee"):
        for attr, val in (("taa_render_samples", 48), ("use_gtao", True), ("use_soft_shadows", True)):
            if hasattr(scene.eevee, attr):
                try:
                    setattr(scene.eevee, attr, val)
                except Exception:
                    pass

    scene.render.image_settings.file_format = "PNG"
    scene.render.image_settings.color_mode = "RGBA"

    world = bpy.data.worlds.new("OwnerStudioWorld")
    scene.world = world
    if not getattr(world, "node_tree", None):
        world.use_nodes = True
    bg = next((n for n in world.node_tree.nodes if n.type == "BACKGROUND"), None)
    if bg is not None:
        bg.inputs["Color"].default_value = (0.72, 0.74, 0.78, 1.0)
        bg.inputs["Strength"].default_value = 0.76

    for vt, lk in (
        ("AgX", "AgX - Medium Contrast"),
        ("Filmic", "Medium High Contrast"),
        ("Standard", "None"),
    ):
        try:
            scene.view_settings.view_transform = vt
            try:
                scene.view_settings.look = lk
            except Exception:
                pass
            break
        except Exception:
            continue
    scene.view_settings.exposure = -0.04

    floor_mesh = bpy.data.meshes.new("StudioFloor")
    bm = bmesh.new()
    bmesh.ops.create_grid(bm, x_segments=1, y_segments=1, size=24.0)
    bm.to_mesh(floor_mesh)
    bm.free()
    floor_obj = bpy.data.objects.new("StudioFloor", floor_mesh)
    floor_obj.location = (0.0, 0.0, -0.001)
    studio_col.objects.link(floor_obj)
    floor_mat = make_material("Mat_Studio_Floor", (0.82, 0.84, 0.88, 1.0), roughness=0.98, specular=0.02)
    assign_single_material(floor_obj, floor_mat)

    def add_area_light(name, loc, target, energy, size, color=(1.0, 1.0, 1.0)):
        ld = bpy.data.lights.new(name, type="AREA")
        ld.energy = energy
        ld.size = size
        ld.color = color
        lo = bpy.data.objects.new(name, ld)
        lo.location = Vector(loc)
        lo.rotation_euler = (Vector(target) - Vector(loc)).to_track_quat("-Z", "Y").to_euler()
        studio_col.objects.link(lo)
        return lo

    tgt = (0.0, 0.0, 0.90)
    add_area_light("KeyLight_FrontRight", (2.6,  3.2, 3.6), tgt, 175.0, 2.8, (1.00, 0.98, 0.94))
    add_area_light("FillLight_FrontLeft", (-3.2, 2.6, 2.2), tgt,  90.0, 3.8, (0.93, 0.96, 1.00))
    add_area_light("RimLight_RearLeft",   (-2.4,-3.2, 3.0), tgt, 120.0, 2.6, (1.00, 0.97, 0.92))
    add_area_light("FillLight_RearRight", (2.6, -2.8, 2.1), tgt,  75.0, 3.4, (0.94, 0.97, 1.00))
    add_area_light("TopSoftBox",          (0.3,  0.2, 4.8), tgt,  55.0, 3.6, (1.00, 0.99, 0.97))
    return floor_obj


def make_cam(studio_col, name, loc, target, ortho=True, ortho_scale=2.15, lens=55.0, up_axis="Y"):
    cd = bpy.data.cameras.new(name)
    cd.type = "ORTHO" if ortho else "PERSP"
    if ortho:
        cd.ortho_scale = ortho_scale
    else:
        cd.lens = lens
    cd.clip_start = 0.05
    cd.clip_end = 80.0
    co = bpy.data.objects.new(name, cd)
    co.location = Vector(loc)
    co.rotation_euler = (Vector(target) - Vector(loc)).to_track_quat("-Z", up_axis).to_euler()
    studio_col.objects.link(co)
    return co


def render_camera(cam_obj, filepath, res_x=800, res_y=800):
    scene = bpy.context.scene
    scene.camera = cam_obj
    scene.render.resolution_x = res_x
    scene.render.resolution_y = res_y
    scene.render.resolution_percentage = 100
    scene.render.filepath = filepath
    bpy.ops.render.render(write_still=True)


def compose_image_grid(image_paths, out_path, cols, rows, cell_w, cell_h):
    grid = np.full((rows * cell_h, cols * cell_w, 4), [0.82, 0.84, 0.88, 1.0], dtype=np.float32)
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
        row_slot = rows - 1 - r
        grid[row_slot * cell_h:(row_slot + 1) * cell_h, c * cell_w:(c + 1) * cell_w] = arr
        bpy.data.images.remove(img)
    out_img = save_rgba_png(out_path, grid)
    bpy.data.images.remove(out_img)


def render_all_reviews(studio_col, parts, paths):
    mid = (0.0, -0.02, 0.87)
    cams = {
        "01_front_ortho": make_cam(studio_col, "Cam_Front", (0.0, 4.4, 0.87), mid, ortho=True, ortho_scale=2.02),
        "02_left_side_ortho": make_cam(studio_col, "Cam_LeftSide", (-4.4, -0.04, 0.87), mid, ortho=True, ortho_scale=2.02),
        "03_back_ortho": make_cam(studio_col, "Cam_Back", (0.0, -4.4, 0.87), mid, ortho=True, ortho_scale=2.02),
        "04_top_ortho": make_cam(studio_col, "Cam_Top", (0.0, -0.02, 4.6), (0.0, -0.02, 0.85), ortho=True, ortho_scale=1.55, up_axis="Y"),
        "05_three_quarter_hero": make_cam(studio_col, "Cam_Hero3Q", (-1.85, 3.25, 1.20), (0.0, 0.0, 0.88), ortho=False, lens=58.0),
        "06_rescue_mode_cam": make_cam(studio_col, "Cam_RescueMode", (0.0, -4.20, 2.38), (0.0, 1.50, 0.96), ortho=False, lens=36.0),
    }

    render_files = {}
    for key, cam in cams.items():
        rx, ry = (1280, 720) if key == "06_rescue_mode_cam" else (768, 768)
        out_p = os.path.join(paths["review_dir"], f"{key}.png")
        render_camera(cam, out_p, res_x=rx, res_y=ry)
        render_files[key] = out_p

    compose_image_grid(
        [
            render_files["01_front_ortho"],
            render_files["02_left_side_ortho"],
            render_files["03_back_ortho"],
            render_files["04_top_ortho"],
            render_files["05_three_quarter_hero"],
        ],
        os.path.join(paths["review_dir"], "07_turnaround_5views.png"),
        cols=5,
        rows=1,
        cell_w=460,
        cell_h=460,
    )

    # Articulation validation poses (Run, Jump, Baseball Slide, Capture)
    rest_locals = {n: o.location.copy() for n, o in parts.items()}

    def reset_pose():
        for n, o in parts.items():
            o.location = rest_locals[n].copy()
            o.rotation_euler = Euler((0.0, 0.0, 0.0), "XYZ")
        bpy.context.view_layer.update()

    cam_pose = make_cam(studio_col, "Cam_Pose3Q", (-2.30, 2.95, 1.28), (0.0, 0.0, 0.80), ortho=False, lens=52.0)

    poses = [
        ("pose_01_run", {
            "pelvis": {"dz": 0.04, "rot": (math.radians(-8), 0, 0)},
            "torso": {"rot": (math.radians(-6), 0, math.radians(6))},
            "head": {"rot": (math.radians(10), 0, math.radians(-4))},
            "ponytail": {"rot": (math.radians(18), 0, math.radians(-8))},
            "thigh_l": {"rot": (math.radians(40), 0, 0)},
            "shin_l": {"rot": (math.radians(-38), 0, 0)},
            "thigh_r": {"rot": (math.radians(-32), 0, 0)},
            "shin_r": {"rot": (math.radians(-46), 0, 0)},
            "upper_arm_l": {"rot": (math.radians(-30), math.radians(-16), 0)},
            "forearm_l": {"rot": (math.radians(62), 0, 0)},
            "upper_arm_r": {"rot": (math.radians(38), math.radians(16), 0)},
            "forearm_r": {"rot": (math.radians(74), 0, 0)},
        }),
        ("pose_02_jump", {
            "pelvis": {"dz": 0.24, "rot": (math.radians(-4), 0, 0)},
            "torso": {"rot": (math.radians(-8), 0, 0)},
            "head": {"rot": (math.radians(8), 0, 0)},
            "ponytail": {"rot": (math.radians(34), 0, 0)},
            "thigh_l": {"rot": (math.radians(52), 0, 0)},
            "shin_l": {"rot": (math.radians(-68), 0, 0)},
            "thigh_r": {"rot": (math.radians(-22), 0, 0)},
            "shin_r": {"rot": (math.radians(-52), 0, 0)},
            "upper_arm_l": {"rot": (math.radians(118), math.radians(-10), 0)},
            "forearm_l": {"rot": (math.radians(32), 0, 0)},
            "upper_arm_r": {"rot": (math.radians(118), math.radians(10), 0)},
            "forearm_r": {"rot": (math.radians(32), 0, 0)},
        }),
        ("pose_03_slide", {
            "pelvis": {"dz": -0.56, "rot": (0, math.radians(-6), math.radians(-16))},
            "torso": {"rot": (math.radians(50), 0, 0)},
            "head": {"rot": (math.radians(-36), 0, math.radians(14))},
            "ponytail": {"rot": (math.radians(-14), 0, 0)},
            "thigh_r": {"rot": (math.radians(84), math.radians(6), 0)},
            "shin_r": {"rot": (math.radians(-10), 0, 0)},
            "thigh_l": {"rot": (math.radians(62), math.radians(-38), 0)},
            "shin_l": {"rot": (math.radians(-98), 0, 0)},
            "upper_arm_r": {"rot": (math.radians(64), math.radians(10), 0)},
            "forearm_r": {"rot": (math.radians(26), 0, 0)},
            "upper_arm_l": {"rot": (math.radians(-22), math.radians(-14), 0)},
            "forearm_l": {"rot": (math.radians(26), 0, 0)},
        }),
        ("pose_04_capture", {
            "pelvis": {"dz": -0.10, "rot": (math.radians(-16), 0, 0)},
            "torso": {"rot": (math.radians(-14), 0, 0)},
            "head": {"rot": (math.radians(16), 0, 0)},
            "ponytail": {"rot": (math.radians(24), 0, 0)},
            "thigh_l": {"rot": (math.radians(26), 0, 0)},
            "shin_l": {"rot": (math.radians(-28), 0, 0)},
            "thigh_r": {"rot": (math.radians(-18), 0, 0)},
            "shin_r": {"rot": (math.radians(-24), 0, 0)},
            "upper_arm_l": {"rot": (math.radians(76), math.radians(-20), 0)},
            "forearm_l": {"rot": (math.radians(20), 0, 0)},
            "upper_arm_r": {"rot": (math.radians(76), math.radians(20), 0)},
            "forearm_r": {"rot": (math.radians(20), 0, 0)},
        }),
    ]

    pose_paths = []
    for pname, cfg in poses:
        reset_pose()
        for part_name, tr in cfg.items():
            o = parts[part_name]
            if "dz" in tr:
                o.location.z += tr["dz"]
            if "rot" in tr:
                o.rotation_euler = Euler(tr["rot"], "XYZ")
        bpy.context.view_layer.update()
        out_p = os.path.join(paths["review_dir"], f"{pname}.png")
        render_camera(cam_pose, out_p, res_x=640, res_y=640)
        pose_paths.append(out_p)

    reset_pose()
    compose_image_grid(pose_paths, os.path.join(paths["review_dir"], "08_poses_articulation.png"), cols=2, rows=2, cell_w=540, cell_h=540)

    # -------------------------------------------------------------------------
    # Joint Owner + Toy Poodle Render (appends REAL Bela Toy Poodle from poodle.blend!)
    # -------------------------------------------------------------------------
    if os.path.exists(paths["poodle_blend"]):
        poodle_holder = bpy.data.objects.new("PoodleDuoHolder", None)
        poodle_holder.location = Vector((-0.62, 0.14, 0.0))
        poodle_holder.rotation_euler = Euler((0.0, 0.0, math.radians(-16.0)), "XYZ")
        studio_col.objects.link(poodle_holder)

        with bpy.data.libraries.load(paths["poodle_blend"], link=False) as (data_from, data_to):
            # Append all character mesh parts (skipping cameras, lights, studio floor)
            poodle_names = [
                n for n in data_from.objects
                if not n.startswith(("Cam_", "KeyLight", "FillLight", "RimLight", "TopSoftBox", "StudioFloor"))
            ]
            data_to.objects = poodle_names

        appended = [o for o in data_to.objects if o is not None]
        for o in appended:
            studio_col.objects.link(o)
            if o.parent is None:
                o.parent = poodle_holder
        bpy.context.view_layer.update()

        cam_duo = make_cam(studio_col, "Cam_Duo", (-1.45, 4.45, 1.16), (-0.24, 0.05, 0.86), ortho=False, lens=52.0)
        render_camera(cam_duo, os.path.join(paths["review_dir"], "09_owner_and_poodle_together.png"), res_x=1280, res_y=840)

        for o in appended:
            md = o.data
            bpy.data.objects.remove(o, do_unlink=True)
            if md is not None and getattr(md, "users", 1) == 0:
                try:
                    bpy.data.meshes.remove(md)
                except Exception:
                    pass
        bpy.data.objects.remove(poodle_holder, do_unlink=True)


# =============================================================================
# 8. Main Pipeline
# =============================================================================

def main():
    paths = get_paths()
    clear_scene()

    char_col = bpy.data.collections.new("Owner_Character")
    studio_col = bpy.data.collections.new("Owner_Studio")
    bpy.context.scene.collection.children.link(char_col)
    bpy.context.scene.collection.children.link(studio_col)

    textures, tex_paths = generate_owner_textures(paths["textures_dir"])
    mats = create_owner_materials(textures)

    root_empty, parts, parent_map, head_tex_path = assemble_owner(char_col, mats, paths["textures_dir"])
    if head_tex_path:
        tex_paths.extend([head_tex_path, head_tex_path[:-4] + ".bmp"])

    setup_studio_scene(studio_col)

    # Save clean editable .blend file (neutral A-pose, zero temp duo objects)
    bpy.ops.wm.save_as_mainfile(filepath=paths["blend_output"])

    # Export complete OBJ/MTL + 20 articulated local-pivot parts + metadata.json
    metadata = export_owner_for_opengl(parts, parent_map, tex_paths, paths, mats)

    # Render all technical validation views, poses, and Owner + Poodle duo shot
    render_all_reviews(studio_col, parts, paths)

    print("=== OWNER 3D MODEL COMPLETE ===")
    print(f"Blender version : {bpy.app.version_string}")
    print(f"Blend file      : {paths['blend_output']}")
    print(f"Export root     : {paths['export_root']}")
    print(f"Parts count     : {metadata['totals']['objects']}")
    print(f"Total vertices  : {metadata['totals']['vertices']}")
    print(f"Total triangles : {metadata['totals']['triangles']}")
    print(f"Dimensions (GL) : {metadata['dimensions_meters_opengl']}")


if __name__ == "__main__":
    main()
