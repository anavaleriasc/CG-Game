"""
Fur Away / Pega Toto — Shared Procedural 3D Dog Modeling Toolkit for Blender
Compatible with Blender 3.6 LTS, 4.x, and 5.x.

Provides reusable organic mesh lofting, localized Voxel Remesh, fur-volume sculpting,
vectorized 3D->UV 1024x1024 coat atlas baking (PNG + OpenGL 1.1 BMP), expressive
stylized cartoon eyes/nose/smile, tailored collar + golden medal, 12-part articulated
hierarchy, calibrated neutral EEVEE studio renders, 6-pose validation, and OpenGL
OBJ/MTL + metadata.json export.
"""

import json
import math
import os
import struct

import bmesh
import bpy
import numpy as np
from mathutils import Euler, Matrix, Vector


TARGET_STANDING_HEIGHT = 0.650


def get_project_paths(breed_id):
    script_dir = os.path.dirname(os.path.abspath(__file__))
    project_root = os.path.abspath(os.path.join(script_dir, "..", ".."))
    export_root = os.path.join(project_root, "assets", "models", "characters", breed_id)
    paths = {
        "project_root": project_root,
        "blend_output": os.path.join(project_root, "assets", "source", breed_id, f"{breed_id}.blend"),
        "export_root": export_root,
        "parts_dir": os.path.join(export_root, "parts"),
        "textures_dir": os.path.join(export_root, "textures"),
        "review_dir": os.path.join(project_root, "docs", "concepts", f"{breed_id}_model_review"),
    }
    for key in ("export_root", "parts_dir", "textures_dir", "review_dir"):
        os.makedirs(paths[key], exist_ok=True)
    os.makedirs(os.path.dirname(paths["blend_output"]), exist_ok=True)
    return paths


def blender_to_opengl_vec(v):
    """Exact mapping matching wm.obj_export(forward_axis='NEGATIVE_Z', up_axis='Y')."""
    return [round(float(v[0]), 6), round(float(v[2]), 6), round(float(-v[1]), 6)]


# =============================================================================
# 1. Texture I/O (PNG + Uncompressed Bottom-Up 24-bit BMP for OpenGL 1.1)
# =============================================================================

def hash_grid_noise_2d(u, v, freq, seed):
    """Smooth tileable 2D value noise (NumPy 1.23 & 2.x uint32-safe)."""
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


def hash_noise_3d(pts, scale, seed):
    """Smooth 3D value noise for organic fur micro-grain during coat baking."""
    p = pts / np.float32(scale)
    ip = np.floor(p).astype(np.int32)
    fp = (p - ip).astype(np.float32)
    sp = fp * fp * (3.0 - 2.0 * fp)
    s_u32 = np.uint32((seed * 2654435761) & 0xFFFFFFFF)

    def h(ix, iy, iz):
        ux = np.bitwise_and(ix.astype(np.int64), 0xFFFFFFFF).astype(np.uint32)
        uy = np.bitwise_and(iy.astype(np.int64), 0xFFFFFFFF).astype(np.uint32)
        uz = np.bitwise_and(iz.astype(np.int64), 0xFFFFFFFF).astype(np.uint32)
        n = (ux * np.uint32(374761393)) ^ (uy * np.uint32(668265263)) ^ (uz * np.uint32(1274126177)) ^ s_u32
        n = (n ^ (n >> np.uint32(13))) * np.uint32(1274126177)
        n = n ^ (n >> np.uint32(16))
        return (n & np.uint32(0xFFFF)).astype(np.float32) / np.float32(65535.0)

    x0, y0, z0 = ip[:, 0], ip[:, 1], ip[:, 2]
    c000 = h(x0,     y0,     z0)
    c100 = h(x0 + 1, y0,     z0)
    c010 = h(x0,     y0 + 1, z0)
    c110 = h(x0 + 1, y0 + 1, z0)
    c001 = h(x0,     y0,     z0 + 1)
    c101 = h(x0 + 1, y0,     z0 + 1)
    c011 = h(x0,     y0 + 1, z0 + 1)
    c111 = h(x0 + 1, y0 + 1, z0 + 1)

    sx, sy, sz = sp[:, 0], sp[:, 1], sp[:, 2]
    c00 = c000 * (1.0 - sx) + c100 * sx
    c10 = c010 * (1.0 - sx) + c110 * sx
    c01 = c001 * (1.0 - sx) + c101 * sx
    c11 = c011 * (1.0 - sx) + c111 * sx
    c0 = c00 * (1.0 - sy) + c10 * sy
    c1 = c01 * (1.0 - sy) + c11 * sy
    return (c0 * (1.0 - sz) + c1 * sz).astype(np.float32)


def smoothstep(edge0, edge1, x):
    t = np.clip((x - np.float32(edge0)) / np.float32(edge1 - edge0), 0.0, 1.0)
    return (t * t * (np.float32(3.0) - np.float32(2.0) * t)).astype(np.float32)


def save_rgb_bmp24(filepath, rgba_float):
    """Save HxWx4 float32 [0..1] array (bottom-up row 0 = v=0) as 24-bit BMP."""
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
            if row_pad:
                f.write(pad)


def save_rgba_png(filepath, rgba_float, also_save_bmp=False):
    """Save HxWx4 float32 [0..1] array as sRGB PNG (and optional sibling BMP)."""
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


def generate_collar_texture(textures_dir, collar_rgb, seed=131):
    """Generate a subtle leather-grain diffuse texture (PNG + BMP) for the dog's collar."""
    size = 512
    lin = np.linspace(0.0, 1.0, size, endpoint=False, dtype=np.float32)
    u, v = np.meshgrid(lin, lin)
    c1 = hash_grid_noise_2d(u, v, 32, seed)
    r = np.clip(np.float32(collar_rgb[0] * 0.94) + np.float32(0.08) * c1, 0.0, 1.0)
    g = np.clip(np.float32(collar_rgb[1] * 0.94) + np.float32(0.06) * c1, 0.0, 1.0)
    b = np.clip(np.float32(collar_rgb[2] * 0.94) + np.float32(0.06) * c1, 0.0, 1.0)
    a = np.ones_like(r)
    path = os.path.join(textures_dir, "collar_diffuse.png")
    img = save_rgba_png(path, np.stack([r, g, b, a], axis=-1), also_save_bmp=True)
    return img, path


# =============================================================================
# 2. 3D-to-UV Coat Atlas Baker (Silky-Smooth Markings in Blender AND OpenGL 1.1)
# =============================================================================

def bake_coat_atlas(part_map, coat_part_names, coat_mat_name, coat_eval_fn, textures_dir, default_rgb, atlas_size=1024):
    """
    Pack all fur parts cleanly into non-overlapping tiles of ONE power-of-two 1024x1024
    atlas (`coat_diffuse.png` + `coat_diffuse.bmp`) and rasterize every triangle's
    interpolated 3D world position & normal through `coat_eval_fn(pts, normals, part_name)`.

    Result: razor-smooth, anti-aliased multi-color coat markings (Husky facial mask,
    Corgi white bib/socks/peach-rump, Beagle tricolor saddle/white tail tip) with ZERO
    jagged polygon seams in BOTH Blender EEVEE and OpenGL 1.1!
    """
    bpy.context.view_layer.update()

    grid_cols = 4
    grid_rows = 4
    tile_w = atlas_size // grid_cols
    tile_h = atlas_size // grid_rows
    pad_frac = 0.035  # keeps UV islands comfortably away from neighbor tiles

    # Background filled with base coat tone before seam dilation
    atlas_rgb = np.empty((atlas_size, atlas_size, 3), dtype=np.float32)
    atlas_rgb[:, :, 0] = default_rgb[0]
    atlas_rgb[:, :, 1] = default_rgb[1]
    atlas_rgb[:, :, 2] = default_rgb[2]
    covered = np.zeros((atlas_size, atlas_size), dtype=bool)

    for tile_idx, pname in enumerate(coat_part_names):
        obj = part_map[pname]
        mesh = obj.data
        uv_layer = mesh.uv_layers.active
        if uv_layer is None:
            continue

        col = tile_idx % grid_cols
        row = tile_idx // grid_cols
        u_min = (col + pad_frac) / float(grid_cols)
        v_min = (row + pad_frac) / float(grid_rows)
        u_span = (1.0 - 2.0 * pad_frac) / float(grid_cols)
        v_span = (1.0 - 2.0 * pad_frac) / float(grid_rows)

        # Find which material index corresponds to coat_mat_name on this object
        coat_mat_idx = -1
        for mi, m in enumerate(mesh.materials):
            if m is not None and m.name == coat_mat_name:
                coat_mat_idx = mi
                break
        if coat_mat_idx < 0:
            continue

        mw = obj.matrix_world
        mw_rot = mw.to_3x3().normalized()
        verts_world = [mw @ v.co for v in mesh.vertices]
        norms_world = [(mw_rot @ v.normal).normalized() for v in mesh.vertices]

        # Shift UVs of coat-material polygons into this part's dedicated tile & rasterize!
        sample_px = []
        sample_py = []
        sample_pos = []
        sample_nrm = []

        for poly in mesh.polygons:
            if poly.material_index != coat_mat_idx:
                continue
            loops = poly.loop_indices
            if len(loops) < 3:
                continue

            # Remap loop UVs into tile
            poly_uvs = []
            poly_vidx = []
            for li in loops:
                uv = uv_layer.data[li].uv
                nu = u_min + max(0.0, min(1.0, float(uv.x))) * u_span
                nv = v_min + max(0.0, min(1.0, float(uv.y))) * v_span
                uv_layer.data[li].uv = (nu, nv)
                poly_uvs.append((nu, nv))
                poly_vidx.append(mesh.loops[li].vertex_index)

            # Fan triangulate (already triangulated, handles safety)
            for k in range(1, len(loops) - 1):
                u0, v0 = poly_uvs[0]
                u1, v1 = poly_uvs[k]
                u2, v2 = poly_uvs[k + 1]
                p0, p1, p2 = verts_world[poly_vidx[0]], verts_world[poly_vidx[k]], verts_world[poly_vidx[k + 1]]
                n0, n1, n2 = norms_world[poly_vidx[0]], norms_world[poly_vidx[k]], norms_world[poly_vidx[k + 1]]

                x0, y0 = u0 * atlas_size, v0 * atlas_size
                x1, y1 = u1 * atlas_size, v1 * atlas_size
                x2, y2 = u2 * atlas_size, v2 * atlas_size

                bx0 = max(0, int(math.floor(min(x0, x1, x2))) - 1)
                bx1 = min(atlas_size - 1, int(math.ceil(max(x0, x1, x2))) + 1)
                by0 = max(0, int(math.floor(min(y0, y1, y2))) - 1)
                by1 = min(atlas_size - 1, int(math.ceil(max(y0, y1, y2))) + 1)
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

                # Slight -0.02 margin covers boundary pixels cleanly
                inside = (w0 >= -0.02) & (w1 >= -0.02) & (w2 >= -0.02)
                if not np.any(inside):
                    continue

                iy, ix = np.where(inside)
                px = ix + bx0
                py = iy + by0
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
                nrms = (
                    cw0[:, None] * np.array(n0, dtype=np.float32)
                    + cw1[:, None] * np.array(n1, dtype=np.float32)
                    + cw2[:, None] * np.array(n2, dtype=np.float32)
                )
                nlen = np.maximum(np.linalg.norm(nrms, axis=-1, keepdims=True), 1e-6)
                nrms /= nlen

                sample_px.append(px)
                sample_py.append(py)
                sample_pos.append(pts)
                sample_nrm.append(nrms)

        mesh.update()
        if sample_px:
            all_px = np.concatenate(sample_px)
            all_py = np.concatenate(sample_py)
            all_pos = np.concatenate(sample_pos, axis=0)
            all_nrm = np.concatenate(sample_nrm, axis=0)
            rgb = np.clip(coat_eval_fn(all_pos, all_nrm, pname), 0.0, 1.0).astype(np.float32)
            atlas_rgb[all_py, all_px] = rgb
            covered[all_py, all_px] = True

    # 8-pass seam bleed dilation so bilinear filtering & mipmaps NEVER show dark seam edges!
    for _ in range(8):
        uncov = ~covered
        if not np.any(uncov):
            break
        acc = np.zeros_like(atlas_rgb)
        cnt = np.zeros((atlas_size, atlas_size), dtype=np.float32)
        for dy, dx in ((-1, 0), (1, 0), (0, -1), (0, 1), (-1, -1), (-1, 1), (1, -1), (1, 1)):
            sh_cov = np.roll(np.roll(covered, dy, axis=0), dx, axis=1)
            sh_rgb = np.roll(np.roll(atlas_rgb, dy, axis=0), dx, axis=1)
            m = uncov & sh_cov
            if np.any(m):
                acc[m] += sh_rgb[m]
                cnt[m] += 1.0
        fill = uncov & (cnt > 0.0)
        if not np.any(fill):
            break
        atlas_rgb[fill] = acc[fill] / cnt[fill, None]
        covered[fill] = True

    rgba = np.concatenate([atlas_rgb, np.ones((atlas_size, atlas_size, 1), dtype=np.float32)], axis=-1)
    coat_path = os.path.join(textures_dir, "coat_diffuse.png")
    coat_img = save_rgba_png(coat_path, rgba, also_save_bmp=True)
    return coat_img, coat_path


# =============================================================================
# 3. Materials (Cross-Version Blender 3.6 LTS / 4.x / 5.x + Clean MTL map_Kd)
# =============================================================================

def make_material(name, base_rgba, roughness=0.92, metallic=0.0, coat=0.0, specular=None, image=None, ao_strength=0.0):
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
            bsdf.inputs["Sheen Weight"].default_value = 0.30
            bsdf.inputs["Sheen Roughness"].default_value = 0.72
        elif "Sheen" in bsdf.inputs:
            bsdf.inputs["Sheen"].default_value = 0.30

    color_source = None
    if image is not None:
        tex_node = nt.nodes.new("ShaderNodeTexImage")
        tex_node.name = "DiffuseImageTex"
        tex_node.image = image
        tex_node.location = (-620, 260)
        color_source = tex_node.outputs["Color"]

    if ao_strength > 0.0 and color_source is not None:
        ao = nt.nodes.new("ShaderNodeAmbientOcclusion")
        ao.name = "CoatAO"
        ao.samples = 16
        ao.inputs["Distance"].default_value = 0.050
        ao.location = (-620, -40)

        ramp = nt.nodes.new("ShaderNodeMix")
        ramp.name = "CoatAOTint"
        ramp.data_type = "RGBA"
        ramp.inputs[6].default_value = (0.76, 0.70, 0.65, 1.0)
        ramp.inputs[7].default_value = (1.00, 1.00, 1.00, 1.0)
        ramp.location = (-400, -40)
        nt.links.new(ao.outputs["AO"], ramp.inputs[0])

        mix_ao = nt.nodes.new("ShaderNodeMix")
        mix_ao.name = "CoatAOMultiply"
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


def attach_image_to_coat_material(mat, image, ao_strength=0.48):
    """Attach the freshly baked coat_diffuse.png to `Mat_Coat` after UV baking."""
    nt = mat.node_tree
    bsdf = next(n for n in nt.nodes if n.type == "BSDF_PRINCIPLED")
    tex_node = nt.nodes.get("DiffuseImageTex")
    if tex_node is None:
        tex_node = nt.nodes.new("ShaderNodeTexImage")
        tex_node.name = "DiffuseImageTex"
        tex_node.location = (-620, 260)
    tex_node.image = image

    for lnk in list(bsdf.inputs["Base Color"].links):
        nt.links.remove(lnk)

    if ao_strength > 0.0:
        ao = nt.nodes.new("ShaderNodeAmbientOcclusion")
        ao.name = "CoatAO"
        ao.samples = 16
        ao.inputs["Distance"].default_value = 0.050
        ao.location = (-620, -40)

        ramp = nt.nodes.new("ShaderNodeMix")
        ramp.name = "CoatAOTint"
        ramp.data_type = "RGBA"
        ramp.inputs[6].default_value = (0.76, 0.70, 0.65, 1.0)
        ramp.inputs[7].default_value = (1.00, 1.00, 1.00, 1.0)
        ramp.location = (-400, -40)
        nt.links.new(ao.outputs["AO"], ramp.inputs[0])

        mix_ao = nt.nodes.new("ShaderNodeMix")
        mix_ao.name = "CoatAOMultiply"
        mix_ao.data_type = "RGBA"
        mix_ao.blend_type = "MULTIPLY"
        mix_ao.inputs[0].default_value = ao_strength
        mix_ao.location = (-180, 180)
        nt.links.new(tex_node.outputs["Color"], mix_ao.inputs[6])
        nt.links.new(ramp.outputs[2], mix_ao.inputs[7])
        nt.links.new(mix_ao.outputs[2], bsdf.inputs["Base Color"])
    else:
        nt.links.new(tex_node.outputs["Color"], bsdf.inputs["Base Color"])


def set_materials_direct_tex_for_mtl_export(mats, direct_mode):
    for mat in mats.values():
        nt = getattr(mat, "node_tree", None)
        if nt is None:
            continue
        bsdf = next((n for n in nt.nodes if n.type == "BSDF_PRINCIPLED"), None)
        tex = nt.nodes.get("DiffuseImageTex")
        mix_ao = nt.nodes.get("CoatAOMultiply")
        if bsdf is None or tex is None or mix_ao is None:
            continue
        bc_in = bsdf.inputs["Base Color"]
        for lnk in list(bc_in.links):
            nt.links.remove(lnk)
        if direct_mode:
            nt.links.new(tex.outputs["Color"], bc_in)
        else:
            nt.links.new(mix_ao.outputs[2], bc_in)


def create_standard_dog_materials(coat_base_rgba, ear_inner_rgba, collar_rgba, collar_img, iris_rgba=None):
    mats = {
        "coat": make_material(
            "Mat_Coat",
            coat_base_rgba,
            roughness=0.95,
            metallic=0.0,
            specular=0.07,
        ),
        "ear_inner": make_material(
            "Mat_Ear_Inner",
            ear_inner_rgba,
            roughness=0.94,
            metallic=0.0,
            specular=0.08,
        ),
        "eyes": make_material(
            "Mat_Eyes",
            (0.032, 0.018, 0.014, 1.0),
            roughness=0.05,
            metallic=0.0,
            coat=1.0,
            specular=0.65,
        ),
        "eye_white": make_material(
            "Mat_Eye_White",
            (0.975, 0.970, 0.955, 1.0),
            roughness=0.18,
            metallic=0.0,
            coat=0.45,
            specular=0.45,
        ),
        "nose": make_material(
            "Mat_Nose",
            (0.062, 0.042, 0.036, 1.0),
            roughness=0.18,
            metallic=0.0,
            coat=0.55,
            specular=0.55,
        ),
        "mouth": make_material(
            "Mat_Mouth",
            (0.145, 0.088, 0.068, 1.0),
            roughness=0.70,
            metallic=0.0,
            specular=0.12,
        ),
        "collar": make_material(
            "Mat_Collar",
            collar_rgba,
            roughness=0.42,
            metallic=0.0,
            coat=0.16,
            specular=0.40,
            image=collar_img,
            ao_strength=0.20,
        ),
        "tag_gold": make_material(
            "Mat_Tag_Gold",
            (0.950, 0.720, 0.160, 1.0),
            roughness=0.20,
            metallic=0.88,
            coat=0.25,
            specular=0.65,
        ),
    }
    if iris_rgba is not None:
        mats["eye_iris"] = make_material(
            "Mat_Eye_Iris",
            iris_rgba,
            roughness=0.08,
            metallic=0.0,
            coat=1.0,
            specular=0.65,
        )
    return mats


# =============================================================================
# 4. Organic Geometry Utilities (Lofting, Voxel Remesh, Fur Sculpting, UVs)
# =============================================================================

def make_empty_mesh_obj(name, collection):
    mesh = bpy.data.meshes.new(name)
    obj = bpy.data.objects.new(name, mesh)
    collection.objects.link(obj)
    return obj


def add_lofted_tube(bm, rings, cap_start=True, cap_end=True, segments=24):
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

    if cap_start and ring_verts:
        c0 = Vector(rings[0][0]) - Vector(rings[0][1]).normalized() * (0.45 * min(rings[0][2], rings[0][3]))
        v_cap = bm.verts.new(c0)
        r0 = ring_verts[0]
        for i in range(segments):
            j = (i + 1) % segments
            bm.faces.new((r0[j], r0[i], v_cap))

    if cap_end and ring_verts:
        cn = Vector(rings[-1][0]) + Vector(rings[-1][1]).normalized() * (0.45 * min(rings[-1][2], rings[-1][3]))
        v_cap = bm.verts.new(cn)
        rn = ring_verts[-1]
        for i in range(segments):
            j = (i + 1) % segments
            bm.faces.new((rn[i], rn[j], v_cap))


def add_deformed_blob(bm, center, radii, rot_euler=(0.0, 0.0, 0.0), subdivisions=3):
    ret = bmesh.ops.create_icosphere(bm, subdivisions=subdivisions, radius=1.0)
    verts = ret["verts"]
    rot_m = Euler(rot_euler, "XYZ").to_matrix().to_4x4()
    scale_m = Matrix.Diagonal((radii[0], radii[1], radii[2], 1.0))
    trans_m = Matrix.Translation(Vector(center))
    bmesh.ops.transform(bm, matrix=trans_m @ rot_m @ scale_m, verts=verts)
    return verts


def select_only(obj):
    bpy.ops.object.select_all(action="DESELECT")
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj


def apply_all_modifiers(obj):
    select_only(obj)
    for mod in list(obj.modifiers):
        bpy.ops.object.modifier_apply(modifier=mod.name)


def voxel_fuse_and_smooth(obj, voxel_size=0.0044, smooth_iters=14, smooth_factor=0.50):
    select_only(obj)
    remesh = obj.modifiers.new(name="LocalVoxelRemesh", type="REMESH")
    remesh.mode = "VOXEL"
    remesh.voxel_size = voxel_size
    remesh.use_smooth_shade = True

    smooth = obj.modifiers.new(name="OrganicSmooth", type="SMOOTH")
    smooth.factor = smooth_factor
    smooth.iterations = smooth_iters
    apply_all_modifiers(obj)


def sculpt_organic_fur(obj, mask_fn, cell_size=0.032, amplitude=0.0040, seed=42, polish_iters=3):
    """Gentle plush fur volume relief (softer & sleeker than Poodle curls for Corgi/Husky/Beagle)."""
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
    n1 = hash_noise_3d(pts, cell_size, seed)
    n2 = hash_noise_3d(pts, cell_size * 0.55, seed + 17)
    disp = (0.68 * n1 + 0.32 * n2 - 0.50) * 2.0
    coords[active] += normals[active] * (disp * masks[active] * amplitude)[:, None]
    mesh.vertices.foreach_set("co", np.ascontiguousarray(coords, dtype=np.float32).ravel())
    mesh.update()

    if polish_iters > 0:
        select_only(obj)
        pol = obj.modifiers.new(name="FurPolish", type="SMOOTH")
        pol.factor = 0.35
        pol.iterations = polish_iters
        apply_all_modifiers(obj)


def decimate_clean_and_uv(obj, target_tris):
    select_only(obj)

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
        apply_all_modifiers(obj)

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

    select_only(obj)
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.smart_project(angle_limit=math.radians(66.0), island_margin=0.025)
    bpy.ops.object.mode_set(mode="OBJECT")
    obj.data.update()


def set_object_pivot_world(obj, pivot_world):
    p = Vector(pivot_world)
    delta = p - obj.location
    if delta.length > 1e-9:
        obj.data.transform(Matrix.Translation(-delta))
        obj.location = p
        obj.data.update()


def assign_single_material(obj, mat):
    obj.data.materials.clear()
    obj.data.materials.append(mat)
    for poly in obj.data.polygons:
        poly.material_index = 0


def build_bezier_tube_obj(name, points_with_radii, bevel_resolution, collection, mat, closed=False):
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
    select_only(curve_obj)
    bpy.ops.object.convert(target="MESH")
    mesh_obj = bpy.context.active_object
    assign_single_material(mesh_obj, mat)
    return mesh_obj


def add_facial_features(head_obj, collection, mats, eye_cfg, nose_cfg, smile_cfg, use_iris=False):
    """
    Create expressive cozy eyes (sclera + optional colored iris + dark pupil + dual catchlights + lash),
    rounded heart/button nose, and surface-snapped cheerful Bézier smile, then join into `head_obj`.
    """
    feature_objs = []

    ex = eye_cfg["x"]
    ey = eye_cfg["y"]
    ez = eye_cfg["z"]
    erx, ery, erz = eye_cfg["radii"]
    eyaw = eye_cfg.get("yaw", 0.22)

    for s in (-1.0, 1.0):
        # Soft sclera rim tucked behind outer/lower eye edge
        sclera_obj = make_empty_mesh_obj(f"_eye_sclera_{'R' if s > 0 else 'L'}", collection)
        bm = bmesh.new()
        add_deformed_blob(
            bm,
            (s * (ex + 0.0035), ey - 0.0045, ez - 0.001),
            (erx * 1.14, ery * 0.96, erz * 1.10),
            (0.05, 0.0, -s * eyaw),
            subdivisions=2,
        )
        bm.to_mesh(sclera_obj.data)
        bm.free()
        assign_single_material(sclera_obj, mats["eye_white"])
        decimate_clean_and_uv(sclera_obj, target_tris=64)
        feature_objs.append(sclera_obj)

        if use_iris and "eye_iris" in mats:
            iris_obj = make_empty_mesh_obj(f"_eye_iris_{'R' if s > 0 else 'L'}", collection)
            bm = bmesh.new()
            add_deformed_blob(
                bm,
                (s * ex, ey, ez),
                (erx, ery, erz),
                (0.05, 0.0, -s * eyaw),
                subdivisions=3,
            )
            bm.to_mesh(iris_obj.data)
            bm.free()
            assign_single_material(iris_obj, mats["eye_iris"])
            decimate_clean_and_uv(iris_obj, target_tris=112)
            feature_objs.append(iris_obj)

            pupil_obj = make_empty_mesh_obj(f"_eye_pupil_{'R' if s > 0 else 'L'}", collection)
            bm = bmesh.new()
            add_deformed_blob(
                bm,
                (s * ex, ey + ery * 0.42, ez),
                (erx * 0.68, ery * 0.72, erz * 0.70),
                (0.05, 0.0, -s * eyaw),
                subdivisions=3,
            )
            bm.to_mesh(pupil_obj.data)
            bm.free()
            assign_single_material(pupil_obj, mats["eyes"])
            decimate_clean_and_uv(pupil_obj, target_tris=80)
            feature_objs.append(pupil_obj)
        else:
            eye_obj = make_empty_mesh_obj(f"_eye_{'R' if s > 0 else 'L'}", collection)
            bm = bmesh.new()
            add_deformed_blob(
                bm,
                (s * ex, ey, ez),
                (erx, ery, erz),
                (0.05, 0.0, -s * eyaw),
                subdivisions=3,
            )
            bm.to_mesh(eye_obj.data)
            bm.free()
            assign_single_material(eye_obj, mats["eyes"])
            decimate_clean_and_uv(eye_obj, target_tris=128)
            feature_objs.append(eye_obj)

        # Dual glossy white catchlights (readable in Blender AND OpenGL 1.1)
        shine_obj = make_empty_mesh_obj(f"_eye_shine_{'R' if s > 0 else 'L'}", collection)
        bm = bmesh.new()
        add_deformed_blob(
            bm,
            (s * ex + 0.0062, ey + ery * 0.88, ez + erz * 0.34),
            (0.0054, 0.0026, 0.0058),
            (0.0, 0.0, -s * eyaw),
            subdivisions=2,
        )
        add_deformed_blob(
            bm,
            (s * ex - 0.0062, ey + ery * 0.84, ez - erz * 0.30),
            (0.0026, 0.0018, 0.0026),
            (0.0, 0.0, -s * eyaw),
            subdivisions=1,
        )
        bm.to_mesh(shine_obj.data)
        bm.free()
        assign_single_material(shine_obj, mats["eye_white"])
        decimate_clean_and_uv(shine_obj, target_tris=48)
        feature_objs.append(shine_obj)

        # Crisp upper lash contour hugging the nestled eyeball cleanly
        lid_pts = [
            ((s * (ex - erx * 0.88), ey + ery * 0.42, ez + erz * 0.28), 0.0026),
            ((s * ex,                ey + ery * 0.56, ez + erz * 0.90), 0.0034),
            ((s * (ex + erx * 0.94), ey - ery * 0.12, ez + erz * 0.28), 0.0024),
        ]
        lid_obj = build_bezier_tube_obj(f"_eyelid_{'R' if s > 0 else 'L'}", lid_pts, 2, collection, mats["mouth"], closed=False)
        decimate_clean_and_uv(lid_obj, target_tris=48)
        feature_objs.append(lid_obj)

    # Rounded button/heart nose
    nx, ny, nz = nose_cfg["center"]
    nrx, nry, nrz = nose_cfg["radii"]
    nose_obj = make_empty_mesh_obj("_nose", collection)
    bm = bmesh.new()
    add_deformed_blob(bm, (nx, ny, nz), (nrx, nry, nrz), (0.08, 0.0, 0.0), subdivisions=3)
    add_deformed_blob(bm, (nx, ny - 0.002, nz - nrz * 0.48), (nrx * 0.62, nry * 0.82, nrz * 0.72), subdivisions=2)
    bm.to_mesh(nose_obj.data)
    bm.free()
    voxel_fuse_and_smooth(nose_obj, voxel_size=0.0025, smooth_iters=6, smooth_factor=0.45)
    assign_single_material(nose_obj, mats["nose"])
    decimate_clean_and_uv(nose_obj, target_tris=120)
    feature_objs.append(nose_obj)

    # Surface-snapped joyful Bézier smile
    head_mw_inv = head_obj.matrix_world.inverted()

    def snap_to_muzzle(pt_vec, push_out=0.0018):
        local_p = head_mw_inv @ Vector(pt_vec)
        ok, hit_loc, hit_no, _ = head_obj.closest_point_on_mesh(local_p)
        if ok:
            return tuple(hit_loc + hit_no.normalized() * push_out)
        return pt_vec

    sy = smile_cfg["y"]
    sz_top = smile_cfg["z_top"]
    sz_mid = smile_cfg["z_mid"]
    sw = smile_cfg["half_width"]

    phil_raw = [
        ((0.0, sy, sz_top), 0.0024),
        ((0.0, sy, 0.5 * (sz_top + sz_mid)), 0.0025),
        ((0.0, sy, sz_mid), 0.0027),
    ]
    phil_obj = build_bezier_tube_obj("_philtrum", [(snap_to_muzzle(p, 0.0018), r) for p, r in phil_raw], 2, collection, mats["mouth"], closed=False)
    decimate_clean_and_uv(phil_obj, target_tris=32)
    feature_objs.append(phil_obj)

    for s in (-1.0, 1.0):
        sm_raw = [
            ((0.0,          sy,         sz_mid),          0.0027),
            ((s * sw * 0.38, sy,        sz_mid - 0.0055), 0.0029),
            ((s * sw * 0.78, sy - 0.012, sz_mid + 0.0020), 0.0027),
            ((s * sw,        sy - 0.024, sz_mid + 0.0105), 0.0021),
        ]
        sm_obj = build_bezier_tube_obj(
            f"_smile_{'R' if s > 0 else 'L'}",
            [(snap_to_muzzle(p, 0.0018), r) for p, r in sm_raw],
            2,
            collection,
            mats["mouth"],
            closed=False,
        )
        decimate_clean_and_uv(sm_obj, target_tris=52)
        feature_objs.append(sm_obj)

    bpy.ops.object.select_all(action="DESELECT")
    head_obj.select_set(True)
    for fo in feature_objs:
        fo.select_set(True)
    bpy.context.view_layer.objects.active = head_obj
    bpy.ops.object.join()


def build_tailored_collar_and_tag(collection, mats, cx, cy, cz, rx, ry, tilt_deg=17.0, band_half_h=0.0135, tag_radius=0.0210):
    """Flat beveled leather collar + brass jump-ring + gleaming golden circular medal."""
    collar_obj = make_empty_mesh_obj("collar", collection)
    bm = bmesh.new()

    tilt = math.radians(tilt_deg)
    ring_segs = 32
    band_thick = 0.0105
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
        loop_verts.append([bm.verts.new(base + radial * dr + up * du) for dr, du in prof])

    for i in range(ring_segs):
        j = (i + 1) % ring_segs
        for k in range(n_p):
            kn = (k + 1) % n_p
            bm.faces.new((loop_verts[i][k], loop_verts[j][k], loop_verts[j][kn], loop_verts[i][kn]))

    bm.to_mesh(collar_obj.data)
    bm.free()
    assign_single_material(collar_obj, mats["collar"])
    decimate_clean_and_uv(collar_obj, target_tris=400)
    set_object_pivot_world(collar_obj, (cx, cy, cz))

    # Golden medal mounted directly onto front bottom rim of collar
    front_y = cy + ry + 0.003
    front_z = cz - ry * math.tan(tilt) - band_half_h
    bail_c = Vector((cx, front_y, front_z))
    tag_center = Vector((cx, front_y + 0.010, front_z - tag_radius - 0.002))

    tag_obj = make_empty_mesh_obj("collar_tag", collection)
    bm = bmesh.new()
    ret_cyl = bmesh.ops.create_cone(
        bm, cap_ends=True, cap_tris=False, segments=24, radius1=tag_radius, radius2=tag_radius, depth=0.0055
    )
    tag_rot = Matrix.Rotation(math.radians(78.0), 4, "X")
    bmesh.ops.transform(bm, matrix=Matrix.Translation(tag_center) @ tag_rot, verts=ret_cyl["verts"])

    rim_edges = [e for e in bm.edges if len(e.link_faces) == 2 and abs(e.link_faces[0].normal.dot(e.link_faces[1].normal)) < 0.5]
    if rim_edges:
        bmesh.ops.bevel(bm, geom=rim_edges, offset=0.0018, segments=2, affect="EDGES", clamp_overlap=True)

    bail_rings = []
    for i in range(12):
        ang = 2.0 * math.pi * i / 12
        p = bail_c + Vector((math.cos(ang) * 0.0068, 0.0055 + math.sin(ang) * 0.0022, math.sin(ang) * 0.0105))
        t = Vector((-math.sin(ang), 0.0, math.cos(ang)))
        bail_rings.append((p, t, 0.0024, 0.0024))
    bail_rings.append(bail_rings[0])
    add_lofted_tube(bm, bail_rings, cap_start=False, cap_end=False, segments=8)

    bm.to_mesh(tag_obj.data)
    bm.free()
    assign_single_material(tag_obj, mats["tag_gold"])
    decimate_clean_and_uv(tag_obj, target_tris=260)
    set_object_pivot_world(tag_obj, (cx, front_y + 0.002, front_z + 0.002))
    return collar_obj, tag_obj


# =============================================================================
# 5. Height Normalization, Articulated Hierarchy, Studio Renders & OpenGL Export
# =============================================================================

def normalize_height_and_ground(parts_dict, target_height=TARGET_STANDING_HEIGHT):
    bpy.context.view_layer.update()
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

    scale = target_height / raw_height
    for name, obj in parts_dict.items():
        if name == "body":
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

    world = bpy.data.worlds.new("StudioWorld")
    scene.world = world
    if not getattr(world, "node_tree", None):
        world.use_nodes = True
    bg = next((n for n in world.node_tree.nodes if n.type == "BACKGROUND"), None)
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

    floor_mesh = bpy.data.meshes.new("StudioFloor")
    bm = bmesh.new()
    bmesh.ops.create_grid(bm, x_segments=1, y_segments=1, size=10.0)
    bm.to_mesh(floor_mesh)
    bm.free()
    floor_obj = bpy.data.objects.new("StudioFloor", floor_mesh)
    floor_obj.location = (0.0, 0.0, -0.001)
    studio_col.objects.link(floor_obj)
    floor_mat = make_material("Mat_Studio_Floor", (0.62, 0.65, 0.70, 1.0), roughness=0.98, specular=0.02)
    assign_single_material(floor_obj, floor_mat)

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

    target = (0.0, 0.0, 0.31)
    add_area_light("KeyLight_FrontRight", (1.8,  1.9, 2.3), target, 38.0, 1.5, (1.00, 0.98, 0.94))
    add_area_light("FillLight_FrontLeft", (-2.2, 1.5, 1.4), target, 20.0, 2.4, (0.93, 0.96, 1.00))
    add_area_light("RimLight_RearLeft",   (-1.5,-2.0, 2.0), target, 28.0, 1.6, (1.00, 0.97, 0.92))
    add_area_light("FillLight_RearRight", (1.8, -1.7, 1.3), target, 18.0, 2.2, (0.94, 0.97, 1.00))
    add_area_light("TopSoftBox",          (0.4,  0.2, 3.2), target, 10.0, 2.4, (1.00, 0.99, 0.97))
    return floor_obj


def create_review_cameras(studio_col):
    cams = {}

    def make_cam(name, loc, target, ortho=True, ortho_scale=0.92, lens=58.0, up_axis="Y"):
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

    mid = (0.0, 0.02, 0.320)
    cams["01_front_ortho"] = make_cam("Cam_Front_Ortho", (0.0, 2.2, 0.320), mid, ortho=True, ortho_scale=0.88)
    cams["02_left_side_ortho"] = make_cam("Cam_LeftSide_Ortho", (-2.2, 0.02, 0.320), mid, ortho=True, ortho_scale=0.96)
    cams["03_back_ortho"] = make_cam("Cam_Back_Ortho", (0.0, -2.2, 0.320), mid, ortho=True, ortho_scale=0.88)
    cams["04_top_ortho"] = make_cam("Cam_Top_Ortho", (0.0, 0.02, 2.5), (0.0, 0.02, 0.30), ortho=True, ortho_scale=0.96, up_axis="Y")
    cams["05_three_quarter_hero"] = make_cam("Cam_Hero_3Q", (-1.12, 1.44, 0.58), (0.0, 0.03, 0.31), ortho=False, lens=58.0)
    cams["06_gameplay_rear_cam"] = make_cam("Cam_Gameplay_Rear", (0.0, -1.68, 0.86), (0.0, 0.04, 0.28), ortho=False, lens=38.0)
    return cams


def render_camera(cam_obj, filepath, res_x=800, res_y=800):
    scene = bpy.context.scene
    scene.camera = cam_obj
    scene.render.resolution_x = res_x
    scene.render.resolution_y = res_y
    scene.render.resolution_percentage = 100
    scene.render.filepath = filepath
    bpy.ops.render.render(write_still=True)


def compose_image_grid(image_paths, out_path, cols, rows, cell_w, cell_h):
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

    out_img = save_rgba_png(out_path, grid)
    bpy.data.images.remove(out_img)


def render_all_review_sheets(parts, cams, review_dir, upright_ears=False):
    render_files = {}
    for key, cam in cams.items():
        res_x, res_y = (1280, 720) if key == "06_gameplay_rear_cam" else (800, 800)
        out_png = os.path.join(review_dir, f"{key}.png")
        render_camera(cam, out_png, res_x=res_x, res_y=res_y)
        render_files[key] = out_png

    compose_image_grid(
        [
            render_files["01_front_ortho"],
            render_files["02_left_side_ortho"],
            render_files["03_back_ortho"],
            render_files["04_top_ortho"],
            render_files["05_three_quarter_hero"],
        ],
        os.path.join(review_dir, "07_turnaround_5views.png"),
        cols=5,
        rows=1,
        cell_w=480,
        cell_h=480,
    )

    rest_locals = {name: obj.location.copy() for name, obj in parts.items()}

    def reset_pose():
        for name, obj in parts.items():
            obj.location = rest_locals[name].copy()
            obj.rotation_euler = Euler((0.0, 0.0, 0.0), "XYZ")
            obj.scale = Vector((1.0, 1.0, 1.0))
        bpy.context.view_layer.update()

    ear_run_x = math.radians(-10 if upright_ears else -14)
    ear_slide_x = math.radians(-26 if upright_ears else -40)
    ear_roll_l = math.radians(16 if upright_ears else -24)
    ear_roll_r = math.radians(-16 if upright_ears else 24)

    poses = [
        ("pose_01_run", cams["05_three_quarter_hero"], {
            "body": {"loc_dz": 0.025, "rot": (math.radians(-6), 0, 0)},
            "head": {"rot": (math.radians(5), 0, 0)},
            "front_leg_left":  {"rot": (math.radians(32), 0, 0)},
            "front_leg_right": {"rot": (math.radians(-28), 0, 0)},
            "rear_leg_left":   {"rot": (math.radians(-30), 0, 0)},
            "rear_leg_right":  {"rot": (math.radians(28), 0, 0)},
            "ear_left":  {"rot": (ear_run_x, ear_roll_l * 0.5, 0)},
            "ear_right": {"rot": (ear_run_x, ear_roll_r * 0.5, 0)},
            "tail": {"rot": (math.radians(-10), 0, math.radians(22))},
        }),
        ("pose_02_jump", cams["05_three_quarter_hero"], {
            "body": {"loc_dz": 0.085, "rot": (math.radians(18), 0, 0)},
            "head": {"rot": (math.radians(-8), 0, 0)},
            "front_leg_left":  {"rot": (math.radians(36), 0, 0)},
            "front_leg_right": {"rot": (math.radians(36), 0, 0)},
            "rear_leg_left":   {"rot": (math.radians(-36), 0, 0)},
            "rear_leg_right":  {"rot": (math.radians(-36), 0, 0)},
            "ear_left":  {"rot": (ear_run_x * 1.4, ear_roll_l * 0.7, 0)},
            "ear_right": {"rot": (ear_run_x * 1.4, ear_roll_r * 0.7, 0)},
            "tail": {"rot": (math.radians(-18), 0, 0)},
        }),
        ("pose_03_duck_slide", cams["05_three_quarter_hero"], {
            "body": {"loc_dz": -0.095, "rot": (math.radians(-5), 0, 0)},
            "neck": {"rot": (math.radians(-18), 0, 0)},
            "head": {"rot": (math.radians(20), 0, 0)},
            "front_leg_left":  {"rot": (math.radians(68), math.radians(-10), 0)},
            "front_leg_right": {"rot": (math.radians(68), math.radians(10), 0)},
            "rear_leg_left":   {"rot": (math.radians(-70), math.radians(-10), 0)},
            "rear_leg_right":  {"rot": (math.radians(-70), math.radians(10), 0)},
            "ear_left":  {"rot": (ear_slide_x, ear_roll_l * 0.8, 0)},
            "ear_right": {"rot": (ear_slide_x, ear_roll_r * 0.8, 0)},
            "tail": {"rot": (math.radians(-42), 0, 0)},
        }),
        ("pose_04_landing", cams["05_three_quarter_hero"], {
            "body": {"loc_dz": -0.038, "rot": (math.radians(-10), 0, 0)},
            "head": {"rot": (math.radians(8), 0, 0)},
            "front_leg_left":  {"rot": (math.radians(20), math.radians(-6), 0)},
            "front_leg_right": {"rot": (math.radians(20), math.radians(6), 0)},
            "rear_leg_left":   {"rot": (math.radians(-16), math.radians(-6), 0)},
            "rear_leg_right":  {"rot": (math.radians(-16), math.radians(6), 0)},
            "ear_left":  {"rot": (math.radians(8), ear_roll_l, 0)},
            "ear_right": {"rot": (math.radians(8), ear_roll_r, 0)},
            "tail": {"rot": (math.radians(10), 0, math.radians(-15))},
        }),
        ("pose_05_ears_motion", cams["01_front_ortho"], {
            "head": {"rot": (0, math.radians(9), 0)},
            "ear_left":  {"rot": (ear_run_x, ear_roll_l * 1.2, 0)},
            "ear_right": {"rot": (ear_run_x * 0.6, ear_roll_r * 1.2, 0)},
            "collar_tag": {"rot": (0, math.radians(-12), 0)},
        }),
        ("pose_06_tail_wag_rear", cams["06_gameplay_rear_cam"], {
            "body": {"rot": (0, math.radians(5), 0)},
            "tail": {"rot": (math.radians(-10), 0, math.radians(40))},
            "ear_left":  {"rot": (ear_run_x, ear_roll_l * 0.6, 0)},
            "ear_right": {"rot": (ear_run_x, ear_roll_r * 0.6, 0)},
        }),
    ]

    pose_paths = []
    for pname, cam, cfg in poses:
        reset_pose()
        for part_name, tr in cfg.items():
            obj = parts[part_name]
            if "loc_dz" in tr:
                obj.location.z += tr["loc_dz"]
            if "rot" in tr:
                obj.rotation_euler = Euler(tr["rot"], "XYZ")
        bpy.context.view_layer.update()
        out_p = os.path.join(review_dir, f"{pname}.png")
        render_camera(cam, out_p, res_x=640, res_y=640)
        pose_paths.append(out_p)

    reset_pose()
    compose_image_grid(pose_paths, os.path.join(review_dir, "08_poses_articulation.png"), cols=3, rows=2, cell_w=512, cell_h=512)


def export_dog_for_opengl(breed_id, display_name, parts, parent_map, textures_list, paths):
    bpy.context.view_layer.update()

    complete_obj_path = os.path.join(paths["export_root"], f"{breed_id}_complete.obj")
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
            "mesh_path": f"assets/models/characters/{breed_id}/parts/{name}.obj",
            "material_path": f"assets/models/characters/{breed_id}/parts/{name}.mtl",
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

    metadata = {
        "character": breed_id,
        "display_name": display_name,
        "game": "Pega Toto",
        "blender_version": bpy.app.version_string,
        "source_blend": f"assets/source/{breed_id}/{breed_id}.blend",
        "complete_mesh": f"assets/models/characters/{breed_id}/{breed_id}_complete.obj",
        "complete_material": f"assets/models/characters/{breed_id}/{breed_id}_complete.mtl",
        "coordinate_convention": {
            "game_opengl": {"right": "+X", "up": "+Y", "forward": "-Z"},
            "blender_source": {"right": "+X", "forward": "+Y", "up": "+Z"},
            "export_operator": "bpy.ops.wm.obj_export(forward_axis='NEGATIVE_Z', up_axis='Y')",
            "conversion_applied_once": True,
        },
        "scale": 1.0,
        "dimensions_meters_opengl": {
            "width_x": round(float(world_max.x - world_min.x), 4),
            "height_y": round(float(world_max.z - world_min.z), 4),
            "length_z": round(float(world_max.y - world_min.y), 4),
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
            f"assets/models/characters/{breed_id}/textures/{os.path.basename(p)}"
            for p in textures_list
        ],
        "materials": sorted({m for entry in part_entries.values() for m in entry["materials"]}),
        "hierarchy_root": "body",
        "parts": part_entries,
    }

    with open(os.path.join(paths["export_root"], "metadata.json"), "w", encoding="utf-8") as f:
        json.dump(metadata, f, indent=2)
    return metadata
