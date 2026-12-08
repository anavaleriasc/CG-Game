"""
Pega Toto! — Shared Procedural Articulated 3D Owner Modeling Toolkit for Blender
Compatible with Blender 3.6 LTS, 4.x, and 5.x (verified on Blender 5.3.0).

Builds any OwnerAvatar (Clara, Maya, Sofia, Lia) sharing the exact cozy stylized
3D cartoon visual identity established by `owner_turnaround_sheet.png` and
harmonizing with Bela the Toy Poodle (`assets/source/poodle/poodle.blend`).

Every owner shares the exact same 20-part articulated hierarchy under `Owner_Root`,
exact 1.7200 m standing height (`config::kOwnerHeight`), 8k-20k triangle budget,
OpenGL 1.1 coordinate convention (X right, Y up, -Z forward), and PNG+BMP textures.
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


TARGET_STANDING_HEIGHT = 1.720  # Matches config::kOwnerHeight
ARM_A_POSE_ANGLE_DEG = 24.0     # Clean neutral A-pose matching turnaround sheet


# =============================================================================
# 0. Paths & Coordinate Conversion
# =============================================================================

def get_owner_paths(avatar_slug):
    script_dir = os.path.dirname(os.path.abspath(__file__))
    project_root = os.path.abspath(os.path.join(script_dir, "..", ".."))
    folder_id = f"owner_{avatar_slug}"
    export_root = os.path.join(project_root, "assets", "models", "characters", folder_id)
    paths = {
        "project_root": project_root,
        "folder_id": folder_id,
        "blend_output": os.path.join(project_root, "assets", "source", folder_id, f"{folder_id}.blend"),
        "export_root": export_root,
        "parts_dir": os.path.join(export_root, "parts"),
        "textures_dir": os.path.join(export_root, "textures"),
        "review_dir": os.path.join(project_root, "docs", "concepts", f"{folder_id}_model_review"),
        "poodle_blend": os.path.join(project_root, "assets", "source", "poodle", "poodle.blend"),
    }
    for key in ("export_root", "parts_dir", "textures_dir", "review_dir"):
        os.makedirs(paths[key], exist_ok=True)
    os.makedirs(os.path.dirname(paths["blend_output"]), exist_ok=True)
    return paths


def blender_to_opengl_vec(v):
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


def generate_avatar_textures(textures_dir, spec):
    """Generate clean 512x512 cozy matte stylized diffuse textures tailored to spec."""
    size = 512
    lin = np.linspace(0.0, 1.0, size, endpoint=False, dtype=np.float32)
    u, v = np.meshgrid(lin, lin)
    textures = {}
    paths = []
    seed_off = spec.get("seed_offset", 0)

    # 1. Top / Shirt / Sweater / Hoodie
    tr, tg, tb = spec["top_rgb"]
    n_s1 = hash_grid_noise_2d(u, v, 24, 101 + seed_off)
    n_s2 = hash_grid_noise_2d(u, v, 96, 102 + seed_off)
    knit = (n_s1 - 0.5) * 0.024 + (n_s2 - 0.5) * 0.015
    shirt_rgba = np.stack([
        np.clip(tr + knit, 0.0, 1.0),
        np.clip(tg + knit * 0.94, 0.0, 1.0),
        np.clip(tb + knit * 0.94, 0.0, 1.0),
        np.ones_like(u),
    ], axis=-1)
    p = os.path.join(textures_dir, "shirt_diffuse.png")
    textures["shirt"] = save_rgba_png(p, shirt_rgba, also_save_bmp=True)
    paths.extend([p, p[:-4] + ".bmp"])

    # 2. Pants / Denim / Athletic Joggers
    pr, pg, pb = spec["pants_rgb"]
    twill = 0.5 + 0.5 * np.sin(2.0 * math.pi * (u * 72.0 + v * 72.0))
    n_j1 = hash_grid_noise_2d(u, v, 14, 201 + seed_off)
    n_j2 = hash_grid_noise_2d(u, v, 48, 202 + seed_off)
    denim = (n_j1 - 0.5) * 0.040 + (n_j2 - 0.5) * 0.020 + (twill - 0.5) * 0.015
    jeans_rgba = np.stack([
        np.clip(pr + denim * 0.90, 0.0, 1.0),
        np.clip(pg + denim * 0.96, 0.0, 1.0),
        np.clip(pb + denim * 1.04, 0.0, 1.0),
        np.ones_like(u),
    ], axis=-1)
    p = os.path.join(textures_dir, "jeans_diffuse.png")
    textures["jeans"] = save_rgba_png(p, jeans_rgba, also_save_bmp=True)
    paths.extend([p, p[:-4] + ".bmp"])

    # 3. Sculpted Hair (smooth cozy clay tonal variation — ZERO UV striping!)
    hr, hg, hb = spec["hair_rgb"]
    n_h1 = hash_grid_noise_2d(u, v, 12, 301 + seed_off)
    n_h2 = hash_grid_noise_2d(u, v, 36, 302 + seed_off)
    hmod = (n_h1 - 0.5) * 0.032 + (n_h2 - 0.5) * 0.018
    hair_rgba = np.stack([
        np.clip(hr + hmod, 0.0, 1.0),
        np.clip(hg + hmod * 0.90, 0.0, 1.0),
        np.clip(hb + hmod * 0.80, 0.0, 1.0),
        np.ones_like(u),
    ], axis=-1)
    p = os.path.join(textures_dir, "hair_diffuse.png")
    textures["hair"] = save_rgba_png(p, hair_rgba, also_save_bmp=True)
    paths.extend([p, p[:-4] + ".bmp"])

    # 4. Warm Matte Skin
    sr, sg, sb = spec["skin_rgb"]
    n_k = hash_grid_noise_2d(u, v, 18, 401 + seed_off)
    kvar = (n_k - 0.5) * 0.014
    skin_rgba = np.stack([
        np.clip(sr + kvar, 0.0, 1.0),
        np.clip(sg + kvar * 0.90, 0.0, 1.0),
        np.clip(sb + kvar * 0.82, 0.0, 1.0),
        np.ones_like(u),
    ], axis=-1)
    p = os.path.join(textures_dir, "skin_diffuse.png")
    textures["skin"] = save_rgba_png(p, skin_rgba, also_save_bmp=True)
    paths.extend([p, p[:-4] + ".bmp"])

    # 5. Treat Bag
    br, bg, bb = spec["bag_rgb"]
    n_t1 = hash_grid_noise_2d(u, v, 32, 501 + seed_off)
    n_t2 = hash_grid_noise_2d(u, v, 96, 502 + seed_off)
    leather = (n_t1 - 0.5) * 0.042 + (n_t2 - 0.5) * 0.022
    bag_rgba = np.stack([
        np.clip(br + leather * 1.05, 0.0, 1.0),
        np.clip(bg + leather * 0.85, 0.0, 1.0),
        np.clip(bb + leather * 0.65, 0.0, 1.0),
        np.ones_like(u),
    ], axis=-1)
    p = os.path.join(textures_dir, "treat_bag_diffuse.png")
    textures["treat_bag"] = save_rgba_png(p, bag_rgba, also_save_bmp=True)
    paths.extend([p, p[:-4] + ".bmp"])

    # 6. Sneaker Upper
    snr, sng, snb = spec["shoe_rgb"]
    n_sn = hash_grid_noise_2d(u, v, 40, 601 + seed_off)
    svar = (n_sn - 0.5) * 0.020
    sneaker_rgba = np.stack([
        np.clip(snr + svar, 0.0, 1.0),
        np.clip(sng + svar * 0.95, 0.0, 1.0),
        np.clip(snb + svar * 0.90, 0.0, 1.0),
        np.ones_like(u),
    ], axis=-1)
    p = os.path.join(textures_dir, "sneaker_diffuse.png")
    textures["sneaker"] = save_rgba_png(p, sneaker_rgba, also_save_bmp=True)
    paths.extend([p, p[:-4] + ".bmp"])

    return textures, paths


def bake_head_skin_blush_texture(head_obj, skin_mat_name, textures_dir, spec):
    """Bake 512x512 face diffuse texture with harmonious rosy cheek blush + nose + lip tint."""
    bpy.context.view_layer.update()
    size = 512
    base_rgb = np.array(spec["skin_rgb"], dtype=np.float32)
    blush_rgb = np.array(spec["blush_rgb"], dtype=np.float32)
    lip_rgb = np.array(spec["lip_tint_rgb"], dtype=np.float32)
    blush_strength = float(spec.get("blush_strength", 0.30))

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

        # Calibrated z anchors (uses actual head height after scale normalization!)
        z_min_head = float(np.min(z))
        z_max_head = float(np.max(z))
        z_span = max(z_max_head - z_min_head, 0.25)
        z_cheek = z_min_head + z_span * 0.31
        z_nose = z_min_head + z_span * 0.34
        z_ear = z_min_head + z_span * 0.39
        z_lip = z_min_head + z_span * 0.19

        front_mask = smoothstep(0.055, 0.115, y)
        d_cheek = np.sqrt(((np.abs(x) - 0.068) / 0.042) ** 2 + ((z - z_cheek) / 0.026) ** 2)
        blush = (1.0 - smoothstep(0.0, 1.0, d_cheek)) * front_mask * blush_strength
        rgb = rgb * (1.0 - blush[:, None]) + blush_rgb * blush[:, None]

        d_nose = np.sqrt((x / 0.020) ** 2 + ((z - z_nose) / 0.016) ** 2)
        nose_t = (1.0 - smoothstep(0.0, 1.0, d_nose)) * smoothstep(0.10, 0.14, y) * 0.15
        rgb = rgb * (1.0 - nose_t[:, None]) + blush_rgb * nose_t[:, None]

        d_ear = np.sqrt(((np.abs(x) - 0.136) / 0.024) ** 2 + ((y - 0.004) / 0.026) ** 2 + ((z - z_ear) / 0.028) ** 2)
        ear_t = (1.0 - smoothstep(0.0, 1.0, d_ear)) * 0.16
        rgb = rgb * (1.0 - ear_t[:, None]) + blush_rgb * ear_t[:, None]

        d_lip = np.sqrt((x / 0.036) ** 2 + ((z - z_lip) / 0.013) ** 2)
        lip_t = (1.0 - smoothstep(0.0, 1.0, d_lip)) * smoothstep(0.09, 0.13, y) * 0.28
        rgb = rgb * (1.0 - lip_t[:, None]) + lip_rgb * lip_t[:, None]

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
# 2. Materials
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


def create_avatar_materials(textures, spec):
    skin = spec["skin_rgb"] + (1.0,)
    hair = spec["hair_rgb"] + (1.0,)
    brow = spec["brow_rgb"] + (1.0,)
    eye_iris = spec["eye_iris_rgb"] + (1.0,)
    mouth = spec["mouth_rgb"] + (1.0,)
    top = spec["top_rgb"] + (1.0,)
    pants = spec["pants_rgb"] + (1.0,)
    shoe = spec["shoe_rgb"] + (1.0,)
    shoe_acc = spec["shoe_accent_rgb"] + (1.0,)
    bag = spec["bag_rgb"] + (1.0,)
    belt = spec["belt_rgb"] + (1.0,)

    return {
        "skin": make_material("Mat_Skin", skin, roughness=0.76, specular=0.14, image=textures["skin"], ao_strength=0.10),
        "head_skin": make_material("Mat_Head_Skin", skin, roughness=0.74, specular=0.15, image=textures["skin"], ao_strength=0.14),
        "hair": make_material("Mat_Hair", hair, roughness=0.68, specular=0.20, image=textures["hair"], ao_strength=0.24),
        "eyebrows": make_material("Mat_Eyebrows", brow, roughness=0.76, specular=0.12),
        "eyes": make_material("Mat_Eyes", eye_iris, roughness=0.04, coat=1.0, specular=0.72),
        "eye_pupil": make_material("Mat_Eye_Pupil", (0.025, 0.014, 0.010, 1.0), roughness=0.03, coat=1.0, specular=0.75),
        "eye_white": make_material("Mat_Eye_White", (0.988, 0.982, 0.970, 1.0), roughness=0.14, coat=0.45, specular=0.48),
        "mouth": make_material("Mat_Mouth", mouth, roughness=0.66, specular=0.15),
        "shirt": make_material("Mat_Shirt", top, roughness=0.88, specular=0.08, image=textures["shirt"], ao_strength=0.14),
        "jeans": make_material("Mat_Jeans", pants, roughness=0.86, specular=0.09, image=textures["jeans"], ao_strength=0.12),
        "sneaker_cream": make_material("Mat_Sneaker_Upper", shoe, roughness=0.80, specular=0.12, image=textures["sneaker"], ao_strength=0.16),
        "sneaker_sole": make_material("Mat_Sneaker_Sole", (0.958, 0.934, 0.880, 1.0), roughness=0.84, specular=0.10),
        "sneaker_accent": make_material("Mat_Sneaker_Accent", shoe_acc, roughness=0.78, specular=0.12),
        "treat_bag": make_material("Mat_TreatBag", bag, roughness=0.68, specular=0.18, image=textures["treat_bag"], ao_strength=0.20),
        "belt": make_material("Mat_Belt", belt, roughness=0.65, specular=0.20),
    }


# =============================================================================
# 3. Geometry Utilities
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
# 4. Shared Body & Garment Builders + 4 Bespoke Stylized Hairstyles
# =============================================================================

def build_pelvis(col, mats):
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
    for side in (-1.0, 1.0):
        add_ellipsoid(bm, (side * 0.076, -0.120, 0.824), (0.046, 0.014, 0.046), rot_euler=(0.06, 0.0, side * 0.24), subdivisions=2)

    bm.to_mesh(jeans_obj.data); bm.free()
    voxel_fuse_and_smooth(jeans_obj, voxel_size=0.0082, smooth_iters=8, smooth_factor=0.45, target_tris=800)
    assign_single_material(jeans_obj, mats["jeans"])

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
    bm.to_mesh(belt_obj.data); bm.free()
    finalize_mesh_part(belt_obj, subsurf_levels=0, target_tris=260)
    assign_single_material(belt_obj, mats["belt"])

    pelvis = join_objects([jeans_obj, belt_obj], "pelvis")
    finalize_mesh_part(pelvis, subsurf_levels=0)
    set_origin_world(pelvis, (0.0, 0.0, 0.785))
    return pelvis


def build_treat_bag(col, mats):
    pouch_body = make_mesh_obj("treat_bag_body", col)
    bm = bmesh.new()
    px, py, pz = 0.188, 0.028, 0.858
    rot_bag = (0.0, 0.10, -0.22)
    add_rounded_box(bm, (px, py, pz), (0.036, 0.056, 0.064), rot_euler=rot_bag, bevel_width=0.015, bevel_segs=3)
    bm.to_mesh(pouch_body.data); bm.free()
    finalize_mesh_part(pouch_body, subsurf_levels=0, target_tris=240)
    assign_single_material(pouch_body, mats["treat_bag"])

    pouch_flap = make_mesh_obj("treat_bag_flap", col)
    bm = bmesh.new()
    add_rounded_box(bm, (px + 0.011, py + 0.003, pz + 0.036), (0.036, 0.059, 0.029), rot_euler=(0.0, 0.16, -0.22), bevel_width=0.012, bevel_segs=3)
    bm.to_mesh(pouch_flap.data); bm.free()
    finalize_mesh_part(pouch_flap, subsurf_levels=0, target_tris=180)
    assign_single_material(pouch_flap, mats["treat_bag"])

    strap_obj = make_mesh_obj("treat_bag_strap", col)
    bm = bmesh.new()
    add_rounded_box(bm, (px - 0.022, py - 0.004, 0.933), (0.014, 0.022, 0.024), rot_euler=(0.0, 0.0, -0.22), bevel_width=0.005, bevel_segs=2)
    add_ellipsoid(bm, (px + 0.047, py + 0.011, pz + 0.016), (0.009, 0.011, 0.011), subdivisions=2)
    bm.to_mesh(strap_obj.data); bm.free()
    finalize_mesh_part(strap_obj, subsurf_levels=0, target_tris=120)
    assign_single_material(strap_obj, mats["belt"])

    bag = join_objects([pouch_body, pouch_flap, strap_obj], "treat_bag")
    finalize_mesh_part(bag, subsurf_levels=0)
    set_origin_world(bag, (0.168, 0.022, 0.930))
    return bag


def build_torso(col, mats, top_style="tee"):
    """
    Build cozy stylized torso matching each avatar's clothing tag:
      - 'tee'     : clean crew-neck t-shirt / sweater (Clara, Sofia)
      - 'jacket'  : sporty short-sleeve zip jacket with soft stand collar (Maya)
      - 'hoodie'  : cozy sporty hoodie with compact sculpted hood collar at upper back (Lia)
    """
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

    bulk = 1.04 if top_style in ("jacket", "hoodie") else 1.00
    rings = [
        (0.916, 0.0,  0.000, 0.144 * bulk, 0.096 * bulk),
        (0.956, 0.0,  0.002, 0.141 * bulk, 0.095 * bulk),
        (1.012, 0.0,  0.004, 0.142 * bulk, 0.098 * bulk),
        (1.074, 0.0,  0.006, 0.152 * bulk, 0.105 * bulk),
        (1.132, 0.0,  0.008, 0.163 * bulk, 0.112 * bulk),
        (1.184, 0.0,  0.003, 0.168 * bulk, 0.109 * bulk),
        (1.224, 0.0, -0.003, 0.166 * bulk, 0.096 * bulk),
        (1.258, 0.0, -0.004, 0.130 * bulk, 0.084 * bulk),
        (1.284, 0.0, -0.001, 0.078,        0.070),
    ]
    add_loft_along_z(bm, rings, segments=28, cap_bottom=True, cap_top=True, profile_fn=torso_profile)

    for side in (-1.0, 1.0):
        add_ellipsoid(bm, (side * 0.154, -0.005, 1.216), (0.056, 0.060, 0.052), rot_euler=(0.0, side * 0.28, 0.0), subdivisions=3)

    # Distinct neckline trim per style (keeps animations 100% unobstructed!)
    collar_pts = []
    collar_r = 0.017 if top_style == "jacket" else (0.016 if top_style == "hoodie" else 0.012)
    collar_z = 1.292 if top_style == "jacket" else 1.278
    for i in range(23):
        ang = 2.0 * math.pi * i / 22.0
        cx = 0.070 * math.cos(ang)
        cy = 0.065 * math.sin(ang) + 0.005
        cz = collar_z - 0.015 * max(0.0, math.sin(ang))
        collar_pts.append((cx, cy, cz, collar_r, collar_r * 0.90))
    add_spline_tube(bm, collar_pts, samples=24, segments=8, cap_start=False, cap_end=False)

    if top_style == "hoodie":
        # Compact cozy folded hood resting behind the upper shoulders (great rear silhouette!)
        add_ellipsoid(bm, (0.0, -0.088, 1.236), (0.118, 0.058, 0.066), rot_euler=(-0.30, 0.0, 0.0), subdivisions=3)
    elif top_style == "jacket":
        # Subtle central vertical zip placket ridge down front of sporty jacket
        zip_pts = [
            (0.0, 0.098, 0.935, 0.010, 0.007),
            (0.0, 0.112, 1.060, 0.010, 0.007),
            (0.0, 0.126, 1.155, 0.010, 0.007),
            (0.0, 0.090, 1.258, 0.010, 0.007),
        ]
        add_spline_tube(bm, zip_pts, samples=10, segments=8, cap_start=True, cap_end=True)

    bm.to_mesh(torso.data); bm.free()
    voxel_fuse_and_smooth(torso, voxel_size=0.0078, smooth_iters=10, smooth_factor=0.46, target_tris=920)
    finalize_mesh_part(torso, subsurf_levels=0)
    assign_single_material(torso, mats["shirt"])
    set_origin_world(torso, (0.0, 0.0, 0.925))
    return torso


def build_neck(col, mats):
    neck = make_mesh_obj("neck", col)
    bm = bmesh.new()
    rings = [
        (1.250, 0.0, 0.002, 0.062, 0.060),
        (1.280, 0.0, 0.004, 0.053, 0.053),
        (1.318, 0.0, 0.006, 0.049, 0.049),
        (1.360, 0.0, 0.008, 0.051, 0.051),
        (1.390, 0.0, 0.008, 0.058, 0.058),
    ]
    add_loft_along_z(bm, rings, segments=20, cap_bottom=True, cap_top=True)
    bm.to_mesh(neck.data); bm.free()
    finalize_mesh_part(neck, subsurf_levels=1, target_tris=220)
    assign_single_material(neck, mats["skin"])
    set_origin_world(neck, (0.0, 0.004, 1.278))
    return neck


def build_head_and_face(col, mats):
    head_skin = make_mesh_obj("head_skin_base", col)
    bm = bmesh.new()

    def head_profile(ang, r_idx):
        sa = math.sin(ang)
        sx, sy, dy = 1.0, 1.0, 0.0
        if sa > 0.0 and 2 <= r_idx <= 6:
            sy = 1.03
        if sa < 0.0 and r_idx >= 5:
            sy = 1.05
        return sx, sy, dy

    head_rings = [
        (1.356, 0.0,  0.030, 0.044, 0.042),
        (1.380, 0.0,  0.022, 0.088, 0.086),
        (1.412, 0.0,  0.012, 0.118, 0.116),
        (1.448, 0.0,  0.006, 0.136, 0.132),
        (1.488, 0.0,  0.002, 0.142, 0.138),
        (1.535, 0.0, -0.002, 0.145, 0.142),
        (1.585, 0.0, -0.006, 0.138, 0.136),
        (1.630, 0.0, -0.010, 0.110, 0.110),
        (1.656, 0.0, -0.012, 0.058, 0.058),
    ]
    add_loft_along_z(bm, head_rings, segments=32, cap_bottom=True, cap_top=True, profile_fn=head_profile)

    add_ellipsoid(bm, (0.0, 0.142, 1.454), (0.015, 0.024, 0.014), rot_euler=(-0.18, 0.0, 0.0), subdivisions=3)
    add_ellipsoid(bm, (0.0, 0.134, 1.466), (0.011, 0.016, 0.018), rot_euler=(-0.22, 0.0, 0.0), subdivisions=2)

    for side in (-1.0, 1.0):
        add_ellipsoid(bm, (side * 0.140, -0.004, 1.472), (0.024, 0.026, 0.038), rot_euler=(0.0, side * 0.12, side * -0.16), subdivisions=3)

    bm.to_mesh(head_skin.data); bm.free()
    voxel_fuse_and_smooth(head_skin, voxel_size=0.0056, smooth_iters=14, smooth_factor=0.50, target_tris=1450)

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

    bm_tmp = bmesh.new()
    bm_tmp.from_mesh(head_skin.data)
    face_bvh = BVHTree.FromBMesh(bm_tmp)
    bm_tmp.free()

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
    bm.to_mesh(brows_obj.data); bm.free()
    finalize_mesh_part(brows_obj, subsurf_levels=0, target_tris=190)
    assign_single_material(brows_obj, mats["eyebrows"])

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
    bm.to_mesh(mouth_obj.data); bm.free()
    finalize_mesh_part(mouth_obj, subsurf_levels=0, target_tris=170)
    assign_single_material(mouth_obj, mats["mouth"])

    head = join_objects([head_skin, brows_obj, mouth_obj], "head")
    finalize_mesh_part(head, subsurf_levels=0)
    set_origin_world(head, (0.0, 0.008, 1.352))
    return head, face_bvh


def build_eyes(col, mats, face_bvh):
    sclera_obj = make_mesh_obj("eyes_sclera", col)
    iris_obj = make_mesh_obj("eyes_iris", col)
    pupil_obj = make_mesh_obj("eyes_pupil", col)
    lash_obj = make_mesh_obj("eyes_lashes", col)

    bm_s, bm_i, bm_p, bm_l = bmesh.new(), bmesh.new(), bmesh.new(), bmesh.new()

    for side in (-1.0, 1.0):
        ex = side * 0.058
        ez = 1.486
        surf_pt = project_point_onto_front_surface(face_bvh, ex, ez, offset_along_normal=-0.004)
        ey = surf_pt.y
        yaw = -side * 0.25

        add_ellipsoid(bm_s, (ex, ey, ez), (0.0345, 0.0195, 0.0345), rot_euler=(0.0, 0.0, yaw), subdivisions=3)
        ix, iy, iz = ex - side * 0.001, ey + 0.0088, ez - 0.0005
        add_ellipsoid(bm_i, (ix, iy, iz), (0.0255, 0.0155, 0.0268), rot_euler=(0.0, 0.0, yaw), subdivisions=3)
        add_ellipsoid(bm_p, (ix, iy + 0.0062, iz), (0.0145, 0.0110, 0.0155), rot_euler=(0.0, 0.0, yaw), subdivisions=2)
        add_ellipsoid(bm_s, (ix + 0.0088, iy + 0.0150, iz + 0.0095), (0.0064, 0.0042, 0.0064), subdivisions=2)
        add_ellipsoid(bm_s, (ix - 0.0075, iy + 0.0146, iz - 0.0082), (0.0032, 0.0026, 0.0032), subdivisions=2)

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

    finalize_mesh_part(sclera_obj, subsurf_levels=0, target_tris=320)
    finalize_mesh_part(iris_obj, subsurf_levels=0, target_tris=220)
    finalize_mesh_part(pupil_obj, subsurf_levels=0, target_tris=120)
    finalize_mesh_part(lash_obj, subsurf_levels=0, target_tris=170)

    assign_single_material(sclera_obj, mats["eye_white"])
    assign_single_material(iris_obj, mats["eyes"])
    assign_single_material(pupil_obj, mats["eye_pupil"])
    assign_single_material(lash_obj, mats["eyebrows"])

    eyes = join_objects([sclera_obj, iris_obj, pupil_obj, lash_obj], "eyes")
    finalize_mesh_part(eyes, subsurf_levels=0)
    set_origin_world(eyes, (0.0, 0.115, 1.486))
    return eyes


def carve_open_face_hair(hair_obj, z_cut=1.558, y_cut=0.050):
    for v in hair_obj.data.vertices:
        co = v.co
        if co.y > y_cut and co.z < z_cut:
            rad_xz = math.sqrt((co.x / 0.138) ** 2 + ((co.z - 1.466) / 0.104) ** 2)
            if rad_xz < 1.0:
                co.y -= (1.0 - rad_xz) * 0.044
    hair_obj.data.update()


def build_hair_pair(col, mats, hair_style):
    """
    Build (`hair`, `ponytail`) pair for each of the 4 OwnerHairStyle designs,
    preserving the exact same 2-part secondary-motion hierarchy across all avatars!
    """
    if hair_style == "ponytail":
        # MAYA: Sleek swept hair cap + lively high athletic ponytail with matching mint scrunchie
        hair = make_mesh_obj("hair", col)
        bm = bmesh.new()
        add_ellipsoid(bm, (0.0, -0.024, 1.542), (0.156, 0.154, 0.142), subdivisions=4)
        add_ellipsoid(bm, (0.0, -0.088, 1.560), (0.118, 0.095, 0.108), rot_euler=(-0.34, 0.0, 0.0), subdivisions=3)
        add_ellipsoid(bm, (0.0, -0.068, 1.462), (0.118, 0.092, 0.082), subdivisions=3)
        for curve in (
            [(0.044, 0.068, 1.652, 0.046, 0.034), (0.106, 0.092, 1.608, 0.054, 0.038), (0.136, 0.066, 1.554, 0.044, 0.034), (0.138, 0.018, 1.500, 0.028, 0.026)],
            [(0.062, 0.068, 1.650, 0.050, 0.036), (0.015, 0.118, 1.618, 0.056, 0.036), (-0.064, 0.116, 1.588, 0.052, 0.034), (-0.122, 0.080, 1.546, 0.042, 0.032), (-0.136, 0.020, 1.498, 0.028, 0.024)],
            [(-0.042, 0.074, 1.648, 0.046, 0.032), (-0.110, 0.086, 1.602, 0.048, 0.034), (-0.142, 0.046, 1.542, 0.036, 0.030), (-0.138, -0.008, 1.488, 0.024, 0.022)],
        ):
            add_spline_tube(bm, curve, samples=14, segments=12, cap_start=True, cap_end=True)
        for x_mid in (-0.092, -0.046, 0.0, 0.046, 0.092):
            add_spline_tube(bm, [
                (x_mid * 0.72, 0.056, 1.642 - abs(x_mid) * 0.30, 0.030, 0.022),
                (x_mid * 0.90, -0.015, 1.654 - abs(x_mid) * 0.36, 0.034, 0.024),
                (x_mid * 0.54, -0.092, 1.628 - abs(x_mid) * 0.24, 0.030, 0.023),
                (x_mid * 0.14, -0.144, 1.592, 0.022, 0.020),
            ], samples=12, segments=10, cap_start=True, cap_end=True)
        bm.to_mesh(hair.data); bm.free()
        voxel_fuse_and_smooth(hair, voxel_size=0.0068, smooth_iters=10, smooth_factor=0.45, target_tris=1200)
        carve_open_face_hair(hair)
        finalize_mesh_part(hair, subsurf_levels=0)
        assign_single_material(hair, mats["hair"])
        set_origin_world(hair, (0.0, -0.010, 1.530))

        # Ponytail + mint hair tie
        tie_obj = make_mesh_obj("ponytail_tie", col)
        bm = bmesh.new()
        pivot = Vector((0.0, -0.156, 1.602))
        axis = Vector((0.0, -0.78, 0.62)).normalized()
        right = Vector((1.0, 0.0, 0.0))
        up_t = axis.cross(right).normalized()
        tie_pts = [(pt.x, pt.y, pt.z, 0.020, 0.020) for pt in [pivot + right * (0.044 * math.cos(2 * math.pi * i / 20)) + up_t * (0.044 * math.sin(2 * math.pi * i / 20)) for i in range(21)]]
        add_spline_tube(bm, tie_pts, samples=22, segments=10, cap_start=False, cap_end=False)
        bm.to_mesh(tie_obj.data); bm.free()
        finalize_mesh_part(tie_obj, subsurf_levels=0, target_tris=200)
        assign_single_material(tie_obj, mats["shirt"])

        tail_obj = make_mesh_obj("ponytail_hair", col)
        bm = bmesh.new()
        add_spline_tube(bm, [
            (0.0, -0.156, 1.602, 0.028, 0.028),
            (0.0, -0.200, 1.656, 0.064, 0.056),
            (0.0, -0.248, 1.664, 0.080, 0.070),
            (0.0, -0.282, 1.584, 0.082, 0.070),
            (0.0, -0.278, 1.482, 0.072, 0.062),
            (0.0, -0.266, 1.392, 0.054, 0.046),
            (0.0, -0.288, 1.332, 0.028, 0.026),
            (0.0, -0.320, 1.326, 0.010, 0.010),
        ], samples=22, segments=18, cap_start=True, cap_end=True, groove_amp=0.06, groove_freq=6)
        for side in (-1.0, 1.0):
            add_spline_tube(bm, [
                (side * 0.012, -0.164, 1.608, 0.024, 0.024),
                (side * 0.046, -0.220, 1.650, 0.042, 0.038),
                (side * 0.056, -0.266, 1.568, 0.044, 0.040),
                (side * 0.046, -0.264, 1.468, 0.038, 0.034),
                (side * 0.022, -0.268, 1.376, 0.024, 0.022),
            ], samples=14, segments=10, cap_start=True, cap_end=True)
        bm.to_mesh(tail_obj.data); bm.free()
        voxel_fuse_and_smooth(tail_obj, voxel_size=0.0068, smooth_iters=10, smooth_factor=0.45, target_tris=920)
        assign_single_material(tail_obj, mats["hair"])

        ponytail = join_objects([tail_obj, tie_obj], "ponytail")
        finalize_mesh_part(ponytail, subsurf_levels=0)
        set_origin_world(ponytail, (0.0, -0.156, 1.602))
        return hair, ponytail

    if hair_style == "high_bun":
        # CLARA: Sculpted pulled-up hair cap with soft curtain bangs + cute rounded high bun & coral scrunchie!
        hair = make_mesh_obj("hair", col)
        bm = bmesh.new()
        add_ellipsoid(bm, (0.0, -0.022, 1.540), (0.156, 0.154, 0.142), subdivisions=4)
        add_ellipsoid(bm, (0.0, -0.070, 1.468), (0.122, 0.094, 0.084), subdivisions=3)
        # Soft parted curtain bangs framing both temples cleanly
        for side in (-1.0, 1.0):
            add_spline_tube(bm, [
                (side * 0.010,  0.072, 1.648, 0.046, 0.034),
                (side * 0.074,  0.112, 1.606, 0.052, 0.036),
                (side * 0.130,  0.072, 1.546, 0.042, 0.032),
                (side * 0.138,  0.015, 1.490, 0.026, 0.024),
            ], samples=14, segments=12, cap_start=True, cap_end=True)
        # Crown pulled smoothly upward toward the high bun at top-back
        for x_mid in (-0.085, -0.042, 0.0, 0.042, 0.085):
            add_spline_tube(bm, [
                (x_mid * 0.75,  0.055, 1.638 - abs(x_mid) * 0.28, 0.028, 0.022),
                (x_mid * 0.85, -0.035, 1.652 - abs(x_mid) * 0.30, 0.032, 0.024),
                (x_mid * 0.32, -0.090, 1.658,                     0.026, 0.024),
            ], samples=10, segments=10, cap_start=True, cap_end=True)
        bm.to_mesh(hair.data); bm.free()
        voxel_fuse_and_smooth(hair, voxel_size=0.0068, smooth_iters=10, smooth_factor=0.45, target_tris=1200)
        carve_open_face_hair(hair)
        finalize_mesh_part(hair, subsurf_levels=0)
        assign_single_material(hair, mats["hair"])
        set_origin_world(hair, (0.0, -0.010, 1.530))

        # High Bun + Coral Scrunchie Ring sitting proudly at top-back crown!
        bun_pivot = Vector((0.0, -0.086, 1.648))
        tie_obj = make_mesh_obj("bun_tie", col)
        bm = bmesh.new()
        axis = Vector((0.0, -0.45, 0.89)).normalized()
        right = Vector((1.0, 0.0, 0.0))
        fwd_t = axis.cross(right).normalized()
        tie_pts = [(pt.x, pt.y, pt.z, 0.022, 0.022) for pt in [bun_pivot + right * (0.068 * math.cos(2 * math.pi * i / 20)) + fwd_t * (0.068 * math.sin(2 * math.pi * i / 20)) for i in range(21)]]
        add_spline_tube(bm, tie_pts, samples=22, segments=10, cap_start=False, cap_end=False)
        bm.to_mesh(tie_obj.data); bm.free()
        finalize_mesh_part(tie_obj, subsurf_levels=0, target_tris=220)
        assign_single_material(tie_obj, mats["shirt"])

        bun_obj = make_mesh_obj("bun_hair", col)
        bm = bmesh.new()
        # Twisted cozy high bun sculpted from central dome + soft swirled coil wrap!
        bun_c = bun_pivot + axis * 0.062
        add_ellipsoid(bm, bun_c, (0.088, 0.086, 0.076), rot_euler=(-0.38, 0.0, 0.0), subdivisions=3)
        coil_pts = []
        for i in range(18):
            t = i / 17.0
            a = t * 2.3 * math.pi
            r = 0.074 * (1.0 - 0.35 * t)
            pt = bun_pivot + axis * (0.028 + 0.086 * t) + right * (r * math.cos(a)) + fwd_t * (r * math.sin(a))
            coil_pts.append((pt.x, pt.y, pt.z, 0.032 * (1.0 - 0.25 * t), 0.026 * (1.0 - 0.25 * t)))
        add_spline_tube(bm, coil_pts, samples=18, segments=10, cap_start=True, cap_end=True)
        bm.to_mesh(bun_obj.data); bm.free()
        voxel_fuse_and_smooth(bun_obj, voxel_size=0.0064, smooth_iters=10, smooth_factor=0.45, target_tris=720)
        assign_single_material(bun_obj, mats["hair"])

        ponytail = join_objects([bun_obj, tie_obj], "ponytail")
        finalize_mesh_part(ponytail, subsurf_levels=0)
        set_origin_world(ponytail, bun_pivot)
        return hair, ponytail

    if hair_style == "short_bob":
        # SOFIA: Chic golden-blonde sculpted Short Bob with soft side bangs, curved inward tips & tiny lavender clip!
        hair_main = make_mesh_obj("hair_bob_main", col)
        bm = bmesh.new()
        add_ellipsoid(bm, (0.0, -0.018, 1.545), (0.162, 0.158, 0.145), subdivisions=4)
        # Side-swept golden bangs
        for curve in (
            [(0.050, 0.070, 1.652, 0.048, 0.036), (0.115, 0.094, 1.602, 0.056, 0.040), (0.152, 0.056, 1.525, 0.050, 0.042), (0.146, 0.032, 1.430, 0.042, 0.040), (0.120, 0.038, 1.376, 0.026, 0.026)],
            [(0.064, 0.068, 1.650, 0.050, 0.036), (0.010, 0.122, 1.616, 0.058, 0.038), (-0.072, 0.118, 1.584, 0.056, 0.036), (-0.136, 0.072, 1.528, 0.048, 0.040), (-0.146, 0.032, 1.430, 0.042, 0.040), (-0.120, 0.038, 1.376, 0.026, 0.026)],
        ):
            add_spline_tube(bm, curve, samples=16, segments=12, cap_start=True, cap_end=True)
        # Lush sculpted cheek-framing bob side panels curving gently inward around jawline!
        for side in (-1.0, 1.0):
            for y_off in (-0.055, -0.008):
                add_spline_tube(bm, [
                    (side * 0.105, y_off,        1.622, 0.046, 0.044),
                    (side * 0.158, y_off - 0.01, 1.520, 0.052, 0.048),
                    (side * 0.154, y_off - 0.01, 1.432, 0.048, 0.046),
                    (side * 0.126, y_off + 0.01, 1.378, 0.032, 0.034),
                ], samples=12, segments=10, cap_start=True, cap_end=True)
        bm.to_mesh(hair_main.data); bm.free()
        voxel_fuse_and_smooth(hair_main, voxel_size=0.0068, smooth_iters=10, smooth_factor=0.45, target_tris=1280)
        carve_open_face_hair(hair_main)
        assign_single_material(hair_main, mats["hair"])

        # Cute subtle lavender barrette clip on her right temple (+X)
        clip_obj = make_mesh_obj("hair_bob_clip", col)
        bm = bmesh.new()
        add_rounded_box(bm, (0.128, 0.095, 1.572), (0.012, 0.028, 0.012), rot_euler=(0.15, -0.25, -0.58), bevel_width=0.005, bevel_segs=2)
        bm.to_mesh(clip_obj.data); bm.free()
        finalize_mesh_part(clip_obj, subsurf_levels=0, target_tris=80)
        assign_single_material(clip_obj, mats["shirt"])

        hair = join_objects([hair_main, clip_obj], "hair")
        finalize_mesh_part(hair, subsurf_levels=0)
        set_origin_world(hair, (0.0, -0.010, 1.530))

        # Back bob curtain layer as `ponytail` part so Sofia's bob sways subtly during running/jumping!
        bob_back = make_mesh_obj("ponytail", col)
        bm = bmesh.new()
        for x_off in (-0.105, -0.054, 0.0, 0.054, 0.105):
            curve_y = -0.118 - 0.040 * math.cos(x_off / 0.12 * math.pi * 0.5)
            add_spline_tube(bm, [
                (x_off * 0.85, curve_y + 0.020, 1.605, 0.044, 0.042),
                (x_off * 1.02, curve_y - 0.018, 1.505, 0.052, 0.048),
                (x_off * 1.00, curve_y - 0.016, 1.425, 0.048, 0.044),
                (x_off * 0.90, curve_y + 0.020, 1.376, 0.032, 0.030),
            ], samples=12, segments=10, cap_start=True, cap_end=True)
        bm.to_mesh(bob_back.data); bm.free()
        voxel_fuse_and_smooth(bob_back, voxel_size=0.0068, smooth_iters=10, smooth_factor=0.45, target_tris=820)
        finalize_mesh_part(bob_back, subsurf_levels=0)
        assign_single_material(bob_back, mats["hair"])
        set_origin_world(bob_back, (0.0, -0.132, 1.565))
        return hair, bob_back

    # LIA: Lush, joyful sculpted Curly Afro cloud volume + mustard athletic headband!
    afro_base = make_mesh_obj("hair_afro_base", col)
    bm = bmesh.new()
    # Full cozy cloud-curl crown framing the face organically
    add_ellipsoid(bm, (0.0, -0.025, 1.548), (0.172, 0.168, 0.155), subdivisions=4)
    # Sculpted organic curly puffs arranged around hairline, temples, sides, and nape
    curl_clusters = [
        # Forehead / brow curls
        ( 0.000,  0.102, 1.648, 0.064),
        (-0.068,  0.100, 1.635, 0.062),
        ( 0.068,  0.100, 1.635, 0.062),
        (-0.128,  0.072, 1.592, 0.064),
        ( 0.128,  0.072, 1.592, 0.064),
        # Lush rounded side curls
        (-0.168,  0.012, 1.542, 0.072),
        ( 0.168,  0.012, 1.542, 0.072),
        (-0.172, -0.056, 1.506, 0.074),
        ( 0.172, -0.056, 1.506, 0.074),
        (-0.146, -0.092, 1.448, 0.066),
        ( 0.146, -0.092, 1.448, 0.066),
        # Back & nape curls
        (-0.076, -0.142, 1.468, 0.072),
        ( 0.076, -0.142, 1.468, 0.072),
        ( 0.000, -0.154, 1.460, 0.074),
        (-0.098, -0.130, 1.560, 0.076),
        ( 0.098, -0.130, 1.560, 0.076),
        # Upper crown puffs
        (-0.102,  0.022, 1.652, 0.072),
        ( 0.102,  0.022, 1.652, 0.072),
        ( 0.000,  0.028, 1.676, 0.074),
    ]
    for cx, cy, cz, rad in curl_clusters:
        add_ellipsoid(bm, (cx, cy, cz), (rad, rad * 0.96, rad * 0.96), subdivisions=2)
    bm.to_mesh(afro_base.data); bm.free()
    voxel_fuse_and_smooth(afro_base, voxel_size=0.0074, smooth_iters=8, smooth_factor=0.42, target_tris=1350)
    carve_open_face_hair(afro_base, z_cut=1.565, y_cut=0.055)
    assign_single_material(afro_base, mats["hair"])

    # Sporty mustard athletic headband sitting cleanly & continuously across front hairline (zero curl clipping!)
    band_obj = make_mesh_obj("hair_afro_band", col)
    bm = bmesh.new()
    band_pts = []
    for i in range(23):
        ang = -0.64 * math.pi + (1.28 * math.pi) * (i / 22.0)
        bx = 0.160 * math.sin(ang)
        by = 0.032 + 0.125 * math.cos(ang)
        bz = 1.485 + 0.168 * (math.cos(ang * 0.72) ** 0.85)
        band_pts.append((bx, by, bz, 0.015, 0.020))
    add_spline_tube(bm, band_pts, samples=24, segments=10, cap_start=True, cap_end=True)
    bm.to_mesh(band_obj.data); bm.free()
    finalize_mesh_part(band_obj, subsurf_levels=0, target_tris=220)
    assign_single_material(band_obj, mats["shirt"])

    # Push front forehead curls slightly back behind the headband so the band reads 100% crisp and continuous!
    for v in afro_base.data.vertices:
        co = v.co
        if co.y > 0.075 and co.z > 1.560 and co.z < 1.665:
            co.y -= 0.022
    afro_base.data.update()
    recalc_normals_outward(afro_base)
    shade_smooth(afro_base)

    hair = join_objects([afro_base, band_obj], "hair")
    finalize_mesh_part(hair, subsurf_levels=0)
    set_origin_world(hair, (0.0, -0.015, 1.540))

    # Top-back sculpted curly afro crown volume as `ponytail` part (bounces joyfully during jumps & runs!)
    afro_crown = make_mesh_obj("ponytail", col)
    bm = bmesh.new()
    crown_puffs = [
        ( 0.000, -0.078, 1.678, 0.078),
        (-0.088, -0.070, 1.662, 0.074),
        ( 0.088, -0.070, 1.662, 0.074),
        (-0.135, -0.085, 1.605, 0.072),
        ( 0.135, -0.085, 1.605, 0.072),
        ( 0.000, -0.145, 1.615, 0.078),
        (-0.072, -0.142, 1.602, 0.074),
        ( 0.072, -0.142, 1.602, 0.074),
        ( 0.000, -0.158, 1.540, 0.074),
    ]
    for cx, cy, cz, rad in crown_puffs:
        add_ellipsoid(bm, (cx, cy, cz), (rad, rad * 0.95, rad * 0.95), subdivisions=2)
    bm.to_mesh(afro_crown.data); bm.free()
    voxel_fuse_and_smooth(afro_crown, voxel_size=0.0074, smooth_iters=8, smooth_factor=0.42, target_tris=820)
    finalize_mesh_part(afro_crown, subsurf_levels=0)
    assign_single_material(afro_crown, mats["hair"])
    set_origin_world(afro_crown, (0.0, -0.100, 1.610))
    return hair, afro_crown


def build_arm_chain(col, mats, side):
    sfx = "l" if side < 0 else "r"
    ang = math.radians(ARM_A_POSE_ANGLE_DEG)
    axis_dir = Vector((side * math.sin(ang), -0.02, -math.cos(ang))).normalized()

    shoulder_p = Vector((side * 0.166, -0.005, 1.216))
    sleeve_len = 0.160
    upper_len = 0.252
    forearm_len = 0.232
    elbow_p = shoulder_p + axis_dir * upper_len
    wrist_p = elbow_p + axis_dir * forearm_len

    sleeve_obj = make_mesh_obj(f"upper_arm_sleeve_{sfx}", col)
    bm = bmesh.new()
    add_spline_tube(bm, [
        (shoulder_p.x - side * 0.014, shoulder_p.y, shoulder_p.z + 0.008, 0.056, 0.058),
        (shoulder_p.x + axis_dir.x * 0.036, shoulder_p.y + axis_dir.y * 0.036, shoulder_p.z + axis_dir.z * 0.036, 0.058, 0.060),
        (shoulder_p.x + axis_dir.x * 0.098, shoulder_p.y + axis_dir.y * 0.098, shoulder_p.z + axis_dir.z * 0.098, 0.056, 0.058),
        (shoulder_p.x + axis_dir.x * sleeve_len, shoulder_p.y + axis_dir.y * sleeve_len, shoulder_p.z + axis_dir.z * sleeve_len, 0.055, 0.057),
        (shoulder_p.x + axis_dir.x * (sleeve_len + 0.005), shoulder_p.y + axis_dir.y * (sleeve_len + 0.005), shoulder_p.z + axis_dir.z * (sleeve_len + 0.005), 0.047, 0.049),
    ], samples=10, segments=18, cap_start=True, cap_end=True)
    bm.to_mesh(sleeve_obj.data); bm.free()
    finalize_mesh_part(sleeve_obj, subsurf_levels=1, target_tris=260)
    assign_single_material(sleeve_obj, mats["shirt"])

    uarm_skin = make_mesh_obj(f"upper_arm_skin_{sfx}", col)
    bm = bmesh.new()
    s_start = shoulder_p + axis_dir * (sleeve_len - 0.040)
    add_spline_tube(bm, [
        (s_start.x, s_start.y, s_start.z, 0.042, 0.044),
        (shoulder_p.x + axis_dir.x * (sleeve_len + 0.014), shoulder_p.y + axis_dir.y * (sleeve_len + 0.014), shoulder_p.z + axis_dir.z * (sleeve_len + 0.014), 0.041, 0.043),
        (elbow_p.x, elbow_p.y, elbow_p.z, 0.039, 0.040),
    ], samples=8, segments=16, cap_start=True, cap_end=True)
    add_ellipsoid(bm, elbow_p, (0.039, 0.040, 0.039), subdivisions=2)
    bm.to_mesh(uarm_skin.data); bm.free()
    finalize_mesh_part(uarm_skin, subsurf_levels=1, target_tris=210)
    assign_single_material(uarm_skin, mats["skin"])

    upper_arm = join_objects([sleeve_obj, uarm_skin], f"upper_arm_{sfx}")
    finalize_mesh_part(upper_arm, subsurf_levels=0)
    set_origin_world(upper_arm, shoulder_p)

    forearm = make_mesh_obj(f"forearm_{sfx}", col)
    bm = bmesh.new()
    mid_f = elbow_p + axis_dir * (forearm_len * 0.45)
    add_spline_tube(bm, [
        (elbow_p.x, elbow_p.y, elbow_p.z, 0.039, 0.040),
        (mid_f.x, mid_f.y, mid_f.z, 0.036, 0.038),
        (wrist_p.x, wrist_p.y, wrist_p.z, 0.030, 0.032),
    ], samples=8, segments=16, cap_start=True, cap_end=True)
    add_ellipsoid(bm, elbow_p, (0.0385, 0.0395, 0.0385), subdivisions=2)
    add_ellipsoid(bm, wrist_p, (0.030, 0.032, 0.030), subdivisions=2)
    bm.to_mesh(forearm.data); bm.free()
    finalize_mesh_part(forearm, subsurf_levels=1, target_tris=230)
    assign_single_material(forearm, mats["skin"])
    set_origin_world(forearm, elbow_p)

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
    bmesh.ops.transform(bm, matrix=Matrix.Translation(palm_c) @ rot_m @ Matrix.Diagonal((0.021, 0.042, 0.045, 1.0)), verts=ret["verts"])
    add_ellipsoid(bm, wrist_p + d_down * 0.005, (0.029, 0.031, 0.025), subdivisions=2)

    thumb_pts = [
        palm_c + d_fwd * 0.029 - d_out * 0.008 - d_down * 0.005,
        palm_c + d_fwd * 0.055 - d_out * 0.014 + d_down * 0.018,
        palm_c + d_fwd * 0.066 - d_out * 0.019 + d_down * 0.043,
    ]
    add_spline_tube(bm, [
        (thumb_pts[0].x, thumb_pts[0].y, thumb_pts[0].z, 0.0140, 0.0140),
        (thumb_pts[1].x, thumb_pts[1].y, thumb_pts[1].z, 0.0120, 0.0120),
        (thumb_pts[2].x, thumb_pts[2].y, thumb_pts[2].z, 0.0096, 0.0096),
    ], samples=7, segments=8, cap_start=True, cap_end=True)

    for f_off_y, f_len, f_rad in ((0.027, 0.062, 0.0108), (0.008, 0.068, 0.0110), (-0.011, 0.062, 0.0104), (-0.030, 0.050, 0.0094)):
        base = palm_c + d_fwd * f_off_y + d_down * 0.035
        mid = base + d_down * (f_len * 0.55) - d_out * 0.008
        tip = base + d_down * f_len - d_out * 0.018
        add_spline_tube(bm, [
            (base.x, base.y, base.z, f_rad, f_rad),
            (mid.x, mid.y, mid.z, f_rad * 0.90, f_rad * 0.90),
            (tip.x, tip.y, tip.z, f_rad * 0.72, f_rad * 0.72),
        ], samples=6, segments=8, cap_start=True, cap_end=True)

    bm.to_mesh(hand.data); bm.free()
    voxel_fuse_and_smooth(hand, voxel_size=0.0044, smooth_iters=8, smooth_factor=0.45, target_tris=310)
    finalize_mesh_part(hand, subsurf_levels=0)
    assign_single_material(hand, mats["skin"])
    set_origin_world(hand, wrist_p)
    return upper_arm, forearm, hand


def build_leg_chain(col, mats, side):
    sfx = "l" if side < 0 else "r"
    hip_x, knee_x, ankle_x = side * 0.095, side * 0.098, side * 0.100
    hip_p, knee_p, ankle_p = Vector((hip_x, 0.0, 0.785)), Vector((knee_x, 0.005, 0.485)), Vector((ankle_x, 0.0, 0.125))

    thigh = make_mesh_obj(f"thigh_{sfx}", col)
    bm = bmesh.new()
    add_loft_along_z(bm, [
        (0.476, knee_x, 0.005, 0.073, 0.077),
        (0.542, knee_x, 0.004, 0.079, 0.084),
        (0.628, hip_x,  0.001, 0.088, 0.094),
        (0.718, hip_x,  0.000, 0.096, 0.102),
        (0.786, hip_x,  0.000, 0.095, 0.100),
    ], segments=22, cap_bottom=True, cap_top=True)
    add_ellipsoid(bm, hip_p, (0.094, 0.098, 0.090), subdivisions=2)
    add_ellipsoid(bm, knee_p, (0.072, 0.076, 0.072), subdivisions=2)
    bm.to_mesh(thigh.data); bm.free()
    voxel_fuse_and_smooth(thigh, voxel_size=0.0074, smooth_iters=8, smooth_factor=0.45, target_tris=400)
    finalize_mesh_part(thigh, subsurf_levels=0)
    assign_single_material(thigh, mats["jeans"])
    set_origin_world(thigh, hip_p)

    shin_jeans = make_mesh_obj(f"shin_jeans_{sfx}", col)
    bm = bmesh.new()
    add_loft_along_z(bm, [
        (0.168, ankle_x, 0.002, 0.067, 0.071),
        (0.174, ankle_x, 0.002, 0.075, 0.079),
        (0.214, ankle_x, 0.002, 0.075, 0.079),
        (0.220, ankle_x, 0.002, 0.067, 0.071),
        (0.298, ankle_x, -0.003, 0.069, 0.074),
        (0.390, knee_x,  -0.001, 0.074, 0.078),
        (0.478, knee_x,   0.005, 0.0725, 0.0765),
    ], segments=22, cap_bottom=True, cap_top=True)
    add_ellipsoid(bm, knee_p, (0.0715, 0.0755, 0.0715), subdivisions=2)
    bm.to_mesh(shin_jeans.data); bm.free()
    voxel_fuse_and_smooth(shin_jeans, voxel_size=0.0070, smooth_iters=6, smooth_factor=0.42, target_tris=400)
    assign_single_material(shin_jeans, mats["jeans"])

    shin_ankle = make_mesh_obj(f"shin_ankle_{sfx}", col)
    bm = bmesh.new()
    add_loft_along_z(bm, [
        (0.104, ankle_x, 0.000, 0.043, 0.047),
        (0.145, ankle_x, 0.002, 0.044, 0.048),
        (0.184, ankle_x, 0.002, 0.047, 0.051),
    ], segments=16, cap_bottom=True, cap_top=True)
    bm.to_mesh(shin_ankle.data); bm.free()
    finalize_mesh_part(shin_ankle, subsurf_levels=0, target_tris=110)
    assign_single_material(shin_ankle, mats["skin"])

    shin = join_objects([shin_jeans, shin_ankle], f"shin_{sfx}")
    finalize_mesh_part(shin, subsurf_levels=0)
    set_origin_world(shin, knee_p)

    upper_obj = make_mesh_obj(f"foot_upper_{sfx}", col)
    bm = bmesh.new()
    add_ellipsoid(bm, (ankle_x, -0.012, 0.078), (0.062, 0.076, 0.050), subdivisions=3)
    add_ellipsoid(bm, (ankle_x,  0.072, 0.066), (0.063, 0.092, 0.043), subdivisions=3)
    add_ellipsoid(bm, (ankle_x,  0.128, 0.054), (0.057, 0.056, 0.032), subdivisions=3)
    add_ellipsoid(bm, (ankle_x,  0.032, 0.110), (0.046, 0.044, 0.034), rot_euler=(-0.35, 0.0, 0.0), subdivisions=2)
    bm.to_mesh(upper_obj.data); bm.free()
    voxel_fuse_and_smooth(upper_obj, voxel_size=0.0056, smooth_iters=8, smooth_factor=0.45, target_tris=350)
    for v in upper_obj.data.vertices:
        if v.co.z < 0.034:
            v.co.z = 0.034
    upper_obj.data.update()
    assign_single_material(upper_obj, mats["sneaker_cream"])

    sole_obj = make_mesh_obj(f"foot_sole_{sfx}", col)
    bm = bmesh.new()
    add_loft_along_z(bm, [
        (0.000, ankle_x, 0.048, 0.064, 0.130),
        (0.008, ankle_x, 0.048, 0.068, 0.136),
        (0.034, ankle_x, 0.048, 0.067, 0.134),
        (0.041, ankle_x, 0.048, 0.061, 0.126),
    ], segments=22, cap_bottom=True, cap_top=True)
    bm.to_mesh(sole_obj.data); bm.free()
    for v in sole_obj.data.vertices:
        if v.co.z < 0.001:
            v.co.z = 0.0
    sole_obj.data.update()
    finalize_mesh_part(sole_obj, subsurf_levels=0, target_tris=190)
    assign_single_material(sole_obj, mats["sneaker_sole"])

    accent_obj = make_mesh_obj(f"foot_accent_{sfx}", col)
    bm = bmesh.new()
    for s_side in (-1.0, 1.0):
        add_spline_tube(bm, [
            (ankle_x + s_side * 0.053, -0.058, 0.056, 0.010, 0.016),
            (ankle_x + s_side * 0.059,  0.002, 0.046, 0.009, 0.014),
            (ankle_x + s_side * 0.058,  0.062, 0.052, 0.008, 0.013),
            (ankle_x + s_side * 0.049,  0.105, 0.045, 0.007, 0.010),
        ], samples=8, segments=8, cap_start=True, cap_end=True)
    add_ellipsoid(bm, (ankle_x, -0.064, 0.066), (0.052, 0.020, 0.027), subdivisions=2)
    for ly, lz in ((0.062, 0.112), (0.086, 0.102), (0.108, 0.090)):
        add_spline_tube(bm, [
            (ankle_x - 0.036, ly, lz - 0.003, 0.0075, 0.0062),
            (ankle_x,         ly + 0.005, lz + 0.004, 0.0080, 0.0065),
            (ankle_x + 0.036, ly, lz - 0.003, 0.0075, 0.0062),
        ], samples=7, segments=8, cap_start=True, cap_end=True)
    bm.to_mesh(accent_obj.data); bm.free()
    finalize_mesh_part(accent_obj, subsurf_levels=0, target_tris=230)
    assign_single_material(accent_obj, mats["sneaker_accent"])

    foot = join_objects([upper_obj, sole_obj, accent_obj], f"foot_{sfx}")
    finalize_mesh_part(foot, subsurf_levels=0)
    set_origin_world(foot, ankle_p)
    return thigh, shin, foot


# =============================================================================
# 5. Assembly, Export, & Studio Rendering
# =============================================================================

def assemble_avatar(col, mats, textures_dir, spec):
    pelvis = build_pelvis(col, mats)
    treat_bag = build_treat_bag(col, mats)
    torso = build_torso(col, mats, top_style=spec["top_style"])
    neck = build_neck(col, mats)
    head, face_bvh = build_head_and_face(col, mats)
    eyes = build_eyes(col, mats, face_bvh)
    hair, ponytail = build_hair_pair(col, mats, hair_style=spec["hair_style"])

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

    # Anatomical parity normalization: anchor scaling on body+head skull (so all 4 owners share
    # identical shoulder/waist/eye height regardless of tall buns, ponytails, or short bobs!)
    bpy.context.view_layer.update()
    min_z, body_max_z = 1e9, -1e9
    for pname, obj in parts.items():
        mw = obj.matrix_world
        for v in obj.data.vertices:
            wz = (mw @ v.co).z
            min_z = min(min_z, wz)
            if pname not in ("hair", "ponytail"):
                body_max_z = max(body_max_z, wz)

    # Cranium top (head mesh top) sits at 1.675 m -> hair crown / bun reaches ~1.71-1.74 m (~1.72 m canonical!)
    target_skull_height = 1.675
    scale_f = target_skull_height / max(body_max_z - min_z, 1e-4)
    for obj in parts.values():
        old_o = obj.location.copy()
        new_o = Vector((old_o.x * scale_f, old_o.y * scale_f, (old_o.z - min_z) * scale_f))
        for v in obj.data.vertices:
            v.co *= scale_f
        obj.data.update()
        obj.location = new_o
    bpy.context.view_layer.update()

    for obj in parts.values():
        unwrap_smart_uv(obj, island_margin=0.025)

    head_img, head_tex_path = bake_head_skin_blush_texture(head, "Mat_Head_Skin", textures_dir, spec)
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

    world_locs = {n: o.location.copy() for n, o in parts.items()}
    world_locs["Owner_Root"] = Vector((0.0, 0.0, 0.0))
    for child_name, parent_name in parent_map.items():
        child = parts[child_name]
        parent_obj = root_empty if parent_name == "Owner_Root" else parts[parent_name]
        child.parent = parent_obj
        child.matrix_parent_inverse = Matrix.Identity(4)
        child.location = world_locs[child_name] - world_locs[parent_name]
    bpy.context.view_layer.update()

    return root_empty, parts, parent_map, head_tex_path


def export_avatar_for_opengl(spec, parts, parent_map, textures_list, paths, mats):
    bpy.context.view_layer.update()
    set_materials_direct_tex_for_mtl_export(mats, True)
    fid = paths["folder_id"]

    complete_obj_path = os.path.join(paths["export_root"], f"{fid}_complete.obj")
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
    total_verts, total_tris = 0, 0
    world_min = Vector((1e9, 1e9, 1e9))
    world_max = Vector((-1e9, -1e9, -1e9))

    for name, obj in parts.items():
        nv, nt_c = len(obj.data.vertices), len(obj.data.polygons)
        total_verts += nv
        total_tris += nt_c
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

        wp = obj.matrix_world.translation
        lp = obj.location
        part_entries[name] = {
            "id": name,
            "parent": parent_map.get(name, None),
            "mesh_path": f"assets/models/characters/{fid}/parts/{name}.obj",
            "material_path": f"assets/models/characters/{fid}/parts/{name}.mtl",
            "materials": [m.name for m in obj.data.materials if m is not None],
            "vertices": nv,
            "triangles": nt_c,
            "pivot_world_opengl": blender_to_opengl_vec(wp),
            "pivot_local_opengl": blender_to_opengl_vec(lp),
            "pivot_world_blender": [round(float(wp[i]), 6) for i in range(3)],
            "pivot_local_blender": [round(float(lp[i]), 6) for i in range(3)],
            "local_rotation_deg": [0.0, 0.0, 0.0],
            "local_scale": [1.0, 1.0, 1.0],
        }

    set_materials_direct_tex_for_mtl_export(mats, False)

    metadata = {
        "character": fid,
        "avatar_id": spec["slug"],
        "display_name": spec["display_name"],
        "style_tag": spec["style_tag"],
        "hair_style": spec["hair_style"],
        "top_style": spec["top_style"],
        "game": "Pega Toto!",
        "blender_version": bpy.app.version_string,
        "source_blend": f"assets/source/{fid}/{fid}.blend",
        "complete_mesh": f"assets/models/characters/{fid}/{fid}_complete.obj",
        "complete_material": f"assets/models/characters/{fid}/{fid}_complete.mtl",
        "coordinate_convention": {
            "game_opengl": {"right": "+X", "up": "+Y", "forward": "-Z"},
            "blender_source": {"right": "+X", "forward": "+Y", "up": "+Z"},
            "export_operator": "bpy.ops.wm.obj_export(forward_axis='NEGATIVE_Z', up_axis='Y')",
            "conversion_applied_once": True,
        },
        "rest_pose": {"type": "A-Pose", "arm_a_pose_angle_deg": ARM_A_POSE_ANGLE_DEG},
        "scale": 1.0,
        "dimensions_meters_opengl": {
            "width_x": round(float(world_max.x - world_min.x), 4),
            "height_y": round(float(world_max.z - world_min.z), 4),
            "depth_z": round(float(world_max.y - world_min.y), 4),
            "min_y": round(float(world_min.z), 5),
            "max_y": round(float(world_max.z), 5),
            "target_game_standing_height": TARGET_STANDING_HEIGHT,
            "aabb_reference": {"half_width": 0.35, "normal_height": 1.72, "slide_height": 0.92, "half_length": 0.34},
        },
        "totals": {"objects": len(parts), "vertices": total_verts, "triangles": total_tris},
        "textures": [f"assets/models/characters/{fid}/textures/{os.path.basename(p)}" for p in textures_list],
        "materials": sorted({m for e in part_entries.values() for m in e["materials"]}),
        "hierarchy_root": "Owner_Root",
        "parts": part_entries,
    }

    with open(os.path.join(paths["export_root"], "metadata.json"), "w", encoding="utf-8") as f:
        json.dump(metadata, f, indent=2)
    return metadata


def setup_studio_scene(studio_col):
    scene = bpy.context.scene
    for engine in ("BLENDER_EEVEE_NEXT", "BLENDER_EEVEE", "CYCLES"):
        try:
            scene.render.engine = engine
            break
        except Exception:
            continue
    if hasattr(scene, "eevee"):
        for attr, val in (("taa_render_samples", 40), ("use_gtao", True), ("use_soft_shadows", True)):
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

    for vt, lk in (("AgX", "AgX - Medium Contrast"), ("Filmic", "Medium High Contrast"), ("Standard", "None")):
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
    bmesh.ops.create_grid(bm, x_segments=1, y_segments=1, size=28.0)
    bm.to_mesh(floor_mesh); bm.free()
    floor_obj = bpy.data.objects.new("StudioFloor", floor_mesh)
    floor_obj.location = (0.0, 0.0, -0.001)
    studio_col.objects.link(floor_obj)
    assign_single_material(floor_obj, make_material("Mat_Studio_Floor", (0.82, 0.84, 0.88, 1.0), roughness=0.98, specular=0.02))

    def add_area_light(name, loc, target, energy, size, color=(1.0, 1.0, 1.0)):
        ld = bpy.data.lights.new(name, type="AREA")
        ld.energy = energy
        ld.size = size
        ld.color = color
        lo = bpy.data.objects.new(name, ld)
        lo.location = Vector(loc)
        lo.rotation_euler = (Vector(target) - Vector(loc)).to_track_quat("-Z", "Y").to_euler()
        studio_col.objects.link(lo)

    tgt = (0.0, 0.0, 0.90)
    add_area_light("KeyLight_FrontRight", (2.6,  3.2, 3.6), tgt, 175.0, 2.8, (1.00, 0.98, 0.94))
    add_area_light("FillLight_FrontLeft", (-3.2, 2.6, 2.2), tgt,  90.0, 3.8, (0.93, 0.96, 1.00))
    add_area_light("RimLight_RearLeft",   (-2.4,-3.2, 3.0), tgt, 120.0, 2.6, (1.00, 0.97, 0.92))
    add_area_light("FillLight_RearRight", (2.6, -2.8, 2.1), tgt,  75.0, 3.4, (0.94, 0.97, 1.00))
    add_area_light("TopSoftBox",          (0.3,  0.2, 4.8), tgt,  55.0, 3.6, (1.00, 0.99, 0.97))
    return floor_obj


def make_cam(studio_col, name, loc, target, ortho=True, ortho_scale=2.05, lens=55.0, up_axis="Y"):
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


def render_camera(cam_obj, filepath, res_x=768, res_y=768):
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


def render_avatar_reviews(studio_col, parts, paths):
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
        rx, ry = (1024, 576) if key == "06_rescue_mode_cam" else (640, 640)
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
        cols=5, rows=1, cell_w=420, cell_h=420,
    )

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
            "ponytail": {"rot": (math.radians(14), 0, math.radians(-6))},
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
            "ponytail": {"rot": (math.radians(22), 0, 0)},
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
            "ponytail": {"rot": (math.radians(-10), 0, 0)},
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
            "ponytail": {"rot": (math.radians(16), 0, 0)},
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
        render_camera(cam_pose, out_p, res_x=540, res_y=540)
        pose_paths.append(out_p)

    reset_pose()
    compose_image_grid(pose_paths, os.path.join(paths["review_dir"], "08_poses_articulation.png"), cols=2, rows=2, cell_w=480, cell_h=480)


def build_and_export_owner(spec):
    paths = get_owner_paths(spec["slug"])
    clear_scene()

    char_col = bpy.data.collections.new(f"Owner_{spec['display_name']}")
    studio_col = bpy.data.collections.new("Owner_Studio")
    bpy.context.scene.collection.children.link(char_col)
    bpy.context.scene.collection.children.link(studio_col)

    textures, tex_paths = generate_avatar_textures(paths["textures_dir"], spec)
    mats = create_avatar_materials(textures, spec)
    root_empty, parts, parent_map, head_tex_path = assemble_avatar(char_col, mats, paths["textures_dir"], spec)
    if head_tex_path:
        tex_paths.extend([head_tex_path, head_tex_path[:-4] + ".bmp"])

    setup_studio_scene(studio_col)
    bpy.ops.wm.save_as_mainfile(filepath=paths["blend_output"])
    metadata = export_avatar_for_opengl(spec, parts, parent_map, tex_paths, paths, mats)
    render_avatar_reviews(studio_col, parts, paths)
    return metadata, paths
