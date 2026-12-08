"""
UPBGE 0.30 (Blender 3.0+) headless mesh generator for Pega Toto! gameplay expansion props.
Run headless:
    /usr/local/bin/upbge --background --python scripts/generate_gameplay_props_upbge.py
"""
import math
import os
import bpy
import bmesh
from mathutils import Matrix, Vector


def clear_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)


def create_principled_material(name, rgba):
    mat = bpy.data.materials.new(name=name)
    mat.use_nodes = True
    bsdf = mat.node_tree.nodes.get("Principled BSDF")
    if bsdf is not None:
        bsdf.inputs["Base Color"].default_value = rgba
        bsdf.inputs["Roughness"].default_value = 0.65
    return mat


def finalize_bmesh_object(name, bm, material=None):
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    uv_layer = bm.loops.layers.uv.verify()
    for face in bm.faces:
        for loop in face.loops:
            co = loop.vert.co
            u = max(0.05, min(0.95, 0.5 + co.x * 0.25))
            v = max(0.05, min(0.95, 0.5 + co.y * 0.25))
            loop[uv_layer].uv = (u, v)

    mesh = bpy.data.meshes.new(name)
    bm.to_mesh(mesh)
    bm.free()

    obj = bpy.data.objects.new(name, mesh)
    bpy.context.collection.objects.link(obj)
    if material is not None:
        obj.data.materials.append(material)
    return obj


def add_box(bm, center, size):
    mat = Matrix.Translation(Vector(center)) @ Matrix.Diagonal(Vector((size[0], size[1], size[2], 1.0)))
    bmesh.ops.create_cube(bm, size=1.0, matrix=mat)


def add_cylinder(bm, center, radius_bottom, radius_top, depth, segments=12, rot_x=0.0, rot_z=0.0):
    rot = Matrix.Rotation(rot_x, 4, 'X') @ Matrix.Rotation(rot_z, 4, 'Z')
    mat = Matrix.Translation(Vector(center)) @ rot
    bmesh.ops.create_cone(
        bm,
        cap_ends=True,
        cap_tris=True,
        segments=segments,
        radius1=radius_bottom,
        radius2=radius_top,
        depth=depth,
        matrix=mat,
    )


def add_sphere(bm, center, radius, subdivisions=2, scale=(1.0, 1.0, 1.0)):
    mat = Matrix.Translation(Vector(center)) @ Matrix.Diagonal(Vector((scale[0], scale[1], scale[2], 1.0)))
    bmesh.ops.create_icosphere(bm, subdivisions=subdivisions, radius=radius, matrix=mat)


def add_torus(bm, center, major_r, minor_r, major_seg=18, minor_seg=8, rot_x=0.0):
    verts_grid = []
    rot = Matrix.Rotation(rot_x, 4, 'X')
    cx, cy, cz = center
    for i in range(major_seg):
        theta = 2.0 * math.pi * i / major_seg
        ct, st = math.cos(theta), math.sin(theta)
        ring = []
        for j in range(minor_seg):
            phi = 2.0 * math.pi * j / minor_seg
            cp, sp = math.cos(phi), math.sin(phi)
            local = Vector(((major_r + minor_r * cp) * ct, (major_r + minor_r * cp) * st, minor_r * sp))
            world = (rot @ local) + Vector((cx, cy, cz))
            ring.append(bm.verts.new(world))
        verts_grid.append(ring)

    for i in range(major_seg):
        i_next = (i + 1) % major_seg
        for j in range(minor_seg):
            j_next = (j + 1) % minor_seg
            bm.faces.new((
                verts_grid[i][j],
                verts_grid[i_next][j],
                verts_grid[i_next][j_next],
                verts_grid[i][j_next],
            ))


def build_protective_collar(mat):
    bm = bmesh.new()
    add_torus(bm, (0.0, 0.0, 0.24), major_r=0.22, minor_r=0.055, major_seg=20, minor_seg=8, rot_x=0.0)
    # Protective shield medal tag on front
    add_box(bm, (0.0, -0.25, 0.22), (0.11, 0.04, 0.13))
    add_sphere(bm, (0.0, -0.26, 0.22), 0.045, subdivisions=1, scale=(1.0, 0.5, 1.0))
    return finalize_bmesh_object("protective_collar", bm, mat)


def build_super_jump_boots(mat):
    bm = bmesh.new()
    for sx in (-0.14, 0.14):
        # Sole
        add_box(bm, (sx, -0.02, 0.04), (0.14, 0.22, 0.07))
        # Ankle cuff + upward wing fin
        add_cylinder(bm, (sx, 0.02, 0.14), 0.068, 0.075, 0.16, segments=10)
        add_box(bm, (sx * 1.48, 0.04, 0.18), (0.03, 0.12, 0.11))
    return finalize_bmesh_object("super_jump_boots", bm, mat)


def build_super_scent(mat):
    bm = bmesh.new()
    # Magnifying nose/scent badge + concentric wave rings
    add_sphere(bm, (0.0, 0.0, 0.22), 0.11, subdivisions=2, scale=(1.1, 0.9, 0.9))
    add_torus(bm, (0.0, 0.0, 0.22), major_r=0.20, minor_r=0.024, major_seg=18, minor_seg=6, rot_x=math.pi * 0.25)
    add_torus(bm, (0.0, 0.0, 0.22), major_r=0.28, minor_r=0.018, major_seg=18, minor_seg=6, rot_x=-math.pi * 0.25)
    return finalize_bmesh_object("super_scent", bm, mat)


def build_favorite_toy(mat):
    bm = bmesh.new()
    # Plush knotted tug-bone / ball-ring favorite toy
    add_torus(bm, (0.0, 0.0, 0.20), major_r=0.16, minor_r=0.052, major_seg=16, minor_seg=8, rot_x=0.25)
    add_sphere(bm, (-0.16, 0.0, 0.20), 0.085, subdivisions=2)
    add_sphere(bm, (0.16, 0.0, 0.20), 0.085, subdivisions=2)
    add_sphere(bm, (0.0, 0.0, 0.34), 0.065, subdivisions=1)
    return finalize_bmesh_object("favorite_toy", bm, mat)


def build_butterfly_wing(mat):
    bm = bmesh.new()
    # Single stylized butterfly wing extending +X (mirrored in Renderer)
    v0 = bm.verts.new((0.0, 0.03, 0.0))
    v1 = bm.verts.new((0.18, 0.09, 0.04))
    v2 = bm.verts.new((0.22, 0.01, 0.02))
    v3 = bm.verts.new((0.14, -0.08, 0.01))
    v4 = bm.verts.new((0.0, -0.04, 0.0))
    bm.faces.new((v0, v1, v2, v3, v4))
    bmesh.ops.solidify(bm, geom=bm.faces[:], thickness=0.012)
    return finalize_bmesh_object("butterfly_wing", bm, mat)


def build_cardboard_box(mat):
    bm = bmesh.new()
    add_box(bm, (0.0, 0.0, 0.28), (0.86, 0.72, 0.56))
    # Slightly opened top flaps
    mat_l = Matrix.Translation((-0.24, 0.0, 0.58)) @ Matrix.Rotation(0.32, 4, 'Y') @ Matrix.Diagonal((0.42, 0.70, 0.04, 1.0))
    mat_r = Matrix.Translation((0.24, 0.0, 0.58)) @ Matrix.Rotation(-0.32, 4, 'Y') @ Matrix.Diagonal((0.42, 0.70, 0.04, 1.0))
    bmesh.ops.create_cube(bm, size=1.0, matrix=mat_l)
    bmesh.ops.create_cube(bm, size=1.0, matrix=mat_r)
    return finalize_bmesh_object("cardboard_box", bm, mat)


def build_interactive_bin(mat):
    bm = bmesh.new()
    add_cylinder(bm, (0.0, 0.0, 0.30), 0.24, 0.30, 0.60, segments=12)
    add_cylinder(bm, (0.0, 0.0, 0.63), 0.32, 0.28, 0.08, segments=12)
    add_box(bm, (0.0, 0.0, 0.69), (0.16, 0.06, 0.05))
    return finalize_bmesh_object("interactive_bin", bm, mat)


def build_leaf_pile(mat):
    bm = bmesh.new()
    add_sphere(bm, (0.0, 0.0, 0.14), 0.52, subdivisions=2, scale=(1.15, 1.05, 0.36))
    add_sphere(bm, (-0.25, 0.16, 0.12), 0.28, subdivisions=1, scale=(1.1, 1.0, 0.40))
    add_sphere(bm, (0.26, -0.14, 0.12), 0.26, subdivisions=1, scale=(1.1, 1.0, 0.38))
    return finalize_bmesh_object("leaf_pile", bm, mat)


def build_mud_puddle(mat):
    bm = bmesh.new()
    add_cylinder(bm, (0.0, 0.0, 0.015), 0.72, 0.72, 0.03, segments=16)
    add_cylinder(bm, (0.35, 0.18, 0.015), 0.34, 0.34, 0.03, segments=12)
    add_cylinder(bm, (-0.32, -0.20, 0.015), 0.30, 0.30, 0.03, segments=12)
    return finalize_bmesh_object("mud_puddle", bm, mat)


def build_water_sprinkler(mat):
    bm = bmesh.new()
    add_cylinder(bm, (0.0, 0.0, 0.04), 0.24, 0.20, 0.08, segments=10)
    add_cylinder(bm, (0.0, 0.0, 0.16), 0.055, 0.045, 0.20, segments=8)
    add_box(bm, (0.0, 0.0, 0.27), (0.28, 0.06, 0.06))
    return finalize_bmesh_object("water_sprinkler", bm, mat)


def build_rolling_ball(mat):
    bm = bmesh.new()
    add_sphere(bm, (0.0, 0.0, 0.34), 0.34, subdivisions=2)
    return finalize_bmesh_object("rolling_ball", bm, mat)


def build_timed_gate(mat):
    bm = bmesh.new()
    # Gate leaf pivoted near center
    add_box(bm, (0.0, 0.0, 0.65), (1.76, 0.10, 1.24))
    add_box(bm, (-0.84, 0.0, 0.72), (0.14, 0.16, 1.44))
    add_box(bm, (0.84, 0.0, 0.72), (0.14, 0.16, 1.44))
    return finalize_bmesh_object("timed_gate", bm, mat)


def main():
    clear_scene()
    mat_gold = create_principled_material("prop_gold", (0.98, 0.78, 0.22, 1.0))
    mat_teal = create_principled_material("prop_teal", (0.22, 0.86, 0.90, 1.0))
    mat_warm = create_principled_material("prop_warm", (0.86, 0.56, 0.30, 1.0))

    build_protective_collar(mat_teal)
    build_super_jump_boots(mat_gold)
    build_super_scent(mat_gold)
    build_favorite_toy(mat_warm)
    build_butterfly_wing(mat_gold)
    build_cardboard_box(mat_warm)
    build_interactive_bin(mat_teal)
    build_leaf_pile(mat_warm)
    build_mud_puddle(mat_warm)
    build_water_sprinkler(mat_teal)
    build_rolling_ball(mat_gold)
    build_timed_gate(mat_warm)

    out_dir = os.path.join(os.getcwd(), "assets", "models")
    os.makedirs(out_dir, exist_ok=True)
    out_obj = os.path.join(out_dir, "Gameplay_Expansion_Props.obj")

    bpy.ops.export_scene.obj(
        filepath=out_obj,
        check_existing=False,
        use_selection=False,
        use_animation=False,
        use_mesh_modifiers=True,
        use_edges=False,
        use_smooth_groups=False,
        use_normals=True,
        use_uvs=True,
        use_materials=False,
        use_triangles=True,
        use_nurbs=False,
        use_vertex_groups=False,
        use_blen_objects=True,
        group_by_object=False,
        group_by_material=False,
        keep_vertex_order=True,
        global_scale=1.0,
        path_mode='AUTO',
        axis_forward='-Z',
        axis_up='Y',
    )
    print(f"Exported UPBGE props OBJ to: {out_obj}")


if __name__ == "__main__":
    main()

