"""
Pega Toto! — Build All 4 Articulated 3D Owner Avatars (Clara, Maya, Sofia, Lia)
matching `src/core/OwnerCatalog.cpp` and the shared cozy 3D cartoon identity!

Generates for each avatar:
  - assets/source/owner_<slug>/owner_<slug>.blend
  - assets/models/characters/owner_<slug>/owner_<slug>_complete.obj + .mtl
  - assets/models/characters/owner_<slug>/parts/*.obj + *.mtl (20 articulated parts)
  - assets/models/characters/owner_<slug>/textures/*.png + *.bmp (7 diffuse textures)
  - assets/models/characters/owner_<slug>/metadata.json
  - docs/concepts/owner_<slug>_model_review/ (turnaround 5-views, rescue cam, 4 poses)

Plus a real Blender 3D lineup studio render showcasing all 4 Tutoras alongside
Bela the Toy Poodle (`assets/source/poodle/poodle.blend`):
  - docs/concepts/owners_lineup_with_poodle.png
  - docs/concepts/owners_lineup_rear_view.png

Run via:
  blender --background --python tools/blender/create_all_owners.py
"""

import math
import os
import sys

import bpy
from mathutils import Euler, Vector

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
if SCRIPT_DIR not in sys.path:
    sys.path.insert(0, SCRIPT_DIR)

import owner_model_utils as omu


OWNER_SPECS = [
    {
        "slug": "clara",
        "display_name": "Clara",
        "style_tag": "Sueter Coral",
        "hair_style": "high_bun",
        "top_style": "tee",
        "seed_offset": 10,
        "skin_rgb": (0.960, 0.790, 0.672),
        "blush_rgb": (0.960, 0.540, 0.500),
        "lip_tint_rgb": (0.880, 0.500, 0.460),
        "blush_strength": 0.30,
        "hair_rgb": (0.370, 0.215, 0.138),
        "brow_rgb": (0.240, 0.135, 0.082),
        "eye_iris_rgb": (0.155, 0.078, 0.045),
        "mouth_rgb": (0.600, 0.285, 0.235),
        "top_rgb": (0.900, 0.465, 0.385),        # Coral cozy sweater
        "pants_rgb": (0.255, 0.405, 0.640),      # Classic medium-deep blue denim
        "shoe_rgb": (0.950, 0.935, 0.895),       # Cream sneakers
        "shoe_accent_rgb": (0.900, 0.465, 0.385),# Coral accents
        "bag_rgb": (0.768, 0.515, 0.268),        # Warm caramel treat pouch
        "belt_rgb": (0.335, 0.230, 0.170),
    },
    {
        "slug": "maya",
        "display_name": "Maya",
        "style_tag": "Jaqueta Menta",
        "hair_style": "ponytail",
        "top_style": "jacket",
        "seed_offset": 20,
        "skin_rgb": (0.775, 0.568, 0.425),
        "blush_rgb": (0.860, 0.440, 0.380),
        "lip_tint_rgb": (0.720, 0.360, 0.320),
        "blush_strength": 0.28,
        "hair_rgb": (0.145, 0.145, 0.180),       # Soft charcoal-black ponytail
        "brow_rgb": (0.110, 0.105, 0.125),
        "eye_iris_rgb": (0.120, 0.068, 0.042),
        "mouth_rgb": (0.560, 0.265, 0.230),
        "top_rgb": (0.245, 0.725, 0.565),        # Fresh sporty mint jacket
        "pants_rgb": (0.235, 0.268, 0.325),      # Sleek dark charcoal joggers/jeans
        "shoe_rgb": (0.960, 0.920, 0.790),       # Warm cream-sand sneakers
        "shoe_accent_rgb": (0.245, 0.725, 0.565),# Mint accents
        "bag_rgb": (0.640, 0.415, 0.245),        # Cognac leather treat pouch
        "belt_rgb": (0.220, 0.190, 0.175),
    },
    {
        "slug": "sofia",
        "display_name": "Sofia",
        "style_tag": "Sueter Lavanda",
        "hair_style": "short_bob",
        "top_style": "tee",
        "seed_offset": 30,
        "skin_rgb": (0.955, 0.818, 0.735),
        "blush_rgb": (0.960, 0.570, 0.560),
        "lip_tint_rgb": (0.890, 0.530, 0.500),
        "blush_strength": 0.30,
        "hair_rgb": (0.845, 0.685, 0.345),       # Warm honey-golden blonde bob
        "brow_rgb": (0.540, 0.405, 0.210),
        "eye_iris_rgb": (0.185, 0.115, 0.060),   # Warm hazel-brown eyes
        "mouth_rgb": (0.640, 0.325, 0.285),
        "top_rgb": (0.655, 0.545, 0.850),        # Soft lavender sweater
        "pants_rgb": (0.400, 0.565, 0.785),      # Light sky-blue denim
        "shoe_rgb": (0.968, 0.965, 0.975),       # Crisp off-white sneakers
        "shoe_accent_rgb": (0.655, 0.545, 0.850),# Lavender accents
        "bag_rgb": (0.795, 0.565, 0.325),        # Warm honey-tan treat pouch
        "belt_rgb": (0.385, 0.275, 0.200),
    },
    {
        "slug": "lia",
        "display_name": "Lia",
        "style_tag": "Moletom Mostarda",
        "hair_style": "curly_afro",
        "top_style": "hoodie",
        "seed_offset": 40,
        "skin_rgb": (0.445, 0.288, 0.202),       # Rich warm deep brown skin
        "blush_rgb": (0.680, 0.310, 0.260),
        "lip_tint_rgb": (0.560, 0.250, 0.220),
        "blush_strength": 0.32,
        "hair_rgb": (0.145, 0.105, 0.095),       # Deep warm espresso-black curls
        "brow_rgb": (0.110, 0.075, 0.068),
        "eye_iris_rgb": (0.095, 0.052, 0.032),
        "mouth_rgb": (0.460, 0.215, 0.190),
        "top_rgb": (0.925, 0.720, 0.240),        # Energetic mustard hoodie
        "pants_rgb": (0.195, 0.275, 0.455),      # Deep indigo jeans
        "shoe_rgb": (0.920, 0.425, 0.365),       # Sporty coral-red sneakers
        "shoe_accent_rgb": (0.955, 0.840, 0.420),# Warm mustard-gold accents
        "bag_rgb": (0.740, 0.490, 0.255),        # Saddle-tan treat pouch
        "belt_rgb": (0.240, 0.165, 0.125),
    },
]


def render_full_lineup(built_paths, project_root):
    """Render all 4 Tutoras standing side by side with Bela the Toy Poodle (front 3/4 + rear view)."""
    omu.clear_scene()
    studio_col = bpy.data.collections.new("Lineup_Studio")
    bpy.context.scene.collection.children.link(studio_col)
    omu.setup_studio_scene(studio_col)

    # Widen studio lighting slightly to bathe all 5 characters evenly
    for o in studio_col.objects:
        if o.type == "LIGHT":
            o.data.energy *= 1.35
            o.data.size *= 1.45

    # Position all 4 owners cleanly across X (facing +Y) + Bela in front-center-right
    # Remember: from +Y looking -Y, +X is viewer's LEFT and -X is viewer's RIGHT!
    placements = [
        ("clara", Vector(( 1.38,  0.00, 0.0)), math.radians(-8.0)),
        ("maya",  Vector(( 0.48,  0.00, 0.0)), math.radians(-3.0)),
        ("sofia", Vector((-0.48,  0.00, 0.0)), math.radians( 3.0)),
        ("lia",   Vector((-1.38,  0.00, 0.0)), math.radians( 8.0)),
    ]

    for slug, loc, yaw in placements:
        blend_path = built_paths[slug]["blend_output"]
        if not os.path.exists(blend_path):
            continue
        holder = bpy.data.objects.new(f"Holder_{slug}", None)
        holder.location = loc
        holder.rotation_euler = Euler((0.0, 0.0, yaw), "XYZ")
        studio_col.objects.link(holder)

        with bpy.data.libraries.load(blend_path, link=False) as (data_from, data_to):
            data_to.objects = [
                n for n in data_from.objects
                if not n.startswith(("Cam_", "KeyLight", "FillLight", "RimLight", "TopSoftBox", "StudioFloor"))
            ]
        for o in data_to.objects:
            if o is None:
                continue
            studio_col.objects.link(o)
            if o.parent is None:
                o.parent = holder

    # Append Bela the Toy Poodle in front of the lineup for scale & style comparison!
    poodle_blend = os.path.join(project_root, "assets", "source", "poodle", "poodle.blend")
    if os.path.exists(poodle_blend):
        p_holder = bpy.data.objects.new("Holder_Poodle", None)
        p_holder.location = Vector((0.0, 0.62, 0.0))
        p_holder.rotation_euler = Euler((0.0, 0.0, math.radians(-10.0)), "XYZ")
        studio_col.objects.link(p_holder)
        with bpy.data.libraries.load(poodle_blend, link=False) as (data_from, data_to):
            data_to.objects = [
                n for n in data_from.objects
                if not n.startswith(("Cam_", "KeyLight", "FillLight", "RimLight", "TopSoftBox", "StudioFloor"))
            ]
        for o in data_to.objects:
            if o is None:
                continue
            studio_col.objects.link(o)
            if o.parent is None:
                o.parent = p_holder

    bpy.context.view_layer.update()

    cam_front = omu.make_cam(studio_col, "Cam_LineupFront", (0.0, 6.20, 1.32), (0.0, 0.05, 0.86), ortho=False, lens=50.0)
    cam_rear = omu.make_cam(studio_col, "Cam_LineupRear", (0.0, -5.80, 1.38), (0.0, 0.0, 0.90), ortho=False, lens=50.0)

    concepts_dir = os.path.join(project_root, "docs", "concepts")
    omu.render_camera(cam_front, os.path.join(concepts_dir, "owners_lineup_with_poodle.png"), res_x=1600, res_y=820)
    omu.render_camera(cam_rear, os.path.join(concepts_dir, "owners_lineup_rear_view.png"), res_x=1600, res_y=820)


def main():
    summaries = []
    built_paths = {}
    project_root = None

    for spec in OWNER_SPECS:
        meta, paths = omu.build_and_export_owner(spec)
        built_paths[spec["slug"]] = paths
        project_root = paths["project_root"]
        summaries.append((spec["display_name"], spec["hair_style"], meta["totals"]["vertices"], meta["totals"]["triangles"], meta["dimensions_meters_opengl"]["height_y"]))
        print(f"Built {spec['display_name']} ({spec['hair_style']}): {meta['totals']['vertices']} verts, {meta['totals']['triangles']} tris, H={meta['dimensions_meters_opengl']['height_y']}m")

    if project_root is not None:
        render_full_lineup(built_paths, project_root)

    print("=== ALL 4 OWNER AVATARS COMPLETE ===")
    for name, hs, v, t, h in summaries:
        print(f"  {name:<6} | {hs:<10} | {v:5d} verts | {t:5d} tris | height = {h:.4f} m")


if __name__ == "__main__":
    main()
