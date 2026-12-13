"""
Pega Toto! — Modelagem 3D do Biscoito-Osso no Blender 5.3.0
============================================================
Gera o modelo 3D esculpido, estilizado e otimizado do biscoito colecionavel
em formato de osso assado (estetica stylized 3D cartoon cozy, coerente com
os cachorros e tutoras), com textura difusa procedural 512x512 (PNG + BMP),
fonte .blend, exportacao OBJ/MTL pronta para OpenGL 1.1 (+X dir, +Y cima, -Z frente)
e renders de verificacao em estudio.

Uso:
  "C:\Program Files\Blender Foundation\Blender 5.3\blender.exe" --background --python tools/blender/create_biscuit.py
"""

import math
import os
import struct
import bpy
import bmesh
from mathutils import Vector, Matrix

ROOT_DIR = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
SOURCE_DIR = os.path.join(ROOT_DIR, "assets", "source", "items")
EXPORT_DIR = os.path.join(ROOT_DIR, "assets", "models", "items")
TEX_DIR = os.path.join(EXPORT_DIR, "textures")
RENDER_DIR = os.path.join(ROOT_DIR, "docs", "visual_review", "biscuit_blender")

for d in (SOURCE_DIR, EXPORT_DIR, TEX_DIR, RENDER_DIR):
    os.makedirs(d, exist_ok=True)


def clear_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)


def write_bmp24(path, width, height, rgb_bytes):
    row_stride = (width * 3 + 3) & ~3
    padding = b"\x00" * (row_stride - width * 3)
    pixel_data_size = row_stride * height
    file_size = 54 + pixel_data_size

    header = struct.pack(
        "<2sIHHI",
        b"BM",
        file_size,
        0,
        0,
        54,
    )
    dib = struct.pack(
        "<IiiHHIIiiII",
        40,
        width,
        height,
        1,
        24,
        0,
        pixel_data_size,
        2835,
        2835,
        0,
        0,
    )
    with open(path, "wb") as f:
        f.write(header)
        f.write(dib)
        for y in range(height):
            row_start = y * width * 3
            row = bytearray()
            for x in range(width):
                idx = row_start + x * 3
                r = rgb_bytes[idx]
                g = rgb_bytes[idx + 1]
                b = rgb_bytes[idx + 2]
                row.extend((b, g, r))
            f.write(row)
            if padding:
                f.write(padding)


def hash2(ix, iy):
    n = (ix * 374761393 + iy * 668265263) ^ (ix * 1274126177)
    n = (n ^ (n >> 13)) * 1274126177
    return ((n ^ (n >> 16)) & 0xFFFF) / 65535.0


def smooth_noise(x, y):
    ix = int(math.floor(x))
    iy = int(math.floor(y))
    fx = x - ix
    fy = y - iy
    ux = fx * fx * (3.0 - 2.0 * fx)
    uy = fy * fy * (3.0 - 2.0 * fy)
    a = hash2(ix, iy)
    b = hash2(ix + 1, iy)
    c = hash2(ix, iy + 1)
    d = hash2(ix + 1, iy + 1)
    return (a * (1.0 - ux) + b * ux) * (1.0 - uy) + (c * (1.0 - ux) + d * ux) * uy


def fbm(x, y):
    val = 0.0
    amp = 0.5
    freq = 1.0
    for _ in range(4):
        val += amp * smooth_noise(x * freq, y * freq)
        freq *= 2.05
        amp *= 0.5
    return val


def generate_biscuit_texture(png_path, bmp_path, size=512):
    """
    Gera textura difusa 512x512 de biscoito assado (tom mel-dourado no centro,
    bordas levemente tostadas em caramelo suave e pontinhos sutis de aveia).
    """
    img = bpy.data.images.new("biscuit_diffuse", width=size, height=size, alpha=False)
    pixels = [0.0] * (size * size * 4)
    rgb_u8 = bytearray(size * size * 3)

    # Paleta cozy de biscoito assado (sRGB)
    center_col = (0.985, 0.845, 0.430)   # Creme dourado apetitoso
    mid_col    = (0.945, 0.725, 0.275)   # Mel dourado
    edge_col   = (0.765, 0.485, 0.165)   # Borda levemente tostada
    oat_col    = (0.640, 0.390, 0.145)   # Pontinhos suaves de aveia/biscoito

    for y in range(size):
        v = y / float(size - 1)
        for x in range(size):
            u = x / float(size - 1)

            # Distancia radial eliptica para sombrear suavemente a borda do biscoito
            dx = (u - 0.5) * 2.0
            dy = (v - 0.5) * 2.0
            edge_dist = math.sqrt(dx * dx * 0.85 + dy * dy * 0.95)
            n = fbm(u * 9.0 + 3.1, v * 9.0 + 1.7)
            grain = fbm(u * 28.0 + 11.4, v * 28.0 + 7.2)

            t_toast = max(0.0, min(1.0, (edge_dist - 0.42) / 0.58 + (n - 0.5) * 0.18))
            if t_toast < 0.55:
                k = t_toast / 0.55
                r = center_col[0] * (1.0 - k) + mid_col[0] * k
                g = center_col[1] * (1.0 - k) + mid_col[1] * k
                b = center_col[2] * (1.0 - k) + mid_col[2] * k
            else:
                k = (t_toast - 0.55) / 0.45
                r = mid_col[0] * (1.0 - k) + edge_col[0] * k
                g = mid_col[1] * (1.0 - k) + edge_col[1] * k
                b = mid_col[2] * (1.0 - k) + edge_col[2] * k

            # Micro-textura de massa assada
            warm_var = (grain - 0.5) * 0.065
            r = max(0.0, min(1.0, r + warm_var))
            g = max(0.0, min(1.0, g + warm_var * 0.85))
            b = max(0.0, min(1.0, b + warm_var * 0.55))

            # Pontinhos sutis de aveia tostada
            speck = smooth_noise(u * 42.0 + 5.0, v * 42.0 + 9.0)
            if speck > 0.86:
                st = (speck - 0.86) / 0.14
                blend = 0.42 * st
                r = r * (1.0 - blend) + oat_col[0] * blend
                g = g * (1.0 - blend) + oat_col[1] * blend
                b = b * (1.0 - blend) + oat_col[2] * blend

            p_idx = (y * size + x) * 4
            pixels[p_idx + 0] = r
            pixels[p_idx + 1] = g
            pixels[p_idx + 2] = b
            pixels[p_idx + 3] = 1.0

            u_idx = (y * size + x) * 3
            rgb_u8[u_idx + 0] = int(round(r * 255.0))
            rgb_u8[u_idx + 1] = int(round(g * 255.0))
            rgb_u8[u_idx + 2] = int(round(b * 255.0))

    img.pixels.foreach_set(pixels)
    img.filepath_raw = png_path
    img.file_format = "PNG"
    img.save()

    write_bmp24(bmp_path, size, size, rgb_u8)
    return img


def bone_contour_2d():
    """
    Contorno 2D parametrico classico de biscoito-osso (haste horizontal fina
    + 4 lobulos bem arredondados nas extremidades com concavidade limpa).
    Retorna pontos em ordem CCW no plano XZ (X = largura, Z = altura).
    """
    # Metade direita: parte do topo da haste (x=0, z=+shaft_h), vai para a direita,
    # contorna o lobulo superior direito, entra na pequena fenda lateral entre os lobulos,
    # contorna o lobulo inferior direito e volta para a base da haste (x=0, z=-shaft_h).
    shaft_h = 0.044
    knob_cx = 0.148
    knob_cz = 0.052
    knob_r  = 0.058

    right_pts = []
    # 1. Haste superior (x: 0 -> 0.098)
    for k in range(4):
        t = k / 4.0
        x = 0.098 * t
        z = shaft_h + 0.004 * (t * t)
        right_pts.append((x, z))

    # 2. Arco do lobulo superior direito (de ~145 deg ate ~-35 deg no sentido horario)
    n_arc = 10
    a_start = math.radians(150.0)
    a_end = math.radians(-32.0)
    for k in range(n_arc + 1):
        t = k / float(n_arc)
        ang = a_start + (a_end - a_start) * t
        right_pts.append((knob_cx + math.cos(ang) * knob_r, knob_cz + math.sin(ang) * knob_r))

    # 3. Pequena concavidade central na extremidade direita (entre lobulo sup e inf)
    right_pts.append((knob_cx + knob_r * 0.72, 0.0))

    # 4. Arco do lobulo inferior direito (de ~+32 deg ate ~-150 deg)
    a_start2 = math.radians(32.0)
    a_end2 = math.radians(-150.0)
    for k in range(n_arc + 1):
        t = k / float(n_arc)
        ang = a_start2 + (a_end2 - a_start2) * t
        right_pts.append((knob_cx + math.cos(ang) * knob_r, -knob_cz + math.sin(ang) * knob_r))

    # 5. Haste inferior voltando para x=0 (x: 0.098 -> 0)
    for k in range(1, 4):
        t = 1.0 - (k / 4.0)
        x = 0.098 * t
        z = -(shaft_h + 0.004 * (t * t))
        right_pts.append((x, z))

    # Espelha horizontalmente para a metade esquerda (ordem continua)
    left_pts = [(-x, z) for (x, z) in reversed(right_pts[1:])]
    pts = right_pts + left_pts

    # Garante orientacao CCW (area positiva)
    area = 0.0
    m = len(pts)
    for i in range(m):
        x0, z0 = pts[i]
        x1, z1 = pts[(i + 1) % m]
        area += x0 * z1 - x1 * z0
    if area < 0.0:
        pts.reverse()
    return pts


def build_sculpted_biscuit(name="DogBiscuit"):
    """
    Constroi o biscoito-osso 3D com perfil estufado (pillowy) e topologia otimizada (~1.8k tris).
    """
    contour = bone_contour_2d()
    n = len(contour)

    bm = bmesh.new()

    # Aneis concentricos suaves formando um biscoito fofinho com borda arredondada
    front_rings = [
        (1.000, 0.000),   # Equador (borda externa)
        (0.965, 0.024),   # Chanfro arredondado
        (0.870, 0.042),   # Crista suave da borda
        (0.680, 0.044),   # Face externa
        (0.360, 0.046),   # Miolo
    ]
    ring_specs = []
    for s_xy, y_off in reversed(front_rings[1:]):
        ring_specs.append((s_xy, -y_off))
    for s_xy, y_off in front_rings:
        ring_specs.append((s_xy, y_off))

    rings = []
    for s_xy, y_off in ring_specs:
        ring_verts = []
        for cx, cz in contour:
            # Escala suavemente preservando a silhueta de osso sem cruzar no centro
            v = bm.verts.new((cx * s_xy, y_off, cz * s_xy))
            ring_verts.append(v)
        rings.append(ring_verts)

    for r_idx in range(len(rings) - 1):
        r0 = rings[r_idx]
        r1 = rings[r_idx + 1]
        for i in range(n):
            ni = (i + 1) % n
            bm.faces.new((r0[i], r0[ni], r1[ni], r1[i]))

    back_center = bm.verts.new((0.0, -0.047, 0.0))
    front_center = bm.verts.new((0.0, 0.047, 0.0))
    r_back = rings[0]
    r_front = rings[-1]
    for i in range(n):
        ni = (i + 1) % n
        bm.faces.new((back_center, r_back[ni], r_back[i]))
        bm.faces.new((front_center, r_front[i], r_front[ni]))

    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)

    # UVs planares limpas (borda externa mapeada para a regiao levemente tostada)
    uv_layer = bm.loops.layers.uv.new("UVMap")
    max_x = max(abs(p[0]) for p in contour)
    max_z = max(abs(p[1]) for p in contour)
    for f in bm.faces:
        for loop in f.loops:
            co = loop.vert.co
            u = 0.5 + 0.44 * (co.x / max_x)
            v = 0.5 + 0.44 * (co.z / max_z)
            edge_push = 1.0 - min(1.0, abs(co.y) / 0.045)
            u = 0.5 + (u - 0.5) * (1.0 + 0.14 * edge_push)
            v = 0.5 + (v - 0.5) * (1.0 + 0.14 * edge_push)
            loop[uv_layer].uv = (max(0.01, min(0.99, u)), max(0.01, min(0.99, v)))

    mesh = bpy.data.meshes.new(name + "_Mesh")
    bm.to_mesh(mesh)
    bm.free()

    obj = bpy.data.objects.new(name, mesh)
    bpy.context.collection.objects.link(obj)

    # Smooth shading sem subsurf excessivo (malha ja tem 56 pontos perimetrais -> ~1.5k tris super leves!)
    for poly in obj.data.polygons:
        poly.use_smooth = True

    # Normaliza largura exata em 0.43 m (centralizado na origem)
    verts = [obj.matrix_world @ v.co for v in obj.data.vertices]
    min_x = min(v.x for v in verts)
    max_vx = max(v.x for v in verts)
    width = max_vx - min_x
    scale_factor = 0.43 / width
    obj.scale = (scale_factor, scale_factor, scale_factor)
    bpy.context.view_layer.objects.active = obj
    obj.select_set(True)
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)

    return obj


def build_embossed_paw_detail(biscuit_obj):
    """
    Adiciona um delicado emblema de patinha tostada em relevo suave nas duas faces do biscoito.
    """
    bm = bmesh.new()
    for side in (-1.0, 1.0):
        base_y = side * 0.046
        mat_pad = Matrix.Translation((0.0, base_y, -0.008)) @ Matrix.Diagonal((0.024, 0.008, 0.020, 1.0))
        bmesh.ops.create_uvsphere(bm, u_segments=10, v_segments=6, radius=1.0, matrix=mat_pad)
        toes = [(-0.023, 0.015, 0.010), (0.0, 0.022, 0.011), (0.023, 0.015, 0.010)]
        for tx, tz, tr in toes:
            mat_toe = Matrix.Translation((tx, base_y, tz)) @ Matrix.Diagonal((tr, 0.008, tr * 1.06, 1.0))
            bmesh.ops.create_uvsphere(bm, u_segments=8, v_segments=5, radius=1.0, matrix=mat_toe)

    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    uv_layer = bm.loops.layers.uv.new("UVMap")
    for f in bm.faces:
        for loop in f.loops:
            loop[uv_layer].uv = (0.5, 0.5)

    mesh = bpy.data.meshes.new("BiscuitPawDetail_Mesh")
    bm.to_mesh(mesh)
    bm.free()

    paw_obj = bpy.data.objects.new("BiscuitPawDetail", mesh)
    bpy.context.collection.objects.link(paw_obj)
    for poly in paw_obj.data.polygons:
        poly.use_smooth = True
    return paw_obj


def create_materials(tex_img):
    mat_body = bpy.data.materials.new("Mat_Biscuit")
    nt = mat_body.node_tree
    bsdf = nt.nodes.get("Principled BSDF")
    tex_node = nt.nodes.new("ShaderNodeTexImage")
    tex_node.image = tex_img
    nt.links.new(tex_node.outputs["Color"], bsdf.inputs["Base Color"])
    bsdf.inputs["Roughness"].default_value = 0.62
    if "Specular IOR Level" in bsdf.inputs:
        bsdf.inputs["Specular IOR Level"].default_value = 0.28

    # Carimbo de patinha em caramelo-tostado quente (contrasta lindamente com o biscoito dourado!)
    mat_stamp = bpy.data.materials.new("Mat_Biscuit_Stamp")
    bsdf2 = mat_stamp.node_tree.nodes.get("Principled BSDF")
    bsdf2.inputs["Base Color"].default_value = (0.42, 0.19, 0.05, 1.0)
    bsdf2.inputs["Roughness"].default_value = 0.58
    if "Specular IOR Level" in bsdf2.inputs:
        bsdf2.inputs["Specular IOR Level"].default_value = 0.24

    return mat_body, mat_stamp


def render_studio_preview(obj, out_path):
    scene = bpy.context.scene
    scene.render.engine = "BLENDER_EEVEE"
    scene.render.resolution_x = 960
    scene.render.resolution_y = 640
    scene.render.film_transparent = False

    world = bpy.data.worlds.new("StudioWorld")
    scene.world = world
    world.use_nodes = True
    bg = world.node_tree.nodes.get("Background")
    if bg:
        bg.inputs["Color"].default_value = (0.14, 0.17, 0.22, 1.0)
        bg.inputs["Strength"].default_value = 0.7

    # Luzes suaves de estudio
    key_data = bpy.data.lights.new("KeyLight", type="AREA")
    key_data.energy = 14.0
    key_data.size = 1.2
    key_obj = bpy.data.objects.new("KeyLight", key_data)
    key_obj.location = (0.7, -0.9, 0.8)
    key_obj.rotation_euler = (math.radians(52), 0.0, math.radians(36))
    bpy.context.collection.objects.link(key_obj)

    fill_data = bpy.data.lights.new("FillLight", type="AREA")
    fill_data.energy = 6.0
    fill_data.size = 1.5
    fill_obj = bpy.data.objects.new("FillLight", fill_data)
    fill_obj.location = (-0.9, -0.7, 0.4)
    fill_obj.rotation_euler = (math.radians(68), 0.0, math.radians(-52))
    bpy.context.collection.objects.link(fill_obj)

    rim_data = bpy.data.lights.new("RimLight", type="AREA")
    rim_data.energy = 8.0
    rim_data.size = 0.9
    rim_obj = bpy.data.objects.new("RimLight", rim_data)
    rim_obj.location = (0.0, 0.8, 0.7)
    rim_obj.rotation_euler = (math.radians(-55), 0.0, 0.0)
    bpy.context.collection.objects.link(rim_obj)

    cam_data = bpy.data.cameras.new("PreviewCam")
    cam_data.lens = 58.0
    cam_obj = bpy.data.objects.new("PreviewCam", cam_data)
    bpy.context.collection.objects.link(cam_obj)
    scene.camera = cam_obj

    # Vista 3/4 heroica do biscoito
    cam_pos = Vector((0.36, -0.58, 0.24))
    cam_obj.location = cam_pos
    direction = Vector((0.0, 0.0, 0.0)) - cam_pos
    cam_obj.rotation_euler = direction.to_track_quat("-Z", "Y").to_euler()

    scene.render.filepath = out_path
    bpy.ops.render.render(write_still=True)

    # Remove luzes/camera antes de salvar .blend/exportar
    for o in (key_obj, fill_obj, rim_obj, cam_obj):
        bpy.data.objects.remove(o, do_unlink=True)


def main():
    clear_scene()

    png_path = os.path.join(TEX_DIR, "biscuit_diffuse.png")
    bmp_path = os.path.join(TEX_DIR, "biscuit_diffuse.bmp")
    tex_img = generate_biscuit_texture(png_path, bmp_path, size=512)

    biscuit = build_sculpted_biscuit("DogBiscuit")
    mat_body, _ = create_materials(tex_img)
    biscuit.data.materials.append(mat_body)

    bpy.ops.object.select_all(action="DESELECT")
    biscuit.select_set(True)
    bpy.context.view_layer.objects.active = biscuit

    # Renderiza preview de estudio
    preview_path = os.path.join(RENDER_DIR, "biscuit_hero_preview.png")
    render_studio_preview(biscuit, preview_path)

    # Salva fonte .blend
    blend_path = os.path.join(SOURCE_DIR, "biscuit.blend")
    bpy.ops.wm.save_as_mainfile(filepath=blend_path)

    # Exporta OBJ/MTL triangulado para OpenGL 1.1 (+X dir, +Y cima, -Z frente)
    bpy.ops.object.select_all(action="DESELECT")
    biscuit.select_set(True)
    bpy.context.view_layer.objects.active = biscuit
    obj_path = os.path.join(EXPORT_DIR, "biscuit.obj")
    bpy.ops.wm.obj_export(
        filepath=obj_path,
        export_selected_objects=True,
        export_materials=True,
        export_uv=True,
        export_normals=True,
        export_triangulated_mesh=True,
        forward_axis="NEGATIVE_Z",
        up_axis="Y",
        path_mode="RELATIVE",
    )

    # Garante caminho relativo limpo para a textura no .mtl
    mtl_path = os.path.join(EXPORT_DIR, "biscuit.mtl")
    if os.path.exists(mtl_path):
        with open(mtl_path, "r", encoding="utf-8") as f:
            mtl_txt = f.read()
        lines = []
        for line in mtl_txt.splitlines():
            if line.strip().startswith("map_Kd"):
                lines.append("map_Kd textures/biscuit_diffuse.png")
            else:
                lines.append(line)
        with open(mtl_path, "w", encoding="utf-8") as f:
            f.write("\n".join(lines) + "\n")

    tri_count = sum(max(0, len(p.vertices) - 2) for p in biscuit.data.polygons)
    dims = biscuit.dimensions
    print(f"[create_biscuit] OK! tris={tri_count} dims=({dims.x:.3f}, {dims.y:.3f}, {dims.z:.3f}) -> {obj_path}")


if __name__ == "__main__":
    main()
